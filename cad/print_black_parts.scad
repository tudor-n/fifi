// One plate, all black parts: front bumper (front face down) + 3 sensor masks (face down) + clip for the left side cap (flange down). Fast PETG: python3 make_shell_3mf.py black
include <front_bumper.scad>
include <cap_clip.scad>
$fn = 64;
rotate([0, 0, 90]) rotate([0, 90, 0]) translate([-fb_xo, 0, -plate_z - 8]) front_bumper();
for (i = [-1:1]) translate([i * 30, 24, mask[2] + mask[3]]) rotate(90) tof_mask();
translate([-36, 49, 0]) rotate([90, 0, 0]) translate([-sw_x, -cl_yi, -sw_z]) cap_clip();
