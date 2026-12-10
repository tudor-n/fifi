// v4 renders (8 Dec): view = "front", "back", "cut", "nose" (shell + display from inside), "noshell"
include <fifi_lib.scad>
view = "front";
module robot(shell = true, alpha = 1) {
    color([0.93, 0.55, 0.2]) chassis();
    color("gold") { sensor_bracket(); mirror([0, 1, 0]) sensor_bracket(); }
    color("khaki") battery_shelf();
    color("darkorange") for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) strap();
    color([0.2, 0.2, 0.2]) { wheel_placed(1); wheel_placed(-1); }
    vitamins();
    color("slategray") { wheel_tub(); mirror([0, 1, 0]) wheel_tub(); }
    color("lightsteelblue") { mid_deck(); deck_spacers(); }
    color([0.85, 0.3, 0.55]) { tof_holders(); tof_front_clip(); } color("gold") pico_end_bracket();
    phase2_vitamins(); color("white") button_cap(); color([0.32, 0.33, 0.36]) clamp_frame();
    if (shell) color([0.92, 0.91, 0.87, alpha]) outer_shell();
}
if (view == "front" || view == "back") { robot(); bottle(); }
if (view == "noshell") robot(false);
if (view == "cut") intersection() { robot(); translate([-100, -1, -10]) cube([200, 200, 300]); }
if (view == "nose") { color([0.92, 0.91, 0.87]) intersection() { outer_shell(); translate([20, -80, 0]) cube([80, 160, 200]); }
    display_board(); tof_boards(); color([0.32, 0.33, 0.36]) clamp_frame(); }
