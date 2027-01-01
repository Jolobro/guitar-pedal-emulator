#!/bin/zsh
# Paints Dead Reckoning's four places into Source/Art, each saved once, 6, 16 and 40 times. Takes about a minute.
set -e
here=${0:A:h}; out=${1:-$here/../../Source/Art}; tmp=$(mktemp -d)
DEVELOPER_DIR=/Library/Developer/CommandLineTools clang++ -std=c++20 -O3 -ffast-math -o $tmp/places $here/places.cpp -lz
$tmp/places $tmp ${2:-160}
$here/../../.venv/bin/python $here/resave.py $tmp $out
rm -r $tmp
