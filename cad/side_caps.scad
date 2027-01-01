// 30 Dec (owner): 2 PLA caps for the left side of the printed shell. Both go on AFTER the shell, from outside.
//  A  blind cap: snaps into the old, empty switch panel in front of the wheel. That panel broke off on 30 Dec: A now snaps into cap_clip.scad, BEFORE the shell goes on
//  B  lower cap: fills the open slot under the power switch; 1 x M1.7x6 into the chassis tab there. Slide it up behind the switch's rim, then push it in
include <fifi_lib.scad>
cap_f   = 1.4;      // how far the caps stand out of the shell
cap_ov  = 1.5;      // how far they cover the shell round the opening
yw      = foot / 2; // shell outer face, left (59)
// ---- A
ca_w    = [sw_cut_x - 0.4, sw_cut_z - 0.4];     // plug, 0.2 loose all round
ca_t    = 0.84;                                  // plug wall: 2 lines
ca_bump = 0.4;                                   // snap: how far a bump hooks behind the panel
module rrect(x0, x1, z0, z1, r) translate([x0 + r, z0 + r]) offset(r) square([x1 - x0 - 2 * r, z1 - z0 - 2 * r]);
module cap_a() {
    x0 = sw_x - sw_cut_x / 2 - 1.9;  x1 = sw_x + sw_cut_x / 2 + 1.9;  zt = sw_z + sw_cut_z / 2 + 2.3;      // the shell's slot
    pb = yw - sw_py0;                            // cap's back face -> panel's back face (3.0)
    translate([0, yw, 0]) rotate([90, 0, 0]) mirror([0, 0, 1]) {   // from here: z = outwards
        hull() {   // plate, edge broken at 45 deg
            linear_extrude(cap_f - 0.6) rrect(x0 - cap_ov, x1 + cap_ov, plate_top + 0.2, zt + cap_ov, 3, $fn = 48);
            linear_extrude(cap_f) offset(-0.6) rrect(x0 - cap_ov, x1 + cap_ov, plate_top + 0.2, zt + cap_ov, 3, $fn = 48);
        }
        translate([sw_x, sw_z, 0]) mirror([0, 0, 1]) difference() {   // z = inwards
            union() {
                translate([0, 0, -0.01]) linear_extrude(pb + 3.2) square(ca_w, center = true);
                for (s = [-1, 1]) scale([s, 1, 1]) hull() {   // bumps on the 2 long sides; 45 deg on the panel's side, so they pull it tight and it still comes off
                    translate([ca_w[0] / 2 - 0.1, -4, pb - 0.35]) cube([0.1, 8, 2.8]);
                    translate([ca_w[0] / 2 - 0.1, -4, pb + 0.35]) cube([0.1 + 0.2 + ca_bump, 8, 0.5]);
                }
            }
            translate([0, 0, -0.02]) linear_extrude(20) square([ca_w[0] - 2 * ca_t, ca_w[1] - 2 * ca_t], center = true);
            translate([-20, -ca_w[1] / 2 + 1.6, -0.02]) cube([40, ca_w[1] - 3.2, 1]);   // slit along the plate: the long sides can bend in
        }
    }
}
// ---- B
cb_r    = sw2_body_d / 2 + 0.8;                  // round cut for the switch's body (its rim, 23, hides the edge)
cb_top  = sw2_z - 3;                             // the 2 arms end here
module cap_b() difference() {
    union() {
        intersection() {   // fills the slot, level with the shell's inside
            translate([0, 0, plate_top + 0.4]) linear_extrude(cb_top - plate_top - 0.4) difference() { shell2d(0.4); shell2d(-shell_t); }
            translate([sw2_x - sw2_slot / 2 + 0.3, yw - 12, 0]) cube([sw2_slot - 0.6, 20, 100]);
        }
        intersection() {   // plate outside, follows the shell's round back corner
            translate([0, 0, plate_top + 0.4]) for (i = [0, 1]) linear_extrude(cb_top - plate_top - 0.4 - 0.6 * i) difference() { shell2d(i ? cap_f : cap_f - 0.6); shell2d(0.05); }
            translate([sw2_x, yw + 10, 0]) rotate([90, 0, 0]) linear_extrude(20) rrect(-sw2_slot / 2 - cap_ov, sw2_slot / 2 + cap_ov, plate_top + 0.4, cb_top, 0.8, $fn = 24);
        }
    }
    translate([sw2_x, yw + 20, sw2_z]) rotate([90, 0, 0]) cylinder(r = cb_r, h = 60, $fn = 96);
    translate([-45, yw + 20, plate_top + 3]) rotate([90, 0, 0]) { cylinder(d = m17_clear, h = 40, $fn = 24); cylinder(d = 3.8, h = 20 - cap_f + 1.4, $fn = 32); }   // M1.7 head sunk
}
