#!/usr/bin/env bash
set -euo pipefail

VAL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$(dirname "$VAL_DIR")/build"
DATA="${1:-$VAL_DIR/data}"
OUT="${2:-$VAL_DIR/out}"

[[ -d "$DATA" ]] || { echo "data folder not found: $DATA (see README.md, step 1)" >&2; exit 1; }
DATA="$(cd "$DATA" && pwd)"
shopt -s nullglob
INPUTS=("$DATA"/*.analysistree.root)
(( ${#INPUTS[@]} )) || { echo "no *.analysistree.root in $DATA (see README.md, step 1)" >&2; exit 1; }
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"

echo "== 1. file list: ${#INPUTS[@]} files from $DATA"
printf '%s\n' "${INPUTS[@]}" > "$OUT/files.txt"
echo "   -> $OUT/files.txt"

echo "== 2. build"
cmake --build "$BUILD" --target EventTagCodec EventTag >/dev/null
source "$BUILD/evtag_env.sh"

encode() {
  rm -rf "${OUT:?}/$1"
  "$BUILD/EventTagCodec" encode -i "$VAL_DIR/$1.yaml" -f "$OUT/files.txt" -o "$OUT/$1" 2> "$OUT/$1.encoder.log" | sed 's/^/   /'
}
echo "== 3. encode first.yaml";  encode first
echo "== 4. encode second.yaml"; encode second

echo "== 5. ROOT validation (log: $OUT/validate.log)"
root -l -b -q "$VAL_DIR/validate_evtag.C(\"$OUT/files.txt\", \"$OUT/first\", \"$OUT/second\", \"$VAL_DIR/first.yaml\", \"$VAL_DIR/second.yaml\", \"$OUT\")" \
  > "$OUT/validate.log" 2>&1 || true
sed -n '/^input /p;/^second tag order/p;/^=====/,/^VALIDATION/p' "$OUT/validate.log"
grep -q '^VALIDATION PASSED' "$OUT/validate.log"
