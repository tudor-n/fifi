# Part 5: Hotspot Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status: waits for the owner's OK. Nothing of this is built. It starts once part 4 (themes) is on her and tried.**

**Goal:** Control fifi from the phone next to her where there's no WiFi: a switch in her double-tap menu opens her own network.

**Architecture:** The WiFi part of `net.c` moves into `wifi.c` with one small state machine: home (as today) or hotspot. Her screen flips the switch and shows two QR codes, one after the other.
The page and the WebSocket stay the same; only the address check learns the hotspot's address.

**Tech Stack:** C / ESP-IDF 5.5.3 (`esp_wifi` AP mode, its DHCP server), LVGL 9.5 with its own QR code part, C tests on the PC.

**Spec:** `docs/superpowers/specs/2026-12-31-maps-themes-screen-hotspot-design.md`, "Part 5", "Constraints", "How it gets checked"

## Global Constraints

- "**A plain on/off switch in her double-tap menu, never by itself.** On = she leaves the WiFi and opens her own network **"fifi"**. Off = she closes it and looks for the home WiFi again, as today."
- "**After she has been switched off and on it's off again**". The switch is never saved.
- "WPA2 password: random, made once on her, saved, 10 easy characters (no 0/O, 1/l)." It's never logged, never in an answer over the network, never in the repo. Tests use a made-up one.
- "The WebSocket check must accept the hotspot address, and still nothing but her own page."
- "With the switch off, WiFi and updates at home work exactly as now."
- The page's address there is `http://192.168.4.1`.
- Free internal memory is tight: with the hotspot on and two phones connected at least 20 KB must stay free. That can only be measured on her. The PC build reports the static part.
- The page and drawing never wait for WiFi. Flash (the password, once) is written only in `map_task` while she stands.
- No change on the Pico. No new libraries. No version numbers. Never contact the robot, never open, print or commit `head/main/secrets.h`.
- Commits end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.

## Review Focus

1. The switch is flipped back and forth quickly, or while she's still looking for the home WiFi. (Task 1)
2. The hotspot can't start (no memory): she says so, goes back to the home WiFi and nothing hangs. (Tasks 1, 2)
3. A new firmware on trial (180 s to confirm) while the hotspot is switched on: she'd fall back to the old one. (Task 1)
4. She's driving when the network changes under the phone: the sticks go quiet, she stops within 300 ms, as today. (Task 3)
5. Another website, open on the phone, tries to reach `192.168.4.1`: refused. (Task 3)

## Files

| File | Job | Task |
|---|---|---|
| `head/main/wifi.c`, `wifi.h` (new), `net.c`, `store.c`, `store.h`, `main.c`, `CMakeLists.txt`, `head/sim/wifi_test.c`, `wifi.sh` (new) | home WiFi or hotspot, password | 1 |
| `head/main/screen_hotspot.c` (new), `screens.c`, `head/sim/sim_hotspot.c` (new), `head/sdkconfig.defaults` | switch in the menu, codes | 2 |
| `net.c`, `head/sim/ws_test.c`, `head/web/page.html`, `mock.mjs`, `test.mjs`, `head/sim/run.sh`, `CONTEXT.md` | address check, words, all together | 3 |

Tasks 1 and 2 can be built at the same time once `wifi.h` below is in; Task 3 comes last.

---

### Task 1: Home or hotspot (`wifi.c`)

**Interfaces, produces:**

```c
typedef enum { W_HOME_SEARCH, W_HOME, W_SPOT_START, W_SPOT, W_SPOT_FAILED } wifi_what;
typedef struct { wifi_what what; int phones; char ip[16]; } wifi_state_t;       // ip = her address on the network she's on, "-" = none
void wifi_start(void);                      // from net_start(), as today
void wifi_hotspot(bool on);                 // returns at once. Refused while a new firmware is on trial
bool wifi_hotspot_ok(void);                 // false = on trial, the switch is off and grey
wifi_state_t wifi_state(void);
const char *wifi_password(void);            // 10 characters, for her screen only
void wifi_tick(void);                       // map_task: saves a new password
```

**How it works:** all changes run in one place (the event handler and one timer), never in the caller. On: stop the retry timer, leave, `WIFI_MODE_AP`, SSID "fifi", WPA2, channel 6, at most 2 phones, start. Off: stop the AP, back to `WIFI_MODE_STA` and `join()` with the first network, retries as today.
A flip while a change is under way is remembered and done after it; only the last one counts. A start that fails or takes longer than 5 s: `W_SPOT_FAILED`, home again. No NAT, no internet.
Password: from `esp_random()`, letters and digits without `0 O o 1 l I`, made on the first `wifi_hotspot(true)`, kept in NVS `"spot"`. Saving waits until she stands; the network starts with it anyway.

