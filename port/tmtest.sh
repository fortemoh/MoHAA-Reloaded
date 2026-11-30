#!/bin/bash
# Marks on terrain (code/renderer_metal/tr_marks.c: R_AddMarkFragmentsToTerrain) against the patch's true surface:
# the unit test code/renderer_metal/tests/test_terrain_marks.c, 4000 random marks on a made-up hilly patch, every
# fragment's point on the surface and no mark without one. Built into build.noindex/tmtest/ under AddressSanitizer and
# UBSan and run, ~2 s.
#   port/tmtest.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"

OUT="$OMM_BUILD/tmtest"
mkdir -p "$OUT"
C="$OMM_ROOT/code"
clang -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=alignment -fno-omit-frame-pointer \
	-fno-sanitize-recover=all -D_LINUX=1 -I"$C/renderer_metal" -I"$C/renderercommon" -I"$C/qcommon" \
	"$C/renderer_metal/tests/test_terrain_marks.c" "$C/renderer_metal/tr_marks.c" "$C/qcommon/q_math.c" \
	"$C/qcommon/q_shared.c" -o "$OUT/test_terrain_marks"
"$OUT/test_terrain_marks"
