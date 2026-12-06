// fifi ramp clamp - print standing on its front face (the face the ramp hangs against),
// no supports. Threads copied from Tudor's camera clamp: use 2 x his clamp_screw.stl.
include <ramp.scad>
translate([0, 0, -Xh]) rotate([0, -90, 0]) clamp();
