#!/bin/sh
# Build the tests, then run the four parts of the DL4 tests side by side (or with --fours: MM4, FM4, DM4, AM4; --echodrive).
cd "$(dirname "$0")/.." || exit 1
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
log=$(mktemp)
cmake --build build -j10 --target PedalTests > "$log" 2>&1 || { grep -E "error" "$log" | sort -u | head -20; exit 1; }
grep -E "warning" "$log" | grep -iE "line6|dl4|fours|sib" | sort -u
out=$(mktemp -d)
for i in 0 1 2 3; do build/PedalTests_artefacts/Release/PedalTests ${1:---dl4} $i > "$out/$i" 2>&1 & done
wait
cat "$out"/?
