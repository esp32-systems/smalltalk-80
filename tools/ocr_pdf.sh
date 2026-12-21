#!/bin/bash
# ocr_pdf.sh PDF OUTDIR [JOBS]
# OCR an image-only scanned PDF page by page with tesseract.
# Writes OUTDIR/<name>.txt with a "==== page N ====" line before each page,
# so text can be cited by PDF page number. Intermediate page images go in a
# temporary directory that is removed afterwards.
set -euo pipefail
# English model: /usr/share/tessdata has none here, so use the copy
# downloaded to the reference directory (tessdata_best eng.traineddata).
export TESSDATA_PREFIX=${TESSDATA_PREFIX:-/aux/claude/p-system-sources/tessdata}
# One thread per tesseract: the script already runs one process per core,
# and tesseract's own OpenMP threads on top of that overload the machine.
export OMP_THREAD_LIMIT=1
pdf=$(realpath "$1"); out=$(realpath "$2"); jobs=${3:-$(nproc)}
name=$(basename "$pdf" .pdf)
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
pages=$(pdfinfo "$pdf" | awk '/^Pages:/{print $2}')
seq 1 "$pages" | xargs -P "$jobs" -I{} sh -c '
  n=$(printf %04d {})
  pdftoppm -f {} -l {} -r 300 -gray -png "$1" "$2/p$n" >/dev/null 2>&1
  img=$(ls "$2"/p$n*.png | head -1)
  tesseract "$img" "$2/t$n" -l eng --psm 6 >/dev/null 2>&1 || echo "page {}: OCR failed" >&2
  rm -f "$img"' _ "$pdf" "$tmp"
mkdir -p "$out"
shopt -s nullglob
for t in "$tmp"/t*.txt; do
  n=$(basename "$t" .txt); echo "==== page $((10#${n#t})) ===="; cat "$t"
done > "$out/$name.txt"
echo "$name: $pages pages -> $out/$name.txt"
