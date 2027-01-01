# Part 4: Own Themes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status: waits for the owner's OK. Nothing of this is built. It starts once part 3 (own screen) is on her and tried.**

**Goal:** Make up to 8 own colour themes on the phone, see every change on fifi's face at once, and keep them next to the five built-in ones.

**Architecture:** A theme = a name and six colours. The other colours are worked out from them by the same short rule in C (her screen) and JS (the phone).
Saved themes live in the storage partition as records (`rec.c` from part 2), so a switch-off can't break them. A try-out is only in memory and runs out by itself.

**Tech Stack:** C / ESP-IDF 5.5.3, LVGL 9.5, plain JS, C and Node tests on the PC.

**Spec:** `docs/superpowers/specs/2026-12-31-maps-themes-screen-hotspot-design.md`, "Part 4", "Constraints", "How it gets checked"

## Global Constraints

- "You pick six colours: **background, eyes, menus, buttons, accent, warnings**. The rest is worked out from these so it stays readable". "The phone's Stop button keeps its red."
- "**Every change shows on her face at once**, and the phone page follows. Not saved yet: leaving the editor or losing the phone for 5 s brings the saved theme back."
- "Eyes that are hard to see on the background get a warning, not a block."
- "Up to 8 own themes, names up to 16 letters. Built-in ones can't be changed or deleted. Deleting the one in use goes back to "appy"."
- "`tools/fifi.py face theme NAME` keeps working for the built-in ones." The built-in five keep exactly the colours they have today.
- Flash is written only in `map_task`, only while she neither moves nor has a trip on. That now also goes for the choice of theme (today `store_theme_save` has a task of its own).
- Drawing never waits for flash or the network. Colours come from another task: `TH` is only changed with the display locked.
- At most 1 KB less free internal memory. No new libraries, no new fonts, no version numbers.
- Never contact the robot, never open or commit `head/main/secrets.h`, `git add` only named files. Commits end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.

## Review Focus

1. The phone dies in the middle of picking: the saved theme comes back after 5 s, and nothing was written. (Tasks 2, 4)
2. A theme with all six colours the same, or a white background: every text, her Stop and the phone's Stop can still be read. (Task 1)
3. Two phones: one deletes or changes the theme the other is editing. (Tasks 2, 4)
4. The older firmware after going back: its saved theme name may be one it doesn't know. It must start with "appy". (Task 2)
5. A drag through a colour field sends 60 changes a second: her face keeps moving, Stop stays quick. (Tasks 2, 4)

## The contract

- **Six colours** in this order: background, eyes, menus, buttons, accent, warnings = `bg eye surface primary accent caution`, 3 bytes each (R G B).
- **Worked out**, the same in both languages, whole numbers only. `Y(c) = (54 R + 183 G + 19 B) / 256`. `mix(a, b, p) = (a (100 - p) + b p + 50) / 100` per channel.
  - `text(on)` = white `#FFFFFF` when `Y(on) < 140`, else black `#000000`.
  - `on_primary = text(primary)`. `muted = mix(bg, eye, 60)`, moved towards `text(bg)` in steps of 10 % until `|Y(muted) - Y(bg)| >= 70`. `ok = accent`. Phone only: `chip = mix(bg, eye, 80)`, `obstacle = mix(surface, eye, 14)`, `stop #C4251C`, `onStop #FFFFFF`.
  - Words on menus use `eye`; when `|Y(eye) - Y(surface)| < 70` they use `text(surface)` instead: new field `on_surface` in `theme_t`, for the built-in five equal to `eye`.
