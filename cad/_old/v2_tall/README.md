# fifi CAD — chassis, mid deck and outer shell (OpenSCAD)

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
| `renders/` | Preview images: `final_*` (finished robot), `see_through_*`, `section_iso`, `exploded`, `inner_layer`, `phase2_no_shell_*`, plus the phase 1 views |

## Layer stack

1. **Chassis**: everything from phase 1, on the 118 × 118 mm plate.
2. **Wheel tubs** (2): close off each wheel opening from the inside. Each rests on the plate and hangs from the mid deck by one screw.
3. **Mid deck**: a roof over the phase 1 bay (z = 46–49 mm) that carries all of phase 2: the sealed bottle well, the display brackets, the speaker cup, the button tower, the amp pegs and the bottle-sensor pocket. It stands on four legs (three on the chassis, one on the front shelf).
4. **Outer shell**: one piece from the plate edge to the top (145 mm). It slides down over everything and is held by 12 × M1.7×6 screws through its walls: 6 into tabs on the chassis, 6 into bosses on the mid deck. The only openings are the wheel arches, the display window, the top of the well, the button, the switch slot, the two USB ports and the speaker grille.

The outer shell is the only set of walls. A second inner wall would push the footprint over 12 cm.

## What to print

All PETG unless noted. No supports needed in the orientation given, except one spot on the outer shell.

| Part | Qty | Notes |
|---|---|---|
| `print_encoder_test` | 1 | **Print this first** (with one wheel and the left bracket) to check the motor fit, sensor pockets and disc clearance before the full chassis |
| `print_wheel` | 2 | **Black**, disc side down. Light colours let the sensors' infrared through |
| `print_sensor_bracket` (left) + `print_sensor_bracket_R` | 1 + 1 | Outer face down. Dark filament is best |
| `print_strap` | 2 | Motor straps |
| `print_chassis` | 1 | Plate down. About 118 × 118 mm |
| `print_front_shelf` | 1 | Holds the Pico perfboard on four pegs |
| `print_battery_shelf` | 1 | Holds the 2S holder |
| `print_wheel_tub` + `print_wheel_tub_R` | 1 + 1 | Liner face down |
| `print_mid_deck` | 1 | Deck side down, about 97 mm tall. Natural (translucent) PETG lets the bottle sensor see through the 0.6 mm skin under the well; otherwise use a microswitch there |
| `print_outer_shell` | 1 | Top on the bed, about 132 mm tall. **Add supports only under the display window's lower edge** (a 74 mm bridge) |
| `print_button_cap` | 1 | Flange down |

About 300 g of filament for the whole robot (mid deck about 105 g, outer shell about 100 g).

## Screws

| Where | Screws | Nuts |
|---|---|---|
| Motor straps → chassis | 4 × M3×20 | 4, in pockets under the plate |
| Casters → sprung pads | 4 × M3×10 | 4, under the pads |
| Sensor brackets → plate | 4 × M3×8 | 4, in pockets under the plate |
| Shelves → posts | 8 × M3×8 | none (self-tapping into the posts) |
| IMU → post | 1 × M3×8 | none (self-tapping) |
| Wheel tubs → mid deck | 2 × M3×8, countersunk, from the top of the deck | none (self-tapping) |
| Mid deck → legs | 4 × M3×8, countersunk, from the top of the deck (all outside the well) | none (self-tapping) |
| Outer shell → chassis tabs and deck bosses | 12 × **M1.7×6** Phillips, horizontal through the walls | none (1.4 mm pilot holes) |

## Layout (where everything goes)

| Zone | Parts |
|---|---|
| Centre, on the axle | Both N20s back to back in saddles + straps; the IMU on a post between the motor ends |
| Around each wheel | Encoder disc (part of the wheel) and a bracket holding 2 TCST2103s at the top-front of the disc, about 64° apart, which gives quadrature |
| Front bay | The vertical power perfboard (DRV8833 + buck); the front shelf above the front caster with the Pico perfboard, Pico at the right-hand end so its micro-USB meets the right wall |
| Rear bay | Battery shelf over the rear caster with the 2S holder; the BMS under the shelf; the charger standing in a sill along the right wall, USB-C out the back |
| Left side, near the front | The rocker switch, in a panel on the side wall |
| Front and rear, under the plate | W420 casters in sprung pads |
| Mid deck, centre | Bottle well, Ø84 inside, from the deck to the top. TCRT5000 bottle sensor in a pocket under its floor |
| Mid deck, front | 4" display standing in two side brackets, glass right behind the outer shell's front window; its cable goes down through a hole under the display |
| Mid deck, rear corners | Speaker on the back wall (left) behind a grille; amp on four pegs (right); button tower (right) under the button cap in the top |
| Under the plate (phase 2) | 4 cliff sensors at the corners; magnetic pogo pair for the dock at the back |

Key numbers (nominal): footprint 118 × 118 mm, height 145 mm, display window 74 × 74 mm, well Ø84 mm and 96 mm deep, wheel Ø42 mm, track 107 mm, casters 86 mm apart, belly clearance 10 mm.

