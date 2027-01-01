// 31 Dec: bolt-on arms for the FRONT caster (the chassis' own left spring strip broke). Two mirrored parts, L + R, joined by the caster's flange.
// Everything goes in from BELOW, the shell and the electronics stay on: cut both old strips, take the old blocks off the caster, screw the
// caster onto the new blocks (its own 2 x M3x10), push it up through the plate, 4 x M1.7x6 per side (self-tapping) from below.
// All 8 screws go into thick plastic: front post, bumper tab, display tower, deck leg. The bare plate (3 mm) is too thin for them.
// PETG, prints as placed (belly side down), no supports. Heights are whole 0.2 mm layers.
include <fifi_lib.scad>
ca_z0  = 6.8;                       // underside: 3.2 under the belly (the front sensor's clip already hangs 2.4 under it)
ca_top = ca_z0 + 9.6;               // block top = caster flange (old one: 16.48)
ca_t   = 1.2;                       // spring strip: thickness ...
ca_w   = 6;                         // ... width ...
ca_y1  = 53;                        // ... from the block (y 27) to here = 26 long (old: 1.0 x 5 x 22)
ca_x   = [28.6, 28.6 + ca_w];       // straight under the old strip's slot, so it can bend up into it
ca_up  = 2.4;                       // travel stop: the block's lip meets the plate's underside after this much (as at the back)
ca_ltop = plate_z - ca_up;          // 7.6: lip's top
ca_seat = ca_z0 + 1.2;              // screw heads sit here: 2 mm of pad under the head, 4 mm of the M1.7x6 in the chassis
ca_scr = [[41.5, 32.5], [53.8, 31.3], [46, 44], [53, 50.5]];     // post, bumper tab, display tower, deck leg
ca_ch  = 0.8;                       // broken bottom edges
module ca_slab(z0, z1, ch = ca_ch) {     // children() = outline; bottom edge broken at 45 deg
    n = 4;      // one step per 0.2 layer
    for (i = [0 : n - 1]) translate([0, 0, z0 + i * ch / n]) linear_extrude(ch / n + 0.001) offset(delta = -ch + (i + 1) * ch / n) children();
    translate([0, 0, z0 + ch]) linear_extrude(z1 - z0 - ch) children();
}
module ca_pad2d() intersection() {
    offset(delta = -0.8) plate2d();
    union() {
        translate([37, 30.2]) square([20, 40]);
        translate([48.6, 29.2]) square([8.4, 5]);
        translate([ca_x[0] - 0.6, ca_y1]) square([20, 20]);
    }
}
module ca_block2d() translate([cst_x - blk_hx, blk_y0]) square([2 * blk_hx, blk_y1 - blk_y0]);
module ca_strip() {
    translate([ca_x[0], blk_y1 - 4, ca_z0]) cube([ca_w, ca_y1 - blk_y1 + 7, ca_t]);      // 3-4 mm into both ends: past their broken edges
    for (e = [[blk_y1, 1], [ca_y1, -1]]) translate([0, e[0], ca_z0]) linear_extrude(ca_t) difference() {      // rounded inner corner (front edge)
        translate([ca_x[1] - 0.01, e[1] > 0 ? 0 : -1.5]) square(1.5);
        translate([ca_x[1] + 1.5, 1.5 * e[1]]) circle(1.5, $fn = 32);
    }
}
module ca_moving() difference() {        // block, strip not included
    union() {
        ca_slab(ca_z0, ca_top) ca_block2d();
        translate([36.8, blk_y1 - 4, ca_z0]) cube([10.4, 2.6 + 4, ca_ltop - ca_z0]);                          // stop lip, in line with the ball
    }
    translate([cst_x, cst_hole_sp / 2, 0]) cylinder(d = m3_tap_d, h = 40, $fn = 24);
}
module ca_fixed() difference() {
    ca_slab(ca_z0, plate_z) ca_pad2d();
    for (p = ca_scr) translate([p[0], p[1], 0]) {
        cylinder(d = 4.2, h = ca_seat, $fn = 32);
        intersection() {                 // 2 bridging layers, so the seat prints clean without supports
            cylinder(d = 4.2, h = ca_seat + 0.2, $fn = 32);
            translate([-3, -m17_clear / 2, 0]) cube([6, m17_clear, ca_seat + 0.2]);
        }
        translate([-m17_clear / 2, -m17_clear / 2, 0]) cube([m17_clear, m17_clear, ca_seat + 0.4]);
        cylinder(d = m17_clear, h = 20, $fn = 24);
    }
}
module caster_arm(side = 1, up = 0) mirror([0, side < 0 ? 1 : 0, 0]) {      // up = how far the caster is pushed (for the checks)
    translate([0, 0, up]) ca_moving();
    ca_fixed();
    if (up == 0) ca_strip();
    else for (i = [0 : 25]) let(s = (i + 0.5) / 26, k = 1 - 3 * s * s + 2 * s * s * s) translate([ca_x[0], blk_y1 + i, ca_z0 + up * k]) cube([ca_w, 1, ca_t]);
}
module ca_shim() linear_extrude(1) square([5, 18]);     // 6 of them, only for fitting: they centre the blocks in the plate's opening (1.2 mm gap)
module ca_screws() for (s = [0, 1]) mirror([0, s, 0]) for (p = ca_scr) translate([p[0], p[1], ca_seat]) { cylinder(d = 1.7, h = 6, $fn = 16); translate([0, 0, -1.1]) cylinder(d = 3.2, h = 1.1, $fn = 24); }
module chassis_cut() difference() {      // her chassis after the job: both old front strips and blocks gone, 5 mm stumps allowed
    chassis();
    translate([cst_x - blk_hx - 0.5, -blk_y1 - 0.5, 0]) cube([2 * blk_hx + 1, 2 * blk_y1 + 1, 30]);
    for (s = [0, 1]) mirror([0, s, 0]) translate([cst_x - blk_hx - 0.5, blk_y1 - 1, 0]) cube([flex_w + 1, 18, plate_z + flex_t + 0.5]);
}
