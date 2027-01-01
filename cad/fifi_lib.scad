// fifi phase 1 - all part modules. Printable parts are in print_*.scad,
// the full layout is in fifi_assembly.scad.
include <fifi_params.scad>

eps = 0.01;

// =====================================================================
//  helpers
// =====================================================================
module rounded_square(size, r) {
    offset(r) offset(-r) square(size, center = true);
}

// 2D annulus sector in the plane, angles in degrees
module sector2d(r0, r1, a0, a1, step = 3) {
    n = ceil((a1 - a0) / step);
    polygon(concat(
        [for (i = [0:n]) let(a = a0 + (a1 - a0) * i / n) [r1 * cos(a), r1 * sin(a)]],
        [for (i = [n:-1:0]) let(a = a0 + (a1 - a0) * i / n) [r0 * cos(a), r0 * sin(a)]]
    ));
}

// D-shaft profile
module dshaft2d(d, flat, tol) {
    R = d / 2 + tol;
    fy = flat - d / 2 + tol;        // centre to flat (flat on the +y side)
    intersection() {
        circle(r = R, $fn = 48);
        translate([-R, -R]) square([2 * R, R + fy]);
    }
}

module hex_pocket(af, h) {
    cylinder(d = af / cos(30), h = h, $fn = 6);
}

// everything that sits around one wheel lives in the x-z plane at y = y0..y1;
// this places a 2D shape drawn in (x, z-axle) coordinates
module xz_extrude(y0, y1) {
    translate([0, y1, axle_z]) rotate([90, 0, 0]) linear_extrude(y1 - y0) children();
}

// =====================================================================
//  WHEEL: hub + O-ring tread (print tread face down) + separate encoder disc (print flat)
//  local frame: z = 0 at the hub's inner face, axis along z
// =====================================================================
wl_tread0 = tread_y0 - (g + gear_gap);
wl_tread1 = tread_y1 - (g + gear_gap);
wl_bore_h = shaft_l - gear_gap + 0.5;

module tread_profile() {
    // (r, z) outline of the tread; grooves have a 45-degree upper wall (prints without support)
    rl = land_d / 2;  rg = groove_d / 2;  ch = rl - rg;
    z0 = wl_tread0;
    zg1 = z0 + lip_w;          zg1e = zg1 + groove_w;
    zg2 = zg1e + land_w;       zg2e = zg2 + groove_w;
    z1 = wl_tread1;
    polygon([
        [hub_r - 1, z0], [rl, z0],
        [rl, zg1], [rg, zg1], [rg, zg1e - ch], [rl, zg1e],
        [rl, zg2], [rg, zg2], [rg, zg2e - ch], [rl, zg2e],
        [rl, z1], [hub_r - 1, z1]
    ]);
}

module encoder_disc(hole = false) {
    pitch = 360 / slots;
    difference() {
        cylinder(r = disc_r, h = disc_t);
        for (i = [0:slots - 1]) rotate(i * pitch)
            translate([0, 0, -1]) linear_extrude(disc_t + 2)
                sector2d(slot_r0, slot_r1, -pitch / 4, pitch / 4, 1);
        if (hole) translate([0, 0, -1]) cylinder(d = (disc_hex + disc_hex_tol) / cos(30), h = disc_t + 2, $fn = 6);
    }
}
// wheel = two prints: the body (hub + tread, prints tread face down, no supports) and the encoder disc (prints flat)
module wheel_body() {
    difference() {
        union() {
            translate([0, 0, disc_t]) cylinder(r = hub_r, h = wl_tread1 - disc_t);       // hub, solid to the outer face
            cylinder(d = disc_hex / cos(30), h = disc_t + eps, $fn = 6);                 // hex peg for the disc
            rotate_extrude($fn = 120) tread_profile();
        }
        // D bore
        translate([0, 0, -1]) linear_extrude(wl_bore_h + 1) dshaft2d(shaft_d, shaft_flat, bore_tol);
        // lead-in chamfer
        translate([0, 0, -eps]) cylinder(d1 = shaft_d + 1.2, d2 = shaft_d, h = 0.6);
        // optional headless M3 set screw onto the D flat, through the bare hub between the disc and the tread
        // (must be M3x4..M3x8: a longer one sticks out into the sensors as the wheel turns)
        if (grub_hole)
            translate([0, 0, grub_z]) rotate([-90, 0, 0]) cylinder(d = m3_tap_d, h = hub_r + 1, $fn = 24);
    }
}
module wheel() { wheel_body(); encoder_disc(hole = true); }   // assembled, for the robot model and checks
module wheel_placed(side = 1) {
    mirror([0, side < 0 ? 1 : 0, 0])
        translate([0, g + gear_gap, axle_z]) rotate([-90, 0, 0]) wheel();
}

// =====================================================================
//  TCST2103 sensor, local frame: u = radial (+x), y across, s = tangent (+z)
// =====================================================================
module tcst_local_body() {
    // two blocks end to end along y, gap between them across the full width
    translate([tcst_r_open, -tcst_l / 2, -tcst_w / 2]) difference() {
        cube([tcst_h, tcst_l, tcst_w]);
        translate([-1, (tcst_l - tcst_gap) / 2, -1]) cube([tcst_gap_depth + 1, tcst_gap, tcst_w + 2]);
    }
    // what is left of the cut-off mounting ears, on the base plate
    translate([tcst_r_open + tcst_h - tcst_base_t, -tcst_stub_l / 2, -tcst_w / 2]) cube([tcst_base_t, tcst_stub_l, tcst_w]);
}
module tcst_local_pocket() {
    t = tcst_tol;  hw = tcst_w / 2 + tcst_grip_tol + tcst_slide;
    // pocket: 15.5 long along the shaft (uneven ear stubs), wide enough around the rim to slide for quadrature
    translate([tcst_r_open - 0.6, -tcst_slot_l / 2, -hw]) cube([tcst_h + 0.6 + t, tcst_slot_l, 2 * hw]);
    // lead window through the outer lip; the base stops on the ledges round it
    translate([tcst_r_open + tcst_h, -(tcst_l / 2 - 0.6), -(tcst_w / 2 - 0.9)])
        cube([band_r1 - tcst_r_open - tcst_h + 2, tcst_l - 1.2, tcst_w - 1.8]);
    // cable slot (6 Dec): the lead window opened out through the band's MOTOR-side end face (-y),
    // so a sensor with its wires soldered on slides in from the side - no unsoldering
    translate([tcst_r_open + tcst_h, -(tcst_band_l / 2 + 4), -(tcst_w / 2 - 0.9)])
        cube([band_r1 - tcst_r_open - tcst_h + 2, tcst_band_l / 2 + 4 - (tcst_l / 2 - 0.6) + 0.5, tcst_w - 1.8]);
}
// place a sensor-local child at angle phi around the axle, at y = yc
module at_sensor(phi, yc) {
    translate([0, yc, axle_z]) rotate([0, -phi, 0]) children();
}

// =====================================================================
//  CASTER flexure (front, +x). Rear = mirror([1,0,0]).
// =====================================================================
module caster_flexure() {
    bx0 = cst_x - blk_hx;              // inner x edge of the blocks, beams start here
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) {
        // block under one flange screw (prints on the bed with the plate), tapped for M3 from the top
        difference() {
            translate([bx0, blk_y0, plate_z]) cube([2 * blk_hx, blk_y1 - blk_y0, pad_top - plate_z]);
            translate([cst_x, cst_hole_sp / 2, plate_z - 1]) cylinder(d = m3_tap_d, h = 20, $fn = 24);   // through: an M3x10 pokes out 0.6 mm underneath
        }
        // beam, joined to the plate at the far end
        translate([bx0, blk_y1 - 1, plate_z]) cube([flex_w, flex_L + 2, flex_t]);
    }
}
module caster_cut() {   // cut through the plate round both blocks, both beams and the cage
    bx0 = cst_x - blk_hx;
    translate([bx0 - slot_gap, -blk_y1 - slot_gap, -1]) cube([2 * blk_hx + 2 * slot_gap, 2 * (blk_y1 + slot_gap), plate_top + 1.5]);
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0])
        translate([bx0 - slot_gap, blk_y1, -1]) cube([flex_w + 2 * slot_gap, flex_L, plate_top + 1.5]);
}

// =====================================================================
//  CHASSIS (one print)
// =====================================================================
module plate2d() { rounded_square([foot, foot], corner_r); }

