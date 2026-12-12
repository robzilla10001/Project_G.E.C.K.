#!/usr/bin/env bash
# Shared settings for the Project G.E.C.K. scripts. Source this file; do not run it.
#
# Folders (override with environment variables):
#   GECK_TREE  where the build tree is assembled (the base + our overlay)   default: <repo>/build-tree
#   GECK_GAME  where the extracted game files are (assets/ update/ dlc/)   default: <repo>/game
#
# Toolchain knobs (all optional):
#   GECK_JOBS             parallel build jobs                                  default: all cores
#   GECK_GCC_INSTALL_DIR  GCC 14 install dir clang should take libstdc++ from, e.g. /usr/lib/gcc/x86_64-linux-gnu/14
#   GECK_LDFLAGS          extra linker flags for executables  (only needed when your glibc is older than 2.38)
#   GECK_LDFLAGS_SHARED   extra linker flags for shared libraries (same case)
#   GECK_GLIBC            directory with a newer glibc (the folder holding ld-linux-x86-64.so.2), for the bundled DXC wrapper (same case)
#   GECK_LD_LIBRARY_PATH  LD_LIBRARY_PATH for the game only (scripts/run_pc.sh), e.g. to point it at newer Mesa/Vulkan libraries
set -euo pipefail

GECK_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export GECK_ROOT
export GECK_TREE="${GECK_TREE:-$GECK_ROOT/build-tree}"
export GECK_GAME="${GECK_GAME:-$GECK_ROOT/game}"
export GECK_JOBS="${GECK_JOBS:-$(nproc)}"

# The base we build on (ChanseyIsTheBest's renut_nx_ultimate_base), pinned to the commit our overlay was made against.
export GECK_BASE_URL="https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base.git"
export GECK_BASE_COMMIT="1b8b23c8ff39bbe9b12de1d0610fb87f213caff4"

need() { command -v "$1" >/dev/null 2>&1 || { echo "error: '$1' not found in PATH ($2)" >&2; exit 1; }; }
require_tree() { [ -f "$GECK_TREE/app/renut_manifest.toml" ] || { echo "error: no build tree at $GECK_TREE: run scripts/setup_tree.sh first" >&2; exit 1; }; }
require_game() {
  for f in assets/default.xex assets/default.xexp update/default.xexp; do
    [ -e "$GECK_GAME/$f" ] || { echo "error: $GECK_GAME/$f missing: run scripts/extract_game_data.sh first" >&2; exit 1; }
  done
}
