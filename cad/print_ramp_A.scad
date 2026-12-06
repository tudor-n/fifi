// fifi ramp, piece A - print flat on its underside, no supports. See ramp.scad.
include <ramp.scad>
translate([-0 * cos(ramp_alpha), 0, 0]) rotate([0, ramp_alpha, 0]) ramp_A();