module wells() {
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) {
        // tyre well, open to the side
        translate([-21, tread_y0 - 0.6, -1]) cube([42, 40, plate_top + 2]);
        // encoder disc slot
        translate([-15.5, disc_c - disc_t / 2 - 0.6, -1]) cube([31, disc_t + 1.2, plate_top + 2]);
    }
}

module motor_section(extra = 0) {
    // N20 cross-section (x-z), centred on the axle
    intersection() {
        circle(d = n20_w + extra);
        square([n20_w + extra + 1, n20_h + extra], center = true);
    }
}

module saddle() {
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) difference() {
        translate([-saddle_hw, saddle_y0, plate_top - eps]) cube([2 * saddle_hw, saddle_y1 - saddle_y0, axle_z - plate_top + eps]);
        // motor cradle (can + gearbox are the same section)
        translate([0, saddle_y1 + 1, axle_z]) rotate([90, 0, 0]) linear_extrude(saddle_y1 - saddle_y0 + 2)
            square([n20_w + 0.4, n20_h + 0.4], center = true);
        // strap screws + nut pockets from underneath
        for (sx = [-1, 1]) translate([sx * m3_x, (strap_y0 + strap_y1) / 2, 0]) {
            cylinder(d = m3_d, h = 40);
            translate([0, 0, plate_z - eps]) rotate(30) hex_pocket(m3_nut_af, m3_nut_h);
        }
    }
}

// ---- sensor bracket (separate print, one per side; right side = mirror)
// holds both TCST2103s around the top-front of the encoder disc.
// Bolts to the plate with two M3 screws through a flange; nuts sit in pockets under the plate.
sb_fx0 = foot_x0;  sb_fx1 = 24;  sb_fy0 = band_y0 - 15.25;   // flange outline (motor side of the band)
sb_scr = [[(foot_x0 + 24) / 2, band_y0 - 12.25], [(foot_x0 + 24) / 2, band_y0 - 4.25]];
module sensor_bracket() {   // left side, in robot coordinates
    difference() {
        union() {
            xz_extrude(band_y0, band_y1) sector2d(band_r0, band_r1, band_phi0, band_phi1);
            translate([foot_x0, band_y0, plate_top]) cube([foot_x1 - foot_x0, band_y1 - band_y0, axle_z + band_r0 * sin(band_phi0) + 1.5 - plate_top]);
            translate([sb_fx0, sb_fy0, plate_top]) cube([sb_fx1 - sb_fx0, band_y0 - sb_fy0 + eps, 3]);
        }
        at_sensor(phiA, disc_c) tcst_local_pocket();
        at_sensor(phiB, disc_c) tcst_local_pocket();
        translate([0, disc_c - disc_t / 2 - 1, axle_z]) rotate([-90, 0, 0]) cylinder(r = disc_r + 1, h = disc_t + 2);
        for (p = sb_scr) translate([p[0], p[1], 0]) cylinder(d = m3_d, h = 30);
    }
}
module sensor_bracket_holes() {   // cut into the plate: screw holes + nut pockets from below
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) for (p = sb_scr)
        translate([p[0], p[1], 0]) { cylinder(d = m3_d, h = 30); translate([0, 0, plate_z - eps]) hex_pocket(m3_nut_af, 2.5); }
}

module imu_post() {
    difference() {
        translate([-5, -5, plate_top - eps]) cube([10, 10, 5 + eps]);
        translate([0, 0, plate_z - 1]) cylinder(d = m3_tap_d, h = 12);   // through the plate: M3x10 fits
    }
}

// vertical power board (DRV8833 + buck + charger) stands in this sill
pb_x = 14;   // board back face
module board_sill() {
    difference() {
        translate([pb_x - 1.2, pb_y0 - 1, plate_top - eps]) cube([perf_t + 2.6 + fit_extra, pb_l + 2 + fit_extra, 5]);
        translate([pb_x - 0.1, pb_y0 - 0.5, plate_top + 1]) cube([perf_t + 0.3 + fit_extra, pb_l + 1.0 + fit_extra, 10]);
    }
}

module post(x0, y0, x1, y1, z1) {
    translate([x0, y0, plate_top - eps]) cube([x1 - x0, y1 - y0, z1 - plate_top + eps]);
}

// ---- shelves (separate prints) screw onto 6x6 posts with M3 self-tapping screws
// front shelf: Pico perfboard on four pegs
// Pico shelf (v3): behind the display, above the front caster. The Pico sits on four pegs in its own holes.
fs_posts = [[25.2, -9], [25.2, 9], [41.5, ps_y0 + 3], [41.5, ps_y1 - 3]];   // clear of the front caster cut
// Pico mounts v3 (28 Nov): two small brackets, one on each FRONT corner post (1 x M3x10 each), replacing the shelf.
// Each carries the Pico's two pegs at its end; the strip in front of the power board stays open (wire joints, 470 uF).
// The front strip also sits ~2 mm over the front caster's screw head = upward travel stop, like the battery shelf at the back.
pm_x0 = 36.5;            // front strip back edge
pm_arm_w = 6;            // arm to the back peg
function pm_post(side) = side < 0 ? fs_posts[2] : fs_posts[3];
function pm_pegy(side) = pico_cy + side * 23.5;
module pico_mount(side) {   // side -1 = robot's right (USB end), +1 = left
    top = front_shelf_z + shelf_t;
    p = pm_post(side);  py = pm_pegy(side);
    ys = side < 0 ? [ps_y0, -cst_hole_sp / 2 + 3.5] : [cst_hole_sp / 2 - 3.5, ps_y1];
    difference() {
        union() {
            translate([pm_x0, ys[0], front_shelf_z]) cube([ps_x1 - pm_x0, ys[1] - ys[0], shelf_t]);        // front strip: post + front peg + caster stop
            translate([pico_cx - 5.7 - 3, py - pm_arm_w / 2, front_shelf_z]) cube([pm_x0 - (pico_cx - 5.7 - 3) + eps, pm_arm_w, shelf_t]);  // arm to the back peg
        }
        translate([p[0], p[1], 0]) cylinder(d = m3_d, h = 60);
    }
    // pegs (v3.1, 5 Dec): 4 mm (clear of pin 1's solder), M1.7x6 self-tapping screw through each Pico hole
    for (sx = [-1, 1]) translate([pico_cx + sx * 5.7, py, top - eps]) difference() {
        cylinder(d = 4, h = pico_standoff);
        translate([0, 0, pico_standoff - 6]) cylinder(d = m17_pilot, h = 6 + 1);
    }
}
module front_shelf() { pico_mount(-1); pico_mount(1); }   // kept name: used by the assembly and the collision check

// display brackets (v3, on the chassis): slots hold the display board's side edges
module display_brackets() {
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) difference() {
        translate([in_face - shell_gap - disp_t - 2, disp_w / 2 - 2, plate_top - eps]) cube([disp_t + 2, 6, disp_z0 + disp_w - plate_top]);
        translate([in_face - shell_gap - disp_t - 0.2, disp_w / 2 - 2.5, disp_z0]) cube([disp_t + 1, 3, disp_w + 5]);
    }
}
// zip-tie anchors: pairs of slots through the plate
tie_pts = [[0, 7], [0, -7], [-22, 20], [-22, -20]];
module tie_slots() { for (p = tie_pts, d = [-2.5, 2.5]) translate([p[0] + d - 0.8, p[1] - 1.6, -1]) cube([1.6, 3.2, plate_top + 2]); }

