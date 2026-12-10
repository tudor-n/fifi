// SUPERSEDED by print_deck_spacers_tapped (10 Dec): use that one (glued on the legs, M3x10).
// v4 (8 Dec): 2 loose spacers (rear legs), 6 mm, between the chassis' deck legs and the raised mid deck. Any filament.
include <fifi_lib.scad>
for (i = [0:1]) translate([i * 10, 0, 0]) deck_spacer();   // 2: rear legs (the front ones are the ToF holders)
