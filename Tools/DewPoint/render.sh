#!/bin/zsh
# Paints Dew Point's pictures into Source/Art: the panel, the same place under water and in bad weather, and the sheet of
# everything that moves. Takes about ten seconds.
set -e
here=${0:A:h}; out=${1:-$here/../../Source/Art}; tmp=$(mktemp -d)
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
for part in scene sprites; do clang++ -std=c++20 -O3 -ffast-math -o $tmp/$part $here/$part.cpp -lz & done; wait
$tmp/scene $tmp 3
$tmp/sprites $tmp 4
for p in base deep gloomy; do sips -s format jpeg -s formatOptions 86 $tmp/dewpoint_$p.png --out $out/dewpoint_$p.jpg >/dev/null; done
cp $tmp/dewpoint_sprites.png $out/
rm -r $tmp
ls -la $out/dewpoint_*
