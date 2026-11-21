#!/usr/bin/env bash
# run_validation.sh — end-to-end consistency validation of EventTagEncoder output.
#
#   validation/run_validation.sh [AT_FILE] [OUT_DIR]
#
#   AT_FILE  AnalysisTree input with 1000 events (default: ../example_data/00001/00001.analysistree.root)
#   OUT_DIR  where everything is written         (default: validation/out)
#
# Steps (see README.md):
#   1. build the EventTagger executables (cmake --build build)
#   2. encode with first.yaml  -> OUT_DIR/first.eventtag.root   ({nSTS})
#   3. encode with second.yaml -> OUT_DIR/second.eventtag.root  ({phiRP, nSTS})
#   4. ROOT: AddFriend ET <-> AT, compare first vs second, plot both categories (validate_evtag.C)
# Exit code 0 only if every check reports 0 mismatches.
set -euo pipefail

VAL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ET_DIR="$(dirname "$VAL_DIR")"
BUILD="$ET_DIR/build"
AT_FILE="$(cd "$(dirname "${1:-$ET_DIR/../example_data/00001/00001.analysistree.root}")" && pwd)/$(basename "${1:-00001.analysistree.root}")"
OUT="${2:-$VAL_DIR/out}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"

[[ -f "$AT_FILE" ]] || { echo "input not found: $AT_FILE" >&2; exit 1; }

echo "== 1. build"
cmake --build "$BUILD" --target EventTagEncoder >/dev/null

# ROOT/AnalysisTree/EventTagCommon.hpp paths for the macro; yaml-cpp for ReadConfig inside cling
source "$BUILD/evtag_env.sh"
YAML_LIB="$(grep -E '^yaml-cpp_DIR' "$BUILD/CMakeCache.txt" | cut -d= -f2)/../.."
export DYLD_LIBRARY_PATH="$YAML_LIB:${DYLD_LIBRARY_PATH:-}"
export LD_LIBRARY_PATH="$YAML_LIB:${LD_LIBRARY_PATH:-}"

printf '%s\n' "$AT_FILE" > "$OUT/files.txt"   # the encoder takes a file list

encode() {  # encode <name>: <name>.yaml -> OUT/<name>.eventtag.root
  local name=$1 dir="$OUT/$1"
  rm -rf "$dir"
  "$BUILD/EventTagEncoder" -i "$VAL_DIR/$name.yaml" -f "$OUT/files.txt" -o "$dir" 2> "$OUT/$name.encoder.log"
  mv "$dir/evtag.$(basename "$AT_FILE")" "$OUT/$name.eventtag.root"
  rm -rf "$dir"   # the remaining CSV database is not used here
  echo "   -> $OUT/$name.eventtag.root"
}
echo "== 2. encode first.yaml";  encode first
echo "== 3. encode second.yaml"; encode second

echo "== 4. ROOT validation (log: $OUT/validate.log)"
cd "$VAL_DIR"
root -l -b -q "validate_evtag.C(\"$AT_FILE\", \"$OUT/first.eventtag.root\", \"$OUT/second.eventtag.root\", \"$VAL_DIR/first.yaml\", \"$VAL_DIR/second.yaml\", \"$OUT\")" \
  > "$OUT/validate.log" 2>&1 || true
# print the report, not ROOT's TStreamerInfo warnings about the example data
sed -n '/^second.eventtag.root tag order/p;/^entries:/p;/^=====/,$p' "$OUT/validate.log"
grep -q '^VALIDATION PASSED' "$OUT/validate.log"
