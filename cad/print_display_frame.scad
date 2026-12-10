// v4 (8 Dec): display clamp frame, print 1 in PETG, front face (the side that touches the screen) on the bed.
// Tree supports "on build plate only" for the 4 ears (they sit 3.5 mm up). 4 x M3x10 into the shell's bosses.
include <fifi_lib.scad>
translate([0, 0, dsp_xmb]) rotate([0, 90, 0]) translate([0, 0, 0]) clamp_frame();
