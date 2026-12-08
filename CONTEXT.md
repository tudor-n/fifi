# fifi — project context (handoff for a new chat)

_Last updated: 28 Nov 2026 (Pico bring-up: MicroPython, IMU, battery ADC, both motors OK)._ Paste or attach this file at the start of a new chat to pick up where we left off._

## 0. START HERE — state on 27 Nov 2026

**28 Nov 2026 (evening) - Pico bring-up DONE (Claude Code, `firmware/HANDOFF_bringup.md` steps 1-5):**
- Tools: `mpremote` 1.29.0 in `~/.venvs/mpremote` (linked in `~/.local/bin`); Tudor already in `dialout`. MicroPython **v1.29.0 RPI_PICO** flashed.
- **Bug found + fixed: the front GND rail R2 was never tied to power ground** (missing from `power_board_layout.png`'s connection list). Symptom: Pico read the battery as 3.7 / 4.7 V with the switch ON (Pico ran on USB only; R2 floated ~3.5 V above P-). Fix: insulated wire on the BACK from an R2 rail joint to power ground (C12 R8 buck GND / C8 R6). Checked: switch board-side pin -> R2 = 7.2 V. Diagram FIXED 28 Nov: `cad/renders/power_board_layout.png` is now the as-built version (dark; GND link, reversed IMU, 470 uF front, divider bridge front, Pico wires); the old 16 Nov one is in `renders/_old/power_board_layout_16nov_light.png`.
- `test_1_basics.py`: battery 6.92 V (meter 7.24 V at the cells -> Pico ADC reads ~4 % low, calibrate later), ULT ok, **IMU MPU-6500 at 0x68, WHO_AM_I 0x70**, accel ~1 g total, gyro ~0-1.5 deg/s.
- Motors (`firmware/test_2_motor_step.py`, one step per run, 45 % for 1.5 s, wheels off): all four steps clean, no fault, battery sag ~0.03 V.
  - **LEFT: GP6 high = FORWARD, GP7 high = backward.**
  - **RIGHT: GP9 high = FORWARD, GP8 high = backward** (right motor is mirrored, as expected).
- Skipped at Tudor's call: the formal Check B readings, the top photo of the Pico plugged in, Check C. Battery ~6.9 V (~3.6 V/cell): **charge before floor driving**.
- Floor drive: `firmware/drive_test.py` is on the Pico as **main.py**: runs on EVERY power-up on battery only (USB plugged = bench mode, no drive); 5 s still (gyro cal), fwd 3.5 s / back 3.5 s at 45 % with gyro heading hold, tilt/fault/runaway guards, log in `:drive_log.txt`. Disable: `mpremote exec "import os; os.rename('main.py','drive_test.py')"`. Open-loop runs drifted left (right wheel faster).
- Charge test (18:17-18:26): charger LED solid purple while charging; charger node held flat ~8.5 V real (8.13 Pico) from the first second; resting 7.29 -> 7.38 V real after ~8 min. Charger module warm (normal), switch area slightly warm (charger B+ joint on the switch pin carries the charge current - watch it), rest cool. Full charge still to do; check each cell <= 4.20 V, unplug if > 4.25 V. Charger open-circuit was 8.60 V on 17 Nov - verify the final rested voltage isn't > 8.4 V.
- **First full charge (28-29 Nov, 22:39-00:48):** resting 7.76 V (~60 %) -> 8.21 V (~90 %, meter). Charger node sits at ~8.35 V real the whole time; it seems to stop ~8.2 V resting, probably because ~0.13 V is lost between charger and cells (fuse, BMS, holder springs, wires: node 8.36 vs cells 8.23 under charge) - charging slows/ends early. **Cell imbalance ~85-105 mV** at the top (final rest 00:50: 4.175 / 4.07 V; was 22 mV at 3.77 V on 17 Nov); the charger's balancer never got going (high cell never reached 4.20). Later: lower the charge-path resistance (check holder springs / fuse holder / switch joint), or top up the low cell alone. Charger module cools to ~room temp at the end. **Pico ADC calibration: real = Pico x 1.048** (meter 8.21 vs Pico 7.82; earlier 7.24 vs 6.92). Switch once read OFF while "on" (22:55) - check the rocker/glue.
- **29 Nov ~01:30 - open issues (left off here):** (1) **intermittent battery contact BEFORE the switch** - board saw 4.9 / 6.2 / 8.2 V with the switch ON while things were handled; 0 V across the switch (switch OK). Suspect the **fuse holder** clips (also explains the ~0.13 V charge-path loss; the charger feeds the switch node directly, so charging hid it). Next: fuse-holder battery side vs P- (8.2 V?), then the switch side; reseat/tighten. (2) **80 % bench run aborted with I2C ETIMEDOUT** ~during the fwd leg (motor noise / supply dip on the IMU bus; 45 % runs were fine). Fix: retry I2C reads instead of aborting, maybe I2C 100 kHz, check IMU wiring/ground. The 80 % sequence (fwd/back/pivotL/pivotR) has not run on the floor yet. **main.py was disabled for the night** (`:drive_test.py`; re-arm: `mpremote exec "import os; os.rename('drive_test.py','main.py')"`).
- **29 Nov ~02:00:** I2C retry fix uploaded, main.py RE-ARMED (runs every battery power-up). 80 % floor run worked but went further than expected and hit things; Tudor had to pick it up. **Tomorrow first:** read `:drive_log.txt` (did the tilt guard stop it when lifted?), then change the test to 60 % / 2 s legs + a bump stop (IMU jolt). Keep the switch OFF when unattended.
- **5 Dec - power dropouts SOLVED:** root cause was the back-side GND link **C8 R6 -> C12 R8** (DRV/battery GND to buck GND) going intermittent (3.78 V across it, beep on/off when the board flexed) - NOT the fuse holder (that 29 Nov guess was wrong: a broken ground link gives the same readings). The buck, Pico, R2 rail and divider all hang off C12 R8, so the robot died depending on the board position. Link replaced. After the cells were out, the **BMS stayed locked out** (P+/P- 2.4 V, cells fine) until the charger was plugged in for ~3 s - normal for this BMS, remember it after every cell swap. Drives again. Still to do: 60 % / 2 s legs + bump stop in the drive test; the ~0.13 V charge-path loss may also have been this link - re-check on the next charge.
- **5 Dec - encoders wired, NOT working yet:** yellows on Pico 16/17/19/20 (LA, LB, RA, RB) - Dupont ends beep through to the sensor legs. All 4 read a constant 1 (blocked) through full wheel turns. LED side OK (2 V across the 220 ohm = ~9 mA). **Spare TCST2103 on the bench, wired the same way, works** (0 with the gap open, 1 when blocked) -> the leg reading / wiring is right; the **disc never uncovers the optical window**. CAD assumes the window 4.0 mm below the arm tops (`tcst_axis`, datasheet-ish); slots cover 2.2-5.4 mm below the arm tops (slot_r0 12.47 .. slot_r1 15.67, open face at r 10.3). Next: find the real window depth (paper-strip test with the Pico LED mirroring the sensor, or the Vishay drawing), then redesign + reprint only the 2 encoder discs. Test script: `firmware/test_3_encoders.py`.
- **5 Dec - encoder disc v2 done in CAD:** window depth confirmed 2.6-2.7 mm below the arm tops (Vishay drawing 2.6 + paper test with the spare). `tcst_axis` 4.0 -> 2.65, `slot_r0` -> tcst_r_open + 0.5 (slots r 10.8-15.67, 4.9 mm tall; spokes 1.4-2.1 mm). New `print_encoder_disc.stl` (old in `cad/_old/`), render `cad/renders/encoder_disc.png`. Only material removed vs v1 -> no new collisions. The old discs got melted onto the wheel hubs while soldering: Tudor checks whether the wheels can be salvaged or need reprinting (`print_wheel.stl` unchanged). OpenSCAD 2021.01 AppImage now in `~/Applications/openscad` (`~/.local/bin/openscad` wrapper).
- **5 Dec (later) - encoders: v2 discs fitted, sensors epoxied.** Finding: each sensor reads 'blocked' only ~25 % of a slot pitch (any light leak = 'lit' with the Pico's ~50k pull-up), so A and B are never blocked together -> classic quadrature can't decode. **Decision: edge counting, direction from the motor command** (`firmware/test_4_edge_count.py`): 'alt' count (edge only when the other sensor switched last) = 48/turn, flicker-proof; raw = 96/turn but chatters by hand. Right wheel verified: ~90-97 rpm at 45 %, counts follow the command. Later option if odometry is sloppy: 4.7k pull-ups yellow->3.3 V (shifts the threshold to ~50 %). Fixed today: L-B detector ground bridge was broken (resoldered); left motor leads shorted on the power board (heat shrink slipped; 0.3 ohm -> re-insulated, 6 ohm OK, motor turns freely). **Open: L-A stuck at 'blocked' since the short fix** (worked in the hand test before) - check E+ leg (~1.2 V = lit), D+ leg while turning, D- to R2 continuity, epoxy in the gap. Until fixed, the left wheel can count on L-B alone (48 edges/turn).
- **6 Dec - L-A fixed: original sensor was dead** (LED good on diode test at 1 mA but open under power, likely heat damage; 3.3 V across its legs). Replaced with the spare - only pressed in for now; **re-glue all with super glue before phase 2** (epoxy was poor). Motor test at 45 % (battery ~20 %): all 4 sensors switch, blocked ~25 % each, counts follow the command, coast/brake adds ~4 counts. raw per 1.5 s: L +283/-267 (~110-116 rpm), R +224/-222 (~91-92 rpm) wheels in the air. **alt is NOT a stable 48/turn under the motor** (L alt/raw 0.64, R 0.50): with 25 % blocked and 25 % offset, A and B edges almost coincide, so the A/B order jitters. Use **raw (96/turn) with a short min-interval filter** against slow-speed chatter instead - next session. Open: left wheel ~20 % faster than right in the air vs the earlier 'drifts left' on the floor - re-check under load. drive_test/main.py set to a short 60 %, 2 s fwd+back for an evening drive. Battery: switch OFF when idle (sensors + Pico ~50-60 mA).
- **6 Dec (late) - SOLVED (same night): the buck GND -> R2 rail wire had popped off again** (2nd time). Re-done; short 60 % / 2 s fwd+back drive ran fine on the floor. Make this link sturdy (solid wire hooked through, hot-glue strain relief) - it keeps failing. Original note: Pico does not start on battery alone. Switch OFF->ON with USB and charger unplugged: no LED, nothing written to `boot_log.txt` (new: main.py appends `boot vbus=.. vbat=..` on every power-up, 0.3 s LED flash = alive, 3 slow blinks = battery low). Motors DO run from the battery (bench test with USB in, same evening), so the pack/BMS/switch/DRV path is fine; the buck -> VSYS (pin 39) or its ground (C12 R8, linked to C8 R6 - the 5 Dec dropout link) is suspect, possibly disturbed while fixing the left-motor short on the board. Next: USB unplugged, switch ON, measure pin 39 to a far GND (~5 V?), buck IN+ (~7 V?), and C8 R6 <-> C12 R8 (should be 0 V). Battery ~20 %: charge before testing.
- **6 Dec (night) - encoder position test PASSED both wheels** (`firmware/test_5_encoder_moves.py`: 4 x quarter turn fwd + 1 turn back, wheels in the air): every step 24-27 counts (90-101 deg, overshoot 0-3 after brake), A/B edges equal (12/12, 48-50/48), net error after the round trip L +3 counts (11 deg), R +1 (4 deg). Counting = every A/B edge (96/turn), direction from the motor command, 1 ms debounce + **max 2 edges in a row per channel** (kills flicker when a wheel stops with a sensor at a spoke edge - the unglued spare L-A added 7 false counts before this filter). Right wheel had been jamming (needed 48-55 % to start): the **right encoder disc scraped the battery shelf** (likely the disc with the bad brim) - user sanded the disc edge; now both start at ~28-33 %. CAD TODO: more disc-to-shelf clearance on a reprint.
- **7 Dec - driving firmware written, NOT yet run:** `firmware/fifi.py` (library: per-wheel position tracking of a trapezoid profile with feed-forward + PI on encoder counts, gyro heading hold on straights, encoder-profiled turns with gyro correction; safety every 10 ms: driver fault, tilt/lift, wheel can't follow, stall, battery sag; refuses low battery / moved during calibration). `firmware/test_6_moves.py` = bench check (drive +/-264 mm = exactly 2 wheel turns, turn +/-90; pen marks must end at the top). `firmware/main_demo.py` = floor demo as main.py (30 cm, 180, 30 cm, 180; tape-check the legs). Gains (FF_STATIC 0.20, FF_V 0.0016, KP 0.025, KI 0.04) are first guesses - tune on the bench. Battery 7 Dec: charged, 8.27 V real at rest (~90-95 %). User is printing + doing cable management first.
- **7 Dec - Pico pins damaged; EEP + ULT disconnected for good.** GP10 (EEP) and GP11 (ULT) read low with nothing connected (GP11 3 ohm to GND); moved ULT to GP21 and EEP to GP20 -> after ~15 min GP21 read low with nothing connected too (GP20 survived). Measured the loose wires (switch ON): **white EEP = 6.68 V** - this DRV8833 module pulls EEP up to the battery side; grey ULT 0.17 V (open-drain, meaningless without a pull-up). EEP over 3.3 V into a Pico pin is the likely killer (and its neighbour). **Rule now: neither wire goes on the Pico** - white + grey taped off; the module's own pull-up keeps the driver awake (IN pins have pull-downs, so the motors stay still while the Pico boots); stop = all IN low / brake; fault detection in software (stall + position error). `fifi.py` updated; the old test scripts still reference GP20/GP21 (harmless with the wires off, but use fifi.py). Dead pins: **GP10, GP11, GP21 - never use**. Replace the Pico when convenient. Also fixed: encoder debounce bug (ticks_us wrap after ~9 min uptime rejected every edge).
- **7 Dec - fifi.py bench test PASSED** (`test_6_moves.py`, on a stand, gyro spread 0.8 deg/s): drive +/-264 mm -> L +260/-265, R +264/-263 mm (within ~4 mm after adding an end nudge: NUDGE 0.33, SETTLE_S 0.6); turns +/-90 -> each wheel 82-84 mm (target 84); net after all moves L -4, R +2 counts; max tracking error 11-13 counts during the moves. Next: floor demo (`main_demo.py` as main.py: 30 cm, 180, 30 cm, 180).
- **7 Dec - first floor demo:** drive 300 mm -> wheels 301/301 mm, heading +0.7 deg (spot on). Turn 180: gyro 173.8 on try 1 (pivot slip ~3.5 %; right wheel ended 6 mm short). Try 2 (6 deg) didn't move the wheels at all (end nudge too weak for a floor pivot) and the 'lifted or stuck' check misfired -> safety stop. Fixed: end nudge escalates 0.33 -> max 0.60 while nothing moves; TURN_SLIP 1.035 on floor turns; a correction that doesn't move the wheels is accepted instead of stopping.
- **7 Dec - FLOOR DEMO PASSED (2nd run, after the fixes):** drive 300 -> L 296 / R 300 mm, heading +0.9; turn 180 -> gyro 179.2 on the first try; drive 300 -> 301 / 301 mm, heading -1.0; turn 180 -> gyro 182.9 (within the 3 deg tolerance). Total heading 362.0 (2 deg off a full circle), battery 7.84 V Pico afterwards (no visible sag), I2C errors 0. User: ended exactly back at the start tape, 30 cm each leg, facing the same way. **Phase 1 driving base works: motors, encoders, gyro, position control, turns, safety.** Remaining phase 1 housekeeping: super glue the 4 sensors (spare L-A only pressed in), sturdy buck-GND->R2 wire, cut/insulate the EEP/ULT stubs, replace the Pico when convenient (GP10/11/21 dead), CAD: disc-to-shelf clearance.
- **7 Dec - route run 1 PASSED** (`main_route.py`: 30 cm square left x4 + right x4, 200 mm/s, turns 120 deg/s): 2.40 m in 42.5 s; every leg 298-304 mm; first-try 90 deg turns land 90.8-96.1 (overshoot grows with turn speed - coast after the brake; TURN_SLIP 1.035 was set from a 90 deg/s 180), the gyro correction brings each within ~1.5 deg; squares +363.7 / -359.9; net gyro heading +3.8 (partly gyro drift over 42 s); I2C errors 0; flicker filtered L 13 R 32. User: ended 1-2 cm right/forward of the start, facing the same way. Next: run 2 at 280 mm/s, turns 150 deg/s.
- **7 Dec - route run 2** (280 mm/s, turns 150 deg/s): 2.39 m in 39.9 s, legs 296-301 mm, turns within ~2.5 after correction; net gyro heading **-5.5** (user: on the finish line, up to ~5 deg rotated right). Cause: each straight drifts 1-3 deg (mostly right) and each turn only fixed its own angle, so straight-line drift accumulated. Fix: **absolute heading target** in fifi.py (`self.target`): straights hold it, turns move it by +/-deg and correct to it (removes the last straight's drift); TURN_TOL 3.0 -> 1.5 deg, up to 3 correction tries.
- **7 Dec - route run 3** (280 mm/s, absolute heading target + small-turn fix): completed, 2.39 m / 43 s, user: 1-2 cm forward of the start, ~5 deg rotated right; gyro said -0.7 -> **~4 deg of gyro drift over 43 s** (bias shifts as the IMU warms). Also several 2 deg corrections were too small to move the wheels (1 count of both wheels = ~1.5 deg of body). Fix: `Fifi.pause(ms)` = zero-rate update (standing still -> blend the measured gyro rate into the bias, ZUPT_K 0.3, skip the first 120 ms after braking); the route pauses 400 ms between moves; turn corrections settle to 1 count instead of 2.
- **7 Dec - route run 4 PASSED (with the gyro zero-rate update):** 280 mm/s, 2.38 m in 44.1 s, legs 290-301 mm, every turn ended within ~3 deg (most < 1); squares +359.5 / -359.2; net gyro +0.4; bias refined from +0.42 +1.11 -0.08 to +0.52 +1.14 -0.05 deg/s over the run; I2C errors 0. **User: facing perfectly straight, 1 cm behind the start line.** Remaining quirk: straights tend to drift slightly right (up to -4 deg on one leg, right wheel 290 vs 300 mm) - the absolute heading target removes it at the next turn; a stronger heading hold (HEAD_K 0.5 -> ~0.8) could tighten the straights later.
- **6 Dec (late) - RAMP REPLACED BY A LIFT (decided, build alongside phase 2).** Only ~20 cm of desk 1 is free beside desk 2 (desk 1 60 cm deep, desk 2 ~44 cm; desk 1 LEFT, desk 2 RIGHT, you facing the wall; fifi can enter desk 2 on a ~25 cm free stretch of its side edge, at the front). No ramp fits: 8.5-9 cm rise needs >= ~41 cm even with tight curves; side-running and two-ramp layouts fail on length/width; a raised shelf was rejected (fifi needs full motion on both desks). **Lift concept** (`lift/cad/lift_concept.scad`, render `lift/renders/lift_concept.png`): ~150 x 160 mm tray on a parallelogram (stays level, ~85 mm rise, ~2 s), slim tower on the wall side hiding **2 x MG996R + ESP32**, smoked front panel with **teal glow** bar + end stripes + tray-edge glow; rests DOWN between rides. **2 x ToF** (one per desk level, behind windows in the tower ends) detect fifi on the tray / waiting at either entrance; later fifi's ESP32-S3 calls it over ESP-NOW. Power 5-6 V >= 4 A, 1000 uF at the servos, common ground; each servo on its own PWM pin with its own trim. PETG for load parts, matte PLA for covers. MG90S rejected (too weak: lifting ~1.3 kg by 9 cm needs ~1.1 J). **Still needed before real CAD:** ToF model, ESP32 board, desk 2 free-zone position (cm from the wall), gap between desks, headroom. Ramp v1 files stay in `cad/` as a fallback.
- **6 Dec - RAMP v1 designed (Claude, `cad/ramp.scad`, renders `cad/renders/ramp_overview.png` + `ramp_hinge_clamp.png`).** Rise is **8-9 cm** (not 5): built for 85 mm at the channel centre. Desk 2 (the arm desk) slopes **4.39 deg front-down** (RobotArmControl `docs/HARDWARE.md`: 35 mm over 457 mm; front edge 905 mm, back 940 mm); the ramp clamps to its **side edge**, so fifi sees that as a roll and the top piece C twists into it (C comes in two hands: `print_ramp_C_desk1_left/right`, = which side of desk 2 desk 1 is on, you facing the wall). Profile: 1.2 mm toe, concave R1000 (caster squash max ~0.9 mm), straight 15 deg, convex R300, level; ~49 cm on desk 1; channel 138, walls 20, funnel 190 at the toe. Pieces A (toe) / B / C join with vertical-slide dovetails (glue optional); underside rises 1 deg from the toe and the ramp hangs on the clamp by 2 wall pegs in open slots (lift-off hinge), so it self-levels for a rise of ~77-97 mm with the toe always down. Clamp: 2 mm top plate on desk 2 (taper to 0.6), 13 mm spine, bottom jaw + threads copied from Tudor's camera clamp (`cad/ref/mag_clamp.stl`, 23.4 mm opening; screws = `cad/ref/clamp_screw.stl` x2). All print without supports (A/B/C on their undersides, clamp on its front face). Anti-slip tape along the tyre tracks. Check: >= 2 mm between the front caster screw heads (taped) and the Pico pins.
- **7 Dec - endurance run 1** (`main_endurance.py`: 5 laps x (30 cm square L x4 + R x4), 320 mm/s, turns 200 deg/s, ~12 m): completed with no safety stop; motors + driver not even warm. User: ended **12.5 cm behind** the start line, 1-3 cm right, heading 2-3 deg left. **Log lost:** save_log joined all lines into one big string at the end -> MemoryError -> empty file. Fixed: the log is now written line by line at every pause (`flush_log`, ~40 ms, robot standing still); bench check 400 lines / 44 KB OK. Re-run to see per-lap data.
- **7 Dec - endurance run 2** (same, log OK): 5 laps, 12.0 m in 203 s, no stops, battery 7.82 -> 7.77 V Pico at rest (~1 %), I2C errors 0, flicker ~30/lap/wheel (filtered). Gyro: every lap ended within 1 deg of the target. **User: 30 cm behind the start, ~11 cm right, heading 5-10 deg LEFT.** Legs average 299.9 / 301.1 mm. First-try turns: L 91.3 deg gyro (wheel arc 86.5 mm), R 90.6 (84.2 mm), arc for 90 = 84 mm. Reading: growing *backward* error with mirrored squares = every turn ~3 deg SHORT in reality while the gyro says 90 -> **gyro over-reads ~3 %** (MPU-6500 sensitivity tolerance +/-3 %). Added `GYRO_SCALE` (1.0 for now) and `main_spin.py` (4 turns left, look, 4 turns right, look) to measure it.
- **7 Dec - spin test** (`main_spin.py`): 4 turns left at 120 deg/s, gyro +1439.3 -> user ~1 deg short; 4 turns right, gyro -1439.4 -> spot on. **Gyro scale is fine (~0.07 %)** - the 3 % theory was wrong; GYRO_SCALE stays 1.0. Found instead: at the end of every move the code braked 150 ms + waited 150 ms and then did ONE imu.update() -> rotation while braking was integrated wrongly. Fixed: gyro integrated every 10 ms through the brake + settle.
- **7 Dec - endurance run 3** (brake fix): 12.0 m / 212 s, no stops, gyro within 1.4 deg every lap, battery flat (7.81 V Pico). **User: <3 cm in front, ~6 cm right (was 30 cm behind / 11 right), heading still ~5-10 deg left.** Next suspect: the MPU-6500 ran with its default 250 Hz gyro bandwidth while we sample at ~100 Hz -> motor vibration aliasing (worse at speed). Fixed: DLPF 41 Hz (CONFIG 0x1A = 3, ACCEL_CONFIG2 0x1D = 3); still-noise on gyro z dropped from sd 0.59 to **0.06 deg/s**.
- **7 Dec - endurance run 4 PASSED (with the 41 Hz IMU filter):** 12.0 m / 202 s at 320 mm/s + 200 deg/s turns, 40 turns, no stops, I2C errors 0, battery flat (7.81 V Pico at rest, ~8.18 real). Gyro end heading -1.5 deg; **user: ~1 deg right - gyro and reality now agree.** Position: 6 cm in front, 2.5 cm right after 12 m (~0.5 %) - about the limit for encoders + gyro without an outside reference. Legs avg 300.1 / 301.2 mm; straights drift ~-0.9 deg each (removed at the next turn). First-try turns now ~88 of 90 (the braking rotation is measured now) -> TURN_SLIP 1.035 -> 1.06.
- **7 Dec - DRAG RACE PASSED** (`main_drag.py`, new `Fifi.sprint()`: both wheels at the 80 % cap after a 0.3 s soft start, gyro steering by easing the faster side, brake when v^2/(2*SPRINT_DEC) reaches the target, then a slow drive() closes the gap): 1.5 m, turn 180, back, turn 180. **Top speed 527 / 518 mm/s (~1.9 km/h), 1.41 m in 3.1 s**, heading error during the sprints -0.3 / +0.2 deg, encoder brake distance 11-12 mm from ~520 mm/s (~11 800 mm/s^2) -> SPRINT_DEC 1500 -> 6000 so it brakes later (less correction). 180 turns overshoot on the first try (188.5 / 184.8 - TURN_SLIP 1.06 was tuned on 90s at 200 deg/s; the coast after braking is closer to a fixed few degrees than a percentage) but the corrections land them; end heading +361.4 vs 360. User: 'perfect'. Bench (air) top speed 550 mm/s.
- **7 Dec - drag race 2** (SPRINT_DEC 6000): braked at 1480 / 1481 mm from ~500 mm/s, stopped at 1491 / 1492 mm (encoders) - 9 mm short, under the 10 mm correction threshold, so no correction; user: a couple cm short at 1.5 m, 1 cm short at the start on return. Threshold 10 -> 4 mm. 180 turns still overshoot on try 1 (189.8, 194.1) and need 2-4 tries; end heading +359.4. TODO: model the post-brake coast as a fixed angle (rate-dependent) instead of the TURN_SLIP percentage.
- **8 Dec - after a fall + desk-edge stress run.** Health check (`firmware/check_health.py`, no motors): battery 8.03 V real, IMU unchanged (bias +0.43 +1.15 -0.08, spread 1.31, |g| 1.009, board 7.6 deg off level - no earlier value to compare), hand encoders 104/104 per ~1 turn; bench moves 264 -> 264/265 mm. Drag race disarmed (main_drag.py). **Edge run** (`firmware/main_edge.py`, desk 1: 600 deep, 1396 front; 12 cm inset left/right/back, **6.4 cm on the front leg** because the keyboard at ~51 cm leaves ~1 cm beside her - user's choice, they catch her; no walls, open drops). Run 1: my route had RIGHT turns at the front corners - wrong, she starts facing the user so the desk's right is HER LEFT (fixed). Run 2: 416 mm leg + turn fine, front leg counted 1156/1159 mm but she sat at the mat edge with the **wheels spinning** (front caster, 12.7 mm ball, vs the 2-5 mm mat step; the drag race crossed it fine somewhere else). Run 3 at **420 mm/s / 900 mm/s^2 on the front legs: climbs the mat**, first part great with the angles right, but then she **drifted right (= towards the front drop) and hung over the edge with the motors still running - no safety check caught it** (a wheel in the air still counts; tilt too small). Log of run 3 not read yet (`mpremote fs cat :fifi_log.txt`). **main.py is STILL THE EDGE RUN (armed, could not disarm - USB out)**: disarm `mpremote exec "import os; os.rename('main.py','main_edge.py')"`. TODO: read run 3 log (where/why the drift: yaw kick at the mat climb? HEAD_K only fixes heading, not the sideways offset), close the "hanging off an edge / wheel in the air" safety gap (ideas: gyro yaw vs wheel-difference mismatch, accel pitch/roll change, wheel speed vs body accel), mat-edge bevel as the gentler option.
- **7 Dec end of session:** main.py on the Pico is STILL THE DRAG RACE (USB was unplugged, could not disarm) - it sprints 1.5 m on every battery power-up. Disarm: `mpremote exec "import os; os.rename('main.py','main_drag.py')"`. Battery 8.18 V real at rest (~85 %). To run something on battery again: `mpremote fs cp firmware/main_<x>.py :main.py`. Open: phase 1 housekeeping (super glue sensors, sturdy buck-GND->R2 wire, cut/insulate EEP+ULT stubs, new Pico, disc-shelf clearance in CAD), 180 turn coast model, then phase 2 (UART link to the head).
- **5 Dec:** the intermittent battery contact was a **bad solder joint** - fixed by Tudor, board power now steady. Now wiring the sensor yellows (wires 13-16 -> pins 16, 17, 19, 20). Encoder test: `firmware/test_3_encoders.py` (USB/bench mode, battery can be off, turn wheels by hand; prints A/B, count (~96/rev), err, phase % - 50 % ideal, slide sensor B to tune, then glue).
- **Pico mounts v3.1 (5 Dec):** pegs 4 mm (were 4.5: touched pin 1's solder fillet), pins replaced by 1.4 mm pilot holes -> **4 x M1.7x6 hold the Pico down** (zip ties impossible: no room in front of the Pico, the display goes there). Uses 4 of the 12 M1.7 meant for the phase 2 shell -> **buy 4+ more M1.7x6**. Old v3 STLs/render in `cad/_old/`, `renders/_old/`.
- **6 Dec - Pico mounted, AS BUILT (no brackets):** the Pico is screwed straight onto the **front-right corner post** with one small screw through a Pico mounting hole. It sits **low and forward, right over the front caster**, with the **USB end towards the robot's LEFT** and the **pin 1-20 row facing the power board** (so `pico_wiring.png`'s "USB to the right wall" view is mirrored). Reason: the Dupont wires were too short for the bracket position. Tudor: keep it this way (stable, least space). The v3.1 bracket STLs are unused. Insulate the front caster's M3 screw heads under the Pico (tape) - bare header stubs above them.
- **6 Dec - sensor bracket v2 (CAD done, to print):** each lead window opened out through the band's **motor-side end** (cable slot, 4.26 mm wide) so a sensor with its wires soldered slides in sideways; pockets snug: **14.9 x 6.26 mm** (were 15.5 x 7.96: `tcst_slide` 0, new `tcst_grip_tol` 0.1). Band outline + screw holes UNCHANGED (`tcst_band_l` 15.5 fixed) -> fits the printed chassis. Collision check clean. Files: `print_sensor_bracket(_R).stl`, both on one plate `print_sensor_brackets_plate.stl`; render `renders/sensor_bracket.png`; v1 in `_old/`. (The cracked v1 was an assembly accident - no strength change.)
- **Phase 2 consequence (decided 6 Dec):** the Pico now occupies the display's planned zone. Plan: **lengthen the outer shell ~1 cm forward** (footprint ~126-130 x 118 mm; width unchanged, ramp channel unaffected; turning sweep ~9.3 cm; nose approach angle ~18 deg vs 15 deg ramp) and hold the display with a **frame in the shell + a clip-on extension on the remaining chassis display brackets** (no chassis reprint). Size it once the display arrives (measure its real thickness) and measure the Pico's real position then.
- Next: connect the yellows (GP12-15) + encoder test, glue sensors, floor drive.

**Where the build is:** phase 1 is assembled mechanically (chassis, casters, motors in straps, wheels with O-rings, encoder discs, sensor brackets with 4 TCST2103 wired but NOT glued yet). Power board fully soldered. Battery side soldered, holder mounted, **first power-up passed** (details in §7). The Pico (original RP2040, no Wi-Fi, still bare: no headers) is not wired yet. No firmware yet.

**Next steps, in order** (cells OUT of the holder while soldering):
0. **Motors: DONE 28 Nov** - wired per the diagram, heat-shrunk; all checks passed (beep OUT->tab, ohms across each motor OK, no shorts to GND/VBAT, no IN-VCC bridge; power-up: nothing moved, ~0 V across motors, buck ~5.05 V, nothing warm). Was: Diagram: `cad/renders/motor_wiring.png`. The 18 AWG leads on the board back go OUT1/OUT2 (C1 R5/R6) -> LEFT motor tabs, OUT3/OUT4 (C1 R7/R8) -> RIGHT motor tabs (never to VBAT/GND); 100 nF "104" across each motor's tabs; solder < 3 s (plastic end cap); heat shrink; strain-relief loop + zip-tie to the strap. Checks: beep OUT->tab, ohms across each motor (a few to a few tens of ohms), no tab to GND/VBAT.
1. [DONE 28 Nov] Battery-side tidy: move the 18 AWG + blue Dupont off the left tyre; trim zip-tie tails (one lies across the holder); insulate the bare switch pins; hot-glue the switch (now at the **back left**); tape-insulate + hot-glue the BMS; fix the fuse holder flat along the right wall/rear edge with one end reachable.
2. [DONE 28 Nov] Power board loose ends: insulate the bare back-side links; tape under the Pico area (caster screw heads).
3. **Pico mounts v3 (28 Nov, LATEST): the shelf is replaced by 2 small brackets** (`print_pico_mount_R/L.stl`, render `cad/renders/pico_mounts.png`), one per FRONT corner post (41.5, -33) / (41.5, 32), 1 x M3x10 each; 2 Pico pegs each (Pico on 4 pegs, 7.5 mm standoff); front strip ~2 mm over the front caster screw heads = travel stop like the battery shelf. Reason: the shelf's back strip hit the soldered wire joints along the power board front. Pico moved again: `pico_cy` 2.5 (USB end at y -23). Inner posts unused. Old shelf files in `cad/_old/`. Collision check clean. IMU fix done 28 Nov (header was reversed: front R1 C2..C11 = VCC, GND, SCL, SDA, EDA, ECL, AD0, INT, NCS, FSYNC; VCC jumper C2 R1->C2 R3, GND bridge C3 R1->C3 R2, old C10/C11 links removed; wire 10 SDA on C5 R1, wire 11 SCL on C4 R1; checks passed). Wires 1-12 soldered. Wire 3 (3V3, Pico pin 36) broke off the rail and is now soldered on the IMU VCC stub C2 R1 (jumpered to R3) - same net. Previously: Pico shelf v2.1 (28 Nov): Pico moved +7 mm in y (`pico_cy` -3.5) because its peg covered the front-right shelf screw (41.5, -33) - bug in v1/v2 too; wire slot shortened to 8 x 13. Screw the shelf down BEFORE the Pico (the inner-left screw sits under the Pico). Sensors: reds (with 220 ohm inline) + browns soldered to the R3/R2 rails 28 Nov; yellows still free. Shelf v2.1 printed. Next: R2-R3 no-beep check, Pico headers, wires 1-12 on the board BEFORE mounting the shelf, then shelf, check B, Pico, yellows, check C. Was: Pico shelf v2: DONE in CAD 27 Nov, ready to print** (`print_front_shelf.stl`, PETG, flat side down; render `cad/renders/pico_shelf.png`; old STL in `cad/_old/print_front_shelf_v1.stl`). From Tudor's measurements + 3 photos: the 470 uF (16 V, 6.3 mm can) lies flat pointing forward, right over the inner-right post (25.2, -9), underside ~1 mm above the post top (cap z 25-31.4, front end x ~29.6). So: shelf on 3 posts (3 x M3x10; that post unused), 2 mm notch round the cap, wire slot 15.5 x 10.5 open at the back, Pico pegs 7.5 mm tall (was 2.5) so the Pico underside sits at z 34.5, ~3 mm above the cap (room for the header stubs). New params: `pico_standoff`, `cap_d/cap_cy/cap_z0/cap_x1`; the cap is now in `power_board()`. Collision check on the 27 pairs with the shelf/Pico/power board: clean (only expected contacts). Pico: **headers facing up + Dupont plugs** (decided).
4. Pico wiring: **full diagram + wire table + checks in `cad/renders/pico_wiring.png` (27 Nov, latest)**. 16 Dupont wires (~26 AWG, female end on the Pico, made from 20 cm F-F jumpers cut in half), numbered 1-16; one GND wire (pin 38) is enough, pin 18 from the old board diagram is not needed. Sensor cables are servo-style: red (+, 220 ohm inline) -> R3 rail, brown (GND) -> R2 rail, yellow -> Pico; reds/browns diagram: `cad/renders/sensor_wiring.png` (suggested rail spots RA C6, RB C7, LB C9, LA C10). Summary:

| From | Pico |
|---|---|
| Buck VO+ (C12 R9) | VSYS, pin 39 |
| GND rail (R2) | GND, pin 38 |
| 3.3 V rail (R3) | 3V3(OUT), pin 36 |
| DRV IN1 (C8 R9) / IN2 (C8 R8) — motor L | GP6 pin 9 / GP7 pin 10 |
| DRV IN3 (C8 R5) / IN4 (C8 R4) — motor R | GP8 pin 11 / GP9 pin 12 |
| DRV EEP (C1 R4) | **not connected** (7 Dec: the module pulls EEP to ~6.7 V - killed GP10; driver stays awake via its own pull-up) |
| DRV ULT (C1 R9), optional | **not connected** (7 Dec: GP11 and GP21 died on it) |
| IMU SDA (C8 R1) / SCL (C9 R1) | GP4 pin 6 / GP5 pin 7 |
| Battery divider wire: the divider-middle bridge C10 R5 = C11 R5 is on the FRONT (as built; see `cad/renders/divider_wire12.png`) | GP26, pin 31 |
| Sensor yellows: L-A, L-B, R-A, R-B | GP12 pin 16, GP13 pin 17, GP14 pin 19, GP15 pin 20 (internal pull-ups) |
| Sensor reds (inline 220 ohm) / blacks | any hole on the 3.3 V rail R3 / GND rail R2 |
IMU's other pins (EDA, ECL, AD0, INT, NCS, FSYNC) unconnected for now. Twist each sensor's 3 wires, route along the plate away from discs/tyres, cut to length at the Pico end.
5. Checks: VSYS-GND no beep; cells in, switch on: pin 36 ~3.3 V, 3.3 V rail ~3.3 V, nothing warm. (Measure with the black probe on a far GND point: probing the buck pins side by side shorts VO+ to GND.)
6. First charge, supervised: stop at ~8.4 V total, each cell <= 4.20 V (stop if any cell > 4.25 V).
7. **Firmware bring-up in MicroPython** (Claude writes the scripts; Thonny; firmware file for plain "Raspberry Pi Pico"), wheels off the table: IMU read (I2C0 GP4/5, expect 0x68) -> each motor both ways at low PWM (cap PWM ~80% on 2S) -> encoder counts by hand, slide sensor B for even quadrature 00-01-11-10, then **hot-glue the sensors** -> battery ADC (divider 100k/47k: Vbat = Vadc x 147/47). Then a floor drive, then the 15° ramp (anti-slip tape essential; go downhill back-first; steer as little as possible on the slope). Final program saved as main.py runs on power-up.

**CAD batch later (files only; NO chassis reprints — Tudor: "i ain't reprinting shit except the wheels", small parts like the Pico shelf are OK):**
- saddle() cuts strap holes + hex pockets only in the saddle, not the plate (Tudor drilled 3.2 mm + 6 mm counterbore + M3x20 by hand); strap pocket doesn't clamp (strap bottoms out; he sanded 0.5 mm)
- battery shelf front corners need notches for the encoder discs (he cut them)
- front shelf: 470 uF clearance (-> the new shelf above)
- switch: round rocker ~20 mm, now at the BACK LEFT -> panel/shell opening must be round and moved (measure position once glued)
- charger real size 31.2 x 21.9 (32.6 with USB-C) vs chg_l 28 / chg_w 17: check the phase 2 wheel tub and move the shell USB-C opening up
- IMU sits chip-up above the power board's top edge -> mid deck underside pocket
- DRV8833 module real size (photo estimate ~21 x 17, pin columns 7 holes apart) and the IMU on the board
- wire channels / tie points on the plate (wiring tidy was painful)
- **mid deck: opening/pocket above the Pico** - with the Pico 5 mm higher (top ~z 35.5), upright Dupont plugs reach ~z 52 but the deck underside is z 46. (The shell's micro-USB opening already follows `pico_usb_z`, now z 37.)

**Tools/session notes for Claude:** project folder on Tudor's PC = `/home/tudor/dev/fifi` (via the desktop device bridge; it drops sometimes). Files were accidentally deleted on 25 Nov and recovered from the Trash on 27 Nov — suggest git or a synced folder. Explain the interpretation before applying numbers; list all needed measurements first, then change everything at once; keep answers short; renders marked "latest version", old ones to `_old/`.

## 1. What fifi is

A small differential-drive desk robot (Tudor's project) that carries a **closed bottle** (500 ml class) from desk 1 to desk 2 over a ~5 cm step, using a **15° ramp**. The full spec is in `fifi/DESIGN.md`: envelope, ramp maths, cliff safety, electronics architecture, parts list, navigation, personality and build order.

- Footprint under 12 × 12 cm; drive wheels on the centre axis (turns in place); two ball casters on sprung flexures.
- **Head (phase 2):** 4" 480×480 ESP32-S3 touch display board (face, Wi-Fi web UI, mission logic, voice).
- **Body (phase 1):** Raspberry Pi Pico (RP2040) for the motors, encoders (PIO), IMU, button, bottle sensor, battery reading, odometry and the safety loop. Head ↔ body over UART.
- **Power:** 2S 18650 pack + BMS, DRV8833 straight off the pack (PWM capped ~80%), 5 V 3 A buck, 2S USB-C charger board, main switch + fuse, battery divider into the Pico ADC.

## 2. Budget and phases

- Budget **350 lei**, split into 2 phases. The phase 1 shopping list and plan are in a Claude Docs doc: https://claude.ai/artifact/DoazvtiC9HsBfhtis29MEe
- **Phase 1** = a driving base: chassis, motors, DIY encoders, Pico, IMU, power and charging, switch. No app yet.
- **Phase 2** = the display head, speaker + amp (MAX98357A), button, TCRT5000 bottle sensor, 4 cliff sensors, magnetic pogo dock, mid deck and outer shell, then the app/web UI.

### Phase 1 parts status
- **Phase 1 parts** (from the plan doc; mostly Sigmanortec, plus Ardushop, eMAG and AliExpress):
  - Raspberry Pi Pico (official), DRV8833 (1.5 A), **MPU-6500 IMU** (I²C)
  - 2S 18650 holder, 2 × Samsung 25R 18650 (2500 mAh), 2S BMS (5 A), 2S USB-C charger with balancing (set it to 2S)
  - 3 A adjustable buck (set to 5.0 V with the multimeter **before** connecting the Pico), KCD-1 rocker switch, inline 5×20 fuse holder + 3.15 A fast fuse
  - 12 mm tactile button, 2 × perfboard 3×7 cm, 470 µF cap (driver input), 100 nF caps (across each motor), 100 kΩ + 47 kΩ battery divider (8.4 V → 2.7 V; stop missions below ~6.8 V)
  - 2 × W420 ball casters (Ardushop), 2 × N20 motors, 4 × TCST2103
- **Have:** all phase 1 parts, plus digital calipers. Tools: Bambu Lab **A1** printer (PLA/PETG), soldering iron, multimeter. Wire: 18 AWG and Dupont jumpers.
- The N20 motors are **plain 6 V ~200 rpm, without Hall encoders**. Encoders are DIY instead: a 24-slot disc on each wheel read by **2 × TCST2103** per wheel, in quadrature, giving 96 counts/rev (~1.4 mm per count).
- **Still to buy:**
  - 4 × O-rings, 3 mm cross-section, ~34 mm inner diameter (2 per wheel)
  - 4 × M3×20
  - 17 × M3×10 (M3×8 also fits everywhere), + 6 × M3×10 countersunk for phase 2
  - 2 × M3 set screws, M3×4 to M3×8, headless hex socket (wheels; NOT M3×10, it would hit the sensors)
  - 8 × M3 nuts
  - a short micro-USB panel-mount extension (brings the Pico's USB to the right wall)
  - TP4056 single-cell charger module (phase 2 OK): top up the low cell to fix the ~100 mV imbalance (28-29 Nov). Not urgent; fix sooner if the gap passes ~200 mV.
  - **Have already:** M1.7×6 micro screws (12 needed, phase 2 outer shell)

## 3. CAD (OpenSCAD) — `fifi/cad/`, latest version "v3 (measured)"

Everything is parametric: `fifi_params.scad` (all dimensions) + `fifi_lib.scad` (modules). There's one `print_*.scad` / `print_*.stl` per part, already in print orientation. `README.md` in that folder has the print list, screw table, layout, assembly order, checks and a tuning table. The renders are in `cad/renders/`. The old v2 (145 mm tall) is in `cad/_old/v2_tall/`.

**Frame:** x = forward (display side), y = left, z = up. The origin is the footprint centre on the floor; the axle is at x = 0, z = 21.

**Layer stack:**
1. **Chassis**: 118 × 118 plate, z 10–13 (10 mm belly clearance).
2. **Wheel tubs** ×2 (phase 2).
3. **Mid deck** (phase 2): roof z 46–49; sealed bottle well Ø84, ~63 deep; speaker cup, button tower, amp pegs, TCRT pocket; a notch for the display. It stands on 4 legs on the chassis.
4. **One-piece outer shell** to z 114 (top radius 8), held by 12 × M1.7×6 screws: 6 into chassis tabs, 6 into deck bosses.

The display stands in two chassis brackets from z 21; its window is 74 × 74, centred at z 64.

**Key numbers:**
- Body: 118 × 118 × 114 mm.
- Wheels: Ø42 over the O-rings; track 107.
- Casters: centres at x = ±41 (82 apart).
- Mass: robot ~580 g; ~1.13 kg with a full bottle; centre of mass on the axle, ~97 mm high with the bottle.
- Tips at ~23° (ramp is 15°).

**Measured on 14 Nov** (now in the params):
- **N20:**
  - can 12.03 × 10.02; gearbox 11.98 × 9.98 × 9.13 long; body 24.15
  - shaft Ø2.98, 2.46 across the flat, 10.36 long, centred
  - terminals stick out ~2 mm
- **W420 caster:**
  - flange top to ball bottom 19.43
  - flange 50.53 × 24.52 × 2.95
  - holes Ø2.92 at 39.9 centres (Ø5.65 counterbore underneath)
  - ball Ø12.68; cage of 4 pillars, 23.72 across
- **TCST2103:**
  - block 11.88 long × 6.06 wide × 10.17 tall; base plate 2.95
  - mounting ears cut off by hand: **14.49 end to end** over the stubs (one uncut sensor kept as a spare)
  - gap 3.1 and window position are datasheet values (not measured)

**Design decisions in the measured update:**
- **Sensor pockets are 16 mm slots.** They tolerate uneven ear cuts up to 15.5 mm, and each sensor can slide ~±0.75 mm to tune the quadrature. The lead window is generous; if the leads catch, open it with a knife.
- **Casters:** the flange sits on **two raised blocks**, one under each screw. Each block hangs off the plate on one 1 × 5 × 22 mm PETG beam (~1.9 N/mm per caster), with an open middle so the cage drops through the plate. **M3 screws go in from the top**, cutting their own thread into the blocks (the holes go through). `cst_preload = 0` (the ball just touches the floor).
- Casters moved to ±41 so the front screw heads clear the display's bottom edge. Pico-shelf posts and the front/back shell tabs (now ±31, 5 mm wide) were moved clear of the caster cuts. BMS model nudged to x −27.3.
- **Battery shelf:** open sides (any 2S holder fits, held by zip ties), with pockets underneath for the rear caster's screw heads.
- Power-board and charger sill grooves have +0.6 mm slack (`fit_extra`).
- All blind M3 holes accept **M3×10**.
- **Collision check:** all 100 pairs (`./run_checks.sh`, ~10 min) are clean. The only expected contacts are touching faces, the shaft in the D-bore, and the Pico/amp pegs.

## 4. Printing

**Settings** (Bambu Studio, A1, 0.4 nozzle, PETG):
- 0.2 mm layers, **4 walls**, 5 top / 4 bottom layers, 30% gyroid infill (40% for the wheels).
- **Elephant foot compensation 0.15** (so the caster beams' 1.2 mm first-layer gaps don't fuse).
- Textured PEI plate, or glue stick on smooth PEI.
- **Black** PETG for the wheels, dark filament for the sensor brackets (light colours let the IR through).

**Phase 1 print list:**
1. **Test first:** `print_encoder_test`, 1 × `print_wheel` and the left `print_sensor_bracket`.
2. Then `print_chassis`, the second wheel, `print_sensor_bracket_R`, 2 × `print_strap`, `print_front_shelf` and `print_battery_shelf`.

Phase 2 later: wheel tubs, mid deck, outer shell and button cap.

**Wheel overhang issue (resolved 14 Nov: the two-piece wheel is now the design):** the one-piece wheel's encoder disc hangs out ~11 mm past the Ø12 hub. Printed disc-down, the tread overhangs instead.
- **Currently printing:** flipped, **tread face down**, with tree supports (not "build plate only") **only under the disc**. The O-ring grooves are painted with support blockers, and supports are off for the sensor bracket (its pocket ceilings bridge fine).
- **Fallback, offered but not done:** split the wheel into a wheel body (tread face down, no supports) and a separate flat encoder disc that pushes onto a 9 mm hex peg on the hub and is superglued. This was prototyped and then reverted, so it is **not** in the folder. Regenerate it if the supported disc comes out rough or rubs the sensors.

**Current status (14 Nov, evening):** the first test print showed the sensor was modelled 90° wrong. On the real TCST2103 the gap cuts ACROSS the width, in the middle of the 11.88 mm length (two ~4.4 mm blocks end to end); measured gap depth 7.27. **Fixed and committed:**
- Each sensor's length now runs along the shaft, straddling the disc.
- `disc_to_tread` went from 7 to 11.5, so both motors moved 4.5 mm inwards (g = 35.4, disc_c = 37).
- **Two-piece wheel**: `print_wheel` (tread face down, no supports) + `print_encoder_disc` (flat; pushes onto a 9 mm hex peg, superglued).
- `quad_k` 3 and phiA 75 (B at 26.25°, 49° apart).
- Pockets 15.5 long along the shaft, and 1.5 mm wider than the sensor around the rim (B slides to tune).
- The bracket bolts through a flange on the motor side.
- Also moved: Pico-shelf posts to (25.2, ±9), a zip-tie pair to (0, ±7), the inner battery-shelf posts, and the power board (pb_y0 −27.5). `ps_x0` is now 23.
- The collision check is clean.

The motor fit and wheel bore were confirmed OK on the first test. **Next: reprint the encoder test, 1 wheel body, 1 disc and the left bracket, and re-check.**

**Test print 2 (14 Nov, night): passed.** The disc runs clean through both sensors. The wheel had a bit of play on the shaft, and the old screw hole (in the inner O-ring groove) turned out to sit ~3.6 mm past the shaft tip after the 4.5 mm move, so it hit nothing. **Fixed:** `bore_tol` 0.15 → 0.08, and the set-screw hole moved onto the shaft (radial, through the bare hub at `grub_z` = 5.5, flush for an M3×5). Only `print_wheel.stl` changed (removing material only, so no collision re-check was needed). **Next: print the chassis, bracket R, 2nd disc, 2 straps, front + battery shelves, and 2 new wheel bodies.**

## 5. What to check on the test print
1. The motor goes into the saddle snugly, and the shaft goes into the wheel's D-bore without forcing it (`bore_tol`, 0.15 by default).
2. The sensors slide in their 16 mm pockets (`tcst_tol`, 0.2) and stop at the outer lip; the leads pass through the window.
3. The disc spins through both sensor slots without rubbing (0.7 mm to the slot floor; `disc_r = gap_floor - 0.7`).

Report how tight or loose each fit is and the matching parameter gets adjusted, rather than changing slicer settings.

## 6. Assembly notes (full order in `cad/README.md`)
- **Sensors:**
  - Push them in from the axle side until they stop at the outer lip. **Don't glue them yet.** Leave A in the middle of its slot.
  - With the Pico running, turn the wheel slowly and slide B until A and B change a quarter-step apart (00 → 01 → 11 → 10, evenly spaced). Then glue both.
- **Order matters: motors → wheels → brackets.** The disc can only enter the sensor gaps edgewise (in the disc's plane), never sideways along the shaft. Lower each bracket (sensors in) straight down over its disc onto the two holes. Do this **before** the power perfboard (it covers the bracket screw heads). The README's assembly order was fixed for this on 14 Nov.
- **Casters:** the cage goes down between the blocks, the flange sits flat on them, then 2 × M3×10 from the top, snug only. Drill the flange holes to 3.2 mm, or let the screw cut its own way.
- **Wheels:** one optional headless M3 set screw (M3×4–M3×8) per wheel, through the hole in the bare hub between the disc and the tread (`grub_z` 5.5 from the hub's inner face), onto the shaft's flat.

## 7. Electronics plan

**Pico pins:**
- DRV8833: GP6–9; sleep (EEP) on GP20 (GP10 until 7 Dec)
- Encoders: GP12–15
- IMU (MPU-6500): I²C0 on GP4/5
- Button: GP16
- Battery ADC: GP26
- UART to the head: GP0/1 (reserved)
- Driver fault (ULT): GP21, pin 27 (since 7 Dec; GP11 is shorted to GND - never use it)
- Dead: GP10, GP11, GP21 read low with nothing connected (7 Dec) - never use them. DRV EEP/ULT are NOT wired to the Pico any more (EEP sits at ~6.7 V)
- Free: GP17–19

**Wiring:** 18 AWG for battery/motor power, Dupont for signals. Layout:
- Vertical power perfboard behind the display (DRV8833 + buck + encoder resistors + battery divider), cut to 45 mm; the freed end is the cable pass.
- Pico on its own shelf behind the display.
- Charger standing against the right wall (USB-C out the back).
- Switch on the left wall.

**Power board, as built (16 Nov):** 18 x 10 hole perfboard cut to 45.65 mm. Full hole map in `cad/renders/power_board_layout.png` (3D: `power_board_3d.png`; old diagram in `renders/_old/`).
- Front: DRV8833 (pins C1/C8, R4-R9), buck (pins C12 R6-R9: EN, IN+, GND, VO+; set to 5.05 V), GND rail R2, 3.3 V rail R3.
- IMU (MPU-9250/6500 board, 26.2 x 15.6) moved OFF the post: L-bent 10-pin header in R1 C2-C11 from the back, lying flat chip-down behind the board.
- Back: VBAT/GND 18 AWG on DRV VCC/GND (C8 R7/R6) + 470 uF; motors 18 AWG on C1 R5-R8; divider 100k/47k on C10/C11.
- Sensor LED 220 ohm resistors go INLINE in each sensor's red wire; sensor yellows go straight to the Pico (GP12-15); Pico internal pull-ups.
- Extra pin: DRV ULT (fault) -> GP11 (optional). Motor L = OUT1/2 (GP6/7), Motor R = OUT3/4 (GP8/9).

**Status, 16 Nov (night):** chassis fixed in place (strap holes drilled + nuts pressed in, straps sanded), wheels reprinted at bore_tol 0.11, motors/wheels/discs/sensor brackets mounted, sensors wired (3 wires each, E+/D+ pinout, cathode+emitter bridged). Power board fully soldered incl. 18 AWG leads; no-short checks passed.
To do next session:
- 470 uF hits the right motor mount: move it to the FRONT gap (legs C10 R9 +, C10 R10 -; back: C10 R9->C10 R8, C10 R10->C11 R8); GP26 wire then on the back of C10 R5. (Fallback: leave it out for first tests.)
- Insulate the bare back-side links (tape / heat shrink / hot glue).
- Front height <= ~7 mm: pull the DRV/buck header plastic off if taller, trim stubs.
- IMU ended up chip UP, sitting above the board's top edge -> phase 2: add a small pocket to the mid deck underside there.
- Battery side: send photos of BMS, charger, switch, fuse holder -> diagram -> first power-up -> motor/encoder firmware.

**Battery side (17 Nov):** diagram in `cad/renders/battery_wiring.png`. Holder leads -> round 2S BMS B+/B-; NEW thin wire from the holder's middle link -> BMS BM. BMS P+ -> fuse -> node -> switch -> power board C8 R7; BMS P- -> C8 R6. Charger HC-5222 (LX-LSC, IP2326, 2S/3S, balancing): B+ on the node after the fuse, B- on P-, BM on BMS BM (so the BMS backs up overcharge). Check the charger outputs ~8.4 V (2S) before connecting cells.

**Status, 17 Nov (afternoon):** battery side soldered and tested; first power-up PASSED (charger 8.60 V open-circuit = 2S; cells 3.766 / 3.788 V; fuse side 7.55 V; buck IN+ 7.55 V, VO+ 5.18 V unloaded, fine for VSYS <= 5.5 V). As built: midpoint wire soldered to the brass rivet on the holder's linked end (outside); charger B+ soldered onto the switch's fuse-side pin (same node as the fuse output); charger GND moved from BMS B- to P-; power board GND lead soldered on the charger's GND pad, which goes 18 AWG to P- (same pad, OK). Holder: leads at the robot's right end, midpoint end at the left. Lessons: a missing fuse gave a fake 3.7 V; a badly held probe gave a fake 2.48 V; probing the buck pins side by side shorts VO+ to GND (use a far GND point).
**Next (left off here, wiring tidy was frustrating):** cells OUT while working. 1) Fix BMS (tape-insulate, hot-glue under the shelf or on the holder) and fuse holder (flat along the right wall/rear edge, one end reachable). 2) Tidy 18 AWG loops (fold + tie, twist pairs). 3) Label sensor ends, twist each 3-wire bundle, route to the Pico, cut to length. 4) Pico bundle per the table (VSYS 39, GND 38, 3V3 36, GP6-11 DRV, GP4/5 IMU, GP26 divider, GP12-15 encoders; sensor red -> R3 rail, black -> R2 rail). 5) Power-up with Pico (3V3 pin 36 ~3.3 V), then MicroPython bring-up (Claude writes the scripts).
Measured, for the CAD batch later: charger 31.2 x 21.9 mm (32.6 with USB-C) - fits the open-ended sill, sticks ~3 mm forward, check vs. the phase 2 wheel tub + shell USB port; switch is a ROUND rocker (needs ~20 mm hole; chassis panel is rectangular -> hot glue / small adapter; change the shell opening). Front Pico shelf was cut (470 uF hit it): Pico now lies flat in front of the power board; move the shelf ~2 mm forward or notch it in CAD.

**17 Nov (evening):** battery holder mounted on its shelf, battery wires zip-tied. **Switch MOVED to the back left** (not front left as in the CAD); the shell's round opening must follow it (measure its position once glued). Still to fix: wires running over the left tyre, zip-tie tails across the holder, bare switch pins (insulate), switch not yet glued.
**28 Nov - incident:** with the power board leaning forward and wire bundles pressed onto the front pin tops, the LEFT motor ran at power-up (VCC C8 R7 bridging IN2/IN1 under pressure); stopped when the board was put upright. Tudor will stop the lean; pin-top insulation (hot glue over C8/C1/C12 columns) deferred by Tudor - re-check before fitting the shelf. Divider bridge confirmed on the FRONT (wire 12 goes there).
**28 Nov - Pico photos** in `photos/pico_top.jpg` + `photos/pico_underside.jpg`: genuine Raspberry Pi Pico (RP2040, 2020 board, no Wi-Fi), standard pinout = `pico_wiring.png`. Top silkscreen shows "1", "2" and "39" next to the pads at the USB end (landmarks once the headers are on). Underside: GP labels, test pads TP1-TP6 (clear: Pico sits 7.5 mm above the shelf), 3-pin DEBUG (SWCLK/GND/SWDIO) at the far end - leave unpopulated. Headers: pins up, soldered on the underside, stubs <= 2 mm.
**18 Nov:** Pico confirmed = original **Raspberry Pi Pico (RP2040), no Wi-Fi**, bare (no headers yet) -> MicroPython firmware for "Raspberry Pi Pico". Wireless comes with the phase 2 ESP32-S3 head (see DESIGN.md §4/§9). Plan: header pins facing up + Dupont plugs at the Pico end.
**New Pico shelf (to design, small reprint, same 4 posts):** clean cutout for the 470 uF, Pico back on its 4 pegs, wider wire pass. Waiting on Tudor's measurements: (1) how far the cap's end sticks out in front of the power board's front face + height of its top above the plate; (2) anything else under the shelf area and its height; (3) are all 4 shelf posts intact; (4) Pico pins up for Dupont (recommended) or soldered wires. Plus a side photo.
**27 Nov:** the fifi folder's files were accidentally deleted on 25 Nov. All 134 were recovered from the Trash (copied back to their original paths, Trash copies left in place); CONTEXT.md is the newer version with the 17-18 Nov notes.

**Charge limiting (idea, not built):** the dock's 5 V goes through a P-MOSFET switch controlled by a Pico pin. Charge within a band of about 7.8–8.1 V so the cells don't sit at full charge. An occasional full charge over the USB-C cable lets the BMS balance the cells. (I offered to add this to DESIGN.md; not done yet.)

## 8. Working preferences (Tudor)
- Hates measuring: only measure what's critical, and design everything else to be tolerant (slots, zip ties, loose fits).
- Wants the interpretation explained before numbers are applied. When collecting measurements, **list them all first, then modify everything at the end**.
- Wants renders marked "latest version", with old versions archived in `_old/`.
- Prefers concise answers.
- **Dark mode is the default (28 Nov)** for wiring diagrams, renders and any other files Claude makes: dark background (#16181c), light text; PCBs/perfboards keep their real colours. OpenSCAD renders: use a dark colour scheme (e.g. `--colorscheme=DeepOcean`). Light versions only on request; the old light wiring diagrams are in `cad/renders/_old/*_light.png`.

## 9. Open items / next steps
- [x] Test print 1: motor/bore fits OK; revealed the 90° sensor-orientation error (fixed).
- [x] Test print 2: disc passes both sensors; wheel play fixed (bore_tol 0.08 + set-screw hole moved onto the shaft).
- [x] Print the full chassis and other phase 1 parts (6 h 04 min plate; wheels reprinted at bore_tol 0.11).
- [x] Two-piece wheel (body + disc) chosen.
- [x] Bought O-rings, M3 screws and nuts (micro-USB extension still open). Once the O-rings arrive, check their size (`oring_cs`, groove for 3 mm × ~34 mm inner diameter).
- [x] Assemble phase 1 and wire it up; Pico firmware (`firmware/fifi.py`: motors, encoder edge counting - PIO quadrature not possible with these discs, IMU, battery ADC, safety) - floor demo passed 7 Dec. Housekeeping left: glue sensors, sturdy GND wire, EEP/ULT stubs, new Pico.
- [ ] Optional ideas offered earlier:
  - a phase 1 chassis variant with bolt-on display brackets
  - writing the dock charge-limit plan into DESIGN.md
- [ ] Phase 2: once the display, speaker, amp and TCRT parts arrive, measure them (`disp_w`, `disp_t` incl. connectors, `spk_*`, `tcrt_*`, amp size and hole spacing) and update the mid deck and outer shell.

## 10. Files
- `fifi/firmware/`: MicroPython bring-up scripts (28 Nov): `test_1_basics.py` (LED, battery ADC, ULT, IMU scan + readings; never drives motors), `test_2_motors.py` (each motor both ways at 45 %, wheels off, refuses below 6.6 V).
  `test_2_motor_step.py`: non-interactive single step for mpremote: `mpremote exec "STEP='L1'" run firmware/test_2_motor_step.py` (L1/L2/R1/R2).
- `fifi/photos/`: reference photos of the real parts (Pico top + underside, 28 Nov).
- `fifi/DESIGN.md`: the original full spec.
- `fifi/cad/`: the CAD, STLs, README and renders.
- `fifi/Claude outputs/`: older renders (v1/v2 era).
- `fifi/CONTEXT.md`: this file.
