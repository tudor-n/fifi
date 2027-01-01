// Print plate: both left-side caps, PLA, no supports. A lies on its outer face; B stands like the shell, so its lines match.
include <side_caps.scad>
$fn = 96;
translate([-20, 0, 0]) rotate([-90, 0, 0]) translate([-sw_x, -yw - cap_f, -sw_z]) cap_a();
translate([20, 0, 0]) rotate([0, 0, 180]) translate([-sw2_x, -yw, -plate_top - 0.4]) cap_b();
