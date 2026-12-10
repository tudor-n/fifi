// v4.2 colour renders (10 Dec): real colours - black chassis/deck/sensor parts, warm light grey shell.
// pass = "final" (scene), "mask" (all black, screen white), "quad" (only the screen, 4 coloured quadrants)
include <fifi_lib.scad>
pass = "final";
bottle_on = true;
blk  = [0.085, 0.085, 0.095];
grey = [218, 216, 208] / 255;   // #DAD8D0
module C(c) { if (pass == "final") color(c) children(); else if (pass == "mask") color([0, 0, 0]) children(); }
module screen_plane() {
    x = dsp_x1 + 0.03;  y0 = -dsp_act[0] / 2;  z0 = dsp_z0 + dsp_act_w[0];  w = dsp_act[0];  h = dsp_act[1];
    if (pass == "quad") {
        color([1, 0, 0]) translate([x, 0, z0 + h / 2]) cube([0.05, w / 2, h / 2]);     // robot +y half, top  = viewer's top-RIGHT
        color([0, 1, 0]) translate([x, -w / 2, z0 + h / 2]) cube([0.05, w / 2, h / 2]); // robot -y half, top  = viewer's top-LEFT
        color([0, 0, 1]) translate([x, -w / 2, z0]) cube([0.05, w / 2, h / 2]);          // bottom-left
        color([1, 1, 0]) translate([x, 0, z0]) cube([0.05, w / 2, h / 2]);               // bottom-right
    } else color(pass == "mask" ? [1, 1, 1] : [0.055, 0.067, 0.086]) translate([x, y0, z0]) cube([0.05, w, h]);
}
if (pass != "quad") {
    C(blk) { chassis(); sensor_bracket(); mirror([0, 1, 0]) sensor_bracket(); battery_shelf(); for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) strap(); }
    C([0.05, 0.05, 0.05]) { wheel_placed(1); wheel_placed(-1); orings_placed(1); orings_placed(-1); }
    C(blk) { wheel_tub(); mirror([0, 1, 0]) wheel_tub(); mid_deck(); deck_spacers(); tof_holders(); tof_front_clip(); pico_end_bracket(); chin_cover(); tof_masks(); clamp_frame(); }
    C([0.75, 0.75, 0.75]) { w420_caster(); mirror([1, 0, 0]) w420_caster(); }
    C([0.05, 0.05, 0.06]) translate([dsp_x1 - 1.6, -dsp_g / 2, dsp_z0]) cube([1.6, dsp_g, dsp_g]);   // glass
    C(grey) { outer_shell(); button_cap(); }
    C([0.12, 0.12, 0.12]) rocker_switch();
    if (bottle_on && pass == "final") color([0.75, 0.88, 0.95, 0.35]) translate([0, 0, deck_top + 0.2]) { cylinder(d = bottle_d, h = bottle_h - 25); translate([0, 0, bottle_h - 25]) cylinder(d1 = bottle_d, d2 = 28, h = 18); }
    if (bottle_on && pass == "final") color([0.15, 0.55, 0.65]) translate([0, 0, deck_top + 0.2 + bottle_h - 7]) cylinder(d = 30, h = 12);   // cap
}
screen_plane();
