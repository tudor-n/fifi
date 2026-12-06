// fifi ramp, top piece C for desk 1 on the RIGHT of desk 2 (you facing the wall).
// Twists into desk 2's 4.39 deg slope. Print flat on its underside, no supports.
include <ramp.scad>
translate([-joint2 * cos(ramp_alpha), 0, 0]) rotate([0, ramp_alpha, 0]) ramp_C(-1);
