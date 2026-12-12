#!/usr/bin/env bash
# Extract the game's files from YOUR OWN Fallout 3 discs (Xbox 360, Game of the Year edition).
#
#   scripts/extract_game_data.sh <disc1.iso> <disc2.iso> [output-dir]        (output-dir default: ./game)
#
# disc1 = "Fallout 3 (USA, Europe)"; disc2 = "Fallout 3 GOTY (USA, Europe) (Disc 2)". See the README for the SHA-256 hashes.
# Result (nothing here ever goes into this repository; game/ is git-ignored):
#   <out>/assets/   disc 1's files (default.xex, Data/, ...) + default.xexp, the Title Update 3 patch, next to default.xex
#   <out>/update/   Title Update 3 (default.xexp + Update.esp), unpacked from disc 2's title_update.bin
#   <out>/dlc/      the five DLC packages from disc 2, as they are
# Needs: extract-xiso (on PATH, or it is built from source into ./.cache), python3, git + cmake + a C compiler (only to build extract-xiso).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; ROOT="$(cd "$HERE/.." && pwd)"

[ $# -ge 2 ] || { sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 1; }
DISC1="$(realpath "$1")"; DISC2="$(realpath "$2")"; OUT="$(realpath -m "${3:-$ROOT/game}")"
[ -f "$DISC1" ] || { echo "error: $DISC1 not found" >&2; exit 1; }
[ -f "$DISC2" ] || { echo "error: $DISC2 not found" >&2; exit 1; }
command -v python3 >/dev/null || { echo "error: python3 not found" >&2; exit 1; }

XISO="$(command -v extract-xiso || true)"
if [ -z "$XISO" ]; then
  for t in git cmake make cc; do command -v $t >/dev/null || { echo "error: extract-xiso is not installed and '$t' is missing to build it" >&2; exit 1; }; done
  echo "== building extract-xiso (XboxDev/extract-xiso) into $ROOT/.cache"
  mkdir -p "$ROOT/.cache"
  [ -d "$ROOT/.cache/extract-xiso" ] || git clone --depth 1 https://github.com/XboxDev/extract-xiso.git "$ROOT/.cache/extract-xiso"
  cmake -S "$ROOT/.cache/extract-xiso" -B "$ROOT/.cache/extract-xiso/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "$ROOT/.cache/extract-xiso/build" -j"$(nproc)" >/dev/null
  XISO="$(find "$ROOT/.cache/extract-xiso/build" -type f -name extract-xiso -perm -u+x | head -1)"
  [ -n "$XISO" ] || { echo "error: could not build extract-xiso" >&2; exit 1; }
fi
echo "== using $XISO"

WORK="$OUT/.extract-tmp"; rm -rf "$WORK"; mkdir -p "$WORK/disc1" "$WORK/disc2"
echo "== extracting disc 1"; "$XISO" -d "$WORK/disc1" -x "$DISC1" >/dev/null
echo "== extracting disc 2"; "$XISO" -d "$WORK/disc2" -x "$DISC2" >/dev/null
[ -f "$WORK/disc1/default.xex" ] || { echo "error: disc 1 has no default.xex: is it really the Fallout 3 game disc?" >&2; exit 1; }
[ -f "$WORK/disc2/title_update.bin" ] || { echo "error: disc 2 has no title_update.bin: is it really the GOTY disc 2?" >&2; exit 1; }

rm -rf "$OUT/assets" "$OUT/update" "$OUT/dlc"
mkdir -p "$OUT"
mv "$WORK/disc1" "$OUT/assets"
echo "== unpacking Title Update 3"
python3 "$HERE/stfs_extract.py" "$WORK/disc2/title_update.bin" "$OUT/update" >/dev/null
[ -f "$OUT/update/default.xexp" ] || { echo "error: title update unpacking gave no default.xexp" >&2; exit 1; }
cp "$OUT/update/default.xexp" "$OUT/assets/default.xexp"      # the code generator and the game want the patch next to default.xex
echo "== collecting the DLC packages"
mkdir -p "$OUT/dlc"
cp "$WORK/disc2/content/0000000000000000/FFED2000/FFFFFFFF/"* "$OUT/dlc/"
rm -rf "$WORK"

echo
echo "done. $OUT:"
du -sh "$OUT/assets" "$OUT/update" "$OUT/dlc" | sed 's/^/  /'
echo "Switch: copy these three folders to sdmc:/switch/fo3/ (next to fo3.nro). PC builds: the other scripts use them from here."