- **Warning** "Her eyes are hard to see on this background": `|Y(eye) - Y(bg)| < 60`.
- **Record "T"** (`rec.c`, ids `REC_THEME + 0..7`, 4 KB a place, after the lines; `REC_N` grows): `'T' 1 n name[n] 18 colour bytes`. Same rules for names as maps. A built-in's name (also "appy mono" with a space) and a name that's taken are refused.
- **In NVS** `"theme"` holds a built-in's id, or `"own0"` .. `"own7"`.
- **Messages:** `t` -> `{"themes":[{"i":0,"n":"Sunset","c":"FF8800..."}],"cur":"own0","tv":3}`; `t,use,ID` (`appy` .. `own7`); `t,try,<36 hex>` = show it, runs out 5 s after the last one; `t,end` = back to the saved one;
  `t,save,I,<36 hex>,NAME` (I = 255 new) -> `{"r":"ok","i":2}`; `t,del,I`. Refusals as in part 2 (`moving` isn't one of them: colours may change while she drives, flash waits).
- **State answer:** `th` = the id as today, for own ones `own3`; `tv` goes up with every change of the list; `tc` = the six colours in hex while `th` is an own one or something is tried.

## Who builds what, at the same time

| Round | Lane A | Lane B |
|---|---|---|
| 1 | Task 1: colours (C and JS) | |
| 2 | Task 2: keeping and trying them on the display | Task 4: the phone |
| 3 | Task 3: her Theme tab, then Task 5: everything together | |

---

### Task 1: Six colours into a whole theme

**Files:** Create `head/main/theme.c`, `theme.h` (the table and `theme_set` move here from `face.c`), `head/web/theme.js`, `head/sim/theme_test.c`, `theme.sh`, `head/web/theme_test.mjs`; modify `face.c`, `face.h`, `pack.sh`, `page.html` (script line and `THEMES`)

```c
typedef struct { uint8_t c[6][3]; } six_t;
theme_t theme_make(const six_t *s);
bool theme_dim_eyes(const six_t *s);
six_t theme_six(int builtin);               // where a new theme starts from
```
```js
Theme.make(six) -> {bg, surface, ink, muted, chip, accent, primary, onPrimary, caution, obstacle, stop, onStop, ok, onSurface}; Theme.dimEyes(six); Theme.six(id)
```

- [ ] **Step 1: Tests:** the built-in five come out exactly as today, in both languages (copy today's values into the test first). For 5000 random sets, and for all black, all white, all grey 128: `|Y|` of `muted`, `on_surface`, `on_primary` against what they stand on is at least 70. The C program and the JS give the same bytes for 1000 random sets. `dimEyes` on both sides of 60.
- [ ] **Step 2:** Run `head/sim/theme.sh; node head/web/theme_test.mjs`. Expected: fail.
- [ ] **Step 3: Write it.** Replace `TH.eye` by `TH.on_surface` where words stand on `TH.surface` (`screens.c` and part 3's screens; `ink` on `surface` in the page).
- [ ] **Step 4:** Run both, `head/sim/run.sh`, `node head/web/test.mjs`. Expected: all ok, and every picture of a built-in theme is the same as before, byte for byte.
- [ ] **Step 5: Commit:** "Themes: six colours make a whole one".

---

### Task 2: Keeping and trying them (display)

**Files:** Create `head/main/themes.c`, `themes.h`, `head/sim/themes_test.c`, `themes.sh`; modify `rec.c`, `rec.h`, `store.c`, `store.h`, `main.c`, `net.c`, `head/sim/ws_test.c`

```c
void themes_start(void);                    // before the screens; an id it doesn't know = appy
maps_r themes_use(const char *id);
maps_r themes_try(const six_t *s); void themes_end(void);
maps_r themes_save(int i, const six_t *s, const char *name, int *out);
maps_r themes_delete(int i);
int  themes_count(void);                    // built-in + own
const char *themes_at(int k, theme_t *t, char name[49]);    // -> id
int  themes_list(char *out, int max);
void themes_tick(void);                     // map_task: writes what's due
void themes_draw_tick(void);                // LVGL's timer, display locked: a changed theme goes into TH here, and only here
```

- [ ] **Step 1: Tests:** save, restart, all there; a ninth refused; names refused as in the contract; use, delete the one in use = appy; `try` shows within one draw tick, ends after 5 s without another, after `end`, and never writes; `try` then `save` keeps it; delete by one phone while another tries it: no crash, `bad` on save to that number; 60 tries a second for 10 s: at most one redraw per tick; no flash while she moves; a cut in the middle of a write: old or new one; NVS `own3` with an empty record = appy.
- [ ] **Step 2 to 4:** run `head/sim/themes.sh` (fails), build it, run it with `rec.sh`, `ws.sh`, `head/build.sh` (all ok).
- [ ] **Step 5: Commit:** "Themes: own ones kept on her display".

---

### Task 3: Her Theme tab

**Files:** `head/main/screens.c`, `head/sim/sim.c`

- Six tiles on a page (2 x 3, sizes as today), own ones after the built-in five; dots at the bottom when there's more than one page.
- Swiping sideways goes through the theme pages first, then to the Settings tab. It opens on the page with the one in use.
- Names of own ones through `name_plain` (part 3), cut with "...".

- [ ] **Step 1: Tests in `sim.c`:** 5, 6, 7 and 13 themes; swipes through all pages and back to Settings; a tap uses the right one on each page; one deleted on the phone while the tab is open. Pictures with 13.
- [ ] **Step 2 to 4:** run (fails), build, run (0 `FAIL`), look at the pictures.
- [ ] **Step 5: Commit:** "Themes: her Theme tab has pages".

---

### Task 4: The phone

**Files:** Create `head/web/themes.js`, `head/web/themes_test.mjs`; modify `page.html` (Settings gets a "Themes" row and the screen), `mock.mjs`, `pack.sh`

- **List:** a tile per theme in its own colours, the one in use marked. Tap = use. Own ones have "…": Edit, Rename, Delete (asks once). "New theme" starts as a copy of the one in use, named "Theme 1" (first free number).
- **Editor:** her face on top, live; six rows with name and colour. A tap opens one picker below: a field for brightness and strength, a bar for the hue, and a box for a code like `#2EC4B6`. No browser picker: it covers her face and looks different on every phone.
- Changes go out at most 10 a second and always once at the end; while the editor is open the last one is said again every 2 s, so the 5 s don't run out.
- `Theme.dimEyes`: the warning under the face, Save stays on.
- Save keeps it and uses it. Leaving with changes asks "Leave without saving?", then `t,end`. A lost link: "Not saved. Try again", the colours stay on the phone.

- [ ] **Step 1: Tests** with real touches against the mock: a new theme from "fifi"; each of the six changed; a code typed, also a wrong one; drag 2 s = at most 21 tries and the last one is the final colour; leave = `t,end`; reload = the saved theme; name taken; a ninth; one deleted elsewhere while editing; the whole page in a theme with white background, and with all six the same: Stop red, every word readable (`|Y| >= 70`, measured on the page's elements); 320 x 568 and sideways.
- [ ] **Step 2 to 4:** run (fails), build, run twice (ALL OK) together with `test.mjs`, look at the pictures.
- [ ] **Step 5: Commit:** "Themes: make your own on the phone".

---

### Task 5: Everything together

- [ ] All tests of parts 1 to 4 and `head/build.sh`; `run.sh` calls `theme.sh` and `themes.sh`; static memory against before.
- [ ] Pictures: her tab with own themes, her face and menu in three own themes (one light), the phone's list, editor and warning.
- [ ] `CONTEXT.md`, commit "Themes: all tests in one run, notes".

## With the owner, after that

1. The pictures. 2. Onto her: only the display. 3. Make one theme by eye with her next to the phone: do the colours on her screen match? 4. Phone off in the middle: the old one is back after 5 s. 5. Off and on: still there.

## My calls, to check

- The colour picker is built into the page instead of the phone's own.
- Her own colours for words on menus may switch to black or white by themselves, when your eyes' colour couldn't be read there.
- A theme can also be changed while she drives; it's saved once she stands.
