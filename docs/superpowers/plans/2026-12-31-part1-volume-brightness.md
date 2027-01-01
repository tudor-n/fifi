# Part 1: Volume and Brightness Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Set fifi's volume and brightness from her own screen and from the phone, remembered after a switch-off.

**Architecture:** The display owns both settings (new `settings.c`, saved in NVS). Brightness goes to the backlight. Volume goes
to the Pico as two bytes of the shared memory that nothing else uses while driving (254, 255), rewritten every second: no
command, no queue, so a Stop can never wait behind it. The Pico turns the percentage into loudness.

**Tech Stack:** MicroPython (Pico), C / ESP-IDF 5.5.3 / LVGL 9.5 (display), plain JS in one HTML file (phone), Python and Node tests on the PC.

**Spec:** `docs/superpowers/specs/2026-12-31-maps-themes-screen-hotspot-design.md`, "Part 1" and "Constraints"

**The other parts** (maps, her own screen, themes, hotspot) each get their own plan once the part before is on her and tried.

## Global Constraints

- Volume 0-100 %, 100 = today's loudness, 0 = silent. Brightness 10-100 %. Both 100 until somebody changes them.
- "Steps should sound even to the ear": loudness factor = (percent / 100)², never rounded to silence above 0 %.
- After 60 s without a touch: 30 % or the set brightness, whichever is lower.
- "A Stop or a touch must never wait behind a volume message." Never put volume into `link_send()`'s queue. `CMD_VOLUME` stays unused.
- "The 'fifi' at switch-on already uses the saved volume."
- All safety stays on the Pico; no stop, guard or driving code changes. A control step stays under ~20 ms.
- Pico: no big memory blocks per event (the lost-sounds bug of 29 Dec).
- Display: drawing never waits for flash or the network.
- The look stays the owner's design (existing sizes, fonts, `TH` colours, tone of the texts). Code style: like the file you're in.
- Never contact the robot (`tools/fifi.py`, `fifi.local`): she's sent the result only with the owner there.
- Don't touch `cad/` or `result.json`: uncommitted work of the owner. `git add` only the files you name. No version numbers anywhere.
- Commits end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Don't push.

## Review Focus

1. The display restarts or gets an update while the Pico stays on: volume is right again within ~1 s, and she doesn't say "fifi" for no reason. (Tasks 1, 2)
2. The Pico reads the two bytes while they're half written: she keeps the volume she had. (Task 1)
3. A finger drags the slider for seconds: one "fifi" when it lifts, one write to flash, no stutter. (Tasks 2, 3, 4)
4. The finger leaves the bar up or down while dragging on her screen: the sheet doesn't close, the tab doesn't change. (Task 3)
5. Volume changed while she drives: she keeps driving, stays silent, and doesn't say "fifi" when she stops later. (Task 1)

## Files

| File | Job |
|---|---|
| `firmware/sounds.py` | loudness of everything played with `say()` |
| `firmware/remote.py` | reads bytes 254 / 255 |
| `firmware/personality.py` | saved volume before the first sound; says "fifi" as a sample |
| `head/main/settings.c`, `settings.h` (new) | the two values: limits, who gets told, when to save |
| `head/main/store.c`, `link.c`, `net.c`, `main.c` | flash, the two bytes, the phone's messages, start-up |
| `head/main/screens.c` | Settings tab, dimming |
| `head/web/page.html` | gear + Settings on the phone |
| `tools/test_volume.py` (new), `tools/sim_fifi.py`, `tools/test_sounds.py`, `head/sim/`, `head/web/mock.mjs`, `test.mjs` | tests |

**The two bytes** (both sides, exactly): 254 = percent (0-100), +128 = "say it"; 255 = byte 254 `^ 0x5A`. A route fills 40-253,
the updater's answers 176-255, so the display must not write them in state `ST_UPDATE`. "Say it" is held for 400 ms, then
cleared; the Pico acts when it goes from off to on.

---

### Task 1: The Pico plays at the volume it's told

**Files:**
- Modify: `firmware/sounds.py` (`say`), `firmware/remote.py` (header comment, `__init__`, `beat`, `poll`), `firmware/personality.py` (`run`), `firmware/head_link.py` (layout comment), `tools/sim_fifi.py` (sounds stub, `World.reset`, `go`)
- Create: `tools/test_volume.py`
- Test: `tools/test_volume.py`, `tools/test_sounds.py`

