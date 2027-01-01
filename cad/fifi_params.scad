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
grub_hole    = true;                   // radial hole for an M3 set screw (M3x4..M3x8, headless) on the D flat
grub_z       = 5.5;                    // hole centre from the hub's inner face: between the disc peg (0-1.2) and the shaft tip (9.4)

// ---------- N20 gearmotor  [measured 2026-11-14]
n20_w       = 12.03; // gearbox and can width (horizontal, x)   [measured: can 12.03, gearbox 11.98]
n20_h       = 10.02; // height across the can flats (z)       [measured: can 10.02, gearbox 9.98]
n20_gear_l  = 9.13;  // [measured]
n20_can_l   = 15.02; // [measured: gearbox + motor body 24.15]
n20_cap_l   = 2;     // end cap + terminals behind the can  [checked: terminals ~2 mm, shaft centred]
n20_len     = n20_gear_l + n20_can_l + n20_cap_l;
shaft_d     = 2.98;  // [measured]
shaft_flat  = 2.46;  // across the D flat [measured]
shaft_l     = 10.36; // from gearbox face [measured: 34.51 shaft tip to back of can - 24.15 body]
bore_tol    = 0.11;  // 0.15 had a bit of play (test 2), 0.08 was too tight to push on (16 Nov)
gear_gap    = 1.0;   // gearbox face to hub inner face

// ---------- encoder disc (part of the wheel hub)
disc_t        = 1.2;
slots         = 24;
disc_to_tread = 11.5;  // disc centre plane to tread inner face: room for the sensor (14.5 mm along the shaft) + the wheel tub
disc_hex      = 9;     // the disc is a separate print: it pushes onto a hex peg on the hub (can't spin)
disc_hex_tol  = 0.15;  // hex hole clearance; a drop of superglue holds it on

// ---------- TCST2103 slot sensor  [measured 2026-11-14, ears cut off]
// Orientation: the gap cuts ACROSS the sensor's width, in the middle of its length, so the two
// blocks (emitter, detector) sit end to end. The length runs along the shaft (y), the width
// around the rim (tangential), the height radially (open face towards the axle).
tcst_l         = 11.88; // block length, along the shaft (y)   [measured]
tcst_w         = 6.06;  // width, around the rim (tangential)   [measured 6.0-6.06]
tcst_h         = 10.17; // open face to lead face (radial)   [measured]
tcst_base_t    = 2.9;   // base plate under the gap (10.17 - 7.27)
tcst_stub_l    = 14.49; // end to end over what is left of the cut-off ears   [measured]
tcst_slot_l    = 14.9;  // pocket length along the shaft (6 Dec: was 15.5 - sensors fell out; stubs measured 14.49)
tcst_band_l    = 15.5;  // FIXED: the band (and its screw holes in the printed chassis) keep the original 15.5 layout
tcst_slide     = 0;     // 6 Dec: was 0.75 (slide B for quadrature) - edge counting needs no tuning, so a snug grip
tcst_grip_tol  = 0.1;   // pocket clearance each side around the rim (6.06 sensor -> 6.26 pocket)
tcst_gap       = 3.1;   // datasheet
tcst_gap_depth = 7.27;  // arm tops to the floor of the gap   [measured]
tcst_axis      = 2.65;  // open face (arm tops) to optical axis [Vishay drawing 2.6; paper test 5 Dec 2.6-2.7]
tcst_r_open    = 10.3;  // radius where the sensor's open face sits (design choice)
tcst_tol       = 0.2;
quad_k         = 3;     // sensors sit (k + 1/4) slot pitches apart -> quadrature A/B
phiA           = 75;    // angle of sensor A from +x, in the x-z plane (deg)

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
slot_r0   = tcst_r_open + 0.5;   // v2 disc (5 Dec): slots start 0.5 mm below the arm tops (was slot_r1 - 3.2 = 2.17 mm: window blocked)
phiB      = phiA - (quad_k + 0.25) * 360/slots;
band_r0   = disc_r + 1.2;
band_r1   = tcst_r_open + tcst_h + tcst_tol + 2.0;     // 2 mm lip outside the lead face
band_y0   = disc_c - tcst_band_l/2 - 1.0;   // band ends fixed (end walls now 1.3 mm)
band_y1   = disc_c + tcst_band_l/2 + 1.0;
band_phi0 = phiB - 18;
band_phi1 = phiA + 18;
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