// battery shelf: rim at the back only (holder sizes vary; zip ties hold it), zip-tie slots,
// pockets in the underside over the rear caster's screw heads
bs_x0 = bh_cx - bh_w / 2 - 1.7;  bs_x1 = bh_cx + bh_w / 2;  bs_hy = bh_l / 2 + 1.5;
bs_posts = [[bs_x0 + 3, bs_hy - 3], [bs_x0 + 3, -bs_hy + 3], [bs_x1 - 7, bs_hy - 3], [bs_x1 - 7, -bs_hy + 3]];   // inner pair clear of the encoder discs
module battery_shelf() {
    top = batt_shelf_z + shelf_t;
    difference() {
        union() {
            translate([bs_x0, -bs_hy, batt_shelf_z]) cube([bs_x1 - bs_x0, 2 * bs_hy, shelf_t]);
            difference() {
                translate([bs_x0, -bs_hy, top - eps]) cube([bs_x1 - bs_x0, 2 * bs_hy, 3]);
                translate([bs_x0 + 1.2, -bs_hy - 1, top - 1]) cube([bs_x1 - bs_x0 + 1, 2 * bs_hy + 2, 5]);
            }
        }
        for (x = [bh_cx - 10, bh_cx + 10], sy = [-1, 1]) translate([x - 2, sy * (bs_hy - 9) - 1.5, batt_shelf_z - 1]) cube([4, 3, 10]);
        for (p = bs_posts) translate([p[0], p[1], 0]) { cylinder(d = m3_d, h = 60); translate([0, 0, batt_shelf_z + 1.2]) cylinder(d = 5.8, h = 10); }
        for (sy = [-1, 1]) translate([-cst_x, sy * cst_hole_sp / 2, batt_shelf_z - 1]) cylinder(d = 8, h = 1 + 1.8);
    }
}
module shelf_posts() {
    for (p = fs_posts) difference() {
        translate([p[0] - 2.4, p[1] - 3, plate_top - eps]) cube([4.8, 6, front_shelf_z - plate_top + eps]);
        translate([p[0], p[1], front_shelf_z - 9]) cylinder(d = m3_tap_d, h = 10);
    }
    for (p = bs_posts) difference() {
        translate([p[0] - 3, p[1] - 3, plate_top - eps]) cube([6, 6, batt_shelf_z - plate_top + eps]);
        translate([p[0], p[1], batt_shelf_z - 10]) cylinder(d = m3_tap_d, h = 12);   // 10 deep: M3x10 fits
    }
}

// left side wall near the front corner: panel for the KCD-1 rocker switch
sw_py1 = foot / 2 - 0.5;  sw_py0 = sw_py1 - 2.5;
module switch_panel() {
    difference() {
        translate([sw_x - sw_cut_x / 2 - 1.6, sw_py0, plate_top - eps]) cube([sw_cut_x + 3.2, 2.5, sw_z + sw_cut_z / 2 + 2 - plate_top]);
        translate([sw_x - sw_cut_x / 2, sw_py0 - 1, sw_z - sw_cut_z / 2]) cube([sw_cut_x, 5, sw_cut_z]);
    }
}

// charger stands on its long edge in this sill, against the right wall
module charger_sill() {   // base + tall outer rail + low inner rail (clears the board's components)
    x0 = chg_x0 + 1;  L = chg_l - 1;
    translate([x0, chg_y0 - 1.5, plate_top - eps]) cube([L, perf_t + 3.5 + fit_extra, 1 + eps]);
    translate([x0, chg_y0 - 1.5, plate_top - eps]) cube([L, 1.3, 4]);
    translate([x0, chg_y0 + perf_t + 0.2 + fit_extra, plate_top - eps]) cube([L, 1.8, 2.5]);
}
// helpers for screw points on a wall: local frame u = inwards from the wall, v = along the wall
function wall_rot(w) = w == "F" ? 180 : w == "B" ? 0 : w == "L" ? 270 : 90;
module on_wall(w, pos, z) {   // origin on the outer shell's inner face, x pointing inwards
    rotate(wall_rot(w)) translate([-in_face + shell_gap, pos * (w == "F" || w == "R" ? -1 : 1), z]) children();
}
module screw_block(h) {       // 6 deep x 5 wide block, M1.7 pilot along its axis at mid height
    difference() {
        translate([0, -2.5, 0]) cube([6, 5, h]);
        translate([-1, 0, h / 2]) rotate([0, 90, 0]) cylinder(d = m17_pilot, h = 6, $fn = 16);
    }
}
module os_tabs_chassis() { for (t = os_tabs) on_wall(t[0], t[1], plate_top - eps) screw_block(6); }
module deck_legs_chassis() {
    for (p = deck_legs) difference() {
        translate([p[0] - 3, p[1] - 3, plate_top - eps]) cube([6, 6, deck_leg_top - plate_top + eps]);
        translate([p[0], p[1], deck_leg_top - 9]) cylinder(d = m3_tap_d, h = 10);
    }
}

module chassis() {
    difference() {
        union() {
            translate([0, 0, plate_z]) linear_extrude(plate_t) plate2d();
            saddle();
            imu_post();
            board_sill();
            charger_sill();
            shelf_posts();
            switch_panel();
            display_brackets();
            os_tabs_chassis();
            deck_legs_chassis();
        }
        wells();
        caster_cut();
        mirror([1, 0, 0]) caster_cut();
        sensor_bracket_holes();
        tie_slots();
    }
    // caster pads hover above the plate cut-outs
    caster_flexure();
    mirror([1, 0, 0]) caster_flexure();
}

// =====================================================================
//  MOTOR STRAP (print 2, flat side down)
// =====================================================================
module strap() {
    difference() {
        translate([-saddle_hw, strap_y0, axle_z]) cube([2 * saddle_hw, strap_y1 - strap_y0, strap_top - axle_z]);
        translate([0, strap_y1 + 1, axle_z]) rotate([90, 0, 0]) linear_extrude(strap_y1 - strap_y0 + 2)
            square([n20_w + 0.4, n20_h + 0.2], center = true);
        for (sx = [-1, 1]) translate([sx * m3_x, (strap_y0 + strap_y1) / 2, 0]) cylinder(d = m3_d, h = 60);
    }
}

// =====================================================================
//  VITAMINS (bought parts, nominal shapes for planning only)
// =====================================================================
module n20_motor() {
    // left motor: gearbox face at y = g, shaft towards +y
    color("silver") translate([0, g, axle_z]) rotate([90, 0, 0]) {
        linear_extrude(n20_gear_l) square([n20_w, n20_h], center = true);
        translate([0, 0, n20_gear_l]) linear_extrude(n20_can_l) motor_section();
        translate([0, 0, n20_gear_l + n20_can_l]) linear_extrude(n20_cap_l) square([n20_w - 2, n20_h - 2], center = true);
    }
    color("gold") translate([0, g, axle_z]) rotate([-90, 0, 0]) cylinder(d = shaft_d, h = shaft_l);
}

module orings() {
    color([0.1, 0.1, 0.1]) for (zg = [wl_tread0 + lip_w + groove_w / 2, wl_tread0 + lip_w + groove_w * 1.5 + land_w])
        translate([0, 0, zg]) rotate_extrude($fn = 96) translate([wheel_od / 2 - oring_cs / 2, 0]) circle(d = oring_cs, $fn = 24);
}
module orings_placed(side = 1) {
    mirror([0, side < 0 ? 1 : 0, 0]) translate([0, g + gear_gap, axle_z]) rotate([-90, 0, 0]) orings();
}

module tcst_placed() {
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) color([0.15, 0.15, 0.15]) {
        at_sensor(phiA, disc_c) tcst_local_body();
        at_sensor(phiB, disc_c) tcst_local_body();
    }
}

module w420_caster() {
    ftop = pad_top + cst_flange_t;     // 19.43 above the floor when just touching
    ball_c = ftop - cst_h + cst_ball_d / 2;
    color("white") translate([cst_x, 0, 0]) difference() {
        union() {
            translate([-cst_flange_w / 2, -cst_flange_l / 2, pad_top]) cube([cst_flange_w, cst_flange_l, cst_flange_t]);
            for (a = [45 : 90 : 315]) rotate(a) translate([cst_cage_d / 2 - 1.5, 0, ball_c - 1]) cylinder(d = 3, h = pad_top - ball_c + 1 + eps, $fn = 12);
            translate([0, 0, pad_top - 2]) difference() { cylinder(d = cst_cage_d, h = 2 + eps); translate([0, 0, -1]) cylinder(d = cst_cage_d - 3, h = 4); }
        }
        for (sy = [-1, 1]) translate([0, sy * cst_hole_sp / 2, 0]) cylinder(d = cst_hole_d, h = 40, $fn = 16);
    }
    // M3 pan heads on top
    color("silver") for (sy = [-1, 1]) translate([cst_x, sy * cst_hole_sp / 2, ftop]) cylinder(d = 5.5, h = 2, $fn = 20);
    color("silver") translate([cst_x, 0, ball_c]) sphere(d = cst_ball_d);
}

module battery() {
    z0 = batt_shelf_z + shelf_t;
    color([0.15, 0.15, 0.15]) translate([bh_cx - bh_w / 2, -bh_l / 2, z0]) difference() {
        cube([bh_w, bh_l, bh_h]);
        translate([1.5, 5, 2]) cube([bh_w - 3, bh_l - 10, bh_h]);
    }
    color("royalblue") for (sx = [-1, 1]) translate([bh_cx + sx * 9.6, 0, z0 + 2 + 9.25]) rotate([90, 0, 0]) cylinder(d = 18.5, h = 65, center = true);
}

