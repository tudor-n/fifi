// latest version (27 Nov): Pico shelf v2 - 3 posts, notch round the 470 uF, open wire slot, Pico 5 mm higher
include <fifi_lib.scad>
show_pico = true;
color("orange") chassis();
color("gold") { sensor_bracket(); mirror([0, 1, 0]) sensor_bracket(); }
color([0.2,0.2,0.2]) { wheel_placed(1); wheel_placed(-1); }
color("khaki") front_shelf();
power_board();
if (show_pico) pico_board();
