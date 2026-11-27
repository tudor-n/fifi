// Print 1 left + 1 right (side = 1 / -1) in PETG, outer face down (as placed here):
// the pockets bridge cleanly and no supports are needed.
include <fifi_lib.scad>
side = 1;
// rotate so the bracket's outer face (y = band_y1) lies on the bed
mirror([side < 0 ? 1 : 0, 0, 0]) translate([0, -axle_z, band_y1]) rotate([-90, 0, 0]) sensor_bracket();
