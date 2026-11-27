// Print 2 in PETG, flat top side down.
include <fifi_lib.scad>
translate([0, 0, strap_top]) rotate([180, 0, 0]) strap();
