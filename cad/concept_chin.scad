// CONCEPT (10 Dec): closed, rounded lower nose. Not print geometry yet.
// The shell's nose walls stop at seam_z; a separate CHIN COVER closes the nose from below (it goes on after the
// shell, from underneath - the chassis-mounted sensors are inside, so a shell with a floor couldn't drop over them).
// Chin cover: floor at the belly line, front-bottom edge rounded r 8, ports for the edge sensors in its corners.
include <fifi_lib.scad>
view  = "front";
seam_z = skirt_z + 8;          // 18: seam between shell and chin cover (= top of the round)
chin_t = 1.6;
toffc  = [toff_c[0], 0, 24];   // front sensor raised so its window sits above the seam
module nose_zone(z0 = skirt_z - 2, z1 = seam_z) translate([foot / 2 + 0.3, -100, z0]) cube([50, 200, z1 - z0]);
module front_round(o = 0) {   // keep-region that rounds the front-bottom edge (r 8 - o)
    union() {
        translate([-200, -200, seam_z]) cube([400, 400, 400]);
        translate([-200, -200, -10]) cube([200 + shell_x1 - 8, 400, 400]);
        translate([shell_x1 - 8, 0, seam_z]) rotate([90, 0, 0]) cylinder(r = 8 - o, h = 400, center = true, $fn = 64);
    }
}
module edge_ports() for (sd = [-1, 1]) tofc_frame(sd) hull() {
    translate([-5.5, -4.5, -1.7]) cube([11, 9, 0.1]);
    translate([-(5.5 + 30 * 0.24 + 1.5), -(4.5 + 30 * 0.24 + 1.5), -30]) cube([2 * (5.5 + 30 * 0.24 + 1.5), 2 * (4.5 + 30 * 0.24 + 1.5), 0.1]);
}
module shell_concept() {
    difference() {
        outer_shell_nochin();
        nose_zone(skirt_z - 5, seam_z);    // nose walls stop at the seam (the chin cover takes over)
        cheek_cut();                       // corner alcoves: the edge sensors look out here
    }
}
// dark liner at the back of each alcove (on the ToF holder, chassis side) so you see the sensor, not the chassis
module cheek_liners() for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) translate([57.2, cheek[1], plate_top]) cube([1.2, 57 - cheek[1], cheek[2] + 2 - plate_top]);
module outer_shell_nochin() {   // the v4.1 shell without its cheek cut-outs, front window moved up
    act_z0 = dsp_z0 + dsp_act_w[0];  act_z1 = dsp_z0 + dsp_g - dsp_act_w[1];
    difference() {
        union() {
            difference() {
                shell_box(0, skirt_z, top_z, top_r);
                shell_box(-shell_t, skirt_z - 1, top_z - shell_t, top_r - shell_t);
                plate_zone();
            }
            cf_bosses();
        }
        translate([0, 0, top_z - 10]) cylinder(d = well_d + 0.4, h = 20, $fn = 160);
        translate([dsp_x1 - dsp_rec - 1, -(dsp_g / 2 + 0.3), dsp_z0 - 0.3]) cube([dsp_rec + 1, dsp_g + 0.6, dsp_g + 0.6]);
        translate([dsp_x1 - 0.01, 0, (act_z0 + act_z1) / 2]) rotate([0, 90, 0])
            linear_extrude(shell_x1 - dsp_x1 + 0.03, scale = [(act_z1 - act_z0 + 0.8 + 2 * (shell_x1 - dsp_x1)) / (act_z1 - act_z0 + 0.8), (dsp_act[0] + 0.8 + 2 * (shell_x1 - dsp_x1)) / (dsp_act[0] + 0.8)])
                square([act_z1 - act_z0 + 0.8, dsp_act[0] + 0.8], center = true);
        cf_pilots();
        translate(toffc) rotate([0, -90 - toff_up, 0]) hull() { translate([-5, -6, -1.7]) cube([10, 12, 0.1]); translate([-9, -10, -12]) cube([18, 20, 0.1]); }   // front window (rounded slot below)
        for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) xz_extrude(in_face - 1, foot / 2 + 1) tub2d(tub_r0 + 0.4);
        sp = [sw_x - sw_cut_x / 2 - 1.9, sw_x + sw_cut_x / 2 + 1.9];
        translate([sp[0], in_face - 1, plate_top - 1]) cube([sp[1] - sp[0], shell_t + 2, sw_z + sw_cut_z / 2 + 2.3 - plate_top + 1]);
        switch_cuts();
        translate([-foot / 2 - 1, chg_usb_y - 6.5, plate_top + 3]) cube([shell_t + 3, 13, 17]);
        for (q = concat([[0, 0]], [for (i = [0:5]) [4.5 * cos(i * 60), 4.5 * sin(i * 60)]], [for (i = [0:11]) [9 * cos(i * 30 + 15), 9 * sin(i * 30 + 15)]]))
            translate([-foot / 2 - 1, spk_y + q[0], spk_z + q[1]]) rotate([0, 90, 0]) cylinder(d = 2.2, h = shell_t + 2, $fn = 12);
        translate([btn_xy[0], btn_xy[1], top_z - 10]) cylinder(d = 9, h = 20);
    }
}
module chin_cover() {   // between the two alcoves
    difference() {
        intersection() { shell_box(0, skirt_z, seam_z + 1, 0.01); front_round(0); nose_zone(skirt_z, seam_z); translate([0, -(cheek[1] - 0.5), 0]) cube([200, 2 * (cheek[1] - 0.5), 100]); }
        intersection() { shell_box(-chin_t, skirt_z + chin_t, seam_z + 5, 0.01); front_round(chin_t); }
        translate([foot / 2, -10, skirt_z - 1]) cube([2.6 + 0.4, 20, 5]);   // slot for the front clip's spine
    }
}
module robot_concept() {
    color([0.93, 0.55, 0.2]) chassis();
    color("gold") { sensor_bracket(); mirror([0, 1, 0]) sensor_bracket(); }
    color([0.2, 0.2, 0.2]) { wheel_placed(1); wheel_placed(-1); }
    vitamins();
    color("slategray") { wheel_tub(); mirror([0, 1, 0]) wheel_tub(); }
    color("lightsteelblue") { mid_deck(); deck_spacers(); }
    color([0.15, 0.15, 0.17]) { tof_holders(); cheek_liners(); }
    display_board(); eyes(); speaker(); amp_board(); button_switch(); color("white") button_cap(); color([0.32, 0.33, 0.36]) clamp_frame();
    for (sd = [-1, 1]) tofc_frame(sd) color("purple") translate([-6, -12.5, -1.6]) cube([12, 25, 1.6]);
    translate(toffc) rotate([0, -90 - toff_up, 0]) color("purple") translate([-6, -12.5, -1.6]) cube([12, 25, 1.6]);
}
if (view == "front") { robot_concept(); bottle(); color([0.92, 0.91, 0.87]) shell_concept(); color([0.22, 0.23, 0.26]) chin_cover(); }
if (view == "under") { robot_concept(); color([0.92, 0.91, 0.87]) shell_concept(); color([0.22, 0.23, 0.26]) chin_cover(); }
if (view == "chin") color([0.22, 0.23, 0.26]) chin_cover();
