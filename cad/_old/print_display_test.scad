// 22 Dec: display fit test, before the full shell. = the shell's front wall round the screen (same pocket, bezel and
// 4 bosses, cut out of outer_shell()), front face on the bed, no supports. Plus the switch hole test beside it.
// Put the glass in, the frame (print_display_frame) behind it, 4 x M3x10: does the green plug clear the frame?
include <fifi_lib.scad>
rotate([0, 90, 0]) translate([-shell_x1, 0, -dsp_z0 - dsp_g / 2]) intersection() {
    difference() {
        outer_shell();
        for (s = [-1, 1]) translate([0, s > 0 ? 20.6 : -40, 0]) cube([shell_x1 - shell_t, 19.4, dsp_z0]);   // no chin cover posts here
    }
    translate([cf_boss_x0 - 0.01, -57, dsp_z0 - 9.5]) cube([40, 114, dsp_g + 17]);
    translate([shell_x1 - 20, -100, 0]) cube([20.01, 200, 200]);
}
translate([-56, -78, 0]) switch_test();
