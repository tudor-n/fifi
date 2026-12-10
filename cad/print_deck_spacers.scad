// v4 (8 Dec): 4 loose spacers, 6 mm, between the chassis' deck legs and the raised mid deck. Any filament.
include <fifi_lib.scad>
for (i = [0:3]) translate([i * 10, 0, 0]) deck_spacer();