**Interfaces:**
- Produces: `sounds.set_level(p: int)`; `Remote.volume() -> bool` (True = the bytes are valid); `Remote.wait_volume(ms=1500)`; `Remote.poll()` may return `("hear",)`.
- Produces for tests: in `sim_fifi`, `vol(p, say=False)` writes both bytes; `W.level` = last level set (100 after `reset`); `W.levels` = the level at each entry of `W.said`. `go()` writes `vol(100)` right after clearing `M`, unless called with `novol=True`.

- [ ] **Step 1: Write the failing tests**

`tools/test_sounds.py`, after the clip loop, with `n = "fifi"` and plenty of memory:

```python
for p, k in ((100, 256), (50, 64), (10, 3), (1, 1)):
    sounds.set_level(p); I2S.last = None; sounds.say("fifi")
    want = real_array.array("h", [(q * k) >> 8 for q in real_array.array("h", open("voice/fifi.pcm", "rb").read())]).tobytes()
    check("level %d" % p, I2S.last.played.startswith(want))
sounds.set_level(0); I2S.last = None; sounds.say("fifi"); check("level 0: silent, amp not opened", I2S.last is None)
sounds.set_level(100)
```

Also run the existing "after a drive" loop once more at level 50 (expected clip scaled by 64/256, times 0.5 for vol 0.5): no `MemoryError`.

`tools/test_volume.py` (`from sim_fifi import *`, `S = 8.0`), one `check` each:

```python
go([(0.5, lambda: vol(30))], 10)                                   # boot: W.levels == [30], clips() == ["fifi"]
go([], 12, novol=True)                                             # display dead: clips() == ["fifi"], W.levels == [100]
go([(0.5, lambda: vol(40))], 10, volt=6.3)                         # empty battery: clips() == ["fii_sleepy"], W.levels == [40]
go([(S, lambda: vol(50, True)), (S + .4, lambda: vol(50))], S + 4) # sample: clips() == ["fifi", "fifi"], W.levels[-1] == 50
go([(S + i * .05, lambda: vol(50, True)) for i in range(60)], S + 5)   # held on: clips() == ["fifi", "fifi"], once
def half(): M[254] = 20                                            # 255 not written yet
go([(S, half)], S + 2)                                             # W.level == 100
go(sticks(S, S + 3, 100, 0) + [(S + 1 + i * .05, lambda i=i: vol(i % 100, True)) for i in range(30)] + [(S + 2.6, lambda: vol(70))], S + 6)
#   drives as without it (230 < W.x < 320), clips() == ["fifi"], W.level == 70
go(sticks(S, S + 3, 100, 0) + [(S + 1 + i * .05, lambda i=i: vol(i % 100)) for i in range(40)] + [(S + 1.5, lambda: cmd(hl.CMD_PAUSE))], S + 6)
#   touched while volume streams: W.x < 150, "fi_q" in clips()
go([(S, lambda: route([(0, 0), (300, 0)]))] + [(S + 2 + i * .05, lambda i=i: vol(i % 100)) for i in range(40)] + [(S + 2.5, lambda: frame(0, 0, 255))], S + 8)
#   phone's Stop while volume streams: W.x < 200, M[9] == remote.W_PHONE
```

End with `sim_fifi.finish()`. `sticks` and the volume list are merged and sorted by `go`.

- [ ] **Step 2: Run them, see them fail**

Run: `python3 tools/test_volume.py; python3 tools/test_sounds.py`
Expected: errors, no `vol` / no `set_level`.

- [ ] **Step 3: `sounds.set_level(p)`**

Module value `_level` = 256 at start. `set_level(p)`: `_level = 0 if p <= 0 else max(1, (min(p, 100) ** 2 * 256 + 5000) // 10000)`.
`say()` scales by `int(vol * 256) * _level >> 8` and returns before opening the file or the amp when that is 0. Same chunked loop, no new buffer. `play()` and `render()` don't change.

- [ ] **Step 4: `Remote.volume()`, `wait_volume()`, `("hear",)`**

- `volume()`: `False` when `M[254] ^ M[255] != 0x5A`. Else a changed percentage goes to `sounds.set_level`, and "say it" going off -> on stores the time in `self.hear`.
- `beat()` calls it after its own 50 ms limit, so it runs in every state.
- `poll()`: right after `beat`, if `self.hear` is set: clear it, return `("hear",)` if it's less than 1000 ms old.
- `wait_volume(ms)`: `volume()` every 20 ms until `True` or the time is over.
- Add the two bytes to the memory list at the top of `remote.py` and in `head_link.py`.

- [ ] **Step 5: `personality.run()`**

