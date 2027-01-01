// Print: BLACK PLA, FRONT FACE DOWN as placed, no supports.
include <front_bumper.scad>
$fn = 64;
rotate([0, 0, 90]) rotate([0, 90, 0]) translate([-fb_xo, 0, -plate_z - 8]) front_bumper();