pico_usb_z = front_shelf_z + 1 + 1.5;   // as built: micro-USB centre height
// AS BUILT (6 Dec): screwed flat onto the front-right corner post (41.5, -33), long side along y,
// USB end towards the robot's LEFT; Dupont plugs on both pin rows reach ~3-5 mm above the battery top
pico_ab_cx = 47.2;   // the hole on the post is the BACK one: the 470 uF (to x 29.6) is under the other option
pico_ab_y0 = -35;  dupont_top = 50;   // 27 Dec: these two had slipped into the comment, so the Pico was missing from every check
module pico_board() {
    z0 = front_shelf_z;
    color("green") translate([pico_ab_cx - pico_w / 2, pico_ab_y0, z0]) cube([pico_w, pico_l, 1]);
    color("silver") translate([pico_ab_cx - 4, pico_ab_y0 + pico_l - 4.2, z0 + 1]) cube([8, 5.5, 3]);   // micro-USB (left end)
    color([0.1, 0.1, 0.1]) for (sx = [-1, 1]) translate([pico_ab_cx + sx * 8.89 - 1.3, pico_ab_y0, z0 + 1]) cube([2.6, pico_l, dupont_top - z0 - 1]);   // Dupont rows
}
module power_board() {   // DRV8833 + buck; the TCST resistors and the battery divider go on the top strip
    color("tan") translate([pb_x, pb_y0, plate_top + 1]) cube([perf_t, pb_l, perf_w]);
    z0 = plate_top + 7;
    color("red")    translate([pb_x + perf_t, pb_y0 + 0.2, z0]) cube([5, drv_l, drv_w]);
    color("blue")   translate([pb_x + perf_t, pb_y0 + 0.2 + drv_l + 0.4, z0]) cube([6, buck_l, buck_w]);
    color("darkgreen") translate([pb_x + perf_t, cap_cy, cap_z0 + cap_d / 2]) rotate([0, 90, 0]) cylinder(d = cap_d, h = cap_x1 - pb_x - perf_t);   // 470 uF, lying forward
}
chg_usb_y = chg_y0 + perf_t + 1.6;  chg_usb_z = chg_z0 + chg_w / 2;
module charger_board() {
    color("purple") translate([chg_x0, chg_y0, chg_z0]) cube([chg_l, perf_t, chg_w]);
    color("purple") translate([chg_x0 + 6, chg_y0 + perf_t, chg_z0 + 2]) cube([chg_l - 8, 3, chg_w - 4]);
    color("silver") translate([chg_x0 - 1, chg_usb_y - 1.6, chg_usb_z - 4.5]) cube([7.5, 3.2, 9]);   // USB-C
}

module imu_board() { color("mediumpurple") translate([-imu_l / 2, -imu_w / 2, plate_top + 5]) cube([imu_l, imu_w, 1.6]); }
module bms_board() { color("darkgreen") translate([-27.3, -bms_l / 2, plate_top + 0.5]) cube([bms_w, bms_l, bms_h]); }
module rocker_switch() {   // 22 Dec: round rocker glued to the back-left deck leg, facing left (as built)
    translate([sw2_x, deck_legs[0][1] + 3 + sw2_out, sw2_z]) rotate([90, 0, 0]) {
        color("red") cylinder(d = sw2_rim, h = 2.2);
        color("black") cylinder(d = sw2_body_d, h = sw2_body_l);
    }
}
module vitamins() {
    n20_motor(); mirror([0, 1, 0]) n20_motor();
    orings_placed(1); orings_placed(-1);
    tcst_placed();
    w420_caster(); mirror([1, 0, 0]) w420_caster();
    battery(); pico_board(); power_board(); charger_board(); imu_board(); bms_board(); rocker_switch();
}

// =====================================================================
//  WHEEL TUBS (print 2; right = mirror): close each wheel opening from the inside.
//  Each hangs from the mid deck by one M3 screw and rests on the plate.
// =====================================================================
liner_y0 = band_y1 + 0.35;              // inner face of each wheel tub
tub_r0 = wheel_od / 2 + tub_gap;
tub_r1 = tub_r0 + tub_t;
tub_scr = [10, 52];                     // screw from the deck into the tub's top tab
tub_open = 45;                          // 12 Dec (owner): side wall left out from the REAR horizontal up to this angle (arc kept)
module tub2d(r) {   // arch around the tyre, open down to below the plate
    circle(r = r, $fn = 120);
    translate([-r, -(axle_z - plate_z) - 2]) square([2 * r, axle_z - plate_z + 2]);
}
module wheel_tub() {   // left side, robot coordinates
    y1 = in_face - shell_gap;
    difference() {
        union() {
            intersection() {
                xz_extrude(liner_y0, y1) tub2d(tub_r1);
                translate([-50, 0, plate_top]) cube([100, 100, deck_z - plate_top]);
            }
            translate([tub_scr[0] - 4, tub_scr[1] - 4, 40]) cube([8, 8, deck_z - 40]);
        }
        xz_extrude(liner_y0 + tub_t, y1 + 1) tub2d(tub_r0);
        xz_extrude(liner_y0 - 1, liner_y0 + tub_t + 1) circle(r = hub_r + 1.5);
        // 12 Dec: no side wall in the REAR-upper sector (rear horizontal .. tub_open deg up); the arc stays.
        // Seen from outside: left tub 0-45 deg, right tub 135-180 deg - the same rear sector on both.
        xz_extrude(liner_y0 - 1, liner_y0 + tub_t + 0.01) intersection() {
            circle(r = tub_r0, $fn = 120);
            polygon([[0, 0], [-3 * tub_r1, 0], [-3 * tub_r1 * cos(tub_open), 3 * tub_r1 * sin(tub_open)]]);
        }
        translate([tub_scr[0], tub_scr[1], deck_z - 8]) cylinder(d = m3_tap_d, h = 10);
    }
}

// =====================================================================
//  MID DECK (one print, deck side down): roof over phase 1 + everything phase 2 mounts on.
//  The bottle well is part of it, so the well floor is sealed (no holes inside the well).
//  v4: 6 mm higher (Pico Dupont plugs), spacers down to the printed chassis legs, front cut for the display.
// =====================================================================
module deck2d() { offset(-(shell_t + shell_gap)) plate2d(); }
// loose spacers (print 2, rear legs; the ToF holders' caps are the front ones): lift the v4 deck from the printed legs (z 46) to z 52
module deck_spacer() { difference() { translate([-3, -3, 0]) cube([6, 6, deck_z - deck_leg_top]); translate([0, 0, -1]) cylinder(d = m3_d, h = 20, $fn = 20); } }
module deck_spacers() { for (p = [deck_legs[0], deck_legs[1]]) translate([p[0], p[1], deck_leg_top]) deck_spacer(); }
module mid_deck() {   // trimmed to the outer shell's inside, so nothing can poke into it
    intersection() { mid_deck_raw(); rounded_box(-(shell_t + shell_gap), 0, deck_well_z - shell_t - shell_gap, old_top_r - shell_t); }
}
module mid_deck_raw() {
    difference() {
        union() {
            translate([0, 0, deck_z]) linear_extrude(deck_t) deck2d();
            // bottle well
            translate([0, 0, deck_top - eps]) difference() {
                cylinder(d = well_d + 2 * well_wall, h = deck_well_z - deck_top + eps, $fn = 160);
                translate([0, 0, -1]) cylinder(d = well_d, h = 200, $fn = 160);
            }
            // speaker cup on the back wall
            translate([-in_face + shell_gap, spk_y, spk_z]) rotate([0, 90, 0]) difference() {
                cylinder(d = spk_d + 4, h = spk_t + 1.5);
                translate([0, 0, -1]) cylinder(d = spk_d + 0.4, h = spk_t + 1.5);
                cylinder(d = 6, h = 20);   // wire exit
            }
            translate([-in_face + shell_gap, spk_y - 4, deck_top - eps]) cube([spk_t + 1.5, 8, spk_z - deck_top - spk_d / 2 + eps]);
            // button tower (12 mm tactile switch on a 14x14 perfboard at the top)
            if (use_button) translate([btn_xy[0] - 8, btn_xy[1] - 8, deck_top - eps]) difference() {
                cube([16, 16, top_z - shell_t - 6 - 3.6 - deck_top]);   // switch sits on top
                translate([2, 2, 4]) cube([12, 12, 200]);
                translate([14 - 1, 5, 4]) cube([4, 6, 12]);   // wire exit (towards the middle)
            }
            // amp pegs
            for (sx = [-1, 1], sy = [-1, 1]) translate([amp_xy[0] + sx * 6.5, amp_xy[1] + sy * 6.5, deck_top - eps]) {
                cylinder(d = 4, h = 2); cylinder(d = 1.8, h = 5);
            }
            // outer-shell screw bosses
            for (b = os_bosses) on_wall(b[0], b[1], deck_top - eps) screw_block(6);
        }
        // leg screws: M3x18 countersunk through the deck and an 8.4 mm spacer / ToF cap into the chassis leg (6.6 mm bite)
        for (p = deck_legs) translate([p[0], p[1], deck_z - 1]) {
            cylinder(d = m3_d, h = 10); translate([0, 0, deck_t + 1 - 1.8]) cylinder(d1 = m3_d, d2 = 6.4, h = 1.81);
        }
        // wheel-tub screws
        for (sy = [-1, 1]) translate([tub_scr[0], sy * tub_scr[1], deck_z - 1]) {
            cylinder(d = m3_d, h = 10); translate([0, 0, deck_t + 1 - 1.8]) cylinder(d1 = m3_d, d2 = 6.4, h = 1.81);
        }
        // front cut: display back, its terminal plug and wires
        translate([47, -42, deck_z - 1]) cube([30, 84, 10]);
        // the chassis' old display brackets pass up through the deck
        for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) translate([in_face - shell_gap - disp_t - 2.4, disp_w / 2 - 4, deck_z - 1]) cube([30, 8.4, 10]);
        // wire passes: speaker/button (back right), amp/switch (back left)
        translate([-29, -46, deck_z - 1]) cube([6, 6, 10]);   // 12 Dec: +1.5 in x, beside the moved button tower
        translate([-50, 27, deck_z - 1]) cube([8, 8, 10]);
        // bottle sensor pocket under the well floor: 0.6 mm skin left above the TCRT5000
        translate([-6, -3.5, deck_z - 1]) cube([12, 7, 1 + deck_t - 0.6]);
    }
}

