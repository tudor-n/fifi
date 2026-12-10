// v4 (8 Dec): print 1 in PETG, deck side down. Natural/translucent PETG lets the bottle sensor see through the 0.6 mm skin.
include <fifi_lib.scad>
translate([0, 0, -deck_z]) mid_deck();
