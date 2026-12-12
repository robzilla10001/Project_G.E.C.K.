#!/usr/bin/env bash
# Build the PC (Linux x86-64) version.        scripts/build_pc.sh [extra ninja targets; default: renut]
# Result: $GECK_TREE/app/out/build/pc/renut   (run it with scripts/run_pc.sh)
source "$(dirname "$0")/common.sh"
require_tree
[ -f "$GECK_TREE/app/generated/codegen.build.stamp" ] || { echo "error: no generated code: run scripts/codegen.sh first" >&2; exit 1; }
need cmake build; need ninja build; need clang-20 "clang 20 is required"; need glslangValidator "package glslang-tools"
GCCDIR=${GECK_GCC_INSTALL_DIR:+--gcc-install-dir=$GECK_GCC_INSTALL_DIR}
SDK="$GECK_TREE/sdk"
cd "$GECK_TREE/app"
cmake -S . -B out/build/pc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
  -DREXSDK_DIR="$SDK" -DBANJO_GLSLANG_VALIDATOR="$(command -v glslangValidator)" \
  -DSASRT_VMX_FAST_ESTIMATES=OFF -DSASRT_VMX_FUSED_MADD=OFF -DBLUR_FMADDS_SINGLE=OFF \
  -DCMAKE_LIBRARY_ARCHITECTURE=x86_64-linux-gnu -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DHAVE_WL_VERSION_SCRIPT=1 \
  -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2 ${GCCDIR:-} -I$SDK/thirdparty/imgui" \
  -DCMAKE_EXE_LINKER_FLAGS="${GECK_LDFLAGS:-}" -DCMAKE_SHARED_LINKER_FLAGS="${GECK_LDFLAGS_SHARED:-}"
# codegen.sh is the only thing that generates code; keep the build from regenerating it (a reconfigure, e.g. after new
# shader captures, would otherwise make ninja re-run the generator and drop the post-codegen passes)
touch "$GECK_TREE/app/generated/codegen.build.stamp"
cmake --build out/build/pc -j"$GECK_JOBS" -- -k 0 "${@:-renut}"
echo "PC build done: $GECK_TREE/app/out/build/pc/renut"
