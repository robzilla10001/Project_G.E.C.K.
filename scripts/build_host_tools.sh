#!/usr/bin/env bash
# Build the code generator (rexglue, the PPC -> C++ recompiler of the ReXGlue SDK fork) for this machine.
#   scripts/build_host_tools.sh        result: $GECK_TREE/sdk/out/linux-amd64/rexglue
source "$(dirname "$0")/common.sh"
require_tree; need cmake "build tool"; need ninja "build tool"; need clang-20 "clang 20 is required"
GCCDIR=${GECK_GCC_INSTALL_DIR:+--gcc-install-dir=$GECK_GCC_INSTALL_DIR}
S="$GECK_TREE/sdk"
cmake -S "$S" -B "$S/out/host" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DHAVE_WL_VERSION_SCRIPT=1 -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_BUILD_TESTS=OFF \
  -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2 ${GCCDIR:-}" \
  -DCMAKE_EXE_LINKER_FLAGS="${GECK_LDFLAGS:-}"
cmake --build "$S/out/host" --target rexglue -j"$GECK_JOBS"
ls -la "$S/out/linux-amd64/rexglue"