// ---------- W420 ball caster  [measured 2026-11-14]
cst_flange_l = 50.53;  // along y, the screw-hole line   [measured]
cst_flange_w = 24.52;  // along x   [measured]
cst_flange_t = 2.95;   // [measured]
cst_hole_sp  = 39.9;   // hole centres   [measured: 42.82 outer edges - 2.92 hole]
cst_hole_d   = 2.92;   // [measured]; drill to 3.2 or let the M3 cut its way
cst_cage_d   = 23.72;  // 4 pillars round the ball   [measured]
cst_h        = 19.43;  // flange top (mounting face) to ball bottom   [measured]
cst_ball_d   = 12.68;  // [measured]
cst_x        = 41;     // caster centre, front (+x) and rear (-x); keeps the front screw heads clear of the display
// The flange sits on two raised blocks (one under each screw), screwed from the top (M3x8
// self-tapping into the block). Each block hangs off the plate on one thin beam (the flexure);
// the open middle lets the cage drop through the plate.
cst_preload  = 0.0;    // ball bottom this far below the floor with the flexure relaxed (0 = just touching)
pad_top      = cst_h - cst_flange_t - cst_preload;   // 16.48: block top = flange underside
blk_hx       = 12;     // block half-length in x (flange is 24.52)
blk_y0       = 12.6;   // block inner edge (cage radius 11.86)
blk_y1       = 27;     // block outer edge (flange ends at 25.27)
flex_L       = 22;     // beam length: longer / thinner = softer
flex_t       = 1.0;    // beam thickness (vertical) - about 1.9 N/mm per caster
flex_w       = 5;
slot_gap     = 1.2;    // cut around blocks and beams

// ---------- shelves
shelf_t       = 3;
front_shelf_z = 24;  // underside
batt_shelf_z  = 22;  // underside

// ---------- 2S 18650 holder  [measure]
bh_l  = 77;  bh_w = 41;  bh_h = 20;
bh_cx = -34;

// ---------- power board (DRV8833 + buck), cut to pb_l so its far end leaves a cable pass
pb_l = 45;  pb_y0 = -27.5;   // clear of the right sensor bracket
fit_extra = 0.6;   // extra slack in the board and charger sill grooves (boards vary)
// Pico shelf behind the display
ps_x0 = 23.0;  ps_x1 = 44.6;  ps_y0 = -36;  ps_y1 = 35;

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
sw_x  = 33.5;  sw_z = 27;      // left side wall, between the wheel and the display

// ---------- charger board: stands vertically against the right wall, USB-C out the back
chg_x0 = -56;  chg_y0 = -53.8; // PCB rear end and outer face (clear of the shell's rounded corner)
chg_z0 = plate_top + 1;   // board edge rests on the sill base
// ---------- Pico perfboard on the front shelf: Pico at the -y end so its USB meets the right wall
pico_cx = 33.55;  pico_cy = 2.5;  /* 28 Nov (v3 mounts): was -3.5; back-right peg now in front of the DRV body, clear of the C1 wire joints */   // Pico centre, on its shelf behind the display; USB end towards -y
pico_standoff = 7.5;  // Pico underside above the shelf top (was 2.5): clears the 470 uF + the header stubs under the Pico
// 470 uF on the power board's front (as built, 27 Nov): 6.3 mm can lying flat, pointing forward,
// right over the inner-right shelf post (25.2, -9), its underside ~1 mm above the post top
cap_d = 6.3;  cap_cy = -9.7;  cap_z0 = 25;  cap_x1 = 29.6;   // [measured 27 Nov] cap_x1 = its front end