`rem.wait_volume()` right before the start-up `_say(...)` and before the `_say(SOUND["low"])` in the calibration loop. In the main loop, next to `what == "low"`: `"hear"` -> `_say(SOUND["boot"])`, `continue`.

- [ ] **Step 6: Run all Pico tests**

Run: `for t in volume sounds drive fast guards map sense straight; do python3 tools/test_$t.py | tail -1; done`
Expected: 8 x `ALL OK` / `all ok`.

- [ ] **Step 7: Commit**

`git add firmware/sounds.py firmware/remote.py firmware/personality.py firmware/head_link.py tools/sim_fifi.py tools/test_volume.py tools/test_sounds.py`, message "Volume: the Pico plays as loud as the display says".

---

### Task 2: The display keeps both settings and passes them on

**Files:**
- Create: `head/main/settings.c`, `head/main/settings.h`
- Modify: `head/main/CMakeLists.txt`, `store.c/.h`, `link.c/.h`, `net.c` (`h_ws` and its comment), `main.c`, `head/main/screens.c` (last line of `tick`), `head/sim/run.sh` (compile `../main/settings.c`), `head/sim/sim.c`

**Interfaces:**
- Consumes: the two bytes from Task 1.
- Produces:

```c
// settings.h
typedef struct { uint8_t volume, light; } settings_t;      // percent
void settings_load(void);                   // from flash, else 100 / 100
settings_t settings_get(void);
void settings_volume(int percent, bool say);        // 0-100; say = let her say "fifi" at it
void settings_light(int percent);                   // 10-100
void settings_tick(void);                           // ~10 x a second from map_task: saves 1 s after the last change
// store.h
bool store_settings_load(settings_t *s);    // false = nothing saved, or damaged
void store_settings_save(settings_t s);     // slow (flash): only from map_task
// link.h
void link_volume(uint8_t percent, bool say);
```

- Phone messages: `v,<0-100>,<0|1>` (1 = say it) and `b,<10-100>`. State JSON gets `"vol":%d,"li":%d`.

- [ ] **Step 1: Write the failing checks in `sim.c`**

Stubs that record: `touch_backlight` -> `light`; `link_volume` -> `vol_p`, `vol_say`, `vol_n`; `store_settings_save` -> `saves`, `kept`; `store_settings_load` returns a settable value. Checks:

```c
settings_load(); check("nothing saved: 100 / 100", settings_get().volume == 100 && settings_get().light == 100);
settings_volume(150, false); settings_light(3); check("limits", settings_get().volume == 100 && settings_get().light == 10);
saves = 0; for (int i = 0; i < 30; i++) { settings_volume(i, false); us += 50000; settings_tick(); }
check("dragging: told at once, not saved yet", vol_p == 29 && !vol_say && saves == 0);
us += 1100000; settings_tick(); settings_tick(); check("saved once, 1 s later", saves == 1 && kept.volume == 29);
settings_light(60); run(200); check("backlight follows", light == 60);
run(61000); check("dimmed after 60 s", light == 30); settings_light(50); run(200); check("a change wakes her", light == 50);
settings_light(20); run(61000); check("dimmed: never brighter than set", light == 20); settings_light(100); settings_volume(100, false);
```

- [ ] **Step 2: Run, see it fail**

Run: `head/sim/run.sh /tmp/fifi_shots`
Expected: compile error, `settings.h` missing.

- [ ] **Step 3: `settings.c`**

Setters clamp, store under a `portMUX` (the web server and LVGL both call them; the sim needs a stub header for it in `run.sh`), call `link_volume` for the volume, note the time. `settings_load` also calls `link_volume(volume, false)`. An unchanged value isn't saved again, but `say` still goes through.

- [ ] **Step 4: Flash and start-up**

`store.c`: NVS namespace `fifi`, keys `vol` and `light` (u8); values out of range count as damaged. `main.c`: `settings_load()` after `store_theme_load()`, `touch_backlight(settings_get().light)` right after `touch_start(...)`, `settings_tick()` in `map_task`.

- [ ] **Step 5: `link_volume` and the two bytes**

Its own variables in `link.c` under the existing `mux`, not the queue. In `task()`, only when this round's read was good and `m[3] != ST_UPDATE`: write `{254, b, b ^ 0x5A}` in one transfer when `b` differs from the last one written, and every 1000 ms anyway. Do it after the stick frame and after the command part of the loop. `say` holds +128 for 400 ms. After a display restart it starts without +128.

- [ ] **Step 6: Dimming and the phone's messages**

