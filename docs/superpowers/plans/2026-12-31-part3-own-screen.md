# Part 3: Her Own Screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status: waits for the owner's OK. Nothing of this is built. It starts once part 2 (maps) is on her and tried.**

**Goal:** Drive fifi in steps and send her somewhere from her own display, without a phone.

**Architecture:** Only the display changes. A step is driven by the display with the same stick messages a phone sends, so all of the Pico's stops
hold. `step.c` watches the distance and the angle in her heartbeat. The two new screens get their own files; `screens.c` keeps gestures and the old sheets.

**Tech Stack:** C / ESP-IDF 5.5.3, LVGL 9.5, Python and C tests on the PC, plain JS for one sentence on the phone.

**Spec:** `docs/superpowers/specs/2026-12-31-maps-themes-screen-hotspot-design.md`, "Part 3", "Constraints", "How it gets checked"

## Global Constraints

- "One tap on forward or back = **10 cm**, one tap on left or right = **45 degrees**." "**She waits 1 s after the last tap**, so the hand is gone, then goes."
- "At most 50 cm forward, 180 degrees, and 20 cm back per go."
- "**Any touch while she moves stops her**, as everywhere else. Here the step is then over; a second touch doesn't carry on."
- "**Left and right are as you see them** when you stand in front of her": her right-hand arrow on the screen = she turns to her own left (heading goes up).
- "Crawl speed, all sensors and stops on, no safety switch here. No change on the Pico." Nothing in `firmware/` changes.
- "Her screen wins over a phone." A Stop from any phone always works.
- Drawing never waits for flash or the network. Anything over 256 bytes goes into PSRAM. At most 2 KB less free internal memory.
- The look stays the owner's: existing fonts, `TH` colours, sizes, tone. Touch targets at least 72 px high. No new fonts.
- No new libraries, no version numbers, never contact the robot, never open or commit `head/main/secrets.h`, `git add` only named files.
- Commits end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.

## Review Focus

1. The touch chip stops answering in the middle of a step: she stops by herself, since no touch could stop her. (Task 1)
2. A finger lands exactly in the 1 s before she goes, or in the moment she sets off. (Tasks 1, 4)
3. A phone holds the sticks, or taps "Go there", while the arrows are open on her screen. (Tasks 1, 6)
4. A wheel slips or her link hangs: the distance never gets there. The step ends by time. (Task 1)
5. A map with a name her fonts can't write, no start point, or ten maps with long names. (Tasks 2, 5)

## Who builds what, at the same time

| Round | Lane A | Lane B | Lane C |
|---|---|---|---|
| 1 | Task 1: steps | Task 2: map picture, names, lines | Task 3: menu, and room for new screens |
| 2 | Task 4: Drive screen | Task 5: Send her screen | |
| 3 | Task 6: phone, wiring, everything together | | |

Same way of working as in part 2: own worktree, own reviewer, a round starts when the one before is in.

## Files

| File | Job | Task |
|---|---|---|
| `head/main/step.c`, `.h` (new), `touch.c`, `.h`, `tools/test_step.py`, `head/sim/step/` (new) | one step: start, watch, stop | 1 |
| `head/main/mapview.c`, `.h`, `head/sim/mapview_test.c`, `mapview.sh` (new), `maps.c`, `.h`, `head/sim/maps_test.c` | the map as a picture, names and lines for her screen | 2 |
| `head/main/sheets.h` (new), `screens.c`, `head/sim/sim.c`, `run.sh` | building blocks shared, menu with three rows | 3 |
| `head/main/screen_drive.c` (new), `head/sim/sim_drive.c` (new) | the arrows | 4 |
| `head/main/screen_send.c` (new), `head/sim/sim_send.c` (new) | map, start points, list, routes | 5 |
| `net.c`, `main.c`, `link.c`, `CMakeLists.txt`, `head/web/page.html`, `mock.mjs`, `test.mjs`, `head/sim/ws_test.c`, `CONTEXT.md` | wiring, the phone's words, notes | 6 |

---

### Task 1: One step (`step.c`)

**Interfaces, produces:**

```c
enum { STEP_FWD, STEP_BACK, STEP_LEFT, STEP_RIGHT };           // her own left and right
enum { STEP_NONE, STEP_ON, STEP_DONE, STEP_TOUCHED, STEP_BLOCKED, STEP_LOST };
typedef struct { uint8_t what, why; int done; } step_t;         // why: the Pico's W_* when BLOCKED. done: mm or degrees so far
bool step_go(int dir, int amount);      // mm or degrees. false = she can't now: offline, moving, a trip on, the battery low, touch chip silent, amount out of range
void step_stop(void);                   // touched, or the screen closed
step_t step_info(void);
void step_feed(const body_t *b);        // link task: every heartbeat, and every 50 ms without one
void step_hold(bool on);                // the arrows are open: her screen has the sticks
bool step_held(void);
bool touch_alive(void);                 // touch.h: the chip answered in the last 250 ms
```

