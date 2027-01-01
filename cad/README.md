# fifi CAD — latest version: v4 deck + case (OpenSCAD)

**Shell = only a cover (29 Dec 2026, latest; `renders/shell_cover.png` = 28 Dec, before the longer nose; inside: `renders/shell_springs.png`).** Fits her as built: display stuck on the FRONT of the two holder halves, no frame, clamps level with the tower tops.
- **Where the display is** (`ab_*` in `fifi_params.scad`): glass front x 76.5 (17.5 mm ahead of the plate): owner's calipers, 29 Dec, 34.5 mm from the bottle well's inside edge, taken at the TOP (the CAD sum gave 74.0, wrong). The top is stuck to the holder; the bottom is NOT quite (owner), it sticks out a little: the shell pushes it back in line with the top. Bottom edge z 35.4 +/-0.8, from the holder (3 mm higher than drawn). Waveshare's 3D model: glass 0.7 thick with the tape on its border, the LCD body sits inside the holder's opening.
- **Shell:** nose 6.8 mm longer than the first design (front face x 79.8, footprint 139 x 118, turn radius ~96), 4 mm taller (top z 128), front wall 1.3 mm in front of the glass and ending at z 12 (15 deg ramp), no screen pocket, no frame posts. A collar under the lid closes the gap to the deck's well. Screws, switch slot, USB-C, speaker holes unchanged. Front sensor opening 15.6 x 14.6.
- **It presses lightly on the glass (owner, 29 Dec; `glass_springs`, `sp_*`):** a thin springy strip down each side, 2 tabs at the top, 2 SOLID pads (7 mm wide) in the bottom corners that hold the loose bottom straight, only on the black border. Relaxed they reach 0.4 / 0.2 / 0.2 mm past the glass front; estimate 35-40 N in all. Fit checks use `springs=false`.
- **No chin cover any more** (`_old/`): its screw posts would hit the glass when the shell slides on; the front wall now goes down to z 12 itself. 30 Dec: `print_front_bumper` closes the nose from below instead, bolted to the base.
- **Print:** owner's choice 29 Dec: 0.16 mm layers, `print_outer_shell_smooth_0.16mm_A1.3mf` (10 h), first `print_shell_test_smooth_0.16mm_A1.3mf` (26 min). Smoothest: the same names without `_0.16mm` = 0.12 mm layers (13 h). All from `make_shell_3mf.py`: solid 5-line walls, outer wall 40 mm/s everywhere, seam on her back, 210 C, supports ONLY under the screen's bottom edge (a support marker; the automatic ones skip it). Until 29 Dec the Bambu Studio WINDOW silently put all these settings back to standard on opening (the file didn't list them as changed); fixed, checked in the app: both presets must show a `*`.
- `dsp_x1`, `cf_boss_x0`, `deck_well_z`, `old_top_r` are FIXED: the printed holder and deck are drawn from them (re-exports identical to the printed STLs). `render_v4*.scad` / `concept_chin.scad` still show the old shell design.


**v4 deck + case (8 Dec 2026, latest):** phase 2's mid deck and outer shell redone for the real display (Waveshare ESP32-S3-Touch-LCD-4, touch) and the as-built phase 1. **Chassis unchanged, no reprint.**
- **Nose:** the shell runs 10 mm past the plate's front edge (footprint 128 × 118, height 124). The as-built Pico sits where the v3 display was.
- **Display** (from Waveshare's drawing: glass 84.2 sq, PCB 74.5 × 76.5, terminal block low, USB-C on the robot's left): glass in a 0.8 mm pocket behind a chamfered bezel; `print_display_frame` presses the LCD back's border and screws to 4 bosses on the front wall with 4 × M3×10. The ears float clear of the bosses, so **any module thickness from ~3.6 to 7 mm clamps without measuring** (`dsp_t` is only for the renders). Use the **bottom-wiring** terminal plug (wires leave downwards, towards the Pico).
- **Chin** under the screen: 3 VL53L0X pads with windows: 2 cliff sensors (y ±34, looking forward-down 35°, ~42 mm to the desk, ~26 mm ahead of the nose) and 1 front sensor (centre, tilted up 13° so it doesn't see the desk). Tape or hot-glue each board onto its pad with the chip over the window (any board size up to 26 × 16).
- **Switch:** round rocker in the left wall near the back (x -40, z 74). The wall is thinned to 1.6 mm round the hole so the clips lock; `print_switch_test` picks the hole size (19.6 / 20.0 / 20.4 / 20.8).
- **Mid deck:** 8.4 mm higher (z 54.4; 10 Dec: raised from z 52 for more room underneath), on 8.4 mm spacers over the printed legs (rear: `print_deck_spacers`; front: the ToF holders' caps), with **4 × M3×18 countersunk**, no glue. Well ~66.6 mm deep. Front cut for the display's back and plug. Speaker 26 mm on the back wall right of centre, amp under the switch (back left), button in the back-right corner. Well ~69 mm deep.
- **v4.1 (10 Dec): the ToF sensors sit on the chassis, the shell just has windows** (it pops on/off without disturbing them; windows have 3 mm extra room all round):
  - `print_tof_holders` (left + right): each cap REPLACES the spacer on a front deck leg, clamped by an M3×18 countersunk (deck -> cap -> 6.6 mm into the leg), no glue; an arm reaches into the nose corner, the pad holds a GY-VL53L0XV2 (back of the board taped/hot-glued to the pad's underside, chip facing away) looking down, outward and a bit forward: spot ~4 mm outside her side, level with the nose, ~35 mm away (edge-route plan, 8 Dec).
  - `print_tof_front_clip`: pushes onto the plate's front edge under the screen; board on its pad, chip forward, tilted 13 deg up.
  - `print_pico_end_bracket`: M3x10 into the free front-left shelf post; its pad sits under the Pico's USB end, 2 x M1.7x6 through the Pico's holes there (the Pico was held by one screw). Holes from the as-built model: if one is off, poke a new 1.4 mm pilot in the solid pad.
  - Deck spacers: only the 2 REAR legs need one now (`print_deck_spacers`, 8.4 mm, clearance hole, M3×18 into the leg). `print_deck_spacers_tapped` is only a fallback (glued on, M3×10 into the spacer).
- **v4.2 (10 Dec): closed lower front.** Sides unchanged. Between the two corner alcoves the shell's front wall stops at z 14 and a separate **`print_chin_cover`** (black) closes the nose from below, front-bottom edge rounded r 4 - it goes on LAST, from underneath, 2 x M3x10 up into the shell (take it off first to lift the shell). Corner alcoves stay open (the edge sensors look out there; with the black chassis you only see black parts through them). **`print_tof_masks`** (3, black): taped on each board's chip side, 8 mm opening over the chip, hides the purple board. Front sensor moved up (chip z 22.5) to sit above the cover, behind a small rounded window. All 3 view cones checked clear (+1 mm). Colour renders with the planned faces: `renders/v42_colour_faces.png`, `v42_hero.png` (`render_v42.scad` + `render_tools/`).
- Not used any more: the chassis' tall display brackets (left as they are; the nose clears them), the front shell tabs, the Pico mounts and the right-wall Pico USB opening. The old switch panel on the left front keeps its slot (a micro-USB panel extension can go in it later).
- Old v3 deck/shell/tub STLs in `_old/`, old renders in `renders/_old/`.

**v3:** the display sits in the lower bay, so the body is 114 mm tall (v2 was 145 mm). The previous version is kept in `_old/v2_tall/`.

**Measured update (14 Nov):** the motor, caster and TCST2103 sizes are now your real measurements. What that changed:
- **Casters:** the real W420 is taller (19.4 mm) with a 50.5 mm flange. Each caster now sits on two raised blocks, one under each screw, screwed from the top. Each block hangs off the plate on its own spring beam. The casters moved 2 mm inwards (centres at ±41) so the front screw heads stay clear of the display.
- **Sensor pockets:** each sensor lies with its length **along the shaft**: one block on the motor side of the disc, one on the tread side, with the disc running through the gap between them. Pockets are 15.5 mm long (uneven ear cuts fit) and 1.5 mm wider than the sensor around the rim, so sensor B can slide to set the A/B timing before you glue it (Assembly step 3).

**Encoder fix (14 Nov, after the first test print):** the first version had the sensors turned 90° the wrong way (gap along the length instead of across it). Fixing it needed more room along the shaft, so:
- The disc now sits 11.5 mm from the tread instead of 7. The tread stays at the edge and **both motors moved 4.5 mm towards the middle**; the saddles, straps and brackets moved with them.
- **Two-piece wheel:** `print_wheel` (hub and tread, printed tread face down, no supports) plus `print_encoder_disc` (printed flat). The disc pushes onto a hex peg on the hub; a drop of superglue keeps it there.
- Sensors A and B are now 49° apart (A at 75°, B at 26°), which keeps B clear of the motor saddle.
- The sensor brackets bolt down through a flange on the motor side. The two Pico-shelf posts nearest the wheels moved to y = ±9 to make room, and one zip-tie pair moved.
- **Pico shelf posts** and the **outer-shell tabs** (front and back, now at ±31) moved clear of the new caster cut-outs. The tabs are 5 mm wide instead of 7.
- **Battery shelf:** open sides, so any 2S holder fits (zip ties hold it). Two shallow pockets underneath clear the rear caster's screw heads.
- **Looser fits:** the power board and charger grooves have 0.6 mm more slack.

What changed from v2:
- **Display:** stands on the chassis in two tall brackets, from 21 mm above the floor; its window is centred at 64 mm. The mid deck has a notch round it.
- **Pico:** on its own shelf behind the display, held on pegs in its 4 mounting holes. A short panel-mount USB extension brings its port to the right wall.
- **Power board:** cut to 45 mm (DRV8833 + buck, the encoder resistors and the battery divider on its top strip). The freed end is the cable pass from the back half of the bay to the front.
- **Small moves:**
    - The switch moved 9 mm back, between the left wheel and the display.
    - There are now four mid-deck legs, all on the chassis.
    - The deck's wire holes moved clear of the battery holder and the amp.
- **Zip-tie slots:** 5 pairs added to the plate.
- **Well:** about 63 mm deep. Add a snug insert sized to your bottle.

All sizes live in `fifi_params.scad`. Parts marked `[measure]` use **nominal sizes**: measure your real parts with calipers, change the numbers, and every part updates.

Frame used everywhere: **x = forward** (the display side), **y = left**, **z = up**, origin = centre of the footprint on the floor. The wheel axle is at x = 0.

## Files

| File | What it is |
|---|---|
| `fifi_params.scad` | Every dimension, in one place |
| `fifi_lib.scad` | All the part modules (printed parts + simple models of the bought parts) |
| `fifi_assembly.scad` | The whole robot, both phases. Flags at the top show or hide each layer; `outer_alpha = 0.3` makes the outer shell see-through; `cut = true` cuts it in half |
| `print_*.scad` / `print_*.stl` | One file per printed part, already in its print orientation |
| `check_fit.scad` + `run_checks.sh` | Collision check: renders the overlap of every listed pair of part groups and prints the ones that touch or overlap |
| `render_encoder_detail.scad` | Close-up of one wheel, its encoder disc and the two sensors |
| `renders/` | Preview images: `final_*` (finished robot), `see_through_*`, `section_iso`, `exploded`, `inner_layer`, `phase2_no_shell_*`, the phase 1 views (incl. `phase1_underside`), and close-ups: `caster_mount`, `sensor_pockets`, `encoder_*` |

## Layer stack

1. **Chassis**: everything from phase 1, on the 118 × 118 mm plate.
2. **Wheel tubs** (2): close off each wheel opening from the inside. Each rests on the plate and hangs from the mid deck by one screw.
3. **Mid deck**: a roof over the phase 1 bay (z = 46–49 mm) that carries the rest of phase 2: the sealed bottle well, the speaker cup, the button tower, the amp pegs and the bottle-sensor pocket. It stands on four legs on the chassis, with a notch at the front for the display.
4. **Outer shell**: one piece from the plate edge to the top (114 mm). It slides down over everything and is held by 12 × M1.7×6 screws through its walls: 6 into tabs on the chassis, 6 into bosses on the mid deck. The only openings are the wheel arches, the display window, the top of the well, the button, the switch slot, the two USB ports and the speaker grille.

The outer shell is the only set of walls. A second inner wall would push the footprint over 12 cm.

## What to print

All PETG unless noted. No supports needed in the orientation given, except one spot on the outer shell.

| Part | Qty | Notes |
|---|---|---|
| `print_encoder_test` | 1 | **Print this first** (with one wheel body, one disc and the left bracket) to check the motor fit, sensor pockets and disc clearance before the full chassis |
| `print_wheel` | 2 | **Black**, tread (outer) face down, no supports |
| `print_encoder_disc` | 2 | **Black**, flat. Light colours let the sensors' infrared through. Push onto the wheel's hex peg (any angle) with a drop of superglue |
| `print_sensor_bracket` (left) + `print_sensor_bracket_R` (or both: `print_sensor_brackets_plate`) | 1 + 1 | v2 (6 Dec): cable slot out through the motor-side end (wired sensors slide in sideways), snug 14.9 x 6.26 mm pockets. Outer face down, no supports. Dark filament |
| `print_strap` | 2 | Motor straps |
| `print_chassis` | 1 | Plate down. About 118 × 118 mm, 97 mm tall at the display brackets |
| `print_pico_mount_R` + `print_pico_mount_L` | 1 + 1 | Pico mounts v3.1 (5 Dec): one small bracket per FRONT corner post (1 x M3x10 each); 4 pegs (4 mm, 7.5 mm tall) with 1.4 mm pilot holes: **4 x M1.7x6 through the Pico mounting holes** hold it down; front strip ~2 mm over the front caster screw heads = travel stop. Flat side down, no supports |
| `print_battery_shelf` | 1 | Holds the 2S holder |
| `print_wheel_tub` + `print_wheel_tub_R` | 1 + 1 | v4 (6 mm taller). Liner face down |
| `print_mid_deck` | 1 | v4. Deck side down, about 70 mm tall. Natural (translucent) PETG lets the bottle sensor see through the 0.6 mm skin under the well; otherwise use a microswitch there |
| `print_deck_spacers` | 2 | 10 Dec: 8.4 mm. Loose on the REAR deck legs (the front legs get the ToF holders' caps); M3×18 countersunk through the deck into the legs |
| `print_outer_shell` | 1 | 29 Dec, cover only. PLA, top on the bed, 118 mm tall. Use `print_outer_shell_smooth_A1.3mf` (settings + support marker inside) |
| `print_side_caps` | 1 (both) | 30 Dec, PLA, `print_side_caps_smooth_0.16mm_A1.3mf` (29 min). A = snaps into the old switch opening (left front); B = under the power switch, up behind its rim, 1 x M1.7x6 into the tab. Both go on AFTER the shell (`side_caps.scad`) |
| `print_display_frame` | 1 | v4. PETG, the screen side on the bed; tree supports "on build plate only" under the 4 ears |
| `print_switch_test` | 1 | v4. 2-minute print: push the switch into each hole, use the one that snaps and holds (`sw2_hole`) |
| `print_tof_holders` | 1 (both) | v4.1. PETG, upside down as placed; tree supports on build plate only |
| `print_tof_front_clip` | 1 | v4.1. PETG, on its side as placed |
| `print_pico_end_bracket` | 1 | v4.1. PETG, bar on the bed; tree supports under the foot (redesign pending: owner wants it flat, photo of the post + holes needed) |
| `print_caster_arms` | 1 plate | 31 Dec: bolt-on arms for the FRONT caster (`caster_arm.scad`, `renders/caster_arm.png`), replace the chassis' own broken strips. PETG, solid, as placed, no supports: `print_caster_arms_PETG_A1.3mf` (42 min, 13 g). L + R + 6 fitting shims (1 mm: centre the blocks in the opening while drilling). From below: cut both old strips (stumps up to 5 mm are fine), caster onto the new blocks (M3x10), 4 x M1.7x6 per side, 1.4 mm pilots |
| `print_dock` | 1 | 31 Dec: fifi's dock (`dock.scad`), positioning only: lip over the desk's LEFT edge, double-sided tape underneath. PETG, upside down as placed, no supports: `print_dock_PETG_A1.3mf` (1 h 18, 49 g). Outer side 6 mm from the desk's front edge = her usual 94 mm line. Replaces the corner guide |
| `print_charge_caps` | keep 1 of 4 | 30 Dec: charging cap v3 (`charge_cap.scad`), a snug plug like the left PLA cap, pulled off by its upper flat corner. 4 sizes, 1 dot = loosest, 4 = tightest. BLACK PETG, outer face down: `print_charge_caps_PETG_A1.3mf` (17 min, 3 g). v1 (ribs) and v2 (spring hook) did not hold |
| `print_bumper_cap` | 1 | 30 Dec, redo: bumper only, BLACK PETG: `print_bumper_cap_PETG_A1.3mf` (8 mm brim, 120 mm/s outer walls). The first one fell over (no brim, 2 mm strip on the bed) |
| `print_black_parts` | 1 plate | 30 Dec: bumper + 3 sensor masks + `cap_clip.scad` (replaces the chassis' broken-off old switch panel: snap it onto side cap A on the table, stand the pair on the plate, the shell's wall slides down into the groove between them) together, BLACK PETG, fast: `print_black_parts_fast_PETG_A1.3mf` ( 0.24 mm, no supports). Instead of the 2 separate files below |
| `print_front_bumper` | 1 | 30 Dec, BLACK PLA, `print_front_bumper_smooth_0.16mm_A1.3mf`. Closes the nose from below, replaces the chin cover. BEFORE the shell: 2 x M1.7x6 from the front into the 2 unused chassis tabs behind the nose; the shell's front wall drops in behind its lip. Corner guards hide the 2 corner sensors from the front and side; the side stays open below z ~21 for their beams (2.5 mm free round the 25 deg view). Print FRONT FACE DOWN as placed, no supports (`front_bumper.scad`, `renders/front_bumper.png`) |
| `print_tof_masks` | 3 (one file) | v4.2. BLACK, face down; double-sided tape on the rim. On BEFORE the shell. `print_tof_masks_smooth_0.16mm_A1.3mf` |
| `print_button_cap` | 0 (v1) | Not used in v1 (13 Dec: no physical button, `use_button = false`). Flange down |

About 240 g of filament for the whole robot (mid deck about 70 g, outer shell about 75 g).

## Screws

Everything is sized for **M3×10** as the short screw (M3×8 also works everywhere). Optional: 1 headless **M3 set screw (M3×4 to M3×8, hex socket)** per wheel, through the hole in the bare hub between the disc and the tread, tightened onto the motor shaft's flat. Not M3×10: it would stick out into the sensors as the wheel turns (cut one down to 5–6 mm if that's all you have).

| Where | Screws | Nuts |
|---|---|---|
| Motor straps → chassis | 4 × M3×20 | 4, in pockets under the plate |
| Casters → sprung blocks | 4 × M3×10, **from the top** through the flange. Drill the flange holes out to 3.2 mm, or let the screw cut its way | none (self-tapping into the blocks) |
| Sensor brackets → plate | 4 × M3×10 (sticks out ~4 mm under the plate; fine) | 4, in pockets under the plate |
| Shelves → posts | 4 (battery shelf) + 2 (Pico mounts, front corner posts only) × M3×10 | none (self-tapping into the posts) |
| IMU → post | 1 × M3×10 | none (self-tapping) |
| Wheel tubs → mid deck | 2 × M3×10, countersunk, from the top of the deck | none (self-tapping) |
| Mid deck → legs | 4 × **M3×18 countersunk**: through the deck (3 mm) and the 8.4 mm spacer / ToF holder cap, 6.6 mm into the leg's pilot (9 mm deep). M3×20 also works (8.6 mm in) if the pilot is full depth | none (self-tapping) |
| Pico end bracket | v4.1: 1 × M3×10 into the front-left shelf post + 2 × M1.7×6 through the Pico | none (self-tapping) |
| Display → shell | v4: clamp frame, 4 × M3×10 into the bosses on the front wall (screw from behind, shell upside down on the table, before it goes on the robot) | none |
| ToF boards → holder pads | v4.1: double-sided foam tape or hot glue, chip facing away from the pad, centred | — |
| Pico → mount pegs | 4 × **M1.7×6** through the Pico's mounting holes (buy 4 more M1.7 for the shell: it needs 12) | none (1.4 mm pilot holes) |
| Outer shell → chassis tabs and deck bosses | v4: 10 × **M1.7×6** Phillips, horizontal through the walls (the 2 front chassis tabs are behind the nose now) | none (1.4 mm pilot holes) |

## Layout (where everything goes)

| Zone | Parts |
|---|---|
| Centre, on the axle | Both N20s back to back in saddles + straps; the IMU on a post between the motor ends |
| Around each wheel | Encoder disc (on the wheel's hub) and a bracket holding 2 TCST2103s over the top-front of the disc, 49° apart, which gives quadrature. Each sensor's length runs along the shaft, straddling the disc |
| Front bay | The vertical power perfboard (DRV8833 + buck, 45 mm, leaving a cable pass at its left end); the Pico shelf above the front caster, behind the display; the 4" display at the very front, standing in its brackets |
| Rear bay | Battery shelf over the rear caster with the 2S holder; the BMS under the shelf; the charger standing in a sill along the right wall, USB-C out the back |
| Left side, between the wheel and the display | The rocker switch, in a panel on the side wall |
| Front and rear, under the plate | W420 casters in sprung pads |
| Mid deck, centre | Bottle well, Ø84 inside, from the deck to the top. TCRT5000 bottle sensor in a pocket under its floor |
| Mid deck, rear corners | Speaker on the back wall (left) behind a grille; amp on four pegs (right); button tower (right) under the button cap in the top |
| Under the plate (phase 2) | 4 cliff sensors at the corners; magnetic pogo pair for the dock at the back |

Key numbers (nominal): footprint 118 × 118 mm, height 114 mm, display window 74 × 74 mm centred 64 mm up, well Ø84 mm and about 63 mm deep, wheel Ø42 mm, track 107 mm, casters 86 mm apart, belly clearance 10 mm.

## Assembly order

1. Fit the motors in the saddles, then the straps (M3×20 from the top, nuts underneath).
2. Push each encoder disc onto its wheel's hex peg (a drop of superglue), then push the wheels onto the shafts until the disc is about 1 mm from the gearbox face.
3. Sensors: push two TCST2103s into each sensor bracket **from the axle side** until they stop firmly at the outer lip, leads out through the window. The sensor's length runs **along the shaft** (the gap between its two blocks lines up with the disc). Note which one is A (top) and B (front). **Don't glue them yet.** The pockets are 15.5 mm long so uneven ear stubs fit, and 1.5 mm wider than the sensor around the rim so it can slide a little. Leave A in the middle of its pocket. If the leads catch on the lip, open the window a little with a knife: the lip only needs to stop the sensor.
4. Brackets on **after the wheels**: the disc can only enter the sensor gaps edgewise, never sideways along the shaft. Hold each bracket above its wheel with the arc parallel to the disc, line the sensor gaps up with the disc's edge, and lower it straight down until its foot sits on the plate, with the flange's two holes over the two holes beside the motor block. Then 2 × M3×10 with nuts underneath. Do this **before** fitting the power perfboard, which covers the screw heads. (Alternative: bracket on first without sensors, then straddle the disc's edge with each sensor and push it outwards into its pocket.) Turn the wheel: the disc must spin freely through both gaps; if it rubs, see Tuning.
   Once the wiring and Pico are in (step 6), turn the wheel slowly by hand and watch both signals. Slide B until A and B change a quarter-step apart: the four states should come round evenly (00 → 01 → 11 → 10), with no two changes landing together. Then put a drop of glue or hot glue on each sensor.
5. Casters: put each one in from above (the cage goes down through the plate, between its two blocks), flange flat on the blocks, then 2 × M3×10 from the top. Snug, not tight: the blocks are plastic.
6. IMU, BMS, power board, charger (slides into its sill), shelves, Pico, switch, then the wiring.
7. Phase 2: slide the display into its brackets and plug it in (it's in the lower bay now, so its cable stays short). Fit the speaker, amp, button and bottle sensor to the mid deck and wire them. Set the mid deck on its legs (fit the wheel tubs under it first), then 4 + 2 × M3×10 from the top.
8. Outer shell last: lower it straight down (the switch panel slides into its slot), then the 12 × M1.7×6 screws.

## Checks done on this version

- **No collisions** between any printed or bought parts across both phases (100 pairs, `run_checks.sh`). The only contacts are faces that are meant to touch, plus the perfboard and amp pegs and the motor shaft in the hub's D bore.
- **Clearances:** at least 0.7 mm between the mid deck and the tallest phase 1 parts; 0.35 mm between each sensor bracket and its wheel tub; 0.5 mm between the tub and the tyre's side; 2 mm around the tyre; 0.2 mm between the outer shell and everything inside. The mid deck is trimmed to the shell's inside shape, so nothing can poke into the shell's rounded top.
- **Encoder:** the disc (Ø33.7) sits 0.7 mm clear of the bottom of each sensor gap and about 1 mm clear of each block. 24 slots × 2 sensors in quadrature = 96 counts per wheel turn, about 1.4 mm of travel per count.
- **Centre of mass (estimated):** in phase 1, about 8 mm behind the axle (the battery is at the back and there's no display yet). The finished robot weighs about 580 g, with its centre of mass on the axle at 43 mm high. With a full 500 ml bottle it's about 1.13 kg, still on the axle, at about 97 mm high. It tips at about 24° forwards or backwards, so the 15° ramp leaves margin.
- **Caster springs:** each caster's two blocks hang on two 1 mm × 22 mm beams, about 1.9 N/mm per caster (estimate). It's set to just touch the floor (`cst_preload = 0`), so the drive wheels keep the robot's weight, and a caster can be pushed up a few mm at the bottom of the ramp. The casters are 82 mm apart; the tip-over angle is about 23° with a full bottle, against a 15° ramp.

## Measure before printing (edit `fifi_params.scad`)

Most important first:

1. **TCST2103:** ✅ measured 14 Nov (block 11.88 long × 6.06 × 10.17, base 2.95, 14.49 over the cut ears). The gap (3.1) and the window position are datasheet values; the slot band tolerates a window anywhere from 2.1 to 5.3 mm in from the open face.
2. **W420 caster:** ✅ measured 14 Nov (19.43 flange top to ball bottom, flange 50.53 × 24.52 × 2.95, holes Ø2.92 at 39.9 centres, ball Ø12.68, cage 23.72 across).
3. **N20 motor:** ✅ measured 14 Nov (can 12.03 × 10.02, gearbox 11.98 × 9.98 × 9.13 long, body 24.15, shaft Ø2.98 / 2.46 flat / 10.36 long, terminals about 2 mm, shaft centred).
4. **O-rings,** once bought: `oring_cs`. The grooves are sized for a 3 mm ring with about a 34 mm inner diameter.
5. **2S holder:** optional now. The shelf has open sides; only check that it isn't longer than 80 mm.
6. **Boards and switch** (optional: the grooves are loose and everything else is held with zip ties): `perf_*`, `imu_*`, `drv_*`, `buck_*`, `chg_*`, `bms_*`, `sw_*` (the KCD-1 cutout and body depth with the wires soldered).
7. **Phase 2, once bought:** `disp_w`, `disp_t` (with the connectors on the back), `spk_d`, `spk_t`, `tcrt_*`, the amp size and its hole spacing.

After changing numbers, run the collision check again (about 10 minutes):

```bash
./run_checks.sh
```

It prints only the pairs that touch or overlap. Faces resting on each other, the perfboard pegs and the motor shaft are expected; open the reported `/tmp/fifi_check_N.stl` to see anything else.

## Tuning

| Symptom | Change |
|---|---|
| Wheel too loose or too tight on the shaft | `bore_tol` (0.11; 0.15 had a bit of play, 0.08 was too tight) |
| Disc rubs a sensor | Check `tcst_gap` / `tcst_gap_depth`; increase the 0.7 mm in `disc_r = gap_floor - 0.7` |
| Sensor too loose or too tight in its pocket | `tcst_tol` (0.2 default); `tcst_slot_l` if the ear stubs are longer than 15.3 mm |
| Disc too loose or tight on the hex peg | `disc_hex_tol` (0.15 default) |
| A and B change at the same moment and can't be slid apart | Change `quad_k` or `phiA` by a few degrees and reprint the brackets only |
| Caster doesn't touch the floor, or lifts the wheels | `cst_preload`: + pushes the ball down, − lifts it (0.5 mm steps) |
| Missed counts | Darker filament for the wheel; check `tcst_axis` sits inside the slot band (`slot_r0`–`slot_r1`) |
| Drive wheels spin at the bottom of the ramp | Softer casters: `flex_t` 0.8, or `flex_L` longer |
| Robot rocks a lot when starting or stopping | Stiffer casters: `flex_t` 1.2 |
| O-rings loose or too tight | `oring_squash`, `groove_d` |
| Outer shell too tight | `shell_gap` (0.2 default) |
| Display doesn't fit its brackets | `disp_w`, `disp_t` (measure the real board), then the window follows |
| A USB plug doesn't reach | Move the board (`chg_x0`, `pico_cy`); the shell ports follow automatically |
| Display sits too low or too high | `disp_z0`; the window and the shell height follow |
