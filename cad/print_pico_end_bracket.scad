// v4.1 (10 Dec): Pico end bracket, PETG, bar side on the bed; tree supports "on build plate only" under the foot.
// M3x10 through the foot into the free front-left shelf post; 2 x M1.7x6 down through the Pico's USB-end holes.
include <fifi_lib.scad>
translate([0, 0, -(front_shelf_z - 2.5)]) pico_end_bracket();
