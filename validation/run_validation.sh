#!/usr/bin/env bash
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
cmake --build "$BUILD" --target EventTagCodec EventTag >/dev/null

source "$BUILD/evtag_env.sh"

printf '%s\n' "$AT_FILE" > "$OUT/files.txt"

encode() {
  local name=$1 dir="$OUT/$1"
  rm -rf "$dir"
  "$BUILD/EventTagCodec" encode -i "$VAL_DIR/$name.yaml" -f "$OUT/files.txt" -o "$dir" 2> "$OUT/$name.encoder.log"
  mv "$dir/$(basename "$AT_FILE" | cut -d. -f1).evtag.root" "$OUT/$name.eventtag.root"
  rm -rf "$dir"
  echo "   -> $OUT/$name.eventtag.root"
}
echo "== 2. encode first.yaml";  encode first
echo "== 3. encode second.yaml"; encode second

echo "== 4. ROOT validation (log: $OUT/validate.log)"
cd "$VAL_DIR"
root -l -b -q "validate_evtag.C(\"$AT_FILE\", \"$OUT/first.eventtag.root\", \"$OUT/second.eventtag.root\", \"$VAL_DIR/first.yaml\", \"$VAL_DIR/second.yaml\", \"$OUT\")" \
  > "$OUT/validate.log" 2>&1 || true
sed -n '/^second.eventtag.root tag order/p;/^entries:/p;/^=====/,$p' "$OUT/validate.log"
grep -q '^VALIDATION PASSED' "$OUT/validate.log"