// ---------- layer stack
// chassis -> wheel tubs -> MID DECK (roof over phase 1, carries all of phase 2) -> one-piece OUTER SHELL
shell_t   = 2;      // outer shell wall
shell_gap = 0.2;    // outer shell inner face to anything inside
in_face   = foot / 2 - shell_t;          // 57: outer shell inner face
deck_z    = 54.4;   // mid deck underside (v4: was 46; 10 Dec: 52 -> 54.4, owner wants 8.4 mm spacers for more room underneath)
deck_t    = 3;
deck_top  = deck_z + deck_t;             // 57.4
tub_gap   = 2;      // tyre to wheel tub
tub_t     = 1.6;
top_z     = 128;    // outer shell top surface (28 Dec: was 124; the display sits 3 mm higher on the towers, its green plug reaches z ~122)
deck_well_z = 124;  // FIXED: what the printed mid deck was cut to (its well rim ends at z 121.8); the shell's collar closes the gap above it
top_r     = 8;      // rounding of the outer shell's top edges ...
top_ch    = 2;      // ... only down to 45 deg, then a 2 mm 45-deg chamfer: printed upside down, a full round starts almost flat in the air and comes out rough
old_top_r = 8;      // FIXED: the rounding the printed mid deck was cut to
// outer-shell screw points (M1.7 x 6 micro screws, horizontal through the wall)
// [wall, position along the wall]  wall: "F" front +x, "B" back -x, "L" left +y, "R" right -y
os_tabs   = [["B", 31], ["B", -31], ["F", 31], ["F", -31], ["L", -45], ["R", 38]];   // on the chassis
os_bosses = [["L", 40], ["R", 40], ["B", 0], ["B", -15], ["L", -12], ["R", -12]];   // on the mid deck
m17_pilot = 1.4;    // M1.7 self-tapping pilot
// GY-VL53L0XV2 ears (owner's calipers 17 Dec): 2 holes 2.91 mm, 19.7 mm centre-centre along the 25 mm side,
// centred across; board 1.16 mm thick. Screwed on with M1.7x5 through a top-hat washer into a boss on the pad.
tof_ear_d   = 2.91;
tof_ear_cc  = 19.7;
tof_board_t = 1.16;
tof_boss    = [4.6, 4.0];     // (future reprint only) boss under each ear: diameter, pad thickness there
tofw        = [5.0, 2.0, 2.7, 0.9, 1.8];   // top-hat washer: flange d, flange t, sleeve d (in the 2.91 ear), sleeve length (< board), bore
                                           // flange 2.0: M1.7x5 = 2.0 + 1.16 board + ~1.8 into the 2 mm pad (no poke-through)
m17_clear = 2.0;
// mid-deck legs (6x6 columns): three on the chassis, one on the front shelf
deck_legs = [[-52, 50], [-53, -45], [53, 50.5], [53, -50.5]];
deck_leg_top = 46;   // as printed on the chassis (v3 deck height); v4 deck spacers make up the rest

// ---------- phase 2 parts  [nominal]
disp_w   = 86;  disp_t = 12;  disp_win = 74;   // 4" 480x480 board, window over the active area
disp_z0  = plate_top + 8;      // display bottom edge: just above the front caster's screw heads
well_d   = 84;  well_wall = 2;                 // bottle well (sealed; its floor is the mid deck)
spk_d    = 26;  spk_t = 6;  spk_y = -15;  spk_z = 80;  // v4: 26 mm speaker on the back wall, right of centre
amp_l    = 18;  amp_xy = [-30, 47];   // v4: on the deck, back-left, under the switch
use_button = false;   // 13 Dec (owner): no physical button in v1 (touchscreen + app only): no shell hole, no deck tower, no cap
btn_xy   = [-38, -46];                            // button on the top, rear-right (v4; 12 Dec: x -46 -> -38, the tower sat over the rear-right deck-leg screw)
tcrt_l   = 32;  tcrt_w = 14;  tcrt_h = 8;       // bottle sensor under the well floor
bottle_d = 65;  bottle_h = 210;

// =====================================================================
//  v4 HEAD (8 Dec 2026): Waveshare ESP32-S3-Touch-LCD-4 in a forward nose
//  The as-built Pico sits where the v3 display was, so the shell runs nose_ext past the
//  plate's front edge and carries the display, its clamp frame and the 3 ToF sensors.
// =====================================================================
nose_ext  = 20.8;                  // 29 Dec: was 18 (28 Dec), 14. Shell front face at x 79.8, its inside 1.3 mm in front of the glass (ab_glass_x); room for the springs that press on it
shell_x1  = foot / 2 + nose_ext;   // 79.8: shell front outer face
skirt_z   = plate_z;               // where no plate is under it, the shell wall comes down to the belly line

