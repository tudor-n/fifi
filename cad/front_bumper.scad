// 30 Dec (owner): black underside bumper for the PRINTED cover-only shell (replaces the old chin cover, whose screw posts would hit the glass).
// Bolted to the BASE: 2 x M1.7x6 from the front into the 2 unused chassis tabs behind the nose (y +/-31, z 16). Goes on BEFORE the shell;
// the shell's front wall then comes down behind its lip. Knocks go: lip / floor -> plate edge.
// Later the same day (owner): corner guards that hide the 2 corner sensors from the front and the side. The sensors look down + outward,
// so the side stays open below z ~21 (fb_view = free space round their 25 deg view). Prints FRONT FACE DOWN, no supports.
include <fifi_lib.scad>
fb_t    = 1.6;                       // walls
fb_gap  = 0.5;                       // lip to shell front (shell and base are 2 parts: play)
fb_y    = cheek[1] - 0.4;            // half width of the floor: between the 2 corner sensor notches
fb_lipz = 13.8;                      // lip's top edge: low enough for a screwdriver to pass over it to the tabs
fb_gz   = cheek[2] - 0.5;            // guards' top edge (the shell's notch ends at z 28)
fb_ch   = 0.5;                       // 45 deg at the front bottom edge. Was 1.8: only a 2 mm strip on the bed, it fell over (30 Dec)
fb_c    = 5;                         // 45 deg corners (a round one would start flat on the bed)
fb_x0   = foot / 2 + 0.3;            // back edge, just in front of the plate
fb_xo   = shell_x1 + fb_gap + fb_t;
fb_tx   = in_face - shell_gap;       // tabs' front face (56.8)
fb_tz   = plate_top + 3;             // their hole
fb_xr   = 58;                        // guards' back end
fb_view = 2.5;
module fb_out2d(o = 0) offset(delta = -o) polygon([[0, -foot / 2], [fb_xo - fb_c, -foot / 2], [fb_xo, -foot / 2 + fb_c], [fb_xo, foot / 2 - fb_c], [fb_xo - fb_c, foot / 2], [0, foot / 2]]);
module fb_front2d() offset(1.5, $fn = 32) offset(-1.5) offset(-4, $fn = 48) offset(4) union() {   // seen from the front: low lip, high guards
    translate([-foot / 2, plate_z]) square([foot, fb_lipz - plate_z]);
    for (s = [-1, 1]) translate([s > 0 ? cheek[1] + 0.5 : -foot / 2, plate_z]) square([foot / 2 - cheek[1] - 0.5, fb_gz - plate_z]);
}
module fb_side2d() hull() {          // seen from the side: round top corner at the back, like the shell's notch
    translate([fb_xr, plate_z]) square([60, 1]);
    translate([fb_xr + 5, fb_gz - 5]) circle(5, $fn = 48);
    translate([fb_xr + 10, plate_z]) square([50, fb_gz - plate_z]);
}
module fb_views() for (s = [0, 1]) mirror([0, s, 0]) tofc_frame(1) translate([0, 0, -60]) cylinder(d1 = 2 * (fb_view + 2.2 + 60 * tan(12.5)), d2 = 2 * (fb_view + 2.2), h = 60, $fn = 96);
module front_bumper() difference() {
    union() {
        difference() {   // lip + guards, one wall
            intersection() {
                translate([0, 0, plate_z]) linear_extrude(40, convexity = 6) difference() { fb_out2d(); fb_out2d(fb_t); translate([0, -foot]) square([fb_xr, 2 * foot]); }
                rotate([90, 0, 90]) linear_extrude(200, convexity = 6) fb_front2d();
                translate([0, 100, 0]) rotate([90, 0, 0]) linear_extrude(200, convexity = 6) fb_side2d();
            }
            fb_views();
            for (s = [-1, 1]) translate([fb_xr - 1, s * foot / 2 - 5, 0]) cube([10, 10, 21.6]);              // nothing hanging behind the opening
        }
        translate([fb_x0, -fb_y, plate_z]) cube([fb_xo - fb_t / 2 - fb_x0, 2 * fb_y, fb_t]);                  // floor
        for (s = [-1, 1]) mirror([0, s < 0 ? 1 : 0, 0]) {
            translate([fb_tx + 0.1, 28, plate_top + 0.2]) cube([fb_x0 + 2 - fb_tx - 0.1, 6, 5]);             // foot in front of the tab
            hull() {                                                                                        // 45 deg wedge down to the floor
                translate([fb_x0, 28, plate_z]) cube([2, 6, plate_top + 5.2 - plate_z]);
                translate([fb_x0, 28, plate_z]) cube([2 + 6.6, 6, fb_t]);
            }
            translate([fb_x0, fb_y - 1.6, plate_z]) hull() { cube([fb_xo - fb_t / 2 - fb_x0 - 5.8, 1.6, 3.4]); cube([fb_xo - fb_t / 2 - fb_x0 - 4, 1.6, fb_t]); }          // side edge
        }
    }
    translate([fb_x0 - 1, -10, plate_z - 1]) cube([4.3, 20, 10]);                                          // the front sensor's clip passes here
    for (s = [-1, 1]) translate([0, s * 31, fb_tz]) rotate([0, 90, 0]) {
        cylinder(d = m17_clear, h = 100, $fn = 24);
        translate([0, 0, fb_tx + 0.1 + 1.65]) { cylinder(d1 = m17_clear, d2 = 4, h = 1.1, $fn = 32); translate([0, 0, 1.09]) cylinder(d = 4, h = 30, $fn = 32); }                         // head: 2.2 mm of plastic under it, 3.7 mm of thread in the tab
    }
    translate([fb_xo, 0, plate_z]) rotate([0, 45, 0]) cube([fb_ch * sqrt(2), 200, fb_ch * sqrt(2)], center = true);   // front bottom edge
}
