#!/bin/zsh
# Paints Say Again's picture into Source/Art (20 s). It's kept clean: the panel does the damage itself.
set -e
here=${0:A:h}; out=${1:-$here/../../Source/Art}; tmp=$(mktemp -d)
DEVELOPER_DIR=/Library/Developer/CommandLineTools clang++ -std=c++20 -O3 -ffast-math -o $tmp/gate $here/gate.cpp -lz
$tmp/gate $tmp/gate.png ${2:-260}
sips -s format jpeg -s formatOptions 90 $tmp/gate.png --out $out/sayagain_gate.jpg >/dev/null
rm -r $tmp