`tick()` in `screens.c`: `touch_backlight(idle ? LV_MIN(30, set) : set)`; a changed brightness counts as a touch (`touched = now`). `h_ws`: parse `v` and `b`, ignore values out of range; `say` only when `!moving()`. Any phone may change them, also while another one drives.

- [ ] **Step 7: Run the screen checks and build the firmware**

Run: `head/sim/run.sh /tmp/fifi_shots | grep -c FAIL; head/build.sh 2>&1 | tail -3`
Expected: `0`, then "Project build complete". Note the size of `head/build/fifi_head.bin` (was 1506304; the slot holds 4 MB).

- [ ] **Step 8: Commit**

`git add head/main head/sim` (check `git status`: `secrets.h` is ignored and must stay out), message "Volume and brightness: kept on the display, passed on to the Pico".

---

### Task 3: Settings tab on her screen

**Files:**
- Modify: `head/main/screens.c` (`sheet_t`, `tabs`, `on_tap`, `on_touch`, `tick`, `screens_command`), `tools/fifi.py` (docstring: `settings`)
- Test: `head/sim/sim.c`

**Interfaces:**
- Consumes: `settings_get/volume/light` from Task 2.
- Produces: `S_SETTINGS`, `screens_command("settings")`, `tabs(int on)` with 0 Status, 1 Settings, 2 Theme. Part 4 adds theme pages after tab 2.

Layout (480 x 480, small eyes top right as on Status): tabs from x 28 with 24 px between them, in the existing font. Two sliders, each a
row of text (name left at x 24 in `TH.muted`, value right-aligned at x 456 in `TH.eye`, `inter_20`) above a bar 448 x 72 at
x 16, radius 16, `TH.surface`, filled from the left with `TH.muted`: text y 146 / bar y 180 "Volume", text y 290 / bar y 324 "Brightness".
Values: "70 %", volume 0 = "Off". Steps of 5.

- [ ] **Step 1: Write the failing checks in `sim.c`**

