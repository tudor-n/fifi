// Both encoder sensor brackets (v2, 6 Dec) on one plate. PETG, dark filament, outer face down, no supports.
include <fifi_lib.scad>
module sb_print(side) mirror([side < 0 ? 1 : 0, 0, 0]) translate([0, -axle_z, band_y1]) rotate([-90, 0, 0]) sensor_bracket();
sb_print(1);
translate([-6, 0, 0]) sb_print(-1);
