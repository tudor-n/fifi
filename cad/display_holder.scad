// 27 Dec (owner's idea): display on the chassis' two old display towers, with the EXISTING print_display_frame and M3x10 only.
// Two PETG halves (L/R) hook over the glass edge from the sides; the frame screws into their 4 posts from behind (same spots as in the
// old shell) and ties them together; the whole pack slides onto the towers from the front, 2 x M3x10 per tower (3.2 mm holes drilled
// through the towers). The shell becomes only a cover.
include <fifi_lib.scad>
h_front = dsp_x1 + 1.2;            // lip front face (73.0)
h_g = dsp_g / 2 + 0.4;             // glass side clearance (42.5)
h_out = h_g + 2.4;                 // side wall outer face (44.9)
h_z0 = dsp_z0 - 0.4;  h_z1 = dsp_z0 + dsp_g + 0.4;
h_tx = in_face - shell_gap + 0.1;  // tower front + 0.1 (56.9)
h_scr = [70, 98];  h_scr_x = 50.5;
module hbox(x0, x1, y0, y1, z0, z1) translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]);
module holder(side = 1) mirror([0, side < 0 ? 1 : 0, 0]) difference() {
    union() {
        // lip over the glass border (2.5 mm; the picture starts 6 mm in)
        hbox(dsp_x1, h_front, h_g - 2.9, h_out, h_z0 - 2, h_z1 + 2);
        hbox(dsp_x1, h_front, 24, h_out, h_z1 - 2.9, h_z1 + 2);
        hbox(dsp_x1, h_front, 13.5, h_out, h_z0 - 2, h_z0 + 2.9);
        // walls round the glass
        hbox(h_tx, h_front, h_g, h_out, 40, 104);                       // side wall = arm back to the tower
        hbox(67.1, h_front, h_g, h_out, h_z0 - 2, h_z1 + 2);            // 0.3 in front of the frame
        hbox(67.5, h_front, 24, h_out, h_z1, h_z1 + 2);
        hbox(68.3, h_front, 13.5, h_out, h_z0 - 2, h_z0);
        // U round the tower + the rib down its groove
        hbox(45, h_tx + 3, 41, 43.3, 40, 104);
        hbox(45, h_tx + 3, 47.2, 49.8, 64, 104);
        hbox(h_tx, h_tx + 3, 41, 49.8, 64, 104);
        hull() { hbox(h_tx, h_tx + 3, h_out - 1, 49.8, 64, 104); hbox(h_tx, h_tx + 8, h_out - 1, h_out, 64, 104); }   // 45 deg, prints without support
        for (z = h_scr) hull() { hbox(46, 54.5, 37.8, 41.5, z - 4.5, z + 4.5); hbox(46, 58, 41, 41.5, z - 4.5, z + 4.5); }   // more thread for the tower screws
        // posts for the frame's 4 screws, as in the old shell
        intersection() { hbox(0, h_front, 0, 100, 0, 200); for (p = cf_pts) if (p[0] > 0) {
            translate([cf_boss_x0, p[0], p[1]]) rotate([0, 90, 0]) cylinder(d = cf_boss_d + 0.5, h = h_front - cf_boss_x0, $fn = 40);
            if (p[1] > dsp_z0) hbox(67.1, h_front, h_out - 1, p[0], p[1] - 3.5, p[1] + 3.5);
            else hbox(68.3, h_front, p[0] - 3.5, p[0] + 3.5, p[1], h_z0);
        } }
    }
    for (p = cf_pts) if (p[0] > 0) translate([cf_boss_x0 - 1, p[0], p[1]]) rotate([0, 90, 0]) cylinder(d = m3_tap_d, h = h_front - 0.8 - cf_boss_x0 + 1, $fn = 24);
    for (z = h_scr) translate([h_scr_x, 40, z]) rotate([-90, 0, 0]) { translate([0, 0, -3]) cylinder(d = m3_tap_d, h = 7, $fn = 24); translate([0, 0, 3.4]) cylinder(d = m3_d, h = 12, $fn = 24); }
    hbox(60, 71.2, 38, 46, 26, 34);                                  // corner sensor + its holder (hand-glued: > 1 mm all round); 1.8 of lip stays
    hull() for (z = [50, 58]) translate([63, 30, z]) rotate([-90, 0, 0]) cylinder(d = 6, h = 30, $fn = 6);       // window for the corner sensor's cable
    if (side < 0) hbox(h_tx - 1, 69, 30, 60, dsp_z0 + usbc_z_w - 8, dsp_z0 + usbc_z_w + 8);                        // display USB-C plug
}
module holders() { holder(1); holder(-1); }
module holders_ab() translate([0, 0, ab_dz]) holders();   // AS BUILT: clamps level with the tower tops, 3 mm higher than drawn; no frame
