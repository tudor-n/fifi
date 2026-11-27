// Print 1, flange down.
include <fifi_lib.scad>
translate([-btn_xy[0], -btn_xy[1], -(top_z - shell_t - 6)]) button_cap();
