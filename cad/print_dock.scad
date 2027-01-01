// fifi's dock, PETG: UPSIDE DOWN as placed (top face on the bed, lip up), no supports.
include <dock.scad>
$fn = 64;
translate([0, 0, dk_h]) rotate([180, 0, 0]) dock();
