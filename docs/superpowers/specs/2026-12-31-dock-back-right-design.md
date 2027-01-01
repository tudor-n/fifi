# Docking at the back-right corner (design)

31 Dec 2026. Approach chosen by the owner in chat: line up by the desk's edge. Short design + build plan in one file.

**Why:** she starts from the printed dock and parks in it again. First a test (out and back in on the bare desk), later
"go to the dock" from anywhere on the map.

**Where:** the dock is taped at the BACK-RIGHT corner (seen from the front), she comes out facing the front. Dock's back level
with the back edge, its side level with the right end. Docked centre: 73 mm from the back edge, 88 mm from the right end.
Dock frame used in the code: docked = 0, 0, heading 0; x = out of the dock, y = her left = towards the right end (edge at y 88).

## Approaches
- Wheel counts only: enough for a short trip, not after the mat, long trips or getting stuck.
- **Desk edge (picked):** both front corner sensors find the right end: a fresh sideways position every time.
- Rear sensor: needs new wiring.

## The test
1. Out 280 mm, turn right 90, 40 mm along the desk, turn 180. (First run, 31 Dec: 200 and 150 hit the monitor.) Turned > 8 deg off a straight = stop.
2. Back at 100 mm/s to 38 mm before where the edge should show, then 40 mm/s until both corners have seen it (one is enough at the limit).
   Nothing seen 10 mm later than expected = stop. Counted and measured position > 20 mm apart, or she stands > 5 deg crooked = stop.
3. Back up to y = 0, turn to heading 0 (left corner swings over the edge on purpose: corner guards off for this turn only;
   wheels and casters stay on the desk).
4. Reverse 70 mm/s to the funnel, steering onto the dock's line, then 50 mm/s in and up to 55 mm past the stop by the count (owner, 31 Dec:
   just push, no "did I feel it" checks or retries; they gave false alarms). Tail drops off the desk = stop and forward 60 mm.

Start: a tap on her face. A touch or the phone's Stop while she moves stops her (Remote.tick()).
Every run logs: edge by count vs by sensor, each corner's crossing, twist, where the back stop was felt.

**Not in the test:** the mat, the map, charging. **Failure even if it works:** a silent miss that pushes her over the back edge.

## Build
- `firmware/dock.py`: `out(f, p)`, `edge(f, p)`, `back_in(f, p)`; p = anything with x, y, h, odo(f), home() = remote.Remote,
  so "go to the dock" can use the same code later.
- `firmware/main_dock_test.py`: waits for a tap, runs it, logs to `dock_log.txt`.
- `tools/fifi.py body --main FILE`: puts another main program on her for a test.
- `tools/test_dock.py`: simulator + walls of the dock. Normal run; many random runs (dock placed up to 4 mm off, wheel slip,
  gyro error, soft edge readings); no edge seen; dock gone; touched on the way. Never off the desk, never "docked" when she isn't.

## Later: "go to the dock"
Fixed dock pose per map (agreed with the map session), drive near it, edge check on the right end AND the back edge, then `back_in`.

## To the dock from anywhere (31 Dec, night)

Each map has one dock spot (mapdef's `dock`). `h,mode` on the phone = `map_dock()`: she plans to 280 mm in front of it, 60 mm to her right, with +16 in
the path's mode and two more points (280 mm in front of the docked place, the docked place). `dock.park()` takes over there. "a,3" = she stands in it,
"a,4" = it is where she stands (a change of the map like any save: rev + 1). Her place may be 60 mm off sideways and 90 mm in depth, 9 deg turned.
Tests: `tools/test_map_dock.py`. On her since 31 Dec, late; not driven yet.
