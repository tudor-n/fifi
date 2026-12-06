// fifi - ramp from desk 1 up onto desk 2 (6 Dec 2026)
// Library + parameters. Print files: print_ramp_A/B/C_*.scad, print_ramp_clamp.scad.
//
// Frame (world): x = uphill, towards desk 2's edge; y = fifi's left while climbing;
// z up, desk 1's top at z = 0. The toe tip sits at x = 0.
//
// Desk 2 (the arm desk, RobotArmControl docs/HARDWARE.md) slopes 4.39 deg front-down
// (35 mm over 457 mm). The ramp clamps to its SIDE edge, so for fifi that slope is a
// sideways roll. The ramp twists into that roll over its top piece (C), and C comes
// in two hands: desk1_side = +1 when desk 1 is LEFT of desk 2 (you facing the wall),
// -1 when it is RIGHT. Everything else (A, B, clamp) is the same part either way.
//
// Profile: 1.2 mm toe -> concave arc R1 (keeps the casters from lifting the wheels,
// ~0.9 mm squash max) -> straight 15 deg -> convex arc R2 -> level at the clamp.
// The ramp hangs on the clamp by two pegs (lift-off hinge), so it finds its own
// angle: the rise can be off by ~ -8 / +12 mm and the toe still lies on desk 1.

ramp_rise   = 85;     // desk 2 top - desk 1 top at the channel centre (Tudor: 8-9 cm)
desk2_roll  = 4.39;   // deg, desk 2's front-down slope = roll seen by fifi
plate_t     = 2;      // clamp's top plate (the only thing on top of desk 2)
S           = ramp_rise + plate_t;   // driving surface height at the hinge (centre)

ramp_t0     = 1.2;    // toe thickness
ramp_R1     = 1000;   // concave radius at the bottom
ramp_R2     = 300;    // convex radius at the top
ramp_th     = 15;     // max slope, deg
ramp_alpha  = 1;      // underside rises 1 deg from the toe (toe always touches)

ch          = 69;     // half channel (138 = fifi 118 + 10 each side)
wall_t      = 4;
wall_h      = 20;     // above the driving surface
funnel_l    = 80;
funnel_w    = 22;     // extra half-width at the toe

ramp_x1 = ramp_R1 * sin(ramp_th);
ramp_z1 = ramp_t0 + ramp_R1 * (1 - cos(ramp_th));
ramp_zc = ramp_R2 * (1 - cos(ramp_th));
ramp_x2 = ramp_x1 + (S - ramp_z1 - ramp_zc) / tan(ramp_th);
Xh      = ramp_x2 + ramp_R2 * sin(ramp_th);   // hinge line: ramp ends, clamp starts
spine_t = 13;
Xe      = Xh + spine_t;                        // desk 2's side edge

joint1  = 200;        // A | B
joint2  = 400;        // B | C (twist starts here)
twist_x0 = joint2;
twist_x1 = Xh - 10;

// clamp, in the top frame T (origin (0,0,S) rolled with desk 2; w = 0 is the surface)
cl_half   = 79.3;     // clamp half width (outer face of the cheeks)
cheek_in  = 75.3;
jaw_open  = 23.4;     // from Tudor's camera clamp (boards ~18-23 mm)
jaw_t     = 12;
jaw_d     = 19.9;
peg_x     = Xh + 7;
peg_w     = 11;       // peg centre above the surface
peg_d     = 6;
slot_d    = 6.5;

function smooth(t) = t <= 0 ? 0 : t >= 1 ? 1 : (1 - cos(180 * t)) / 2;
function zs(x) =
    x <= ramp_x1 ? ramp_t0 + ramp_R1 - sqrt(ramp_R1 * ramp_R1 - x * x) :
    x <= ramp_x2 ? ramp_z1 + (x - ramp_x1) * tan(ramp_th) :
    S - ramp_R2 + sqrt(max(0, ramp_R2 * ramp_R2 - (Xh - x) * (Xh - x)));
