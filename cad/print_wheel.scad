// Print 2 in black PETG, tread (outer) face down, no supports.
// The encoder disc is a separate print: print_encoder_disc.
include <fifi_lib.scad>
translate([0, 0, wl_tread1]) mirror([0, 0, 1]) wheel_body();
