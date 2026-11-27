// Print 1, top on the bed (as placed here). Use supports only under the display window's lower edge (a 74 mm bridge).
include <fifi_lib.scad>
translate([0, 0, top_z]) rotate([180, 0, 0]) outer_shell();