**How it works:** `step_feed` sends `link_drive(thr, steer, 1)` every 50 ms while `STEP_ON`. First 100 ms zeros (after a touch the Pico wants the sticks let go first).
Full stick until 30 mm / 20 degrees before the end, then down in a straight line to the smallest stick that still moves her; stop so that she comes to rest at the target. Distance = along her heading at the start, angle = sum of the changes of `h`.
Over when: there; `why` is 1-8, 12-16; state leaves DRIVE after it was in it; not in DRIVE within 1 s; no heartbeat for 300 ms; `touch_alive()` false; or longer than 3 s + twice the time it should take. Every end sends `link_drive(0, 0, 255)` once.

- [ ] **Step 1: Tests** in `tools/test_step.py`: her real program (`sim_fifi.py`) and the real `step.c` as a `.so`, the same way `test_map.py` does it.
  - 10, 30, 50 cm forward, 10 and 20 cm back: within 10 mm, heading within 3 degrees. 45, 90, 180 degrees both ways: within 5 degrees, middle within 10 mm.
  - `step_go(STEP_LEFT, 45)`: her heading goes up.
  - 510 mm, 210 mm back, 181 degrees, 0: refused. While moving, `nav` going, `ST_LOWBATT`, offline: refused.
  - Edge 20 cm ahead, 50 cm asked: never falls, `STEP_BLOCKED` with why 1 or 2. A box 15 cm ahead: `STEP_BLOCKED`, why 3.
  - `step_stop()` at 5, 50, 500 ms after `step_go`: she moves less than 20 mm more, `STEP_TOUCHED`, and nothing moves her in the next 5 s.
  - `touch_alive()` false in the middle: stops within 400 ms. Heartbeats gone: stops within 400 ms and `STEP_LOST`.
  - A blocked wheel: ends by itself. Another step right after one that's done, within 1.5 s: goes.
  - REAL=1: forward 30 cm within 15 mm, 90 degrees within 8.
- [ ] **Step 2:** Run `python3 tools/test_step.py`. Expected: fails, no `step.h`.
- [ ] **Step 3: Write it.** `touch_alive` = time of the last good answer in `touch.c`'s task.
- [ ] **Step 4:** Run it plain and with `REAL=1`. Expected: `ALL OK` twice.
- [ ] **Step 5: Commit:** "Her screen: one step, driven like a phone's stick".

---

### Task 2: The map as a picture, names and lines

**Interfaces, produces:**

```c
// mapview.h
typedef struct { float x0, y0, k; int w, h; } view_t;           // mm at the picture's top left corner, px per mm. Up = x, left = y
view_t view_fit(const mapdef_t *d, const uint8_t *cells, spot_t her, int w, int h);      // the desks and her; without a desk everything known and her; at least 1 m, at most 6.4 m across
void view_draw(view_t v, const mapdef_t *d, const uint8_t *cells, const theme_t *t, uint16_t *px);   // RGB565, cells = map_pack() bytes
void view_px(view_t v, int x, int y, int *px, int *py);
void view_mm(view_t v, int px, int py, int *x, int *y);
void name_plain(const char *utf8, char *out, int max);          // letters her fonts have: accents taken off (ă â î ș ț é ü ...), anything else "?"
int  line_thin(int16_t (*xy)[2], int n, int max);               // in place, 3 mm rule, then coarser up to 25 mm. -> points, 0 = doesn't fit
// maps.h
typedef struct { char name[49]; uint8_t starts; bool learn, there; } maps_row_t;
maps_row_t maps_row(int i);                                     // 0 .. MAPS-1
int  maps_line(int slot, char name[49], int16_t (*xy)[2]);      // -> points, 0 = none
bool maps_def(int i, mapdef_t *d);                              // a copy
```

