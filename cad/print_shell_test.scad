// Test piece for the smooth shell: its top front-left corner (top edge, corner, flat wall next to it, a bit of the spring that presses on the screen), same orientation and settings.
include <fifi_lib.scad>
rotate([0, 0, -90]) translate([0, 0, top_z]) rotate([180, 0, 0]) intersection() { outer_shell(); translate([52, 35, top_z - 15]) cube([60, 60, 60])   /* 15 mm tall: the height sets the print time (10 s a layer) */; }
