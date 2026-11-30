/*
===========================================================================
Copyright (C) 2026 the OpenMoHAA team

This file is part of OpenMoHAA source code.

OpenMoHAA source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

OpenMoHAA source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OpenMoHAA source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

// Marks on terrain (tr_marks.c: R_AddMarkFragmentsToTerrain), built with port/tmtest.sh: 4000 random marks on a
// made-up hilly patch, their clipping planes made as R_MarkFragmentsWorld makes them, and every point of every
// fragment checked against the patch's true surface (the heightmap by rows of y, as cm_terrain.c and tr_terrain.c
// read it, on the mark code's own triangles). Every mark must have fragments, every point lie on the surface. Before
// session 118 none had any (the patch's cull tested one corner a plane, and every square took the first one's heights).

#include "tr_local.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

trGlobals_t	tr;
refimport_t	ri;
cvar_t		*ter_minMarkRadius;

// tr_marks.c's (not in tr_local.h)
void R_AddMarkFragmentsToTerrain( cTerraPatchUnpacked_t *pTerPatch, int numPlanes, const vec3_t *normals, float *dists,
	int maxPoints, vec3_t pointBuffer, markFragment_t *fragmentBuffer, int *returnedPoints, int *returnedFragments );

static world_t					world;
static cTerraPatchUnpacked_t	patch;

void QDECL Com_Error( int level, const char *error, ... ) { abort(); }
void QDECL Com_Printf( const char *msg, ... ) {}

static int SquareType( int terrainPatch, int i, int j ) {
	return 1;	// both of a square's triangles
}

static float H( int i, int j ) {
	return patch.heightmap[j * 9 + i] * 2.0f + patch.z0;
}

// the surface's height at (x, y) on the triangles tr_marks.c makes of each square
static float TrueHeight( float x, float y ) {
	int		i = (int)floorf( ( x - patch.x0 ) / 64.0f ), j = (int)floorf( ( y - patch.y0 ) / 64.0f );
	float	fx, fy, h00, h10, h11, h01;

	if ( i > 7 ) i = 7;
	if ( j > 7 ) j = 7;
	if ( i < 0 ) i = 0;
	if ( j < 0 ) j = 0;
	fx = ( x - patch.x0 ) / 64.0f - i;
	fy = ( y - patch.y0 ) / 64.0f - j;
	h00 = H( i, j ); h10 = H( i + 1, j ); h11 = H( i + 1, j + 1 ); h01 = H( i, j + 1 );
	if ( ( i + j ) & 1 ) {
		// v0 v3 v1 and v2 v1 v3: the diagonal from (i+1, j) to (i, j+1)
		return fx + fy <= 1.0f ? h00 + fx * ( h10 - h00 ) + fy * ( h01 - h00 )
			: h11 + ( 1.0f - fx ) * ( h01 - h11 ) + ( 1.0f - fy ) * ( h10 - h11 );
	}
	// v3 v2 v0 and v1 v0 v2: the diagonal from (i, j) to (i+1, j+1)
	return fx >= fy ? h00 + fx * ( h10 - h00 ) + fy * ( h11 - h10 ) : h00 + fy * ( h01 - h00 ) + fx * ( h11 - h01 );
}

int main( void ) {
	static vec3_t			pointBuffer[4096];
	static markFragment_t	fragments[512];
	int		k, i, marks = 4000, missing = 0, points = 0, off = 0;
	float	worst = 0.0f;

	srand( 118 );
	ri.CM_TerrainSquareType = SquareType;
	tr.world = &world;
	world.terraPatches = &patch;
	patch.x0 = 1024.0f;
	patch.y0 = -512.0f;
	patch.z0 = -300.0f;
	for ( i = 0; i < 81; i++ ) {
		patch.heightmap[i] = (unsigned char)( ( ( i % 9 ) * 37 + ( i / 9 ) * 23 + ( i * i ) % 41 ) % 120 );
	}

	for ( k = 0; k < marks; k++ ) {
		// a mark lying on the surface, its square's corners and a projection straight down, as a blast's
		float	r = 8.0f + ( rand() % 33 );
		float	px = patch.x0 + r + ( rand() % (int)( 512 - 2 * r ) ), py = patch.y0 + r + ( rand() % (int)( 512 - 2 * r ) );
		float	pz = TrueHeight( px, py );
		// clockwise seen from above: the side planes face in (the clip keeps what is in front of them, as of the near
		// and far planes)
		vec3_t	pts[4] = { { px - r, py - r, pz }, { px - r, py + r, pz }, { px + r, py + r, pz }, { px + r, py - r, pz } };
		vec3_t	projection = { 0.0f, 0.0f, -20.0f }, projectionDir, normals[6], v1, v2, mins, maxs, boxsize;
		float	dists[6], radius, frontpush, backpush, projdir;
		int		rp = 0, rf = 0, n;

		// R_MarkFragmentsWorld's planes
		VectorNormalize2( projection, projectionDir );
		ClearBounds( mins, maxs );
		for ( n = 0; n < 4; n++ ) {
			vec3_t temp;

			AddPointToBounds( pts[n], mins, maxs );
			VectorAdd( pts[n], projection, temp );
			AddPointToBounds( temp, mins, maxs );
			VectorMA( pts[n], -20, projectionDir, temp );
			AddPointToBounds( temp, mins, maxs );
		}
		VectorSubtract( maxs, mins, v1 );
		projdir = -DotProduct( v1, projectionDir );
		VectorMA( v1, projdir, projectionDir, boxsize );
		radius = VectorLength( boxsize );
		frontpush = radius >= 32.f ? 32.f : radius;
		backpush = radius;
		for ( n = 0; n < 4; n++ ) {
			VectorSubtract( pts[( n + 1 ) % 4], pts[n], v1 );
			VectorAdd( pts[n], projection, v2 );
			VectorSubtract( pts[n], v2, v2 );
			CrossProduct( v1, v2, normals[n] );
			VectorNormalize( normals[n] );
			dists[n] = DotProduct( normals[n], pts[n] );
		}
		VectorCopy( projectionDir, normals[4] );
		dists[4] = DotProduct( normals[4], pts[0] ) - frontpush;
		VectorCopy( projectionDir, normals[5] );
		VectorInverse( normals[5] );
		dists[5] = DotProduct( normals[5], pts[0] ) - backpush;

		R_AddMarkFragmentsToTerrain( &patch, 6, (const vec3_t *)normals, dists, 4096, pointBuffer[0], fragments, &rp, &rf );
		if ( !rf ) {
			missing++;
		}
		for ( n = 0; n < rp; n++ ) {
			float d = fabsf( pointBuffer[n][2] - TrueHeight( pointBuffer[n][0], pointBuffer[n][1] ) );

			points++;
			if ( d > 0.05f ) {
				off++;
			}
			if ( d > worst ) {
				worst = d;
			}
		}
	}
	printf( "%d marks on a patch of heights %.0f..%.0f: %d with no fragment; %d points, %d off the surface (worst %.1f units)\n",
		marks, patch.z0, patch.z0 + 2.0f * 119, missing, points, off, worst );
	return missing || off;
}
