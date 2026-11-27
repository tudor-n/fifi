# fifi — desk transport robot

Small differential-drive robot with a transport box on top. It carries **closed
bottles and similar sealed items** (plus small tools) from desk 1 to desk 2,
using a short ramp to climb the ~5 cm step between them. One whole side of the
box is a 4" square touchscreen face, and its only voice is "fifi".

Source: whiteboard brainstorm (2026-10-26) and follow-up decisions:
- **Closed containers only.** No open coffee or tea. A lidded travel mug fits
  the same limits.
- **Desk 2 stays.** Dropping open drinks shrinks the ramp from ~29 cm to ~19 cm.
- **4" square display** covering one side, so the electronics are split into a
  head board and a body board (§4).

Numbers marked **[measure]** are still pending (the ATLAS request "fifi: desks,
ramp & payloads" is out; its mug questions are now moot).

---

## 1. Envelope

| Item | Value |
|---|---|
| Footprint | < 12 × 12 cm |
| Bottle well | ≥ 8 cm diameter (fits 500 ml bottles) |
| CM → robot boundary | ≈ 4 cm |
| Display side | ≥ ~10 × 10 cm (4" module is ~86 × 86 mm) |
| Rise desk 1 → desk 2 | ≈ 5 cm **[measure]** |
| Mass estimate | ~0.65 kg robot + ~0.55 kg payload ≈ **1.2 kg** |

Put the drive wheels on the centre axis so it turns in place. A 12 cm square
sweeps an 8.5 cm radius while turning, so keep turns away from the desk edge, or
chamfer the corners.

---

## 2. The ramp (the biggest hurdle)

### Angle vs. length for a 5 cm rise

| Angle | Ramp length | Horizontal run | Uphill force @ 1.2 kg | Torque per motor (Ø42 wheel) |
|---|---|---|---|---|
| 10° | 28.8 cm | 28.4 cm | 2.0 N | 0.22 kg·cm |
| 12° | 24.0 cm | 23.5 cm | 2.5 N | 0.26 kg·cm |
| **15°** | **19.3 cm** | **18.7 cm** | **3.1 N** | **0.33 kg·cm** |
| 20° | 14.6 cm | 13.7 cm | 4.0 N | 0.43 kg·cm |

**Target: 15°.** With closed containers, tipping sets the limit, not spilling:

- **Tipping:** with CM 4 cm from the rear contact, the robot tips backwards at
  atan(4/h): 26.6° if the CM is 8 cm high, 21.8° if it is 10 cm high (a tall
  bottle). 15° leaves margin for acceleration on the ramp.
- **Traction:** you need roughly μ × (share of weight on the drive wheels) > tan θ.
  At 15° that is 0.27, which TPU tyres or O-rings on wood or laminate clear.
  Hard PLA wheels will not.
- **Motors:** the 0.33 kg·cm per motor is well under the N20's ~1.5–2.5 kg·cm
  stall torque.

### The real trap: losing traction at the bottom of the ramp

Two drive wheels plus a caster in front and a caster behind make four rigid
contact points. At the **concave** bottom transition, the front caster is already
on the ramp and the rear caster is still on the flat, so the chassis bridges the
dip. The drive wheels in the middle then hang and spin. (The convex top
transition is harmless; it only rocks the robot onto the drive wheels.)

Fixes, pick ≥ 1:
1. **Spring-loaded casters**: print PETG flexure mounts so the casters always
   give way before the drive wheels lift. This is the preferred fix.
2. Set the drive wheels 1–2 mm lower than the casters.
3. Round off both ramp transitions with a large radius (≥ 10 cm), or use 2–3
   short facets instead of one sharp kink.

Also check **breakover**: with a 10 cm wheelbase and 1 cm belly clearance, the
breakover angle is ≈ 22°, so a 15° crest is OK. Test it on the real ramp.

### Ramp features
- **Side rails** 1.5 cm high, with a channel ≈ 1 cm wider than the robot on each
  side. The robot then can't drive off the ramp sideways, and you don't depend on
  cliff sensors there.
- **Funnel-shaped entry** at the bottom, so dead-reckoning drift of a cm or two is
  absorbed.
- **Grip surface**: 25 mm anti-slip tape.
- **Hook lip** over desk 2's edge **[measure edge thickness]** so the ramp can't
  slide back.
- Print it in 2 dovetailed PLA sections, or cut it from 6 mm plywood.
- **[measure]** the desk gap and the free run on desk 1. If there's no room for
  ~19 cm, the fallback is a single-desk fifi with no ramp.

---

## 3. Not falling off the desk

Layered, so no single failure drops it:

1. **Cliff sensors**: 3–4 downward-facing **VL6180X** ToF sensors (0–10 cm range,
   unaffected by desk colour), two at the front corners and one or two at the
   rear. Use XSHUT pins to give them separate I²C addresses. Mount them ≥ 3 cm
   ahead of the wheel contact. Stopping distance at 25 cm/s with 2 m/s² braking
   ≈ 1.6 cm, plus ~0.5 cm of loop latency.
2. **Threshold** of about +1.5 cm over the nominal floor distance. A sensor 2.5 cm
   ahead of the wheel only sees about +0.7 cm extra at the 15° crest, so the ramp
   doesn't trigger a false cliff. No special "ramp mode" is needed.
3. **Geofence in software**: each desk is a rectangle in the odometry frame, and
   targets outside it are refused.
4. **IMU pitch/roll watchdog**: if the robot tilts unexpectedly (> 20° off the
   ramp, or any roll), it stops the motors.
5. Edge detection and braking run on the **body board** (§4), independent of the
   display, the UI and Wi-Fi.
6. **Emergency braking is capped at ~2 m/s².** An upright 500 ml bottle tips
   inside a loose well at ~3 m/s², and the robot tips forward at ~4 m/s².

---

## 4. Electronics

### Architecture: head + body

The 4" 480×480 panel uses a parallel RGB interface that takes ~20 GPIOs. That
leaves one ESP32-S3 too few pins for the motors and sensors, so the work is
split across two boards:

- **Head: a 4" ESP32-S3 display board** (Guition/Sunton ESP32-4848S040 or
  Waveshare ESP32-S3-Touch-LCD-4). It runs the face, the touch buttons, the Wi-Fi
  web UI, mission logic and the voice (if the board exposes I²S pins; otherwise
  the voice moves to the body).
- **Body: a Raspberry Pi Pico (RP2040).** It runs the motors, encoders (read with
  PIO), cliff sensors, IMU, button, bottle sensor, battery reading, odometry and
  the safety loop.
- **Link:** UART. The head sends commands such as "go to desk 2" or "teach
  start", and the body reports its pose, battery level and events (cliff,
  bottle placed or taken, docked).