Existing checks that go from Status to Theme change to the new order (Theme's tab is now third; one swipe left from Status = Settings, two = Theme). New ones, `shot("tab-settings")` with volume 70 and brightness 40:

```c
// open with swipe up, then swipe left once
check("swipe left from status = settings", face_now() == FACE_STATUS);            // and a tap at (240, 216) changes the volume:
tap(240, 216); check("tap in the middle = 50 %", settings_get().volume == 50 && vol_say);
swipe(240, 216, 230, 0); check("drag to the right end = 100 %, still settings", settings_get().volume == 100);
swipe(240, 216, -230, 0); check("drag to the left end = off", settings_get().volume == 0);
swipe(240, 360, -230, 0); check("brightness stops at 10 %", settings_get().light == 10 && settings_get().volume == 0);
swipe(240, 216, 60, 250); run(500); check("finger leaves the bar downwards: stays open", face_now() == FACE_STATUS);
settings_volume(35, false); run(600); shot("settings-from-phone");               // set elsewhere: the bar follows
```

Also: during a drag `vol_say` is false until the finger lifts (check inside a manual press / move / lift); swipe down starting at y 60 closes the sheet; swipe right goes back to Status, swipe left goes on to Theme.

- [ ] **Step 2: Run, see it fail** (`head/sim/run.sh /tmp/fifi_shots | grep FAIL`)

- [ ] **Step 3: Implement**

A press that lands on a bar belongs to that bar until the finger lifts: no tap, no swipe, no tab change; the value follows x, clamped to the ends, sent only when it changes. On lift: `settings_volume(v, !link_moving(link_body()))` for the volume. With Settings open, `tick` refreshes the bars every 8th round unless a finger is on one. `on_tap` finds the tab by the labels' real widths, not by `TAB_X`.

- [ ] **Step 4: Run and look**

Run: `head/sim/run.sh /tmp/fifi_shots | grep -c FAIL; head/build.sh 2>&1 | tail -3`
Expected: `0`, "Project build complete". Open `tab-settings.ppm`, `tab-status.ppm`, `themes-appy.ppm`: no overlap with the eyes, nothing cut off.

- [ ] **Step 5: Commit**

`git add head/main/screens.c head/sim/sim.c tools/fifi.py`, message "Settings tab on her screen: volume and brightness".

---

### Task 4: Settings on the phone

**Files:**
- Modify: `head/web/page.html`, `head/web/mock.mjs` (`her.vol = 100`, `her.li = 100`, messages `v` and `b`)
- Test: `head/web/test.mjs`

**Interfaces:**
- Consumes: messages and JSON fields from Task 2.
- Produces: screen `"settings"` for `show()` / `open()`; `slider(el, {min, max, step, base, set, end})` returning `{put(v)}`, used by the Drive screen's `#top` too (`base` = share of the bar filled at `min`: .24 there, 0 here). Part 4 puts Themes on this screen.

Layout: a round gear button (`id="toSet"`, `aria-label="Settings"`, 44 px, `T.muted`) at the right end of the home header, the battery to its left. Screen `#settings`: header "Settings" + "Close" like Send her, then "Volume" and "Brightness", name left, value right, bar below, 64 px high (bars `id="vol"`, `id="light"`, values `id="volv"`, `id="lightv"`). Under Volume, small and muted: "She says fifi when you let go".

- [ ] **Step 1: Write the failing checks in `test.mjs`**

```js
await tap("#toSet"); await shot("settings"); check("settings opens, nothing sent", await js("scr") === "settings" && got.length === 0, got);
// drag #vol from the middle to 25 % of its width, 12 moves 30 ms apart
check("dragging: at most 10 a second, none says it", got.length <= 6 && got.every(g => /^v,\d+,0$/.test(g)), got);
// lift
check("lift: one last message, says it", got.at(-1) === "v,25,1" && got.filter(g => g.endsWith(",1")).length === 1, got);
// drag #light beyond its left end, lift
check("brightness stops at 10", got.at(-1) === "b,10", got.at(-1));
set({ vol: 70 }); await sleep(1500); check("set on her screen: follows", await txt("#volv") === "70 %" && await js(`document.querySelector("#vol").getAttribute("aria-valuenow")`) === "70");
set({ silent: true }); await sleep(2200); check("she's gone: sliders off", await js(`document.querySelector("#vol").getAttribute("aria-disabled")`) === "true");
```

Also: arrow keys on `#vol` change it by 5 and send `v,..,1`; volume 0 shows "Off"; Close goes home; the existing speed slider checks pass unchanged; a `shot("settings-small")` at 320 x 568.

- [ ] **Step 2: Run, see it fail** (`node head/web/test.mjs /tmp/fifi_web | grep FAIL`)

- [ ] **Step 3: Implement**

Pull the slider code out of the `#top` block into `slider()`, keep its handling of the turned stage. Send while dragging at most every 100 ms and only changed values; the last one always on lift. A slider ignores her values while a finger is on it and for 1 s after. Offline: `aria-disabled="true"`, 40 % opacity, no reaction.

- [ ] **Step 4: Run and look**

Run: `node head/web/test.mjs /tmp/fifi_web | tail -1`
Expected: `ALL OK`. Look at `settings.png`, `settings-small.png`, `home.png`, `drive-slider.png`.

- [ ] **Step 5: Commit**

`git add head/web/page.html head/web/mock.mjs head/web/test.mjs`, message "Settings on the phone: volume and brightness".

---

### Task 5: Everything together, and the notes

**Files:**
- Modify: `CONTEXT.md` (one entry under the 31 Dec ones)

- [ ] **Step 1: Run everything**

Run: `for t in volume sounds drive fast guards map sense straight updater; do echo $t; python3 tools/test_$t.py | tail -1; done; head/sim/run.sh /tmp/fifi_shots | grep -c FAIL; node head/web/test.mjs /tmp/fifi_web | tail -1; head/build.sh 2>&1 | tail -3`
Expected: all ok (`test_updater.py` ends with "bad checksum and protected files refused"), `0`, `ALL OK`, "Project build complete".

- [ ] **Step 2: Write the entry**

What it does, the two bytes and why not a command, the tests, "tested on the PC only, NOT on her yet", and the list below as the next step.

- [ ] **Step 3: Commit** (`git add CONTEXT.md`, message "Notes: volume and brightness")

---

## Then, with the owner (not for a subagent)

1. Show the pictures: her Settings tab, the phone's Settings, the phone's home with the gear. Wait for the OK.
2. With the owner next to her, her standing still, freshly switched on: free memory from `tools/fifi.py status`, then the display (`head`), then the
   Pico (`body`, `start`). The display goes first: an old Pico program ignores the two bytes.
3. By ear and eye: 100, 50, 20 and 5 % (even steps? crackling below 100 %?), Off, "fifi" once per change, volume changed while driving, 10 % brightness
   readable, dimming after a minute, both still there after off / on, the start-up "fifi" at the saved volume.
4. Free memory again; compare.
