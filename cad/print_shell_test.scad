// Test piece for the smooth shell: its top front-left corner (top edge, corner, a bit of the window), same orientation and settings.
include <fifi_lib.scad>
rotate([0, 0, -90]) translate([0, 0, top_z]) rotate([180, 0, 0]) intersection() { outer_shell(); translate([42, 22, top_z - 40]) cube([60, 60, 60]); }