If the head crashes or Wi-Fi drops, the body still brakes at edges and stops the
motors when commands stop arriving.

### Power

- **2S 18650 pack with BMS** (7.4 V, ~3000 mAh), mounted low and against the
  wall opposite the display to balance it.
- **Motors** run straight off the pack via the DRV8833, with PWM capped at ~80%
  to stay near their 6 V rating.
- **5 V 3 A buck converter** for the head, the Pico, the sensors and the amp.
- **Charging:** a 2S USB-C charger board, so the dock supplies plain 5 V.

2S replaces the earlier 1S idea. A 1S boost module (~1–2 A at 5 V) could sag
under the motors straining on the ramp plus the display backlight (~1–1.5 W)
and the ESP32's Wi-Fi current spikes, and reset the ESP32.

---

## 5. Parts list & cost

Rough AliExpress-level prices; shipping and customs not included.

### Brains

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| 4" 480×480 ESP32-S3 touch display board (ESP32-4848S040 or Waveshare ESP32-S3-Touch-LCD-4) | 1 | Head. Check exposed GPIO / I²S before buying. | 20–40 |
| Raspberry Pi Pico (RP2040) | 1 | Body. | 4–6 |

### Drive

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| N20 gearmotor, 6 V ~200 rpm, magnetic encoder | 2 | Pololu Micro Metal HPCB 100:1 is the upgrade (+~€45). | 5–7 each |
| DRV8833 dual motor driver | 1 | TB6612FNG works too. | 2 |
| Wheels Ø40–42 mm | 2 | Printed PLA hubs + TPU tyres or rubber O-rings. | — |
| Ball caster, ~12 mm metal ball | 2 | On PETG flexures (§2). | 2 each |

### Sensors

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| VL6180X ToF breakout | 3–4 | Cliff sensors (§3). | 3–5 each |
| IMU: ICM-42688 / LSM6DSOX, or BNO085 | 1 | The BNO085 does sensor fusion on-chip (simpler firmware); the cheap ones are fine. | 5–20 |
| TCRT5000 IR sensor or microswitch in the well floor | 1 | Bottle placed / taken. | 1 |
| 12 mm tactile button | 1 | Short press: other desk. Long press: home. | <1 |

### Voice

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| MAX98357A I²S amp | 1 | | 2–3 |
| Speaker, 20–28 mm, 8 Ω 1 W | 1 | | 1–2 |

### Power

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| 2S 18650 pack with BMS, ~3000 mAh | 1 | | 10–15 |
| 2S USB-C charger board (IP2326-class, 5 V in) | 1 | | 2–3 |
| 5 V 3 A mini buck (MP1584 or Pololu D24V22F5) | 1 | | 2–8 |
| Main switch + 3 A fuse | 1 + 1 | | 2 |
| Resistor divider → Pico ADC | 1 | Battery level. | — |

### Dock

| Part | Qty | Notes | ~€ |
|---|---|---|---|
| Magnetic pogo connector pair, 2-pin | 1 | Or plain pogo pins with copper pads. | 2–4 |
| Neodymium magnets 6×3 mm | 4 | Pull fifi onto the same spot every time (§6). | 2 |
| 5 V 2 A USB-C supply + USB-C breakout | 1 | | 5 |

### Ramp, materials, small parts

- **Ramp:** anti-slip tape (€5–8); optional 6 mm plywood (€0–5).
- **Filament:** ~400 g PLA (shell, ramp, lid, bezel), ~200 g PETG (frame,
  flexures, bottle well, display bracket), ~30 g TPU 95A (tyres).