- [ ] **Step 1: Tests** in `mapview_test.c`: a desk 120 x 60 in 448 x 280 is whole, centred, not stretched; `view_mm(view_px(p))` within 1 px of `p`; her near the border stays inside; an obstacle, an edge line and a learned cell have the colour of `t` at their place; empty map: 1 m across; a 6 m map draws inside its buffer (sanitizer). `name_plain("Bucătărie ș")` = `"Bucatarie s"`, an emoji = `"?"`, 16 letters of 3 bytes don't overflow. `line_thin`: a straight line of 200 points = 2, a circle of 255 fits into 51, a scribble that can't = 0. In `maps_test.c`: rows with gaps, a line there and back, slot 12 = 0.
- [ ] **Step 2:** Run `head/sim/mapview.sh`. Expected: doesn't build.
- [ ] **Step 3: Write it.** Same colours as the phone: desk = `eye` at 9 %, edges `caution`, obstacles `muted`, this trip's cells half as strong.
- [ ] **Step 4:** Run `head/sim/mapview.sh && head/sim/maps.sh`. Expected: exit 0, no `FAIL`.
- [ ] **Step 5: Commit:** "Her screen: the map as a picture".

---

### Task 3: The menu, and room for new screens

**Interfaces, produces** (`sheets.h`, for the new screen files; the functions exist in `screens.c` and lose their `static`):

```c
lv_obj_t *label(...), *box(...); void set_btn(int i, lv_obj_t *o, uint32_t c); int hit(lv_point_t p); void set_text(lv_obj_t *l, const char *s);
#define NBTN 16
typedef struct {                        // one per new screen
    void (*open)(void);                 // draws into sheet_new()
    void (*tap)(int btn, lv_point_t p); // a tap, btn -1 = beside the buttons
    void (*tick)(void);                 // every 60 ms while it's open
    void (*closed)(void);
    bool (*touch)(void);                // finger down, before anything else. true = dealt with
} screen_t;
extern const screen_t SCREEN_DRIVE, SCREEN_SEND;                // stubs for now, in screen_drive.c / screen_send.c
lv_obj_t *sheet_new(const screen_t *s, face_t eyes); void sheet_close(void);
const char *why_text(uint8_t why);      // the phone page's sentences (WHY)
```

- [ ] **Step 1: Tests in `sim.c`:** every existing check passes with the new rows' positions. Menu: three rows, each 448 x 88 at y = 144 + 98 i, "Drive", "Send her", "Keyboard route" with today's note. Tap each: the stub opens / `CMD_GO` 1. A sheet of the new kind stays open while she moves; the old ones still close. The 3000 random touches include the new screens.
- [ ] **Step 2:** Run `head/sim/run.sh /tmp/x`. Expected: the new ones fail.
- [ ] **Step 3: Build it.** Nothing else in `screens.c` moves. `why_text` has the same words as `WHY` in `page.html`; a test reads both files and compares.
- [ ] **Step 4:** Run it again. Expected: 0 `FAIL`. Look at the menu's picture.
- [ ] **Step 5: Commit:** "Her screen: three rows in the menu".

---

### Task 4: The Drive screen (`screen_drive.c`)

**Layout** (480 x 480): small eyes on top as in the menu; the cross at the top left, 72 x 72; forward arrow 120 x 96 at the middle top (y 132), back at the bottom (y 332), left and right 120 x 96 at y 232; in the middle the sum in `inter_sb_52`, its unit in `inter_20`. Bottom line, `inter_20`, `muted`.

- Taps on the same arrow add up to the limit (then the number stays and the line says "50 cm is the most" / "180° is the most" / "20 cm is the most, she can't see behind her"). Another arrow starts over with that one. The cross cancels a waiting sum, or closes the screen when there's none.
- 1 s after the last tap: `step_go`. Meanwhile the line says "Hands off". While she moves: "Touch her to stop", the arrows dimmed.
- Afterwards the sum is empty again and the line says "Tap, then hands off", or `why_text`, "Stopped" after a touch, "Her body doesn't answer", "My screen doesn't feel touches" .
- Opening it: `map_blind(false)`, `step_hold(true)`; closing: `step_stop()`, `step_hold(false)`. It closes by itself after 2 minutes untouched.
- A finger down while she moves or while a step is on: `step_stop()` and `link_pause()`, and that finger does nothing else.

- [ ] **Step 1: Tests in `sim_drive.c`** (run by `run.sh`, `step_*` faked): 3 taps forward = "30 cm", nothing sent before 1 s, then one `step_go(FWD, 300)`; 7 taps = 50; left arrow = `STEP_RIGHT` (her own right), right arrow = `STEP_LEFT`; forward, forward, left = 45 degrees only; cross in the 1 s: never goes; a tap at 990 ms restarts the second; a finger held down past 1 s: she doesn't go before it's lifted plus 1 s; touch while she moves: stop, no arrow counted; the next tap after that counts; every end's words; closed by the cross, by 2 minutes, by low battery: `step_hold(false)` each time. Pictures: empty, "30 cm", "90°", moving, blocked.
- [ ] **Step 2:** Run `head/sim/run.sh /tmp/x`. Expected: fails.
- [ ] **Step 3: Build it.**
- [ ] **Step 4:** Run it again. Expected: 0 `FAIL`. Look at every picture.
- [ ] **Step 5: Commit:** "Her screen: tap for steps".

