#!/bin/zsh
# Renders The Autopilot's panel art (autopilot.html) into the image layers the plugin draws:
# base (nothing lit), lit (everything lit), the hatch door, the knob caps, and the number glyphs.
set -e
here=${0:A:h}; out=$here/../../Source/Art; tmp=$(mktemp -d)
chrome="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
shot() { "$chrome" --headless --disable-gpu --hide-scrollbars --user-data-dir=$tmp/$1 --default-background-color=00000000 \
  --force-device-scale-factor=$3 --window-size=$2 --virtual-time-budget=4000 --screenshot=$tmp/$1.png "file://$here/autopilot.html#layer-$1" >/dev/null 2>&1 }
shot base 560,450 3 & shot lit 560,450 3 & shot door 560,450 3 & shot knobs 560,450 3 & shot glyphs 1920,96 1 &
"$chrome" --headless --disable-gpu --user-data-dir=$tmp/m --virtual-time-budget=4000 --dump-dom "file://$here/autopilot.html#layer-glyphs" 2>/dev/null | grep -o 'ADVANCES[^<]*' | head -1 &
wait
for l in base lit; do sips -s format jpeg -s formatOptions 90 $tmp/$l.png --out $out/autopilot_$l.jpg >/dev/null; done
for l in door knobs glyphs; do cp $tmp/$l.png $out/autopilot_$l.png; done
rm -rf $tmp; ls -la $out
echo 'Now build PedalTests and run: PedalTests --autopilot-picture Source/Art/autopilot_picture.png (the browser thumbnail)'
