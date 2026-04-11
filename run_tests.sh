#!/usr/bin/env bash
set -u

OUT_FILE="output.txt"
EXE="./main"
PROG_DIR="programs"

: > "$OUT_FILE"

if [[ ! -x "$EXE" ]]; then
  echo "Executable ./main not found. Build first with: make compile FILE=main.cpp" >&2
  exit 1
fi

normalize_text() {
  local in_file="$1"
  local out_file="$2"
  local enc

  # Detect encoding robustly. UTF-16 answer files need conversion; normal UTF-8 output does not.
  enc=$(file -b --mime-encoding "$in_file" 2>/dev/null || echo "unknown")
  if [[ "$enc" == utf-16le || "$enc" == utf-16be || "$enc" == utf-16 ]]; then
    iconv -f UTF-16 -t UTF-8 "$in_file" > "$out_file"
  else
    cp "$in_file" "$out_file"
  fi

  # Normalize line endings for stable diff behavior across platforms.
  tr -d '\r' < "$out_file" > "${out_file}.tmp"
  mv "${out_file}.tmp" "$out_file"
}

for i in {1..7}; do
  code_file="$PROG_DIR/code${i}.txt"
  ans_file="$PROG_DIR/ans${i}.txt"

  if [[ ! -f "$code_file" || ! -f "$ans_file" ]]; then
    echo "TC${i}: FAIL" >> "$OUT_FILE"
    echo "Missing file(s): $code_file or $ans_file" >> "$OUT_FILE"
    echo >> "$OUT_FILE"
    continue
  fi

  tmp_out=$(mktemp)
  tmp_err=$(mktemp)
  tmp_out_norm=$(mktemp)
  tmp_ans_norm=$(mktemp)

  "$EXE" "$code_file" > "$tmp_out" 2> "$tmp_err"

  normalize_text "$tmp_out" "$tmp_out_norm"
  normalize_text "$ans_file" "$tmp_ans_norm"

  if diff -q "$tmp_out_norm" "$tmp_ans_norm" >/dev/null 2>&1; then
    echo "TC${i}: PASS" >> "$OUT_FILE"
  else
    echo "TC${i}: FAIL" >> "$OUT_FILE"
    echo "Program output:" >> "$OUT_FILE"
    cat "$tmp_out" >> "$OUT_FILE"
    if [[ -s "$tmp_err" ]]; then
      echo >> "$OUT_FILE"
      echo "Program errors:" >> "$OUT_FILE"
      cat "$tmp_err" >> "$OUT_FILE"
    fi
    echo >> "$OUT_FILE"
  fi

  rm -f "$tmp_out" "$tmp_err" "$tmp_out_norm" "$tmp_ans_norm"
done

echo "Wrote results to $OUT_FILE"
