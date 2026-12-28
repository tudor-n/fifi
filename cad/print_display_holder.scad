// Display holder halves, left + right. PETG, the lip (screen side) on the bed, no supports.
include <display_holder.scad>
module flat(s) translate([0, 0, h_front]) rotate([0, 90, 0]) holder(s);
s = 0;   // 0 both, 1 left, -1 right
if (s >= 0) translate([0, -8, 0]) flat(1);
if (s <= 0) translate([0, 8, 0]) flat(-1);   // 11 mm apart (28 Dec: they were pushed INTO each other)
