// Print 1 in PETG, upside down (roof on the bed) as placed here. No supports.
include <fifi_lib.scad>
translate([0, 0, deck_z + deck_t]) rotate([180, 0, 0]) body_shell();
