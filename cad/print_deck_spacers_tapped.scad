// v4b (10 Dec): the 4 deck spacers with a TAP hole instead of a clearance hole, for short screws.
// Why: the deck (3 mm) + spacer (6 mm) leave an M3x10 only 1 mm in the leg's pilot hole, and an M3x20 would go
// 11 mm into a 9 mm pilot. Glue each spacer onto its leg top (CA / superglue, holes lined up - poke a drill bit
// or a screw through to align), then 4 x M3x10 countersunk from the top of the deck: ~6 mm of thread in the
// spacer + ~1 mm in the leg. Any filament. Print flat, 2 walls+, 100 % infill is fine (tiny).
include <fifi_lib.scad>
module deck_spacer_tapped() {
    difference() {
        translate([-3, -3, 0]) cube([6, 6, deck_z - deck_leg_top]);
        translate([0, 0, -1]) cylinder(d = m3_tap_d, h = 20, $fn = 20);
    }
}
for (i = [0:3]) translate([i * 10, 0, 0]) deck_spacer_tapped();