// display, from Waveshare's outline drawing (glass 84.2 sq, PCB 74.5 x 76.5); numbers below are for the board UPRIGHT
dsp_flip   = true;       // terminal at the top; that IS the panel's own upright (22 Dec: no UI rotation), only the print on its back is upside down: terminal block at the top, clear of the Pico; USB-C on the robot's right
dsp_g      = 84.2;       // touch glass, square
dsp_lcd    = [81.6, 82.4];  // LCD module back (y, z), centred on the glass
dsp_t      = 5;          // [nominal, NOT needed] glass front -> LCD back; the clamp frame takes 3.6..7
dsp_pcb    = [74.5, 76.5];  // PCB (y, z)
dsp_pcb_dz = [4.5, 3.2]; // PCB margins inside the glass: bottom, top
dsp_act    = [71.86, 70.18];
dsp_act_dz = [6.3, 7.7]; // active area margins: bottom, top
dsp_z0     = 31;         // glass bottom edge
dsp_rec    = 0.8;        // glass sits in a pocket this deep in the front wall's inner face
dsp_x1     = 71.8;       // FIXED: glass front in the old in-shell design; the printed holder halves are drawn from it (real glass: ab_glass_x)
term_dz    = [-2, 23.9];   // 22 Dec, from the owner's photos: the plug reaches ~2 mm PAST the glass edge (was [14.6, 23.9]).  // green terminal block (bottom-wiring plug), above the glass bottom
term_w     = 41;  term_h = 11;   // plug length; height off the PCB's back
usbc_dz    = 31;         // USB-C centre above the glass bottom, on the +y (robot-left) edge

// clamp frame (separate PETG print): presses the LCD back's border, 4 x M3x10 into bosses on the front wall
cf_t       = 2.5;        // frame thickness
cf_s       = 3.5;        // ears sit this far behind the frame's front face
cf_ear     = 7;
cf_rib     = [-22, 32];  cf_rib_h = 5;   // (2 still pushed it, owner 22 Dec) touch ribbon along the glass' bottom edge: y from..to (owner's photos), height kept free
cf_boss_d  = 6.5;
cf_boss_x0 = 65.3;             // FIXED (printed holder halves). boss back ends; with dsp_t 3.6..7 the ears never touch them
cf_pts     = [[17, dsp_z0 - 5], [-17, dsp_z0 - 5], [51, dsp_z0 + 80], [-51, dsp_z0 + 80]];   // [y, z] of the 4 screws

// ToF sensors (VL53L0X boards, taped / hot-glued onto angled pads in the chin, chip over a window)
tof_cliff_c   = [66.5, 34, 24];   // chip centre [x, |y|, z]; looks 35 deg below horizontal, forward
tof_cliff_ang = 35;
tof_front_c   = [69, 0, 21];      // looks 13 deg up (lower edge of its cone stays level)
tof_front_ang = 13;
tof_pad       = [26, 16];         // pad face (along y, along the tilted direction)

// round rocker switch, snaps into the shell's left wall near the back
// AS BUILT 22 Dec (owner): glued to the back-left deck leg, BELOW the deck, sticking ~14 mm out past the leg = ~8 mm past
// the shell. The shell gets a slot open at the bottom, so it slides down around the switch (no snap-in any more).
sw2_x     = -foot / 2 + 17.35;  sw2_z = 35.9;   // measured: from the chassis' back edge / from the table
sw2_rim   = 23;                                 // widest, over the 2 rim points (22.97)
sw2_slot  = sw2_rim + 2;                        // slot width
sw2_out   = 14;                                 // face past the leg's outer side
sw2_hole  = 20.2;    // panel hole; check with print_switch_test (holes 19.6 / 20.0 / 20.4 / 20.8)
sw2_panel = 1.6;     // wall thinned to this around the hole so the clips lock
sw2_body_d = 20;  sw2_body_l = 22;   // body + terminals behind the panel [nominal]

// world-frame display features (after the flip)
dsp_pcb_w  = dsp_flip ? [dsp_pcb_dz[1], dsp_pcb_dz[0]] : dsp_pcb_dz;    // PCB margins bottom, top
dsp_act_w  = dsp_flip ? [dsp_act_dz[1], dsp_act_dz[0]] : dsp_act_dz;
term_z_w   = dsp_flip ? [dsp_g - term_dz[1], dsp_g - term_dz[0]] : term_dz;
usbc_side  = dsp_flip ? -1 : 1;                                         // +1 = robot's left
usbc_z_w   = dsp_flip ? dsp_g - usbc_dz : usbc_dz;
edge_z_w   = dsp_flip ? [dsp_g - 74, dsp_g - 24] : [24, 74];            // USB-C / TF / buttons stretch of that edge

