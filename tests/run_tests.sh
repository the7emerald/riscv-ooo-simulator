#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
OUT_FILE="output.txt"
EXE="./main"
[[ -x "$EXE" ]] || EXE="./main.exe"
PROG_DIR="programs"

if [[ ! -x "$EXE" ]]; then
  echo "Simulator not found. Build first with: make" >&2
  exit 1
fi

for tool in file iconv diff mktemp tr cp; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Required test utility not found: $tool" >&2
    exit 1
  fi
done

tmp_dir=$(mktemp -d)
trap 'rm -rf "$tmp_dir"' EXIT
: > "$OUT_FILE"
failures=0

normalize_text() {
  local in_file="$1" out_file="$2" enc
  enc=$(file -b --mime-encoding "$in_file")
  if [[ "$enc" == utf-16le || "$enc" == utf-16be || "$enc" == utf-16 ]]; then
    iconv -f UTF-16 -t UTF-8 "$in_file" > "$tmp_dir/decoded"
  else
    cp "$in_file" "$tmp_dir/decoded"
  fi
  tr -d '\r' < "$tmp_dir/decoded" > "$out_file"
}

for i in {1..7}; do
  code_file="$PROG_DIR/code${i}.txt"
  ans_file="$PROG_DIR/ans${i}.txt"
  status="FAIL"

  if [[ ! -f "$code_file" || ! -f "$ans_file" ]]; then
    echo "Missing file(s): $code_file or $ans_file" >> "$OUT_FILE"
  elif "$EXE" "$code_file" > "$tmp_dir/stdout" 2> "$tmp_dir/stderr"; then
    normalize_text "$tmp_dir/stdout" "$tmp_dir/actual"
    normalize_text "$ans_file" "$tmp_dir/expected"
    if diff -u "$tmp_dir/expected" "$tmp_dir/actual" >> "$OUT_FILE"; then
      status="PASS"
    fi
  else
    echo "Simulator exited with an error for $code_file" >> "$OUT_FILE"
    cat "$tmp_dir/stdout" "$tmp_dir/stderr" >> "$OUT_FILE"
  fi

  echo "TC${i}: $status"
  echo "TC${i}: $status" >> "$OUT_FILE"
  if [[ "$status" == "FAIL" ]]; then
    failures=$((failures + 1))
  fi
done

echo "Wrote results to $OUT_FILE ($failures failed)"
[[ "$failures" -eq 0 ]]
