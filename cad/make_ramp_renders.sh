#!/bin/sh
# world-frame STLs for render_ramp.scad (dark renders go to /tmp/r_*.png)
set -e; cd "$(dirname "$0")"; mkdir -p /tmp/wst
for p in A B C; do printf 'include <ramp.scad>\nramp_%s(1);\n' $p > _w$p.scad; openscad -o /tmp/wst/$p.stl _w$p.scad; done
printf 'include <ramp.scad>\ntop_frame(1) clamp();\n' > _wK.scad; openscad -o /tmp/wst/K.stl _wK.scad
rm -f _w?.scad
xvfb-run -a openscad -o /tmp/r_iso.png -D 'view="iso"' --camera=250,0,40,58,0,212,1250 --imgsize=1600,1000 --colorscheme="Tomorrow Night" render_ramp.scad
xvfb-run -a openscad -o /tmp/r_side.png -D 'view="side"' --camera=290,0,45,90,0,0,760 --projection=o --imgsize=1800,620 --colorscheme="Tomorrow Night" render_ramp.scad
