// Print 1 left + 1 right (side = 1 / -1), liner face down. No supports.
include <fifi_lib.scad>
side = 1;
mirror([side < 0 ? 1 : 0, 0, 0]) translate([0, 0, -liner_y0]) rotate([-90, 0, 0]) mirror([0, 0, 1]) mirror([0, 1, 0]) wheel_tub();