// =====================================================================
//  v4.1 (10 Dec): ToF sensors held by the CHASSIS (shell just has windows), Pico end bracket
// =====================================================================
// corner (edge) sensors: on 2 holders that replace the FRONT deck spacers (clamped by the deck screws)
tofc_c    = [63.5, 43.5, 27];   // chip centre, left side (right mirrors)
tofc_roll = 36;   // board rises outward: the beam goes down + outward
tofc_fwd  = 15;   // and leans this far forward: spot ~4 mm outside her side, level with the nose, ~35 mm away
// front sensor: on a clip that pushes onto the plate's front edge
toff_c    = [65.5, 0, 22.5];    // chip centre; looks 13 deg up (v4.2: above the chin seam, room for its mask)
toff_up   = 13;
tof_win_m = 3;    // extra window margin all round (shell vs chassis tolerance)
// Pico end bracket: on the free front-left post, 2 x M1.7 into the Pico's USB-end holes
pb_post   = [41.5, 32];   // = fs_posts[3] (front-left shelf post, free)
pico_holes_usb = [[41.5, 14], [52.9, 14]];   // as-built Pico (USB end), from the post it's screwed to
cheek     = [57, 40.5, 28, 5];   // v4.1 corner cut-outs ("cheeks") at the nose's bottom corners for the edge sensors' beams: x from, |y| from, up to z, edge radius
// v4.2 (10 Dec): closed lower front - chin cover, black liners + masks so the sensors don't show
seam_z    = skirt_z + 4;    // 14: the shell's front wall stops here between the alcoves; the chin cover goes below
chin_r    = 4;              // chin cover's front-bottom edge radius
chin_t    = 1.6;
chin_scr  = 25;             // |y| of the 2 M3x10 that hold the chin cover (from below)
mask      = [22, 12, 0.8, 1.2, [8, 8]];   // opening: chip 4.4 x 2.4 + its 25 deg cone at 2 mm, either way round   // ToF mask: outer (Y, X), face thickness, rim height, chip opening (Y, X)
// =====================================================================
//  AS BUILT (owner, 28 Dec): display stuck on the FRONT of the two holder halves with the factory tape on its back (no
//  print_display_frame); the halves' clamps are level with the tops of the chassis' two towers.
//  Display depths from Waveshare's own 3D model (Esp32-s3-touch-lcd-4_asm.stp): the glass is 0.7 thick and carries the tape on its
//  border; the LCD body (75.4 x 76.9) hangs behind it INSIDE the holder's 79.2 opening; PCB back 8.0 behind the glass front.
// =====================================================================
ab_tower_z = disp_z0 + disp_w;              // 107: tower tops (same in the printed STL)
ab_dz      = ab_tower_z - 104;              // 3: the halves sit this much higher than drawn (their clamps end at z 104 in display_holder.scad)
ab_glass_t = 0.7;  ab_tape = 0.3;           // glass [Waveshare], tape [estimate]
ab_glass_x = well_d / 2 + 34.5;             // 76.5: glass front [owner's calipers 29 Dec: 34.5 from the bottle well's inside edge, at the top]. Was 74.0 = holder lip + tape + glass, too small
ab_front   = 12;                            // the front wall ends here (z), 2 mm above the rest: a 15 deg ramp reaches z 10.2 under the longer nose before the front caster is on it
// the shell presses LIGHTLY on the glass (owner, 29 Dec), only on its black border and only where the holder or the LCD is behind it:
sp_t       = 0.84;                          // spring thickness (2 lines)
sp_side    = 0.4;                           // how far the relaxed springs reach past the glass front: side strips (~8 N a side) ...
sp_top     = 0.2;                           // ... top tabs
sp_bot     = 0.2;                           // ... pads in the bottom corners
ab_lift    = 1.4;                           // glass above centre in the holder: the touch ribbon needs > 0.7, the LCD's top edge < 2.2
ab_glass_z = dsp_z0 + ab_dz + ab_lift;      // 35.4: glass bottom edge, +/-0.8
ab_lcd     = [75.4, 2.6, 79.5];             // LCD body: width; bottom and top edge above the glass bottom
ab_pcb_d   = 8.0;                           // PCB back behind the glass front
win_y      = dsp_act[0] / 2 + 1.6;          // window half width: picture + play of the hand-placed display (it can sit +/-1.9 sideways)
win_z      = [ab_glass_z + dsp_act_w[0] - 1.2, ab_glass_z + dsp_g - dsp_act_w[1] + 1.2];   // window bottom, top
