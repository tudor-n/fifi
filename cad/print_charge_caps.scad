// 4 sizes of the charging cap, BLACK PETG, outer face down, no supports. Dots on the inside: 1 = loosest ... 4 = tightest. Keep the one that fits snugly.
include <charge_cap.scad>
$fn = 64;
cc_plays = [0.15, 0.08, 0, -0.07];            // per side
for (i = [0 : 3]) translate([28 * (i - 1.5), 0, 0]) rotate([0, -90, 0]) translate([foot / 2 + cc_f, -(cc_y[0] + cc_y[1]) / 2, -(cc_z[0] + cc_z[1]) / 2]) charge_cap(cc_plays[i], i + 1);