function zu(x) = x * tan(ramp_alpha);
function roll(x, side) = side * desk2_roll * smooth((x - twist_x0) / (twist_x1 - twist_x0));
function win(x) = x < funnel_l ? ch + funnel_w * pow(1 - x / funnel_l, 2) : ch;
// point at local (v across, w up from the surface) of the section at x, rolled by r
function P(x, v, w, r) = [x, v * cos(r) - w * sin(r), zs(x) + v * sin(r) + w * cos(r)];
function wb(x, v, r) = (zu(x) - zs(x) - v * sin(r)) / cos(r);   // local w of the underside

ramp_xs = concat([for (x = [0 : 2.5 : Xh - 0.01]) x], [Xh]);

module sweep(secs) {
    n = len(secs[0]); m = len(secs);
    pts = [for (s = secs) each s];
    faces = concat(
        [[for (i = [0 : n - 1]) i]],
        [[for (i = [n - 1 : -1 : 0]) (m - 1) * n + i]],
        [for (j = [0 : m - 2], i = [0 : n - 1], t = [0, 1]) t == 0
            ? [j * n + i, (j + 1) * n + i, (j + 1) * n + (i + 1) % n]
            : [j * n + i, (j + 1) * n + (i + 1) % n, j * n + (i + 1) % n]]);
    polyhedron(pts, faces, convexity = 6);
}

module top_frame(side) { translate([0, 0, S]) rotate([side * desk2_roll, 0, 0]) children(); }

module above_underside() {
    rotate([0, -ramp_alpha, 0]) translate([-100, -400, 0]) cube([1000, 800, 400]);
}

module ramp_raw(side) {
    // slab: floor body down to the underside plane
    sweep([for (x = ramp_xs) let(r = roll(x, side), W = win(x) + wall_t)
        [P(x, -W, wb(x, -W, r), r), P(x, W, wb(x, W, r), r), P(x, W, 0, r), P(x, -W, 0, r)]]);
    // walls
    for (s = [-1, 1])
        sweep([for (x = ramp_xs) let(r = roll(x, side), a = s * win(x), b = s * (win(x) + wall_t - 0.05))
            s > 0 ? [P(x, a, -1, r), P(x, b, -1, r), P(x, b, wall_h, r), P(x, a, wall_h, r)]
                  : [P(x, b, -1, r), P(x, a, -1, r), P(x, a, wall_h, r), P(x, b, wall_h, r)]]);
}

// hinge leaves (wall extensions over the clamp) + pegs, in the top frame
module leaves() {
    for (s = [-1, 1]) {
        translate([0, s > 0 ? ch + wall_t : -ch, 0]) rotate([90, 0, 0])
            linear_extrude(wall_t)
                polygon([[Xh - 3, -0.5], [Xh - 0.5, 0], [Xh + 13, 13.5], [Xh + 13, wall_h - 2.2],
                         [Xh + 11, wall_h - 0.2], [Xh - 3, wall_h - 0.2]]);
        translate([peg_x, s * (ch + wall_t - 0.5), peg_w]) rotate([s > 0 ? -90 : 90, 0, 0])
            cylinder(d = peg_d, h = cheek_in - ch - wall_t + 0.5 + 3.5, $fn = 40);
    }
}

module end_cut() {   // slanted end face: 0.5 mm gap at the surface, leans back 2 deg
    translate([Xh - 0.5, 0, 0]) rotate([0, 2, 0]) translate([0, -300, -300]) cube([300, 600, 600]);
}

module ramp_body(side) {
    union() {
        intersection() {
            difference() { ramp_raw(side); top_frame(side) end_cut(); }
            above_underside();
        }
        top_frame(side) leaves();
    }
}

// dovetails: tab on the lower piece, blind slot (open at the bottom) in the upper one
module dt2d(c) { polygon([[-1, -(7 + c)], [10 + c, -(10 + c)], [10 + c, 10 + c], [-1, 7 + c]]); }
dt_y = [-45, 0, 45];
module dt_tabs(xj) {
    intersection() {
        for (y = dt_y) translate([xj, y, -10]) linear_extrude(zs(xj) - 3.5 + 10) dt2d(0);
        above_underside();
    }
}
module dt_slots(xj) {
    for (y = dt_y) translate([xj, y, -10]) linear_extrude(zs(xj) - 3.5 + 10) dt2d(0.2);
}

module xrange(a, b) { translate([a, -300, -50]) cube([b - a, 600, 400]); }