// =====================================================================
//  OUTER SHELL v4 (one print, top on the bed). Plate outline + a 10 mm nose at the front.
//  Carries the display (glass in a pocket behind a bezel, clamp frame on 4 bosses), the 3 ToF
//  sensors in the chin, the round power switch (left wall, back) and the speaker grille (back).
//  Slides down over everything; M1.7x6 screws through the walls (side + back chassis tabs, deck bosses).
// =====================================================================
module rounded_box(o, z0, z1, r) {   // plate outline offset by o, from z0 to z1, top edges rounded with r
    hull() {
        translate([0, 0, z0]) linear_extrude(eps) offset(o) plate2d();
        for (i = [0:6]) let(a = 90 * i / 6)
            translate([0, 0, z1 - r + r * sin(a) - eps]) linear_extrude(eps) offset(o - r * (1 - cos(a))) plate2d();
    }
}
module shell2d(o = 0) { translate([nose_ext / 2, 0]) offset(o) rounded_square([foot + nose_ext, foot], corner_r); }
module shell_box(o, z0, z1, r, ch = 0) {   // ch > 0: round only down to 45 deg, then a 45-deg chamfer of ch (prints clean upside down)
    amax = ch > 0 ? 45 : 90;
    zs = z1 - ch - r * sin(amax);   // where the rounding starts
    hull() {
        translate([0, 0, z0]) linear_extrude(eps) shell2d(o);
        for (i = [0:12]) let(a = amax * i / 12)
            translate([0, 0, zs + r * sin(a) - eps]) linear_extrude(eps) shell2d(o - r * (1 - cos(a)));
        if (ch > 0) translate([0, 0, z1 - eps]) linear_extrude(eps) shell2d(o - r * (1 - cos(amax)) - ch);
    }
}
module plate_zone() { translate([0, 0, skirt_z - 2]) linear_extrude(plate_top - skirt_z + 2.3) offset(0.3) plate2d(); }

// ---------- v4.1 ToF sensors on the chassis
// 17 Dec: boards screwed on (M1.7x5 + top-hat washer per ear) instead of taped. AS BUILT the holders stay as
// printed (the mid deck can't come off: stripped screw) -> 1.4 mm pilots drilled by hand through the 2 mm pads,
// marked through the board's ears; the thick washer flange eats the screw length. tof_ear_bosses/pilots = for a
// future reprint only (not in the holders now). Board frame: pad at z 0..2 behind
// the board, board at z < 0 (chip looks -Z), ears at y = +/- tof_ear_cc/2 on the centre line.
module tof_ear_bosses() for (sy = [-1, 1]) translate([0, sy * tof_ear_cc / 2, 0]) cylinder(d = tof_boss[0], h = tof_boss[1], $fn = 24);
module tof_ear_pilots() for (sy = [-1, 1]) translate([0, sy * tof_ear_cc / 2, -1]) cylinder(d = m17_pilot, h = tof_boss[1] + 2, $fn = 12);
module tof_washer() difference() {   // print flange down
    union() { cylinder(d = tofw[0], h = tofw[1], $fn = 32); cylinder(d = tofw[2], h = tofw[1] + tofw[3], $fn = 24); }
    translate([0, 0, -1]) cylinder(d = tofw[4], h = 5, $fn = 16);
}
// board frame: local XY = board plane, -Z = where the chip looks, Y = the board's 25 mm side, X = its 12 mm side
module tofc_frame(side = 1) {
    mirror([0, side < 0 ? 1 : 0, 0]) translate(tofc_c)
        rotate(a = -tofc_fwd, v = [0, cos(tofc_roll), sin(tofc_roll)]) rotate([tofc_roll, 0, 0]) children();
}
module toff_frame() { translate(toff_c) rotate([0, -90 - toff_up, 0]) children(); }
module tof_boards() {   // GY-VL53L0XV2: ~25 x 12, chip in the middle
    for (sd = [-1, 1]) tofc_frame(sd) color("purple") translate([-6, -12.5, -1.6]) cube([12, 25, 1.6]);
    toff_frame() color("purple") translate([-6, -12.5, -1.6]) cube([12, 25, 1.6]);
}
module tof_cone(l = 40) {   // view cone + margin, along -Z of a board frame
    hull() { translate([-5, -4, -1.7]) cube([10, 8, 0.1]); translate([-(5 + l * 0.24 + tof_win_m), -(4 + l * 0.24 + tof_win_m), -l]) cube([2 * (5 + l * 0.24 + tof_win_m), 2 * (4 + l * 0.24 + tof_win_m), 0.1]); }
}
module cheek_cut() {   // tidy rounded notch at each bottom front corner of the nose (the edge sensors look out through it)
    for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) hull() {
        translate([cheek[0], cheek[1], skirt_z - 5]) cube([30, 30, 1]);
        for (dx = [cheek[0] + cheek[3], 100], dy = [cheek[1] + cheek[3], 100]) translate([dx, dy, cheek[2] - cheek[3]]) sphere(r = cheek[3], $fn = 32);
    }
}
module tof_cuts() {   // corner alcoves + a tidy rounded window for the front sensor (chip + its cone + 1.5 mm tolerance)
    cheek_cut();
    translate([shell_x1 - shell_t - 1, 0, toff_c[2] + 3.8]) rotate([0, 90, 0]) linear_extrude(shell_t + 2) offset(r = 2) square([15.6 - 4, 14.6 - 4], center = true);   // 29 Dec: 15.6 high x 14.6 wide, 0.5 higher (28 Dec: 14.6 x 13.6; first 11 x 12), the wall is further out
}
// v4.2 closed chin: shell front wall stops at seam_z between the alcoves; the cover screws up into 2 bosses
module chin_zone() translate([foot / 2 + 0.3, -cheek[1], skirt_z - 5]) cube([40, 2 * cheek[1], seam_z - skirt_z + 5]);
module chin_bosses() for (sy = [-1, 1]) hull() {
    translate([shell_x1 - shell_t - 0.01, sy * chin_scr - 3, seam_z]) cube([0.5, 6, 13]);
    translate([shell_x1 - shell_t - 5, sy * chin_scr - 3, seam_z]) cube([5, 6, 8]);
}
module chin_pilots() for (sy = [-1, 1]) translate([shell_x1 - shell_t - 2.5, sy * chin_scr, seam_z - 1]) cylinder(d = m3_tap_d, h = 9, $fn = 20);
module chin_round(o = 0) union() {   // keep-region: rounds the cover's front-bottom edge
    translate([-200, -200, seam_z]) cube([400, 400, 400]);
    translate([-200, -200, -10]) cube([200 + shell_x1 - chin_r, 400, 400]);
    translate([shell_x1 - chin_r, 0, seam_z]) rotate([90, 0, 0]) cylinder(r = chin_r - o, h = 400, center = true, $fn = 48);
}
module chin_cover() {   // print 1, floor down. Goes on last, from below; 2 x M3x10 up into the shell
    difference() {
        intersection() { shell_box(0, skirt_z, seam_z, 0.01); chin_round(0); translate([foot / 2 + 0.3, -(cheek[1] - 0.5), skirt_z]) cube([30, 2 * (cheek[1] - 0.5), seam_z - skirt_z]); }
        intersection() { shell_box(-chin_t, skirt_z + chin_t, seam_z + 1, 0.01); chin_round(chin_t); translate([foot / 2 + 0.3 + chin_t, -(cheek[1] - 0.5 - chin_t), 0]) cube([30, 2 * (cheek[1] - 0.5 - chin_t), 100]); }
        translate([foot / 2, -10, skirt_z - 1]) cube([3.6, 20, 10]);   // slot: the front clip's spine passes here
        for (sy = [-1, 1]) translate([shell_x1 - shell_t - 2.5, sy * chin_scr, skirt_z - 1]) { cylinder(d = m3_d, h = 10, $fn = 20); cylinder(d1 = 6.4, d2 = m3_d, h = 1 + 1.6, $fn = 20); }
    }
    for (sy = [-1, 1]) translate([shell_x1 - shell_t - 5, sy * chin_scr - 3, skirt_z]) difference() { cube([5, 6, seam_z - skirt_z - 0.2]); translate([2.5, 3, -1]) cylinder(d = m3_d, h = 10, $fn = 20); translate([2.5, 3, -0.01]) cylinder(d1 = 6.4, d2 = m3_d, h = 1.6, $fn = 20); }   // screw columns
}
// black mask for a ToF board: sits on the chip side (double-sided tape), hides the purple, chip shows through
module tof_mask() {
    difference() {
        translate([-mask[1] / 2, -mask[0] / 2, -mask[2] - mask[3]]) cube([mask[1], mask[0], mask[2] + mask[3]]);
        translate([-mask[1] / 2 + 1, -mask[0] / 2 + 1, -mask[3]]) cube([mask[1] - 2, mask[0] - 2, mask[3] + 1]);   // rim only round the edge
        translate([-mask[4][1] / 2, -mask[4][0] / 2, -5]) cube([mask[4][1], mask[4][0], 10]);                       // chip opening
        for (sy = [-1, 1]) translate([0, sy * tof_ear_cc / 2, -5]) cylinder(d = tofw[0] + 0.8, h = 10, $fn = 24);  // 17 Dec: room for the washers + screw heads
    }
}
module tof_masks() { for (sd = [-1, 1]) tofc_frame(sd) translate([0, 0, -1.6]) tof_mask(); toff_frame() translate([0, 0, -1.6]) tof_mask(); }
// black liner at the back of each alcove + a rib up to the holder's post (part of print_tof_holders)
module cheek_liner(side = 1) mirror([0, side < 0 ? 1 : 0, 0]) {
    translate([57.2, cheek[1], plate_top]) cube([1.2, 56.6 - cheek[1], cheek[2] + 2 - plate_top]);
    translate([57.2, 55.4, cheek[2]]) cube([2.5, 1.4, deck_leg_top - cheek[2]]);
}

