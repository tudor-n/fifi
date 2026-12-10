// v4.2 (10 Dec): 3 masks for the VL53L0X boards, BLACK, face down. Double-sided tape on the rim; centre the 8 mm
// opening over the chip (the little black square). They hide the purple board so only a dark "eye" shows.
include <fifi_lib.scad>
for (i = [0:2]) translate([i * 16, 0, mask[2] + mask[3]]) tof_mask();
