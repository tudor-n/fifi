// v4.1 (10 Dec): the 2 corner ToF holders (left + right on one plate), PETG. Printed upside down
// (the cap/arm top on the bed); tree supports "on build plate only" under the angled pads.
// Each holder's cap REPLACES the spacer on a FRONT deck leg: superglue it on (holes lined up, like
// print_deck_spacers_tapped), then the deck's M3x10 screws into the cap's tap hole.
// Tape (double-sided foam) or hot-glue a GY-VL53L0XV2 to the underside of each pad, chip facing away.
include <fifi_lib.scad>
translate([0, 0, deck_z]) rotate([180, 0, 0]) { translate([0, 12, 0]) tof_holder(1); translate([0, -12, 0]) tof_holder(-1); }
