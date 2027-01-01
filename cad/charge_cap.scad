// 30 Dec (owner): black PETG cap for the charging opening (shell's back wall, right, on the rounded corner). Pull it off by its corner to charge.
// v3: a plain snug plug like the PLA cap (side_caps.scad): closed rim on all 4 sides, no deeper than the shell's wall (deck leg + charger sit right behind).
// v1 (ribs) and v2 (spring hook) did not hold on the real shell. How snug depends on 0.1 mm, so print_charge_caps.scad has 4 sizes, marked with 1-4 dots.
// The outside is flat + one 45 deg face instead of round: prints OUTER FACE DOWN, no supports.
include <fifi_lib.scad>
cc_f  = 1.4;                                  // how far it stands out, as the PLA caps
cc_ov = 1.5;                                  // how far it covers the shell round the opening
cc_y  = [chg_usb_y - 6.5, chg_usb_y + 6.5];   // the shell's opening
cc_z  = [plate_top + 3, plate_top + 20];
cc_d  = 1.7;                                  // rim's depth
cc_w  = 1.0;                                  // rim's wall
cc_xe = -foot / 2 + 3.85;                     // rim's end on the rounded side: the opening is cut to x -55
cc_c  = -foot / 2 + corner_r;                 // centre of the shell's round corner (x = y)
module cc_yz(x0, x1) translate([x0, 0, 0]) rotate([90, 0, 90]) linear_extrude(x1 - x0) children();   // 2D (y, z) -> along x
module cc_rect(o) translate([cc_y[0] - o, cc_z[0] - o]) square([cc_y[1] - cc_y[0] + 2 * o, cc_z[1] - cc_z[0] + 2 * o]);
module charge_cap(play = 0.1, dots = 0) {     // play: per side
    xo = -foot / 2 - cc_f;  yt = cc_c - (corner_r + cc_f) * tan(22.5);
    difference() {   // plate
        intersection() {
            translate([0, 0, -1]) linear_extrude(100) difference() {
                polygon([[xo, 0], [xo, yt], [xo + 20, yt - 20], [xo + 20, 0]]);
                shell2d(0.05);
            }
            cc_yz(xo - 1, 0) offset(2, $fn = 48) offset(-2) cc_rect(cc_ov);
        }
cc_yz(-foot / 2 - 0.7, 0) difference() { translate([cc_y[1] - 6, cc_z[1] - 6]) square(10); cc_rect(0); }   // upper flat corner: a fingernail fits under it (0.7)
        for (i = [0 : 1 : dots - 1]) translate([-foot / 2 - 0.5, -47, cc_z[0] + 4 + 3 * i]) rotate([0, 90, 0]) cylinder(d = 1.4, h = 2, $fn = 16);   // size, on the inside
    }
    for (k = [0, 1]) intersection() {   // rim; its tip is 0.25 smaller to find the opening
        cc_yz(-foot / 2 - 1.3, cc_xe - (k ? 0 : 0.5)) difference() { cc_rect(-play - 0.25 * k); cc_rect(-play - cc_w); }
        translate([0, 0, -1]) linear_extrude(100) difference() { polygon([[xo + 0.1, 0], [xo + 0.1, yt], [xo + 20, yt - 19.8], [xo + 20, 0]]); shell2d(-cc_d + (k ? 0 : 0.5)); }
    }
}