// corner holder (left; print the mirror for the right): cap on the front deck leg = that leg's spacer (clamped by an M3x18 countersunk, no glue)
module tof_holder(side = 1) {
    leg = [deck_legs[2][0], deck_legs[2][1]];   // (53, 50.5)
    h = deck_z - deck_leg_top;
    mirror([0, side < 0 ? 1 : 0, 0]) difference() {
        union() {
            translate([leg[0] - 3, leg[1] - 3, deck_leg_top]) cube([6, 6, h]);                     // cap = spacer
            translate([leg[0] - 3, 49.5, deck_leg_top]) cube([66 - (leg[0] - 3), 6, h]);             // arm forward into the nose
            hull() {                                                                               // post down to the pad
                translate([58.5, 50.5, deck_leg_top + 1]) cube([7.5, 5, 2]);
                mirror([0, 0, 0]) tofc_frame(1) translate([-4, 10.3, 0]) cube([8, 2.5, 2]);
            }
            tofc_frame(1) difference() {                                                           // pad behind the board
                translate([-4, -13, 0]) cube([8, 25.8, 2]);
            }
        }
        translate([leg[0], leg[1], 0]) cylinder(d = m3_d, h = 100, $fn = 20);   // clearance: an M3x18 countersunk clamps deck -> cap -> leg (6.6 mm in the leg)
        tofc_frame(1) tof_cone();
    }
}
module tof_holders() { tof_holder(1); tof_holder(-1); }

// front sensor clip: pushes onto the plate's front edge (2.9 mm jaws on the 3 mm plate; a drop of superglue)
module tof_front_clip() {
    difference() {
        union() {
            translate([53.5, -9, plate_top]) cube([foot / 2 - 53.5 + 0.6, 18, 2]);                 // top jaw
            translate([54.5, -9, plate_z - 2.5 + 0.1]) cube([foot / 2 - 54.5 + 0.6, 18, 2.5]);     // bottom jaw
            translate([foot / 2 + 0.6, -9, plate_z - 2.4]) cube([2, 18, plate_top + 2 - plate_z + 2.4]);   // spine
            hull() {
                translate([foot / 2 + 0.6, -9, plate_top]) cube([2, 18, 2]);
                toff_frame() translate([-4, -12.5, 0]) cube([2, 25, 2]);
            }
            toff_frame() translate([-4, -12.5, 0]) cube([8, 25, 2]);                                 // pad behind the board
        }
        toff_frame() tof_cone();
    }
}

// Pico end bracket: screws onto the free front-left post (M3x10), its plate sits under the Pico's USB end
// (top flush with the Pico's underside); 2 x M1.7x6 down through the Pico's two holes there
module pico_end_bracket() {
    zt = front_shelf_z;  zb = zt - 2.5;   // plate under the Pico: z 21.5-24
    difference() {
        union() {
            translate([pb_post[0] - 3, pb_post[1] - 3.5, zt]) cube([6, 7, 3]);                    // foot on the post top
            translate([pb_post[0] - 3, pb_post[1] - 3.5 - 2, zb]) cube([pb_post[0] + 9 - (pb_post[0] - 3), 2, zt + 3 - zb]);   // web down the post's front
            translate([pb_post[0] + 3, 11, zb]) cube([6, pb_post[1] - 3.5 - 11, 2.5]);            // bar (clear of the caster screw head at x 41)
            translate([pico_holes_usb[0][0] - 3.2, 11, zb]) cube([pico_holes_usb[1][0] - pico_holes_usb[0][0] + 6.4, 5.5, 2.5]);   // pad under the holes
        }
        translate([pb_post[0], pb_post[1], 0]) cylinder(d = m3_d, h = 60, $fn = 20);
        for (hp = pico_holes_usb) translate([hp[0], hp[1], zb - 1]) cylinder(d = m17_pilot, h = 5, $fn = 12);
        for (x = [pico_ab_cx - 8.89, pico_ab_cx + 8.89]) translate([x - 1.6, 0, zb - 1]) cube([3.2, 30, 5]);   // pin rows' solder stubs
    }
}

// clamp frame + bosses
dsp_xmb = dsp_x1 - dsp_t;                   // LCD back (frame front face)
module teardrop_x(r, x0, x1) {   // cylinder along x with a 45-degree point towards +z (prints upside down without support)
    translate([x0, 0, 0]) rotate([0, 90, 0]) linear_extrude(x1 - x0) hull() { circle(r = r, $fn = 32); translate([-r * 1.414, 0]) rotate(45) square(0.01, center = true); }
}
module cf_bosses() {
    for (p = cf_pts) translate([0, p[0], p[1]]) teardrop_x(cf_boss_d / 2, cf_boss_x0, shell_x1 - shell_t + 0.5);
}
module cf_pilots() { for (p = cf_pts) translate([cf_boss_x0 - 1, p[0], p[1]]) rotate([0, 90, 0]) cylinder(d = m3_tap_d, h = shell_x1 - 0.8 - cf_boss_x0 + 1, $fn = 20); }