- **Small parts** (€10–20): M2/M2.5/M3 screws and heat-set inserts, JST-PH/XH
  connectors, silicone wire (22 AWG power, 26 AWG signal), perfboard, a
  220–470 µF capacitor at the motor driver, 100 nF capacitors across each motor's
  terminals.

### Cost summary

| Group | ~€ |
|---|---|
| Brains | 24–46 |
| Drive | 16–20 |
| Sensors | 15–41 |
| Voice | 3–5 |
| Power | 16–28 |
| Dock | 9–11 |
| Ramp | 5–13 |
| Small parts | 10–20 |
| **Core build** | **~100–185** |
| Spares (1 VL6180X + 1 N20) | 8–12 |
| Filament used (from spools you own) | 10–15 |
| **Total** | **~115–210** (realistic mid-range ≈ 130) |

**Cheapest sensible build (≈ €115):** Guition display board, cheap IMU, generic
N20s, O-ring tyres, printed ramp. If you have no TPU, a spool adds €20–25;
O-rings avoid that.

**Order timing:** buy the wheels and ramp material only after the desk-gap and
free-run measurements are in. Everything else can be ordered now.

---

## 6. Navigation ("simple algorithm")

- **Teach & replay**: drive the route once by hand from the UI, record waypoints
  in the odometry frame, then replay them. Odometry comes from wheel encoders
  plus IMU heading.
- **Calibration = docking.** Every trip starts and ends at the dock, which resets
  the pose to (0, 0, 0°). This is the "calibration system" from the whiteboard.
  Drift only accumulates over one leg.
- **Ramp segment**: the rails take over guidance. Drive straight at a fixed slow
  speed until the IMU pitch returns to ~0°, then re-zero the pitch and continue.
- **Optional later:** a small strip of tape or an ArUco marker at the ramp foot
  and the delivery spot for an absolute fix.

### Motion profile
- Jerk-limited S-curve.
- Normal: a ≤ 1 m/s², v ≤ 25 cm/s.
- Ramp: v ≤ 10 cm/s at a constant speed, no stopping halfway.
- Emergency stop: ≤ 2 m/s² (§3).

---

## 7. Payload & materials

- **Bottle well:** a snug PETG well, so a tall bottle can't rock or build
  momentum when braking. Line it with a thin TPU or felt strip.
- **Condensation:** cold bottles sweat, so keep the well floor sealed (no holes
  into the electronics) and give it a small drip lip.
- **Inserts:** swappable PETG inserts for a bottle and a tool tray, so the CM
  stays centred and items can't slide.
- **Display face:** recess the glass 1–2 mm behind a dark PLA bezel so it
  survives bumps, and hold the board with a PETG bracket inside. It weighs
  ~60–80 g, so the battery goes on the opposite wall.
- **Material rule:** PLA outside (shell, lid, bezel), PETG inside (frame,
  flexures, well, brackets), TPU for the tyres.

---

## 8. Personality

States drive both the face (two large animated ovals on the 480×480 screen,
drawn with LVGL) and the voice, from one "fifi" recording:

| Event | Eyes | Sound |
|---|---|---|
| Boot / undock | open + blink | "fifi" normal |
| Bottle placed | happy squint | "fifi" ↑ pitch, fast |
| Climbing ramp | determined (flat lids) | short low "fi" |
| Arrived | wide + bounce | "fifi-fi!" |
| Bottle taken | heart / closed happy | "fifi" ↓ soft |
| Cliff / blocked | wide + shake | "fi?!" stutter |
| Low battery | droopy | slow low "fiii…" |

Pitch and speed shifts of a single sample are done on the ESP32 (resample + I²S).

---

## 9. Control interface

- **Web app** served by the head board over Wi-Fi, with a WebSocket for live
  state. Open it on a phone or desktop, and add it to the home screen as a PWA.
- **One-tap missions:** "Bring to desk 2", "Come to desk 1", "Go home".
- **Manual drive** (joystick) with **body-side cliff override**: you can't drive
  it off the edge even by hand.
- **Teach mode:** record or replace a route.
- **Status:** battery, bottle present, pose on a mini map, sensor health.
- **On the robot:**
  - Touch the face: a double-tap or a swipe shows mission buttons over the eyes.
  - Physical button: a short press sends it to the other desk, a long press
    sends it home.
  - No phone needed for either.

---

## 10. Open questions

- Is my reading of "≈ 4 cm CM–RB" right (centre of mass → robot boundary)?
- What does "calibration system written in p…?" on the whiteboard say?
- Should the lid be motorised, or manual/optional?
- Pending measurements: desk rise, gap, free ramp run, edge thickness, desk
  surface, bottle size, heaviest load, route lengths.

## 11. Suggested build order

1. Rolling chassis: motors, encoders, casters with flexures, the battery and
   the Pico. Prove the ramp climb with dead weight, and test the concave
   transition first.
2. Cliff sensors + IMU safety loop on the Pico, tested on desk 1's edge with a
   cushion below.
3. Odometry + dock + teach/replay.
4. Head board: UART link, then the web UI.
5. Box and bottle well, bottle sensor, face, voice.
