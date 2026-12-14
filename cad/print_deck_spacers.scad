// CURRENT (10 Dec): 2 x 8.4 mm spacers for the REAR deck legs (deck raised to z 54.4), clearance hole, no glue:
// M3x18 countersunk through the deck and the spacer into the leg. (print_deck_spacers_tapped = glued fallback.)
// v4 (8 Dec): 2 loose spacers (rear legs), 6 mm, between the chassis' deck legs and the raised mid deck. Any filament.
include <fifi_lib.scad>
for (i = [0:1]) translate([i * 10, 0, 0]) deck_spacer();   // 2: rear legs (the front ones are the ToF holders)