module clamp_frame() {   // world position; print_display_frame.scad lays it flat
    xe1 = dsp_xmb - cf_s;  xe0 = xe1 - cf_t;   // ear front / back
    y1 = dsp_lcd[0] / 2 - 0.2;  z0 = dsp_z0 + (dsp_g - dsp_lcd[1]) / 2 + 0.2;  z1 = dsp_z0 + dsp_g - (dsp_g - dsp_lcd[1]) / 2 - 0.2;
    iy = dsp_pcb[0] / 2 + 0.4;  iz0 = dsp_z0 + dsp_pcb_w[0] - 0.4;  iz1 = dsp_z0 + dsp_g - dsp_pcb_w[1] + 0.4;
    difference() {
        union() {
            // 22 Dec (owner's fit test): the bottom bar sat on the touch ribbon -> it arches over it, pressing only beside it
            translate([dsp_xmb - cf_rib_h - 3, cf_rib[0] - 4, z0 - 3]) cube([3, cf_rib[1] - cf_rib[0] + 8, iz0 - z0 + 3]);
            for (p = cf_pts) if (p[1] < dsp_z0) translate([dsp_xmb - cf_rib_h - 3, p[0] - 5, z0 - 5]) cube([xe1 - dsp_xmb + cf_rib_h + 3, 10, 3.5]);   // ties the chin ears to the arch, below the ribbon
            for (y = [cf_rib[0] - 4, cf_rib[1]]) translate([dsp_xmb - cf_rib_h - 3, y, z0]) cube([cf_rib_h + 3, 4, iz0 - z0]);
            translate([dsp_xmb - cf_t, 0, 0]) difference() {
                translate([0, -y1, z0]) cube([cf_t, 2 * y1, z1 - z0]);
                translate([-1, -iy, iz0]) cube([cf_t + 2, 2 * iy, iz1 - iz0]);
                translate([-1, usbc_side > 0 ? iy - 1 : -iy - 9, dsp_z0 + edge_z_w[0]]) cube([cf_t + 2, 10, 50]);   // USB-C / TF / buttons edge stays clear
            }
            for (p = cf_pts) {
                ear = [[xe0, p[0] - cf_ear / 2, p[1] - cf_ear / 2], [cf_t, cf_ear, cf_ear]];
                if (p[1] < dsp_z0) {   // chin ears: straight up behind the glass line, then forward to the bottom bar
                    hull() { translate(ear[0]) cube(ear[1]); translate([xe0, p[0] - 3.5, z0]) cube([cf_t, 7, iz0 - z0]); }
                    hull() { translate([xe0, p[0] - 3.5, z0]) cube([cf_t, 7, iz0 - z0]); translate([dsp_xmb - cf_t, p[0] - 3.5, z0]) cube([cf_t, 7, iz0 - z0]); }
                } else {               // top ears: out past the old chassis brackets, then back to the side bar
                    s = sign(p[0]);
                    c1 = [[xe0, s > 0 ? 44 : -46, p[1] - cf_ear / 2], [cf_t, 2, cf_ear]];
                    hull() { translate(ear[0]) cube(ear[1]); translate(c1[0]) cube(c1[1]); }
                    hull() { translate(c1[0]) cube(c1[1]); translate([dsp_xmb - cf_t, s > 0 ? iy - 0.5 : -46, p[1] - cf_ear / 2]) cube([cf_t, 46 - iy + 0.5, cf_ear]); }
                }
            }
        }
        for (p = cf_pts) translate([xe0 - 1, p[0], p[1]]) rotate([0, 90, 0]) cylinder(d = 3.4, h = cf_t + 2, $fn = 20);
        for (p = cf_pts) translate([xe0 - 12, p[0], p[1]]) rotate([0, 90, 0]) cylinder(d = 6.8, h = 12, $fn = 32);   // screw head + driver
        translate([dsp_xmb - cf_t - 1, -term_w / 2 - 1.5, iz1 - 3]) cube([cf_t + 1 - 1.4, term_w + 3, 20]);   // 22 Dec: top bar only 1.4 thick behind the green plug (it reaches past the glass edge)
        translate([dsp_xmb - cf_rib_h, cf_rib[0], z0 - 1.5]) cube([cf_rib_h + 1, cf_rib[1] - cf_rib[0], iz0 - z0 + 1.51]);
        translate([dsp_xmb - cf_s, cf_rib[0], z0 - 12]) cube([cf_s + 1, cf_rib[1] - cf_rib[0], 12]);   // free space for the ribbon
    }
}

module switch_cuts() {   // slot open at the bottom, round top
    translate([sw2_x, in_face - 8, 0]) {
        translate([-sw2_slot / 2, 0, 0]) cube([sw2_slot, 20, sw2_z]);
        translate([0, 0, sw2_z]) rotate([-90, 0, 0]) cylinder(d = sw2_slot, h = 20, $fn = 96);
    }
}

// 28 Dec: ONLY A COVER. The display is on the chassis (as built: stuck on the holder halves), so the glass pocket, the 4 frame bosses and
// the chin cover's 2 screw posts are gone: the front wall is smooth inside and slides down past the glass. The wall runs down to z 10.
module well_collar() difference() {   // hangs from the lid round the well opening, ends just above the deck's well rim (z 121.8)
    translate([0, 0, deck_well_z - shell_t + 0.2]) cylinder(d = well_d + 2 * well_wall + 0.4, h = top_z - shell_t - deck_well_z + shell_t - 0.2 + 0.01, $fn = 160);
    translate([0, 0, deck_well_z - 10]) cylinder(d = well_d + 0.4, h = 30, $fn = 160);
}
springs = true;   // false = the shell without them (fit checks: only the springs may touch the display)
module glass_springs() {   // 29 Dec: press the display onto its holder. All of it prints without support (upside down) and has a lead-in at the bottom
    xin = shell_x1 - shell_t;
    intersection() {
        shell_box(-shell_t + 0.3, skirt_z, top_z - shell_t + 0.3, top_r - shell_t, top_ch);   // ends inside the walls and the lid
        for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) {
            let(x = ab_glass_x - sp_side) hull() {   // side: a strip parallel to the wall, held only at the nose's corner; its free edge presses on the glass
                translate([x, 39.3, ab_glass_z + 11]) cube([sp_t, 17, 95]);
                translate([x + 0.44, 39.3, ab_glass_z + 7]) cube([sp_t - 0.44, 17, 1]);
            }
            let(x = ab_glass_x - sp_top) hull() {    // top: a tab hanging from the lid's slope (none in the middle: only bare glass there)
                translate([x, 27, ab_glass_z + dsp_g - 1.8]) cube([sp_t, 7, 20]);
                translate([x + 0.44, 27, ab_glass_z + dsp_g - 3.6]) cube([sp_t - 0.44, 7, 1]);
            }
            let(x = ab_glass_x - sp_bot, h = xin - x) hull() {   // bottom corner: a SOLID pad: the display's bottom isn't stuck down (owner, 29 Dec), this holds it in line with the top. 45 deg above (prints), gentle below (slides on)
                translate([xin - 0.01, 35.9, ab_glass_z - 2]) cube([0.3, 7, 8]);
                translate([x, 35.9, ab_glass_z + 1.2]) cube([h, 7, 4.8 - h]);
            }
        }
    }
}
module outer_shell() {
    sp = [sw_x - sw_cut_x / 2 - 1.6 - 0.3, sw_x + sw_cut_x / 2 + 1.6 + 0.3];   // the chassis' old switch panel
    sp_top = sw_z + sw_cut_z / 2 + 2 + 0.3;
    wh = win_z[1] - win_z[0];
    difference() {
        union() {
            difference() {
                shell_box(0, skirt_z, top_z, top_r, top_ch);
                shell_box(-shell_t, skirt_z - 1, top_z - shell_t, top_r - shell_t, top_ch);
                plate_zone();   // over the plate the walls stop at the plate top
            }
            well_collar();
            if (springs) glass_springs();
        }
        translate([foot / 2 + 1, -100, skirt_z - 1]) cube([50, 200, ab_front - skirt_z + 1]);   // front wall ends a bit higher (15 deg ramp)
        // well opening
        translate([0, 0, top_z - 10]) cylinder(d = well_d + 0.4, h = 20, $fn = 160);
        // screen window: 45-degree chamfer on the sides and the top; the bottom edge is flat and full thickness, because it prints as a 75 mm
        // bridge (upside down) and the supports need something to hold
        intersection() {
            translate([shell_x1 - shell_t - 0.01, 0, (win_z[0] + win_z[1]) / 2]) rotate([0, 90, 0])
                linear_extrude(shell_t + 0.03, scale = [(wh + 2 * shell_t) / wh, (win_y + shell_t) / win_y]) square([wh, 2 * win_y], center = true);
            translate([0, -100, win_z[0]]) cube(200);
        }
        tof_cuts();
        // wheel arches
        for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) xz_extrude(in_face - 1, foot / 2 + 1) tub2d(tub_r0 + 0.4);
        // slot round the chassis' old switch panel (left front; open at the bottom so the shell slides past it)
        translate([sp[0], in_face - 1, plate_top - 1]) cube([sp[1] - sp[0], shell_t + 2, sp_top - plate_top + 1]);
        // round power switch, left wall near the back
        switch_cuts();
        // charger USB-C (back, right; tall so the measured 21.9 mm board fits)
        translate([-foot / 2 - 1, chg_usb_y - 6.5, plate_top + 3]) cube([shell_t + 3, 13, 17]);
        // speaker grille
        for (q = concat([[0, 0]], [for (i = [0:5]) [4.5 * cos(i * 60), 4.5 * sin(i * 60)]], [for (i = [0:11]) [9 * cos(i * 30 + 15), 9 * sin(i * 30 + 15)]]))
            translate([-foot / 2 - 1, spk_y + q[0], spk_z + q[1]]) rotate([0, 90, 0]) cylinder(d = 2.2, h = shell_t + 2, $fn = 12);
        // button
        if (use_button) translate([btn_xy[0], btn_xy[1], top_z - 10]) cylinder(d = 9, h = 20);
        // screw holes (the front chassis tabs are behind the nose now: unused)
        for (t = os_tabs) if (t[0] != "F") on_wall(t[0], t[1], plate_top + 3) translate([-shell_t - 1, 0, 0]) rotate([0, 90, 0]) cylinder(d = m17_clear, h = shell_t + 2, $fn = 16);
        for (t = os_bosses) on_wall(t[0], t[1], deck_top + 3) translate([-shell_t - 1, 0, 0]) rotate([0, 90, 0]) cylinder(d = m17_clear, h = shell_t + 2, $fn = 16);
    }
}