## Assembly order

1. Glue two TCST2103s into each sensor bracket: push them in **from the axle side** until they stop at the outer lip, leads out through the window. Note which one is A (top) and B (front).
2. Bolt the brackets to the plate **before** fitting the power perfboard: the board covers the screw heads.
3. Fit the motors in the saddles, then the straps (M3×20 from the top, nuts underneath).
4. Push the wheels onto the shafts. The disc must spin freely in both sensor slots; if it rubs, see Tuning.
5. Casters: drop each one into its pad from above, flange on top, M3×10 with nuts underneath.
6. IMU, BMS, power board, charger (slides into its sill), shelves, Pico, switch, then the wiring.
7. Phase 2: fit the display, speaker, amp, button and bottle sensor to the mid deck and wire them. Set the mid deck on its legs (fit the wheel tubs under it first), then 4 + 2 × M3×8 from the top.
8. Outer shell last: lower it straight down (the switch panel slides into its slot), then the 12 × M1.7×6 screws.

## Checks done on this version

- **No collisions** between any printed or bought parts across both phases (100 pairs, `run_checks.sh`). The only contacts are faces that are meant to touch, plus the perfboard and amp pegs and the motor shaft in the hub's D bore.
- **Clearances:** at least 0.7 mm between the mid deck and the tallest phase 1 parts; 0.35 mm between each sensor bracket and its wheel tub; 0.5 mm between the tub and the tyre's side; 2 mm around the tyre; 0.2 mm between the outer shell and everything inside. The mid deck is trimmed to the shell's inside shape, so nothing can poke into the shell's rounded top.
- **Encoder:** the disc (Ø33.2) sits 0.7 mm clear of the bottom of each sensor slot and about 1 mm clear of each slot side. 24 slots × 2 sensors in quadrature = 96 counts per wheel turn, about 1.4 mm of travel per count.
- **Centre of mass (estimated):** in phase 1, about 8 mm behind the axle (the battery is at the back and there's no display yet). The finished robot weighs about 630 g, with its centre of mass on the axle at 53 mm high. With a full 500 ml bottle it's about 1.18 kg, still on the axle, at about 100 mm high. It tips at about 23° forwards or backwards, so the 15° ramp leaves margin.
- **Caster springs:** each pad is held by two 1 mm beams, about 1.5 N/mm (estimate). It's set to just touch the floor (`cst_preload = 0`), so the drive wheels keep the robot's weight, and a caster can be pushed up a few mm at the bottom of the ramp.

## Measure before printing (edit `fifi_params.scad`)

Most important first:

1. **TCST2103:** `tcst_l`, `tcst_w`, `tcst_h`, `tcst_gap`, `tcst_gap_depth`, and `tcst_axis` (open face to the middle of the small window on the inside of the slot). These set the encoder radius.
2. **W420 caster:** `cst_h` (top of the flange to the bottom of the ball), `cst_flange_l/w/t`, `cst_hole_sp`, `cst_body_d`.
3. **N20 motor:** `n20_w`, `n20_h`, `n20_gear_l`, `n20_can_l`, `shaft_d`, `shaft_flat`, `shaft_l`.
4. **O-rings,** once bought: `oring_cs`. The grooves are sized for a 3 mm ring with about a 34 mm inner diameter.
5. **2S holder:** `bh_l`, `bh_w`, `bh_h`.
6. **Boards and switch:** `perf_*`, `imu_*`, `drv_*`, `buck_*`, `chg_*`, `bms_*`, `sw_*` (the KCD-1 cutout and body depth with the wires soldered).
7. **Phase 2, once bought:** `disp_w`, `disp_t` (with the connectors on the back), `spk_d`, `spk_t`, `tcrt_*`, the amp size and its hole spacing.

After changing numbers, run the collision check again (about 15 minutes):

```bash
./run_checks.sh
```

It prints only the pairs that touch or overlap. Faces resting on each other, the perfboard pegs and the motor shaft are expected; open the reported `/tmp/fifi_check_N.stl` to see anything else.

## Tuning

| Symptom | Change |
|---|---|
| Wheel too loose or too tight on the shaft | `bore_tol` (0.15 default) |
| Disc rubs a sensor | Check `tcst_gap` / `tcst_gap_depth`; increase the 0.7 mm in `disc_r = gap_floor - 0.7` |
| Missed counts | Darker filament for the wheel; check `tcst_axis` sits inside the slot band (`slot_r0`–`slot_r1`) |
| Drive wheels spin at the bottom of the ramp | Softer casters: `flex_t` 0.8, or `flex_L` longer |
| Robot rocks a lot when starting or stopping | Stiffer casters: `flex_t` 1.2 |
| O-rings loose or too tight | `oring_squash`, `groove_d` |
| Outer shell too tight | `shell_gap` (0.2 default) |
| Display doesn't fit its brackets | `disp_w`, `disp_t` (measure the real board), then the window follows |
| A USB plug doesn't reach | Move the board (`chg_x0`, `pico_cy`); the shell ports follow automatically |