- [ ] **Step 1: Tests** in `wifi_test.c` (`esp_wifi_*`, events and timers faked, time by hand): switch off = the same calls in the same order as today's `net.c`, over 20 minutes with the network gone and back (record today's first, then move the code); on, off, on within 100 ms; on while searching; start fails; start never answers; a phone joins, leaves; off = home again with retries at 1 s and 10 s; while on: no search, not once in an hour; restart: off; the password has 10 allowed characters, stays the same, is in no log line; on trial: refused.
- [ ] **Step 2 to 4:** run `head/sim/wifi.sh` (fails), build, run it and `head/build.sh` (ok), report static memory.
- [ ] **Step 5: Commit:** "Hotspot: home WiFi or her own network".

---

### Task 2: The switch and the codes

- **Menu:** a fourth row "Hotspot". Four rows of 76 px, 8 px apart, from y = 140. On its right a switch as on the phone; beside it "On", "No WiFi" (searching for more than 15 s and off), or nothing. Grey with "After the update" while on trial.
- A tap on the switch flips it. Tapping the row beside the switch while it's on shows the codes again.
- **Code 1**, when it's on and no phone is there: QR `WIFI:T:WPA;S:fifi;P:<password>;;`, 240 x 240, always dark on white with a white border whatever the theme; below "Network: fifi" and "Password: ..." in `inter_20`, and "If your phone says there's no internet, stay connected."
- **Code 2**, once a phone has joined: QR `http://192.168.4.1`, "Now open her page", the address as text. Back to code 1 when the last phone leaves. The cross or a swipe down closes it; the hotspot stays on.
- Starting: "Opening her network". Failed: "Didn't work. She's looking for the home WiFi again".
- `CONFIG_LV_USE_QRCODE=y`; the codes' buffers in PSRAM.

- [ ] **Step 1: Tests in `sim_hotspot.c`:** both codes are read back from the picture by a decoder on the PC (`zbarimg` if it's there, else the bits compared with LVGL's own encoder run separately) in all built-in themes and in one light own theme; four rows, each tap does its own thing; switch on, phone joins, leaves; failed; on trial; "No WiFi" after 15 s and gone when it's back; she drives off while the code shows: it closes. Pictures.
- [ ] **Step 2 to 4:** run (fails), build, run (0 `FAIL`), look at the pictures.
- [ ] **Step 5: Commit:** "Hotspot: switch in her menu, codes to join".

---

### Task 3: The address check, and everything together

- [ ] **Step 1: Tests in `ws_test.c`:** hotspot on: Host and Origin `192.168.4.1` accepted, `fifi.local` too; any other Host or Origin, or none: refused; hotspot off: `192.168.4.1` refused. In `test.mjs`: "No connection" says "Is she switched on, and is your phone on the same WiFi, or on her own?".
- [ ] **Step 2:** `ws_check` uses `wifi_state().ip`. mDNS also answers in the hotspot. `calm_t` and the power saving calls only in the home WiFi. `/status` gets `"net":"home"` or `"hotspot"`, never the password.
- [ ] **Step 3: All tests** of parts 1 to 5, `head/build.sh`; `run.sh` calls `wifi.sh`.
- [ ] **Step 4: Pictures** of the menu, both codes, "No WiFi".
- [ ] **Step 5: `CONTEXT.md`** and **commit:** "Hotspot: all tests in one run, notes".

## With the owner, after that

1. The pictures.
2. Onto her at home, hotspot off: WiFi, page and `tools/fifi.py` as before. Free memory.
3. Hotspot on next to her: join with code 1, open with code 2, drive on the floor, Stop. Free memory again, with one and two phones.
4. Off: she's back in the home WiFi by herself. Then on, switch her off and on: the hotspot is off.
5. Where the home WiFi can't be reached: the same once more.

## Left out

- Internet through her, a page that opens by itself after joining (phones then often leave the network again), more than 2 phones, updates over the hotspot (`tools/fifi.py` looks for `fifi.local`; it may work, but isn't promised).

## My calls, to check

- While a fresh firmware is still on trial the switch is off, or she would fall back to the old one.
- At most 2 phones at a time, to save memory.