---

### Task 5: The Send her screen (`screen_send.c`)

**Layout:** no eyes. Top row 72 px: the map's name with "›" (opens the list), the cross on the right. The map 448 x 280 at y 84. Bottom row 80 px: "Routes" and "Go".

- The picture is made in a PSRAM buffer when the map, her place or the cells change, at most twice a second, outside the touch handler.
- A tap on the map sets B; within 24 px of a start point it's that point ("To A"). Go: `map_go(x, y, 1)`. She sets off: the screen closes and her face comes back, as today.
- A trip that was started here and ends any other way than "there" brings the screen back with the phone's words for `nav` 3, 4, 5, 7 or `why_text`. A touch that stopped her doesn't.
- **"Where is she?"** when she's lost: start points as buttons in the bottom row (A-F, first one picked, her shell drawn there), Go reads "She's here" and calls `maps_put`. "Not moved" instead of Routes when `same_ok`. A start point where she doesn't fit is dimmed. No start point: "Draw a start point on the phone first".
- **List:** rows of 88 px, four on a page, "More" when there are others; the current one marked. A tap calls `maps_use` and goes back when `maps_state().cur` changes; after 5 s without: "Didn't work. Try again".
- **Routes:** the same list with her saved lines. A tap shows the line on the map from where she stands; Go runs it with `link_path`, crawl. "No saved lines. Draw one on the phone".

- [ ] **Step 1: Tests in `sim_send.c`** (real `mapview.c`, `maps_*` and `map_*` faked): tap on the map gives the right mm; tap beside A = A; Go sends once; refused: says so and stays; ends 3, 4, 5, 7 bring it back with their words, a touch doesn't; lost with three start points: pick C, `maps_put(2)`; a start point that doesn't fit can't be sent; ten maps over three pages; a name with ș and an emoji; a map switched on the phone while it's open; no maps with start points; a line of 255 points goes as at most 52. Pictures of each.
- [ ] **Step 2:** Run `head/sim/run.sh /tmp/x`. Expected: fails.
- [ ] **Step 3: Build it.**
- [ ] **Step 4:** Run it again. Expected: 0 `FAIL`. Look at every picture.
- [ ] **Step 5: Commit:** "Her screen: send her from her own display".

---

### Task 6: Wiring, the phone, everything together

- [ ] **Step 1: Wiring.** `link.c` calls `step_feed` where it calls `map_feed`, and every 50 ms while a step is on. `net.c`: with `step_held()` a phone's `d`, `r`, `g` are refused; the state gets `"scr":1`; `s` always works and also calls `step_stop()`. CMakeLists.
- [ ] **Step 2: Phone:** with `scr`: Drive says "She's being driven from her own screen", home the same with Stop shown while she moves. An older firmware without `scr`: as today. Tests in `test.mjs` and `ws_test.c`: refused while held, `s` works, words.
- [ ] **Step 3: All tests:** every `tools/test_*.py`, REAL=1 for map, guards, front, sense, fast, step, `tools/fuzz_touch.py`, `head/sim/run.sh`, all three web tests, `head/build.sh`. Static internal memory against the version before.
- [ ] **Step 4: Pictures** of the menu, the arrows (empty, 30 cm, 90°), Send her, "Where is she?", the list.
- [ ] **Step 5: `CONTEXT.md`** and **commit:** "Her screen: wired up, notes".

## With the owner, after that

1. The pictures.
2. Onto her: only the display.
3. On the floor first: 10 and 30 cm, 45 and 90 degrees by eye, a touch in the middle, the hand out of the way in time. Is 1 s right?
4. On the desk, hand at the edge: a step towards the edge.
5. Send her to a start point and back, from her own screen.

## My calls, to check

- Send her always crawls from her own screen (spec), and has no zoom.
- The Drive screen closes after 2 minutes, the menu after 20 s as today.
- While the arrows are open, no phone can drive her, also when she stands still. Stop always works.
- Names with letters her fonts don't have lose their accents ("Bucătărie" = "Bucatarie"); an emoji becomes "?".