// button cap (print 1): sits in the top hole, presses the tactile switch
module button_cap() {
    if (use_button) translate([btn_xy[0], btn_xy[1], top_z - shell_t - 6]) { cylinder(d = 8.4, h = 6 + 1); cylinder(d = 12, h = 1.5); }
}

// switch test coupon: 4 holes in a plate as thin as the panel; pick the one the switch snaps into
module switch_test() {
    ds = [19.6, 20.0, 20.4, 20.8];
    difference() {
        translate([0, -14, 0]) cube([4 * 27 + 4, 28, sw2_panel]);
        for (i = [0:3]) translate([4 + 13.5 + 27 * i - 2, 0, -1]) cylinder(d = ds[i], h = 5, $fn = 96);
        for (i = [0:3]) for (k = [0:i]) translate([4 + 13.5 + 27 * i - 2 - 1.5 * i + 3 * k, -12, sw2_panel - 0.4]) cylinder(d = 1.6, h = 1, $fn = 12);   // 1-4 dots = size
    }
}

// ---------- phase 2 vitamins (v4)
module display_board() {   // Waveshare ESP32-S3-Touch-LCD-4; modelled upright, then flipped (dsp_flip) about the glass centre
    color([0.06, 0.06, 0.08]) translate([dsp_x1 - 1.6, -dsp_g / 2, dsp_z0]) cube([1.6, dsp_g, dsp_g]);                        // glass
    color([0.25, 0.45, 0.8]) translate([dsp_x1 + 0.01, -dsp_act[0] / 2, dsp_z0 + dsp_act_w[0]]) cube([0.05, dsp_act[0], dsp_act[1]]);
    translate([0, 0, dsp_z0 + dsp_g / 2]) rotate([dsp_flip ? 180 : 0, 0, 0]) translate([0, 0, -dsp_z0 - dsp_g / 2]) display_back();
}
module display_back() {   // upright
    xpb = dsp_xmb - 1.6;
    color([0.55, 0.42, 0.3]) translate([dsp_xmb, -dsp_lcd[0] / 2, dsp_z0 + (dsp_g - dsp_lcd[1]) / 2]) cube([dsp_x1 - 1.6 - dsp_xmb, dsp_lcd[0], dsp_lcd[1]]);   // LCD
    color([0.1, 0.3, 0.6]) translate([xpb, -dsp_pcb[0] / 2, dsp_z0 + dsp_pcb_dz[0]]) cube([1.6, dsp_pcb[0], dsp_pcb[1]]);   // PCB
    color([0.25, 0.3, 0.35]) translate([xpb - 4, -dsp_pcb[0] / 2 + 3, dsp_z0 + dsp_pcb_dz[0] + 18]) cube([4, dsp_pcb[0] - 6, dsp_pcb[1] - 21]);   // parts + ESP32 module
    color([0.25, 0.3, 0.35]) translate([xpb - 6, -dsp_pcb[0] / 2 + 6, dsp_z0 + dsp_pcb_dz[0] + 2]) cube([6, dsp_pcb[0] - 12, 12]);   // tallest low parts (caps, inductors) [nominal]
    color([0.2, 0.75, 0.35]) translate([xpb - term_h, -term_w / 2, dsp_z0 + term_dz[0]]) cube([term_h, term_w, term_dz[1] - term_dz[0]]);   // terminal plug
    color("silver") translate([xpb - 3.2, dsp_pcb[0] / 2 - 7.3, dsp_z0 + usbc_dz - 4.5]) cube([3.2, 7.5, 9]);   // USB-C
}
module display_ab() translate([ab_glass_x, 0, ab_glass_z]) {   // the display AS BUILT, from Waveshare's 3D model; x = 0 is the glass front, z = 0 its bottom edge
    color([0.06, 0.06, 0.08]) translate([-ab_glass_t, -dsp_g / 2, 0]) cube([ab_glass_t, dsp_g, dsp_g]);
    color([0.55, 0.42, 0.3]) translate([-3.2, -ab_lcd[0] / 2, ab_lcd[1]]) cube([3.2 - ab_glass_t - 0.01, ab_lcd[0], ab_lcd[2] - ab_lcd[1]]);
    color([0.8, 0.5, 0.2]) translate([-2.9, -17, 1.83]) cube([0.5, 45.4, 3]);                                            // touch ribbon
    color([0.1, 0.3, 0.6]) translate([-ab_pcb_d, -dsp_pcb[0] / 2, 2.87]) cube([1.6, dsp_pcb[0], dsp_pcb[1]]);
    color([0.25, 0.3, 0.35]) translate([-ab_pcb_d - 6, -dsp_pcb[0] / 2 + 3, 5]) cube([6, dsp_pcb[0] - 6, 54]);             // parts on its back
    color([0.2, 0.75, 0.35]) translate([-ab_pcb_d - term_h, -term_w / 2, dsp_g - term_dz[1]]) cube([term_h, term_w, term_dz[1] - term_dz[0]]);   // green plug
}
module eyes() {   // two ovals on the screen, for the look
    color("white") for (sy = [-1, 1]) translate([shell_x1 - shell_t + dsp_rec + 0.1, sy * 15, dsp_z0 + dsp_g / 2 + 4])
        rotate([0, 90, 0]) scale([1.5, 1, 1]) cylinder(r = 7, h = 0.1);
}
module speaker() { color("dimgray") translate([-in_face + shell_gap + 0.2, spk_y, spk_z]) rotate([0, 90, 0]) cylinder(d = spk_d, h = spk_t); }
module amp_board() { color("darkred") translate([amp_xy[0] - amp_l / 2, amp_xy[1] - amp_l / 2, deck_top + 2]) cube([amp_l, amp_l, 1.6]); }
module button_switch() { if (use_button) color("black") translate([btn_xy[0] - 6, btn_xy[1] - 6, top_z - shell_t - 6 - 3.6]) cube([12, 12, 3.6]); }
module tcrt_module() { color("navy") translate([-tcrt_w / 2, -tcrt_l / 2, deck_z - tcrt_h]) cube([tcrt_w, tcrt_l, tcrt_h - 0.3]); }
module bottle() { color([0.7, 0.9, 0.75, 0.45]) translate([0, 0, deck_top + 0.2]) cylinder(d = bottle_d, h = bottle_h); }
module under_plate_parts() {   // dock contacts (v2)
    color("gold") translate([-foot / 2 + 1, 28.8, plate_z - 5]) cube([6, 10.4, 5]);   // magnetic pogo pair (clear of the rear caster cut)
}
module phase2_vitamins() { display_ab(); tof_boards(); speaker(); amp_board(); button_switch(); tcrt_module(); under_plate_parts(); }
