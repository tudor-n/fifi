# Desk-edge route: reliable every trip (design)

Date: 8 Dec 2026. Status: agreed in conversation; awaiting the owner's approval of this document.

## Intent and why

The desk-edge route on desk 1 is **the basis of all of fifi's trips**: every errand will run along it. The owner wants
to prove it works **every time**, not once. Today (8 Dec) three runs showed what's in the way:

- the front leg must pass a **keyboard that leaves only 1-2 cm spare** in total beside her 118 mm body, right on the
  front edge (open drop, no walls anywhere);
- at 280 mm/s her **front caster jams at the mat edge** (wheels spin, she doesn't move); at 420 mm/s she climbs it, but
  then drifted toward the front drop and **hung over the edge with the motors running; she did stop eventually,
  but far too late**.

## The route (desk 1, as the owner stands at the front, facing the wall)

- Desk 1: 600 mm deep (left and right edges), 1396 mm wide (front edge). No walls: open drops on every side.
- Desk mat: 2-5 mm thick, on the front strip from ~250 mm to ~1140 mm from the desk's left end; her front-leg path is
  fully on it. Its long edge is not under her wheels.
- Keyboard: solid, does not slide; starts ~510 mm from the left end, beside the front-leg path; with her driving
  right at the front edge there is ~1 cm free between her and the keyboard. Its length along the edge and its
  front-edge profile are not measured yet.
- Route (`firmware/main_edge.py`): start at the back-left corner facing the front -> drive to the front-left ->
  LEFT 90 (the desk's right is HER left) -> front leg to the right end -> LEFT 90 -> drive to the back-right ->
  turn 180 -> the same way back -> turn 180 -> home. Current insets: 120 mm (path centre line) from the left,
  right and back edges; front leg 64 mm (half-width 59 + 5 mm).

## Goals

1. **Home bay** at the back-left corner gives every trip an exact, square start and an exact park.
2. **Mat crossing** that climbs every time and doesn't carry a twist into the keyboard stretch.
3. **Keyboard stretch** driven slowly enough to pass with ~5 mm each side.
4. **Fast hang/edge stop**: if a wheel goes over the edge, motors off within ~0.2 s, not seconds.
5. **Measure, don't guess**: a repeatability test decides whether the tight line is safe without extra sensors.

## Non-goals

- Cliff sensors, the dock's charging contacts, the display head: phase 2 (the bay is shaped so it can become the
  dock later).
- Curved corners: corners stay exact 90 deg pivots (tested and accurate).
- Desk 2 and the lift.

## Anti-goals (it fails even if it "works")

- Passing the keyboard on a lucky run without knowing the real sideways spread.
- A safety check so jumpy it stops her on the mat crossing (that tips her nose-up ~7 deg).
- Anything that needs the owner to place her by hand precisely before each trip.

## Constraints

- Body 118 x 118 mm, wheels on the centre axis (track 107 mm), wheel outer face 0.5 mm inside her side; base plate
  underside 10 mm above the floor, 3 mm thick; ball casters (12.7 mm balls) on the centre line at x = +/-41 mm,
  sprung flexures. Pivot sweep radius ~83 mm.
- Motor duty cap 0.80 on 2S; top speed ~520 mm/s at 0.80; braking from ~480 mm/s takes 11-14 mm.
- Sensing today: wheel encoders (edge counting, 96/turn, direction from the command), MPU-6500 gyro+accel (DLPF
  41 Hz, heading on the gravity "up" axis, ZUPT at stops). No cliff or distance sensors yet.
- Safety today (`fifi.py`): tilt > 0.42 g for 0.25 s, wheel can't follow (> 60 counts), stall, battery sag.
- Never use GP10, GP11, GP21 (dead). EEP/ULT not connected to the Pico.
- Owner catches her during tests; every physical run needs the owner's explicit go.

## Approaches considered (for the keyboard stretch)

| Approach | Trade-off | Decision |
|---|---|---|
| **Crawl, no new sensors**, made exact by a square start (bay) and a stop-and-straighten after the mat climb | Cheapest; works only if her real sideways spread is within ~+/-5 mm | **Chosen**, gated by the measurement test |
| Side-looking distance sensor (VL6180X) holding a set gap to the keyboard | ~1 mm reference exactly where it is tight; new part + bracket | Fallback if the spread is too wide |
| Ride with one wheel in the keyboard's front slope, leaning in (self-centring groove) | Frees ~1 cm and gives a physical guide; tilts her toward the drop, needs the keyboard profile | Fallback; keyboard doesn't slide (good), profile unmeasured |
| Printed curb along the front edge | Bulletproof; eats part of the 1-2 cm, permanent on the desk | Rejected for now |

Pure dead reckoning with a hand-placed start was estimated at about +/-1.5 cm at the keyboard (start squareness
1 deg = ~15 mm over ~85 cm; start position a few mm; gyro heading ~+/-5 mm; climb kick unknown): not enough.

## Decided

### 1. Home bay (printed, back-left corner)
- U-shaped bay open toward the front, inner width ~1 mm over her 118 mm, a back wall ~15 mm tall (her base plate's
  back edge at 10-13 mm is what touches; casters are well inside).
- It hooks over the desk's back and left edges with lips, so it is square to the desk by construction.
- Its position sets her start: path centre line 120 mm from the left edge (or whatever the route needs).
- Shaped so phase 2 can add the dock's contacts to the same bay; assume the contacts go on her back face
  (she backs in). *(Builder's call.)*
- The back and left edges are open (no wall), so the lips can hook over both.
- No-print stopgap: two strips glued to the desk as an L corner.

### 2. Squaring at start and park (firmware)
- Trip start: reverse slowly into the bay until she stops moving, push gently ~0.5 s more (flat back against the
  wall squares her), then zero the heading and position, then calibrate/start.
- Trip end: back into the bay the same way to park (errors of the trip wiped out before the next one).

### 3. Mat crossing (firmware)
- The leg knows (from the wheel counts) where the mat edge is; she is at ~420 mm/s about 10 cm before it.
- The accelerometer feels the bumps: front caster at the edge, then both wheels ~4 cm later.
- **As soon as both wheels are up: brake at once** (stops within ~2 cm), **straighten** to the exact heading with
  the gyro, then go on at crawl speed. The rear caster is still below the step at that moment (nose-up ~7 deg).
- If the bumps never come (wheels spinning / stalled at the edge): stop, don't drive on blind.
- Leaving the mat (step down): just slow a little, no stop.
- Both directions (out: climb near 250 mm from the left end; back: climb near 1140 mm).

### 4. Sideways tracking (firmware)
- Integrate the heading error times distance driven into a sideways-offset estimate on straight legs; steer it back
  out (or correct it at the post-climb stop). Catches twists the gyro sees; can't see a pure sideways slide.

### 5. Keyboard stretch
- Crawl at ~100 mm/s past the keyboard, back to normal speed after it.

### 6. Fast hang/edge stop (firmware, until cliff sensors exist)
- The owner saw her hang over the edge with the motors running; she stopped eventually, but much too late.
- New check reacting in ~0.2 s. Leading idea: a **sideways roll** check (a few degrees), separate from nose-up pitch
  so the mat crossing doesn't trigger it; alternative signal: gyro yaw vs wheel-difference mismatch.
- The run-3 log only has one summary line per move (no IMU trace), so the threshold comes from the owner's account
  of the hang plus a **logged raw IMU + wheel trace** (new logging mode; staged hang held by hand if the owner agrees).
- Also find which existing check finally stopped her and why it took so long.

### 7. Measurement before the tight line
- Run the front leg 5 times **on the real tight line, including the mat climb and stop-and-straighten**, starting
  from the bay, with the **keyboard moved away** for the test (the 120 mm line would drive into it, and a different
  line would cross the mat differently). Tape marks where the keyboard's front edge was; the owner marks where her
  side passes it each time. *(Builder's call.)*
- Spread within +/-5 mm: move to the tight line. Wider: pick the side sensor or the keyboard groove, sized from the
  measured spread.

## Left to the builder

- Bay CAD details (wall heights, lip shape, fit to the desk edges, print orientation, material).
- Exact bump-detection signal and thresholds (from logged accel data on a few crossings).
- Squaring push duty and duration; how "stopped moving" is detected.
- Crawl speed fine-tuning; where exactly the crawl starts and ends (needs the keyboard length).
- Sideways-tracking gain and when it corrects.
- Order of work, provided the hang-stop check comes before any more edge runs.

## Open measurements (owner)

- Keyboard length along the edge (start ~510 mm from the left end).
- Bay: desk edge thickness / shape at the back-left corner (for the lips).
- Keyboard front-edge profile (only if the groove fallback is needed).
