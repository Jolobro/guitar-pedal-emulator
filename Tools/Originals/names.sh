#!/bin/zsh
# Draws the pedals' names in white, four times their size: Source/Art/name_*.png. (Typefaces: Poiret One, Amatic SC, IM Fell English SC and
# Stardos Stencil, all under the SIL Open Font License, fetched by Chrome from Google Fonts.)
set -e
here=${0:A:h}; out=$here/../../Source/Art; tmp=$(mktemp -d)
chrome="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
for n in thinice murmuration twelveclocks allclear; do
  "$chrome" --headless --disable-gpu --hide-scrollbars --user-data-dir=$tmp/$n --default-background-color=00000000 --force-device-scale-factor=4 \
    --window-size=420,90 --virtual-time-budget=8000 --screenshot=$out/name_$n.png "file://$here/names.html#$n" >/dev/null 2>&1 &
done
wait; rm -rf $tmp; ls -la $out/name_*.png