// weight saving: open-bottom tunnels under the floor (gable roofs at 50 deg, so no supports);
// ribs between them stand on the desk. Kept clear of the dovetail joints.
tun_w    = 25;
tun_rib  = 3.25;
tun_roof = 4;                                   // floor thickness over each apex
tun_n    = 5;
tun_eave = tun_roof + tun_w / 2 * tan(50);      // eave depth below the surface
module tunnels(side, xa, xb) {
    xs = concat([for (x = [xa : 2.5 : xb - 0.01]) x], [xb]);
    for (k = [0 : tun_n - 1]) let(vc = (k - (tun_n - 1) / 2) * (tun_w + tun_rib))
        sweep([for (x = xs) let(r = roll(x, side), a = vc - tun_w / 2, b = vc + tun_w / 2)
            [P(x, a, wb(x, a, r) - 2, r), P(x, b, wb(x, b, r) - 2, r), P(x, b, -tun_eave, r),
             P(x, vc, -tun_roof, r), P(x, a, -tun_eave, r)]]);
}

module ramp_A(side = 1) {
    intersection() { ramp_body(side); xrange(-5, joint1); }
    dt_tabs(joint1);
}
module ramp_B(side = 1) {
    difference() {
        intersection() { ramp_body(side); xrange(joint1, joint2); }
        dt_slots(joint1);
        tunnels(side, 235, joint2 - 15);
    }
    dt_tabs(joint2);
}
module ramp_C(side = 1) {
    difference() {
        intersection() { ramp_body(side); xrange(joint2, Xh + 50); }
        dt_slots(joint2);
        tunnels(side, joint2 + 25, Xh - 6);
    }
}

// ---------------- clamp (built level in its own frame; top_frame() rolls it) --------
mag_clamp_stl = "ref/mag_clamp.stl";   // Tudor's camera-arm clamp: its threaded jaw is reused

module cheek2d() {
    difference() {
        polygon([[Xh, -12], [Xe, -12], [Xe, -2], [Xe + 25, -2], [Xe + 25, 1], [Xe + 8, wall_h],
                 [Xh, wall_h]]);
        translate([peg_x, peg_w]) circle(d = slot_d, $fn = 40);
        polygon([[peg_x - slot_d / 2, peg_w], [peg_x + slot_d / 2, peg_w],
                 [peg_x + slot_d / 2 + 20, peg_w + 20], [peg_x - slot_d / 2, peg_w + 20]]);
    }
}

module clamp() {
    union() {
        translate([Xh, -cl_half, -12]) cube([spine_t, 2 * cl_half, 12]);            // spine, top
        translate([Xh, -35, -(plate_t + jaw_open + jaw_t)])
            cube([spine_t, 70, plate_t + jaw_open + jaw_t - 11]);                   // spine, lower
        translate([Xe - 0.01, -cl_half, -plate_t]) cube([20.01, 2 * cl_half, plate_t]);  // plate
        hull() {                                                                    // taper
            translate([Xe + 19.9, -cl_half, -plate_t]) cube([0.1, 2 * cl_half, plate_t]);
            translate([Xe + 44.9, -cl_half, -plate_t]) cube([0.1, 2 * cl_half, 0.6]);
        }
        // threaded bottom jaw, copied from mag_clamp.stl (its y -> our -w, its z -> our v)
        translate([Xe, -29.77, -plate_t]) rotate([-90, 0, 0])
            intersection() {
                import(mag_clamp_stl, convexity = 6);
                translate([-1, jaw_open, -1]) cube([jaw_d + 1, jaw_t, 62]);
            }
        for (s = [-1, 1])
            translate([0, s > 0 ? cl_half : -cheek_in, 0]) rotate([90, 0, 0])
                linear_extrude(cl_half - cheek_in) cheek2d();
    }
}

// ---------------- context for renders ----------------
module desks(side) {
    color([0.35, 0.27, 0.2]) translate([-150, -300, -25]) cube([Xe + 150, 600, 25]);   // desk 1
    color([0.42, 0.33, 0.24]) top_frame(side) translate([Xe, -300, -plate_t - 20]) cube([300, 600, 20]);
}
