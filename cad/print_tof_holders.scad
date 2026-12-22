// v4.1 (10 Dec): the 2 corner ToF holders (left + right on one plate), PETG. Printed upside down
// (the cap/arm top on the bed); tree supports "on build plate only" under the angled pads.
// Each holder's cap REPLACES the spacer on a FRONT deck leg, no glue: an M3x18 countersunk goes through the
// deck and the 8.4 mm cap (clearance hole) 6.6 mm into the leg and clamps it.
// GY-VL53L0XV2 on the underside of each pad, chip facing away: 17 Dec - 2 x M1.7x5 through print_tof_washers
// into the bosses (was: tape / hot glue).
include <fifi_lib.scad>
translate([0, 0, deck_z]) rotate([180, 0, 0]) { translate([0, 12, 0]) tof_holder(1); translate([0, -12, 0]) tof_holder(-1); }
