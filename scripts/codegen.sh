#!/usr/bin/env bash
# Recompile the game: default.xex (+ Title Update 3) -> C++ (app/generated), then the project's post-codegen passes.
#   scripts/codegen.sh
# Always starts from a fresh code generation: the post-codegen passes must run exactly once on a tree (running them
# twice on the same files gives different code). With the fixed hash seed below the result is reproducible.
source "$(dirname "$0")/common.sh"
require_tree; require_game
REX="$GECK_TREE/sdk/out/linux-amd64/rexglue"
[ -x "$REX" ] || { echo "error: $REX missing: run scripts/build_host_tools.sh first" >&2; exit 1; }
need python3 "needed by the post-codegen passes"
cd "$GECK_TREE/app"
export REXGLUE_DUMP_IMAGE="$GECK_TREE/out/renut_image.bin"; mkdir -p "$GECK_TREE/out"
rm -rf generated
echo "== code generation"
"$REX" codegen --ignore-stamp renut_manifest.toml 2>&1 | grep -v "float16" | grep -E "Unresolved|Codegen summary|Done in|rror|Failed" | tail -40 || true
[ -d generated ] && [ -n "$(ls generated 2>/dev/null)" ] || { echo "error: code generation produced nothing" >&2; exit 1; }
echo "== post-codegen passes (takes a few minutes)"
cd "$GECK_TREE"
# fixed hash seed: the passes iterate Python sets, so without it two runs on the same input differ in a few lines
PYTHONHASHSEED=0 python3 -s tools/post_codegen.py 2>&1 | tail -30
# the build must not run the generator again by itself (it would drop the passes above)
touch "$GECK_TREE/app/generated/codegen.build.stamp"
echo "generated code ready: $GECK_TREE/app/generated ($(du -sh "$GECK_TREE/app/generated" | cut -f1))"
