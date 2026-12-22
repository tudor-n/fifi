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
2. Hold BOOTSEL while plugging in USB: MicroPython 1.29.0, then boot.py, updater.py, voice/ and the deploy.txt files. No main.py that drives.
   Do this BEFORE mounting: BOOTSEL ends up underneath.
3. Pin 36 to 38: about 3.3 V. Unplug.

## C. Mounting
- Flat, it does not fit: the USB socket hits the white bracket and a chip-side part may hit the post (CAD check, 22 Dec).
- Raised **4 mm** it clears the bracket, post, caster, deck and display. The M1.7x6 screws are then too short for a loose spacer, so the
  bracket gets a new small print with raised pads. Final height after measurement B1.
- Tape over the caster screw heads under it: the chip side now faces them.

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
