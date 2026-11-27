// fifi phase 1 - shared parameters (all mm)
// Frame: x = forward (display side), y = left, z = up.
// Origin = centre of the footprint, on the floor. Wheel axle along y at x = 0.
// Values marked [measure] are nominal: measure your part with calipers and edit here.

$fn = 72;

// ---------- footprint and base plate
foot      = 118;     // square footprint (DESIGN: < 120)
corner_r  = 8;       // rounded corners shrink the turning sweep
plate_z   = 10;      // belly clearance = plate underside height
plate_t   = 3;
plate_top = plate_z + plate_t;

// ---------- wheels with two O-ring tyres each
wheel_od     = 42;                     // over the O-rings
axle_z       = wheel_od/2;
oring_cs     = 3.0;                    // [measure] O-ring cross-section
oring_squash = 0.2;                    // how far the ring sinks into the groove under load
groove_d     = wheel_od - 2*oring_cs + 2*oring_squash;   // groove bottom diameter (36.4)
land_d       = wheel_od - oring_cs;    // rim between grooves: ring stands half proud
groove_w     = oring_cs + 0.4;
land_w       = 1.2;
lip_w        = 1.0;
tread_w      = 2*lip_w + 2*groove_w + land_w;            // 10
hub_r        = 6;                      // tube between encoder disc and tread
side_margin  = 0.5;                    // tread outer face to footprint edge
grub_hole    = true;                   // radial hole for an M3 grub/self-tap screw on the D flat

// ---------- N20 gearmotor  [measure all]
n20_w       = 12;    // gearbox and can width (horizontal, x)
n20_h       = 10;    // height across the can flats (z)
n20_gear_l  = 9;
n20_can_l   = 15;
n20_cap_l   = 2;     // end cap + terminals
n20_len     = n20_gear_l + n20_can_l + n20_cap_l;
shaft_d     = 3.0;
shaft_flat  = 2.5;   // across the D flat
shaft_l     = 10;    // from gearbox face
bore_tol    = 0.15;
gear_gap    = 1.0;   // gearbox face to hub inner face

// ---------- encoder disc (part of the wheel hub)
disc_t        = 1.2;
slots         = 24;
disc_to_tread = 7.0;   // disc centre plane to tread inner face (room for the shell's wheel tub)

// ---------- TCST2103 slot sensor  [measure all]
tcst_l         = 12.0;  // length along the disc rim (tangential)
tcst_w         = 6.3;   // across the slot (y)
tcst_h         = 10.8;  // open face to lead face (radial)
tcst_gap       = 3.1;
tcst_gap_depth = 7.0;
tcst_axis      = 4.0;   // open face to optical axis
tcst_r_open    = 10.3;  // radius where the sensor's open face sits (design choice)
tcst_tol       = 0.2;
quad_k         = 4;     // sensors sit (k + 1/4) slot pitches apart -> quadrature A/B
phiA           = 80;    // angle of sensor A from +x, in the x-z plane (deg)

// ---------- derived: wheel stack along y (left side; right side mirrors)
g         = foot/2 - side_margin - tread_w - disc_to_tread - disc_t/2 - gear_gap; // gearbox face
disc_c    = g + gear_gap + disc_t/2;
tread_y0  = disc_c + disc_to_tread;
tread_y1  = tread_y0 + tread_w;
motor_y0  = g - n20_len;                 // inner end of each motor
track     = 2*(tread_y0 + tread_w/2);

r_s       = tcst_r_open + tcst_axis;     // optical axis radius
gap_floor = tcst_r_open + tcst_gap_depth;
disc_r    = gap_floor - 0.7;
slot_r1   = disc_r - 1.2;
slot_r0   = slot_r1 - 3.2;
phiB      = phiA - (quad_k + 0.25) * 360/slots;
band_r0   = disc_r + 1.2;
band_r1   = tcst_r_open + tcst_h + tcst_tol + 2.0;     // 2 mm lip outside the lead face
band_y0   = disc_c - tcst_w/2 - tcst_tol - 1.4;
band_y1   = disc_c + tcst_w/2 + tcst_tol + 1.2;
band_phi0 = phiB - 24;
band_phi1 = phiA + 22;
foot_x0   = band_r0;
foot_x1   = band_r1;

// ---------- motor saddle (in the chassis) + strap (separate print)
saddle_hw = 12;
saddle_y0 = motor_y0 + 1;
saddle_y1 = g - 3.5;
strap_y0  = g - n20_gear_l - n20_can_l + 2;
strap_y1  = strap_y0 + 10;
strap_top = axle_z + n20_h/2 + 3.5;
m3_x      = 9.5;
m3_d      = 3.3;
m3_tap_d  = 2.8;     // M3 screwed straight into PETG
m3_nut_af = 5.8;     // hex across flats, with clearance
m3_nut_h  = 3.0;     // pocket depth

