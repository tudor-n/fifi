// fifi lift - CONCEPT render (not print geometry yet)
// world: x left->right (desk 1 -> desk 2), y from the wall (0) toward you, z up; desk 1 top z = 0
$fn = 48;
state = "up";
ghost = true;
tilt   = 4.39;          // desk 2 front-down slope
rise   = 85;            // desk 2 top above desk 1 at the lift
ly     = 315;           // lift centre, mm from the wall
tray   = [150, 160, 6]; // x, y, thickness
tx0    = -158;          // tray left edge (desk 2's side edge at x = 0)
L      = 56;            // parallelogram link length
c      = 4;             // lower pivot below tray top
a      = rise - c - L * sin(45);   // tower pivot height (lower link)
h      = 24;            // upper link above lower
py     = ly - tray[1] / 2 - 4;     // pivot line on the tray side (tray's wall-side edge)
tower_y1 = py - L * cos(45) - 6;   // tower front face
tower_t  = 40;
glow   = [0.23, 0.86, 0.76];
wood1  = [0.42, 0.31, 0.22];
wood2  = [0.47, 0.35, 0.25];

module rpanel(s, r) { hull() for (i = [r, s[0] - r], k = [r, s[2] - r]) translate([i, 0, k]) rotate([-90, 0, 0]) cylinder(r = r, h = s[1]); }
module rbox(s, r) { hull() for (i = [r, s[0] - r], j = [r, s[1] - r]) translate([i, j, 0]) cylinder(r = r, h = s[2]); }

module scene() {
// ---------- desks + wall
color([0.20, 0.21, 0.23]) translate([-900, -20, -400]) cube([2000, 20, 900]);
color(wood1) translate([-700, 0, -25]) cube([700, 600, 25]);
color(wood2) translate([0, ly, rise]) rotate([-tilt, 0, 0]) translate([0, -ly, -25]) cube([900, 440, 25]);

// ---------- tower
module tower() {
    color([0.86, 0.86, 0.88]) difference() {
        translate([tx0 - 6, tower_y1 - tower_t, 0]) rbox([tray[0] + 12, tower_t, 140], 12);
        for (x = [tx0 + 22, tx0 + tray[0] - 22])        // arm slots
            translate([x - 4, tower_y1 - 12, a - L - 6]) cube([8, 14, 2 * L + h + 12]);
    }
    // glow bar along the top of the front face + a thin cap line
    color([0.09, 0.10, 0.11]) difference() {                                                     // smoked front panel
        translate([tx0 + 2, tower_y1 - 1, 8]) rpanel([tray[0] - 4, 1.6, 126], 6);
        for (x = [tx0 + 22, tx0 + tray[0] - 22]) translate([x - 4, tower_y1 - 3, a - L - 6]) cube([8, 6, 2 * L + h + 12]);
    }
    color(glow) translate([tx0 + 12, tower_y1 + 0.4, 116]) cube([tray[0] - 24, 1.4, 6]);         // light bar
    color(glow) for (x = [tx0 - 6.8, tx0 + tray[0] + 5.6]) translate([x, tower_y1 - 22, 20]) cube([1.2, 3, 100]);  // end stripes
    // ToF windows (one per level, facing down the lane)
    color([0.05, 0.05, 0.06]) for (z = [10, rise + 10]) translate([tx0 - 6.4, tower_y1 - 14, z]) cube([1, 8, 6]);
}
tower();
if (state == "up") { tray_at(45); fifi(rise); if (ghost) tray_at(-45, 0.2); }
else { tray_at(-45); fifi(6 - 6); }
}

// ---------- tray + links at a given link angle
module tray_at(phi, alpha = 1) {
    zt = a + c + L * sin(phi);             // tray top
    yo = py - (L * cos(45)) + L * cos(phi); // tray pivot line y (swings out mid-stroke)
    dy = yo - py;
    translate([0, dy, 0]) {
        color([0.86, 0.86, 0.88, alpha]) translate([tx0, ly - tray[1] / 2, zt - tray[2]]) rbox(tray, 8);
        color([0.12, 0.12, 0.13, alpha]) translate([tx0 + 4, ly - tray[1] / 2 + 14, zt]) rbox([tray[0] - 8, tray[1] - 28, 0.8], 4);  // grip pad
        color([0.86, 0.86, 0.88, alpha]) for (s = [0, 1])                                      // side guards
            translate([tx0 + 6, ly - tray[1] / 2 + s * (tray[1] - 4), zt]) rbox([tray[0] - 12, 4, 12], 1.9);
        color(concat(glow, alpha)) translate([tx0 + 10, ly + tray[1] / 2 - 1, zt - 5]) cube([tray[0] - 20, 1.8, 4]);  // edge glow
        color(concat(glow, alpha * 0.22)) translate([tx0 + 6, ly + tray[1] / 2 - 1, zt - 8]) cube([tray[0] - 12, 6, 10]);
    }
    // links (lower + upper per side), tower pivots fixed
    color([0.55, 0.57, 0.6, alpha]) for (x = [tx0 + 22, tx0 + tray[0] - 22], dz = [0, h])
        hull() {
            translate([x - 3, tower_y1 - 6, a + dz]) rotate([0, 90, 0]) cylinder(d = 8, h = 6);
            translate([x - 3, tower_y1 - 6 + L * cos(phi), a + dz + L * sin(phi)]) rotate([0, 90, 0]) cylinder(d = 8, h = 6);
        }
}

// ---------- fifi (stylised, phase 2 look)
module fifi(zt) {
    translate([tx0 + tray[0] / 2, ly, zt]) {
        color([0.80, 0.80, 0.82]) translate([-59, -59, 6]) rbox([118, 118, 92], 12);
        color([0.07, 0.08, 0.09]) translate([57.5, -50, 14]) cube([2, 100, 76]);         // display (front = +x)
        color(glow) for (s = [-1, 1]) translate([59.6, s * 18 - 7, 52]) cube([0.6, 14, 18]);   // eyes
        color([0.25, 0.26, 0.28]) for (s = [-1, 1]) translate([-14, s * 59 - 3, 0]) cube([28, 6, 14]); // tyre hints
        color([0.70, 0.85, 0.95, 0.45]) translate([-15, 0, 98]) {                                     // bottle
            cylinder(d = 66, h = 140); translate([0, 0, 140]) cylinder(d1 = 66, d2 = 28, h = 35); translate([0, 0, 175]) cylinder(d = 28, h = 12); }
        color([0.92, 0.92, 0.94]) translate([-15, 0, 285]) cylinder(d = 31, h = 13);
    }
}

mirror([1, 0, 0]) {   // desk 1 on the left, desk 2 on the right (you facing the wall)
    scene();
}
