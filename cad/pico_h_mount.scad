// 28 Dec: mount for the Pico H (real one, photos of both sides). It lies CHIP SIDE DOWN, pins up, USB end to her LEFT, 4 mm higher than the
// old Pico: the micro-USB then has exactly the old height. Two PETG parts:
//  pico_h_bracket(): as pico_end_bracket (M3x10 into the front-left post), with 2 raised pads; 2 x M1.7x6 down through the Pico
//  pico_h_foot(): stands on the front-right post, its peg in the post's screw hole; 1 x M1.7x6 down through the Pico into it
include <fifi_lib.scad>
ph_up = 4;                              // Pico underside above front_shelf_z
ph_z = front_shelf_z + ph_up;           // 28
ph_hole_foot = [41.5, -33];             // Pico hole right above the front-right post
module pico_h_bracket() {
    zb = front_shelf_z - 2.5;
    difference() {
        union() {
            pico_end_bracket_body();
            for (hp = pico_holes_usb) translate([hp[0], hp[1], zb]) cylinder(d = 3.8, h = ph_z - zb, $fn = 40);
            for (hp = pico_holes_usb) translate([hp[0], hp[1], zb]) cylinder(d1 = 6, d2 = 3.8, h = 3.6, $fn = 40);   // root
        }
        for (hp = pico_holes_usb) translate([hp[0], hp[1], ph_z - 5.6]) cylinder(d = m17_pilot, h = 10, $fn = 16);
        translate([50, 10, ph_z - 1.2]) cube([6, 14 - 1.45 - 10, 3]);            // the LED sits 1.7 mm from the pin 1 side hole
        translate([pico_ab_cx - 4, 11.5, ph_z - 3.4]) cube([8, 20, 6]);          // micro-USB socket
    }
}
module pico_end_bracket_body() {        // pico_end_bracket without its pilot holes / stub slots (the stubs are 4 mm higher now)
    zt = front_shelf_z;  zb = zt - 2.5;
    difference() {
        union() {
            translate([pb_post[0] - 3, pb_post[1] - 3.5, zt]) cube([6, 7, 3]);
            translate([pb_post[0] - 3, pb_post[1] - 5.5, zb]) cube([12, 2, zt + 3 - zb]);
            translate([pb_post[0] + 3, 11, zb]) cube([6, pb_post[1] - 3.5 - 11, 2.5]);
            translate([pico_holes_usb[0][0] - 3.2, 11, zb]) cube([pico_holes_usb[1][0] - pico_holes_usb[0][0] + 6.4, 5.5, 2.5]);
        }
        translate([pb_post[0], pb_post[1], 0]) cylinder(d = m3_d, h = 60, $fn = 20);
    }
}
module pico_h_foot() translate([ph_hole_foot[0], ph_hole_foot[1], front_shelf_z]) difference() {
    union() {
        cylinder(d = 6, h = 1.6, $fn = 40);
        translate([0, 0, 1.6]) cylinder(d1 = 6, d2 = 4, h = 1, $fn = 40);
        cylinder(d = 4, h = ph_up, $fn = 40);
        translate([0, 0, -4]) cylinder(d1 = 2.1, d2 = m3_tap_d - 0.1, h = 4.01, $fn = 24);   // locating peg
    }
    translate([0, 0, ph_up - 5.5]) cylinder(d = m17_pilot, h = 10, $fn = 16);
    translate([2.2, -5, 0.4]) cube([5, 10, 10]);      // flat side towards the debug plug
}
module pico_h(part = 0) {   // 0 all, 1 without plugs. Chip-side parts: heights from datasheets/photo, a bit generous
    z = ph_z; cx = pico_ab_cx; y0 = pico_ab_y0;
    difference() {
        union() {
            translate([cx - 10.5, y0, z]) cube([21, 51, 1]);
            for (sx = [-1, 1]) translate([cx + sx * 8.89 - 1.27, y0, z + 1]) cube([2.54, 51, 2.5]);
            if (part == 0) for (sx = [-1, 1]) translate([cx + sx * 8.89 - 1.3, y0, z + 3.5]) cube([2.6, 51, 21.5]);      // plugs + wire bends
        }
        for (x = [cx - 5.7, cx + 5.7], y = [y0 + 2, y0 + 49]) translate([x, y, z - 1]) cylinder(d = 2.1, h = 3, $fn = 20);
    }
    translate([cx - 3.8, y0 + 46, z - 2.95]) cube([7.6, 6.3, 2.95]);               // micro-USB
    translate([cx - 2.9, y0 - 0.4, z - 3.05]) cube([5.8, 4.6, 3.05]);              // debug plug
    translate([cx - 6, y0 + 7, z - 2.1]) cube([12, 38, 2.1]);                      // BOOTSEL + small parts
    translate([cx + 5, y0 + 45.8, z - 0.9]) cube([1.6, 1.2, 0.9]);                 // LED: 1.8-3 mm inside of the pin 1 side hole
    for (sx = [-1, 1], i = [0:19]) translate([cx + sx * 8.89, y0 + 1.37 + i * 2.54, z - 1.4]) cylinder(d = 1.7, h = 1.4, $fn = 8);
}