// ---------- W420 ball caster  [measure all]
cst_flange_l = 33;   // along y
cst_flange_w = 20;   // along x
cst_flange_t = 3.5;
cst_hole_sp  = 26;
cst_body_d   = 19;
cst_h        = 16;   // flange top (mounting face) to ball bottom
cst_ball_d   = 15;
cst_x        = 43;   // caster centre, front (+x) and rear (-x)
// The caster drops into a hole in a sprung pad that prints flat at plate level;
// its flange rests on the pad. Two thin beams (the flexure) join the pad to the plate.
cst_preload  = 0.0;  // ball bottom this far below the floor with the flexure relaxed (0 = just touching)
pad_t        = 2.5;
pad_top      = cst_h - cst_flange_t - cst_preload;   // 12.5
pad_lx       = 22;
pad_ly       = 36;
flex_L       = 24;   // beam length: longer / thinner = softer
flex_t       = 1.0;  // beam thickness (vertical) - about 1.5 N/mm per caster
flex_w       = 5;
slot_gap     = 1.2;  // cut around pad and beams

// ---------- shelves
shelf_t       = 3;
front_shelf_z = 24;  // underside
batt_shelf_z  = 22;  // underside

// ---------- 2S 18650 holder  [measure]
bh_l  = 77;  bh_w = 41;  bh_h = 20;
bh_cx = -34;

// ---------- boards  [measure]
perf_l = 70;  perf_w = 30;  perf_t = 1.6;
pico_l = 51;  pico_w = 21;
imu_l  = 25.5; imu_w = 15.5;
drv_l  = 18.5; drv_w = 16;
buck_l = 22;  buck_w = 17;
chg_l  = 28;  chg_w  = 17;
bms_l  = 30;  bms_w  = 15;  bms_h = 4;
sw_cut_x = 13.2; sw_cut_z = 19.2;      // KCD-1 panel cutout
sw_body_x = 15;  sw_body_z = 19;  sw_body_d = 18;  // [measure] depth incl. soldered terminals
sw_x  = 42.5;  sw_z = 27;      // left side wall, near the front corner

// ---------- charger board: stands vertically against the right wall, USB-C out the back
chg_x0 = -56;  chg_y0 = -53.8; // PCB rear end and outer face (clear of the shell's rounded corner)
chg_z0 = plate_top + 1;   // board edge rests on the sill base
// ---------- Pico perfboard on the front shelf: Pico at the -y end so its USB meets the right wall
pico_cx = 41;  pico_cy = -19;

// ---------- layer stack
// chassis -> wheel tubs -> MID DECK (roof over phase 1, carries all of phase 2) -> one-piece OUTER SHELL
shell_t   = 2;      // outer shell wall
shell_gap = 0.2;    // outer shell inner face to anything inside
in_face   = foot / 2 - shell_t;          // 57: outer shell inner face
deck_z    = 46;     // mid deck underside
deck_t    = 3;
deck_top  = deck_z + deck_t;             // 49
tub_gap   = 2;      // tyre to wheel tub
tub_t     = 1.6;
top_z     = 145;    // outer shell top surface
top_r     = 8;      // rounding of the outer shell's top edges
// outer-shell screw points (M1.7 x 6 micro screws, horizontal through the wall)
// [wall, position along the wall]  wall: "F" front +x, "B" back -x, "L" left +y, "R" right -y
os_tabs   = [["B", 25], ["B", -25], ["F", 30], ["F", -30], ["L", -45], ["R", 38]];   // on the chassis
os_bosses = [["L", 40], ["R", 40], ["B", 0], ["B", -15], ["L", -12], ["R", -12]];   // on the mid deck
m17_pilot = 1.4;    // M1.7 self-tapping pilot
m17_clear = 2.0;
// mid-deck legs (6x6 columns): three on the chassis, one on the front shelf
deck_legs = [[-52, 50], [-53, -45], [53, 49]];
deck_leg4 = [53, 23];

// ---------- phase 2 parts  [nominal]
disp_w   = 86;  disp_t = 12;  disp_win = 74;   // 4" 480x480 board, window over the active area
disp_z0  = deck_top + 3;
well_d   = 84;  well_wall = 2;                 // bottle well (sealed; its floor is the mid deck)
spk_d    = 23;  spk_t = 5;  spk_y = 40;  spk_z = 72;   // speaker on the back wall, left
amp_l    = 18;  amp_xy = [-40, -47];
btn_xy   = [-48.7, -30];                          // button on the top, rear-right
tcrt_l   = 32;  tcrt_w = 14;  tcrt_h = 8;       // bottle sensor under the well floor
bottle_d = 65;  bottle_h = 210;
