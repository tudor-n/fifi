# Putting in the new Pico H

Map: `cad/renders/pico_h_wiring.png`. It goes in **chip side down**, pins up, USB end to her LEFT as now. The two pin rows swap sides.
**Go by pin number, never by the old spot.** The old spot of the red 5 V wire is GP1 on the new one: that would kill it.

## A. Before it arrives
1. Switch off, charger and USB out. The old Pico is still in, so every wire is still where it belongs: **tape a label on each one now**
   (names from the map). Red and orange are already off: label them 5V and 3V3, keep them taped.
2. Photo of both rows from above.
3. Which pin is the display's ground on: 3, 8 or 33? All are ground; on the new Pico it goes to 8.

## B. New Pico alone, on the PC (no wires)
1. Measure how far these stick out from the board, chip side: the USB socket, and the small debug plug at the other end (if it has one).
2. Hold BOOTSEL while plugging in USB, copy MicroPython 1.29.0 (RPI_PICO-20260824-v1.29.0.uf2, micropython.org) onto the drive that appears.
   Then `tools/new_pico.py`: tests every pin, loads everything except main.py, checks it. **DONE 28 Dec: all pins ok, 14 files loaded + checked, link starts.**
   Do this BEFORE mounting: BOOTSEL ends up underneath. main.py goes on last, over WiFi (`tools/fifi.py body`).
3. Pin 36 to 38: about 3.3 V. Unplug.

## C. Mounting (28 Dec: `cad/print_pico_h_mount.stl`, picture `cad/renders/pico_h_mount.png`)
- Raised 4 mm, chip side down: the micro-USB ends up at the old height. Clear of everything in the CAD, also the new display holder.
- **USB end:** new bracket instead of the white one, same M3x10 into the front-left post, 2 x M1.7x6 down through the Pico.
- **Other end:** the small foot stands on the front-right post, peg in its screw hole, flat side towards the white debug plug; 1 x M1.7x6.
- Tape over the caster screw heads under it: the chip side now faces them.

## Status 28 Dec
- Old Pico is OUT. Bare, it still beeps 3V3 (36) to GND (38): **the short is in the old Pico**, not in her wiring. Most likely cause (owner): the ~6.7 V from the motor
  driver's EEP on its GPIO pins. That killed GP10/11/21 by 7 Dec; the weakened chip then failed on 22 Dec. Fits, can't be proven.
- From the owner's photo before removal (front row, then back): green 22, blue 24, brown 25, grey 29, dark 31, black 38 | yellow 7, purple 6, grey 5, white 4, green 9.
  Empty in the photo: 8, 21, 23, 26 (XF, A-GND, XR wires already off or elsewhere). The taped white + grey pair = EEP/ULT, stays taped.
- Not known yet: are the wires labelled; where D-GND sat.

## Pin change, 28 Dec
**IMU SDA (purple) = pin 34 (GP28), IMU SCL (yellow) = pin 27 (GP21)**; 6 and 7 stay EMPTY (the wires pulled too much). In `firmware/fifi.py` as IMU_SDA / IMU_SCL.
Right wheel sensors have grey (19) and orange (20) plugs. Current maps: `cad/renders/pico_h_plug.png`, `pico_h_from_to.png`; `pico_h_wiring.png` is the older plan.
**Motors and amp traded places:** driver IN1-IN4 = pins 22, 24, 25, 32 (GP17, 18, 19, 27); amp BCLK, LRC, DIN, GND = pins 9, 10, 11, 13 (GP6, 7, 8, GND). 12, 13 and 23 stay EMPTY: the amp's GND comes from a GND splitter (owner, 28 Dec), like its 5 V, so the "13 amp GND" in the diagrams is not used.
**Distance sensors (edge test, 28 Dec):** pin 21 = her LEFT corner, pin 26 = RIGHT corner, pin 29 = FRONT. Front and left were swapped; fixed in software, no wire moved.
Wherever the sections below give other pins for the IMU, driver, amp or distance sensors, these ones win.
The new Pico was loaded BEFORE these changes. `updater.py` changed too (USB only): `tools/new_pico.py --wired`, with NO red (39) and NO orange (36) connected.

## D. Wires off the old Pico, meter checks (black probe on the charger's GND pad)
Switch off, everything unplugged:
1. All wires off, the ends apart and not touching anything. White/grey from the motor driver (EEP, ULT) stay taped for good.
2. Beep: 3V3 to GND: none. 3V3 to 5V: none. GND wire to the charger's GND pad: beeps, also while you wiggle the charger joint.
3. Reach: the wires for pins 1-20 must reach ~18 mm further forward. Too short = an extension jumper, never a tight wire.
Then switch on, wheels off the desk, only the probes touching:
4. 5V: 5.0-5.2 V. BAT: about 2.4-2.7 V. All others: under 3.6 V. Anything higher does not go on the Pico. Switch off.

## E. Plugging in (switch off)
1. In the order of the map: grounds, signals, motors. Then read every label against its pin number once more.
2. 3V3 on pin 36, then 5V on pin 39 (40 at the USB end stays empty, 37 too).
3. Beep: 39 to 38 none, 36 to 38 none (a short chirp is fine).
4. Wheels off the desk, switch on: 39 = ~5 V, 36 = ~3.3 V, nothing warm after 30 s. Otherwise switch off at once.
5. Display wires on 4 and 5 are back too. Then: IMU, 3 distance sensors, wheel sensors, sound, link, WiFi update on battery. Shell last.
   With the Pico's USB in, the switch must be ON.
