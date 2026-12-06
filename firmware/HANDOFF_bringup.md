# Handoff: fifi Pico bring-up (for a Claude Code agent on Tudor's PC)

_Written 28 Nov 2026. Read `CONTEXT.md` (repo root) first: it is the full project state. This file is the task._

## The situation in 5 lines
- fifi is a small 2-wheel desk robot (Tudor's). Body board = **Raspberry Pi Pico (RP2040, no Wi-Fi)**, MicroPython.
- Phase 1 hardware is wired: motors (DRV8833), power board, IMU (MPU-6500 class, I2C), battery divider. The 4 encoder sensor **signal** wires (yellows -> GP12-15) are **NOT connected yet**: skip anything encoder-related.
- The Pico is currently **loose** (on cardboard, not mounted); its 3D-printed brackets are still printing.
- MicroPython is probably **not flashed yet**. Two test scripts exist: `firmware/test_1_basics.py`, `firmware/test_2_motors.py`.
- Tudor is on Linux; the project is `~/dev/fifi` (a git repo). He prefers short answers, dark-mode files, and being told the interpretation before changes.

## Your job, in order
1. **Tools.** Install `mpremote` (`pip install --user mpremote` or pipx). Make sure Tudor's user can open the Pico's serial port (`dialout` group; if you add it, he must log out/in - tell him). Thonny is optional; use mpremote yourself.
2. **Human checks first - ask Tudor and WAIT for his readings** (you cannot measure; never skip these):
   - **Check B** (Pico NOT plugged onto the wires, cells in, switch ON), black probe in wire 2's Dupont end: wire 1 ~5.0-5.2 V, wire 3 ~0 V, wire 12 ~2.2-2.7 V; wheels must not move. Anything else -> stop and diagnose with him.
   - Then he plugs wires 2, 3, 4-12 onto the Pico and **wire 1 (red, pin 39) last**, switch OFF. Ask him for a **photo from above** saved to `photos/` and read it: check against the pin map below (pins 37 and 40 must be empty).
   - **Check C** (switch ON, wheels off the table): Pico pin 36 ~3.3 V, 3.3 V rail ~3.3 V, nothing warm after 30 s, wheels still. Switch OFF.
3. **Flash MicroPython.** Download the stable RPI_PICO firmware (currently `https://micropython.org/resources/firmware/RPI_PICO-20260824-v1.29.0.uf2`; NOT the Pico W build). Tudor holds BOOTSEL while plugging the USB in; copy the .uf2 onto the `RPI-RP2` drive. Verify with `mpremote connect auto exec "import sys; print(sys.implementation)"`.
4. **Run `firmware/test_1_basics.py`** (`mpremote connect auto run firmware/test_1_basics.py`), switch ON for a real battery number. It never drives the motors. Expected: battery ~7-8.4 V (switch on), ULT "ok", IMU found at 0x68/0x69 with WHO_AM_I 0x70/0x71/0x73, one accel axis ~ +/-1 g when still. If the IMU is not found: check wires 10/11, the 3.3 V rail, then consider NCS (see notes).
5. **Motor test** - `test_2_motors.py` uses `input()`, which does not work through `mpremote run`. Write a **non-interactive variant** (e.g. `firmware/test_2_motor_step.py` that runs ONE step chosen by a constant or argument) keeping **all** its safety logic: battery check >= 6.6 V before anything, duty <= 0.45 for the test (hard cap 0.80), <= 1.5 s, stop on ULT low, `finally:` all PWM 0 and EEP (GP10) low. Before **each** step ask Tudor: wheels off the table? switch ON? Then run it and ask him which wheel turned and whether that would roll the robot FORWARD (towards the display) or backward. Record the result per step.
6. **Report and record.** Summarise results to Tudor in a few lines. Add a dated status note to `CONTEXT.md` section 0 (results, motor direction map: which GP pair drives which wheel and which way is forward). Commit with git (short message). Do not edit CAD files.

## Safety rules (non-negotiable)
- Never energise the motors unless Tudor has just confirmed **wheels off the table** and the **battery switch is ON**. On USB alone the driver gets ~4 V back-fed through the buck (the driver LED glows dimly - normal) - never run motors that way.
- Only these Pico pins may be outputs: GP6, GP7, GP8, GP9 (motor IN1-4, PWM), GP20 (driver sleep/EEP; was GP10 until 7 Dec - GP10 and GP11 are shorted to GND, never use them), GP25 (LED). GP21 is an input (driver fault, pull-up; GP11 until 7 Dec - that pin is shorted to GND, never use it). GP4/GP5 = I2C0. GP26 = ADC. Never drive GP12-15 (sensor inputs) or anything else.
- PWM duty never above 0.80 (2S pack on 6 V motors). Short runs only.
- If anything unexpected happens (motor moves when it shouldn't, fault, heat, smell): run a stop (all four motor pins 0, GP10 low), tell Tudor to switch off, and diagnose before continuing. Known past issue: with the power board pushed forward, wire bundles pressed onto the driver's front pin tops bridged VCC to IN2 and the left motor ran - check the board is upright and the female Dupont ends aren't touching anything.

## Pin map (Pico <- board)
| Wire | From (power board) | Pico pin | GPIO |
|---|---|---|---|
| 1 red | buck VO+ (C12 R9), 5 V | 39 | VSYS |
| 2 black | GND rail R2 | 38 | GND |
| 3 orange | IMU VCC stub C2 R1 (= 3.3 V rail via jumper) | 36 | 3V3(OUT) - the Pico feeds the rail |
| 4 / 5 green | DRV IN1 (C8 R9) / IN2 (C8 R8) - LEFT motor | 9 / 10 | GP6 / GP7 |
| 6 / 7 blue | DRV IN3 (C8 R5) / IN4 (C8 R4) - RIGHT motor | 11 / 12 | GP8 / GP9 |
| 8 white | DRV EEP (C1 R4) | **26** | **GP20** (was 14 / GP10 - shorted, 7 Dec) |
| 9 grey | DRV ULT (C1 R9), fault, optional | **27** | **GP21** (was 15 / GP11 - shorted, 7 Dec) |
| 10 purple | IMU SDA (C5 R1) | 6 | GP4 |
| 11 yellow | IMU SCL (C4 R1) | 7 | GP5 |
| 12 brown | divider middle (C10 R5 = C11 R5, front) | 31 | GP26 / ADC0 |
| 13-16 | sensor yellows L-A, L-B, R-A, R-B | 16, 17, 19, 20 | GP12-15 (NOT CONNECTED YET) |
Pins 37 (3V3_EN) and 40 (VBUS): always empty. Diagrams: `cad/renders/pico_wiring.png`, `divider_wire12.png`, `motor_wiring.png`, `sensor_wiring.png`.

## Useful facts
- Battery: 2S 18650 (Samsung 25R), BMS, fuse, switch. Divider 100k/47k: `Vbat = Vadc * 147/47`. Full 8.4 V, stop missions below ~6.8 V.
- IMU board: MPU-9250/6500/9255 breakout, I2C0 GP4/GP5, has its own pull-ups. Its 10-pin header ended up **reversed** on the board and was rewired on 28 Nov (VCC/GND now correct). NCS and FSYNC, AD0, INT, ECL, EDA are unconnected; if I2C finds nothing even with good wiring, NCS may need tying to 3.3 V (ask Tudor before any soldering).
- Motors: N20 6 V ~200 rpm, no Hall encoders (DIY optical encoders come later: 24-slot disc, 2 x TCST2103 per wheel, quadrature, internal pull-ups).
- Next stages after this (not yours unless Tudor asks): connect the yellows, encoder test + tune sensor B (00-01-11-10), glue sensors, mount the Pico on its brackets, floor drive, then the 15 degree ramp.
