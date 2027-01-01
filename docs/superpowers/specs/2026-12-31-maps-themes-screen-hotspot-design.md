# Volume, drawn maps, driving from her screen, own themes, hotspot (design)

Date: 31 Dec 2026. Status: approved by the owner, 31 Dec 2026.

"Owner" marks what Tudor asked for or picked. "Call" marks what Claude filled in: correct any of them.

## Intent and why

fifi v1 is finished and drives well, but most of what she can do needs the phone and the home WiFi, and her map
only holds what she happened to bump into. The owner wants to:

- set how loud and how bright she is;
- give her a proper map of a desk before she drives on it;
- drive her and send her somewhere from her own screen, without a phone;
- make his own colour themes;
- use the phone when he is **next to her and there is no WiFi** (owner, 31 Dec).

## Goals, in build order

Each part goes onto her and gets tried before the next one starts.

1. **Volume and brightness**, on her screen and on the phone.
2. **Maps**: drawn on the phone with shapes, saved by name, with an auto learn switch per map.
3. **Her own screen**: tap an arrow to drive a step, tap the map to send her, start a saved route.
4. **Own themes**: colours only, saved next to the five built-in ones.
5. **Hotspot**: her own WiFi network, switched on by hand in her menu.

## Non-goals

- Driving her from far away (Tailscale, internet). Dropped by the owner on 31 Dec.
- Themes that change eye shapes, reactions or sounds. Colours only (owner).
- Correcting her position from landmarks. It stays wheels + gyro, so it drifts, as today.
- Changes to the keyboard route, the dock, charging, or Appy's link (`docs/APPY_LINK.md`).
- Phone app, accounts, several robots.

## Anti-goals: it failed if

- a new screen or message makes any stop slower or lets something skip it;
- she trusts a drawing more than her edge sensors;
- a switch-off at the wrong moment loses the saved maps;
- the phone page on the home WiFi works worse than it does today.

## Where things stand (checked in the code, 31 Dec)

- Display = ESP32-S3 (`head/main/`): face, screens, web server, map and planning. Body = Pico (`firmware/`):
  motors, sensors, sounds, **all safety**. They talk over I2C at 100 kHz.
- Brightness: `touch_backlight()` works, used only for 100 %, and 30 % after 60 s without a touch.
- Volume: `sounds.say(name, vol)` can scale, `CMD_VOLUME` exists on both sides, but nothing sends it and nothing
  reacts to it. `VOL` is fixed at 1.0, the loudest she goes.
- Map: `map.c`, one map, 320 x 320 cells of 20 mm (6.4 m), written only by her sensors, one start point (A = 0, 0),
  kept raw at the start of the `storage` partition (4 MB, otherwise empty).
- Drawn-line routes are saved in the phone's browser, not on her.
- Themes: 9 colours each, fixed in `face.c`; the phone page has its own copy of the list with a few more colours.
- Any touch on her screen while she moves = soft stop, again = carry on.
- WiFi: joins known networks only. The WebSocket accepts only her own page, at her IP or `fifi.local`.
- **The safety switch and speed slider of 30 Dec are on her but not committed.** They must be committed before any
  subagent starts from a copy of the repo.

## Approaches

| Question | Considered | Picked |
|---|---|---|
| Reaching her without WiFi | Own hotspot: works anywhere, only close by. Tailscale: from far, but needs WiFi where she is and a computer that stays on | **Hotspot** (owner) |
| When the hotspot opens | By itself when no known WiFi is found: nothing to do, but it needs rules for going back. By hand: simple and predictable | **By hand, in her menu** (owner) |
| Making a map | A: shapes with sizes, quick and to scale. B: finger on a grid, easily 5-10 cm off. C: drive around, then tidy up, no measuring but slow | **A, plus C as auto learn** (owner) |
| Where maps, routes, themes live | On the phone: less work, but her own screen can't use them. On her: every phone and her screen see the same | **On her** (call; told to the owner, no objection) |
| Arrows on her own screen | Hold to drive: direct, but the hand is in front of her front sensor, the screen moves away from the finger, and pressing can tilt her. Tap for steps: hand gone before she moves | **Tap for steps** (owner) |
| Own themes | All 9 colours by hand: easy to end up unreadable. A few picked, the rest worked out | **Six picked, the rest worked out** (call) |

## Part 1: volume and brightness

- **Her screen:** swipe up opens Status, as today. Tabs become Status, Settings, Theme. Settings has a Volume
  slider and a Brightness slider.
- **Phone:** a gear on the home screen opens Settings with the same two sliders. Moving one moves the other within
  a second.
- Volume 0-100 %, 100 = today's loudness, 0 = silent. Steps should sound even to the ear, not only on paper.
  When you let go of the slider and she's standing still, she says "fifi" at the new volume (call).
- Brightness 10-100 %, never lower, so her screen can always be found again (call). The dimming after 60 s goes to
  30 % or the set value, whichever is lower.
- Both are saved on the display and survive a switch-off. **The "fifi" at switch-on already uses the saved volume.**
- **A Stop or a touch must never wait behind a volume message.** Commands to the Pico go through one queue that
  repeats each one for up to 2 s, so volume needs its own way or a place behind everything else.

## Part 2: maps

### What a map is

- A name, an auto learn switch, shapes, start points, and what she learned. Up to 10 maps (call).
- **Shapes** (owner: obstacles, edges, start points):
  - **Desk**: a rectangle. Several may overlap, for an L-shaped desk. Outside all desks = edge. No desk on the map
    = a floor: everything not drawn is free.
  - **Obstacle**: a rectangle.
  - **Line**: drawn by finger, either an edge or an obstacle, for anything not square.
  - Rectangles are not rotated (call): use a line for slanted things.
- **Start point**: a spot and the way she faces there. Letters A to F, up to six (call).
- **Learned**: the cells her sensors wrote. Kept apart from the shapes; one never overwrites the other.
- Everything must fit in 6 x 6 m.

### Auto learn

- **Off** (default for a map you draw): what she meets is used for this trip only. She stops, backs off and finds a
  way round, exactly as today, and forgets it when the trip ends. New tries within one trip don't count as an end.
  With the sticks: forgotten when the drive ends. During the trip it's on the map in a paler colour.
- **On** (default for "New map by driving"): it stays, as today. Drawn shapes stay too, whatever she sees.
- Switching it off freezes what she learned so far. Tidying up = drawing shapes on top, and an **eraser** that only
  removes learned cells.

### Her sensors always win

- A drawn desk never makes an edge safe. All stops in `remote.py` stay as they are and don't know about the map.
- Ground you drew counts as known: A to B may use Normal speed there. But an edge she really sees on drawn ground must
  be treated like any edge today, including the guess that it continues in a straight line. So "drawn" ground and
  ground she has driven on must be told apart.
- A to B only: two edges seen in one trip more than 3 cm inside the drawn desk = the trip ends, and the phone says:
  "The desk ends sooner than you drew it. Is she on the right start point?" Her position is then unknown: you pick a
  start point again before the next trip. What she met on that trip is thrown away, also with auto learn on, because
  it's probably all in the wrong place. So with auto learn on, a trip's finds join the map only once the trip has
  ended normally. (call) Sticks and drawn lines just stop at an edge, as today.
- She keeps the same distances as today: her middle 12 cm from edges, 8 cm from obstacles. So the lane beside the
  keyboard stays closed for A to B, as it is now.

### Drawing (phone)

```
 ‹ Maps          Desk 1            Save
 ┌──────────── 140 cm ────────────┐
 │  ▲A                  ┌──────┐  │
 │                      │ 15x20│  │ 60 cm
 │        ┌──────────┐  └──────┘  │
 │  ►B    │  45 x 15 │            │
 └────────┴──────────┴────────────┘
 [Desk] [Obstacle] [Line] [Start] [Erase]
 Auto learn  ( off )        Undo   Delete
```

- Send her gets the map's name at the top. Tapping it opens Maps: the list, "Draw a map", "New map by driving",
  rename, copy, delete (delete asks once).
- A tool puts a shape in the middle; drag it to move, drag a side to resize. Sizes show in cm while dragging and snap
  to 1 cm. Tapping the number lets you type it. Two fingers zoom and move the view.
- Start points: drag to move, drag the arrow to turn (15 degree steps, call).
- No editing while she moves. Leaving with unsaved changes asks first.

### Using a map

- After a switch-on, a lift or a change of map she doesn't know where she is. The phone shows the start points; you
  tap the one you set her on. The text says how to set her down: "A: 6 cm from the left edge, 4 cm from the front,
  facing right". The distances are from the desk's edge to **her shell**, since that's what you can see. (Shell size:
  from the CAD her wheel axle, which is her position on the map, is 59 mm from the shell's sides and back and 80 mm from its
  front. Kept in one place in the code, checked with the owner before it goes onto her: the front bumper may add to it.)
- A start point may be anywhere the whole shell fits on the desk, so also in her corner. She can leave it, but
  sending her back to one that's closer than 12 cm to an edge ends "as close as she can get" (call: no exception to
  the distance, since she can't see behind her).
- "She hasn't moved" stays, for the same map only.
- A map without a start point can be saved, but not used.
- Tapping close to a start point when sending her picks that start point.
- **First start with this version:** her present map becomes "My map", auto learn on, start point A where it is now.
- Changing a map she's on keeps her position.

### Routes

- "Draw a line" works as today: the line starts from wherever she stands, on any map. Saved lines move onto her
  (up to 12, call). Lines saved in a phone's browser are copied to her once, the first time that phone connects.

### Saving

- A switch-off in the middle of saving must leave the old version readable. Damaged data = that one map is missing
  and the others still load.

## Part 3: her own screen

Double tap opens the menu, as today, with **Drive**, **Send her**, **Keyboard route**, and from part 5 on **Hotspot** with its
on/off switch. Four rows, so they get a bit lower than the one there is now.

### Drive: tap for steps (owner)

```
 +-----------------------+
 | x        o o          |
 |        [  ^  ]        |
 |   [ < ] 30 cm [ > ]   |
 |        [  v  ]        |
 |  Tap, then hands off  |
 +-----------------------+
```

- One tap on forward or back = **10 cm**, one tap on left or right = **45 degrees**. Taps on the same arrow add up, and the
  sum shows in the middle ("30 cm", "90 degrees"). A tap on another arrow starts over with that one. The cross cancels.
- **She waits 1 s after the last tap**, so the hand is gone, then goes.
- At most 50 cm forward, 180 degrees, and 20 cm back per go: she has no sensors behind her, and the screen says so (call).
- **Any touch while she moves stops her**, as everywhere else. Here the step is then over; a second touch doesn't carry on (call).
- The arrows stay open when she stops, for the next step. Up = forward, the way her face looks. **Left and right are
  as you see them** when you stand in front of her: tap the right arrow and her face swings to your right, which is
  her own left (call).
- Crawl speed, all sensors and stops on, no safety switch here (call). No change on the Pico: its own rules hold, also
  "no new message for 300 ms = stop" if the steps are sent as stick messages.
- Her screen wins over a phone: the phone then shows that she's being driven from her screen.
- When something stops her, the screen says why, in the phone page's words.

### Send her

- Shows the current map fitted to the screen, her on it, and the start points. Tap a spot, then **Go**. Crawl
  speed (call). No zoom.
- The map's name at the top opens the list of maps. **Routes** opens the saved lines.
- If she doesn't know where she is: "Where is she?" and you tap a start point.
- Once she moves, her face comes back and any touch stops her, as today. When she can't get there, the screen says so.
- Drawing and editing maps stays on the phone.

## Part 4: own themes

- Phone, Settings > Themes: the built-in five and yours. "New theme" starts as a copy of the one in use.
- You pick six colours: **background, eyes, menus, buttons, accent, warnings**. The rest is worked out from these so
  it stays readable: grey text, text on buttons, "ok", and the phone page's extra ones. The phone's Stop button keeps its red.
- **Every change shows on her face at once**, and the phone page follows. Not saved yet: leaving the editor or losing
  the phone for 5 s brings the saved theme back.
- Eyes that are hard to see on the background get a warning, not a block (call).
- Up to 8 own themes, names up to 16 letters (call). Built-in ones can't be changed or deleted. Deleting the one in
  use goes back to "appy".
- Her Theme tab shows them all, in more pages when needed: swiping sideways goes through the pages and tabs.
- `tools/fifi.py face theme NAME` keeps working for the built-in ones.

## Part 5: hotspot

- **A plain on/off switch in her double-tap menu (owner), never by itself.** On = she leaves the WiFi and opens her own
  network **"fifi"**. Off = she closes it and looks for the home WiFi again, as today.
- Only on her screen, not on the phone (call): the phone would cut itself off with it, and you're next to her anyway.
- It stays on until switched off. **After she has been switched off and on it's off again** (call), so she can't be missing
  from the home WiFi because of a forgotten switch. While it's on she doesn't search for other networks, so driving isn't
  interrupted.
- When she isn't on any WiFi, the menu says "No WiFi" on the Hotspot row, so you know to turn it on (call).
- WPA2 password: random, made once on her, saved, 10 easy characters (no 0/O, 1/l). It's needed because anyone who
  can open her page can drive her.
- **Joining:** switching it on shows a QR code on her screen that joins the network, with the name and password as
  text below. Once a phone has joined, it shows a second QR code that opens her page at `http://192.168.4.1`. One line says: "If your
  phone says there's no internet, stay connected." While it's on, tapping the row's name shows the codes again; the switch turns it off.
- The page does everything it does at home. The WebSocket check must accept the hotspot address, and still nothing but
  her own page.
- With the switch off, WiFi and updates at home work exactly as now.

## Constraints

- All safety stays on the Pico. This work touches the Pico only for the volume.
- Pico: no big memory blocks per event, make buffers once at import (the lost-sounds bug of 29 Dec). A control step stays under ~20 ms.
- Display: drawing never waits for flash or the network. Flash writes and planning stay in their own tasks.
- Delivery over WiFi with `tools/fifi.py`, not USB. A new display firmware falls back by itself if it isn't confirmed.
- Look: the owner's design as it is on her now (sizes, fonts, tone of the texts). Dark is the default.
- Money is tight: no new parts.
- **No version stamp without asking the owner.**

## How it gets checked

- All PC tests that exist keep passing: `tools/test_*.py`, `head/sim/run.sh`, `head/web/test.mjs`. Every part adds its own there first.
- Must be covered on the PC: a Stop sent while volume messages are waiting; a drawn desk bigger than the real one (never falls);
  auto learn off really forgets, and on keeps; drawn shapes survive what she sees; a save cut off halfway; the old map and
  phone routes carried over; taps adding up, the 1 s wait, a touch in the middle of a step and a dead touch chip on the Drive screen.
- Pictures of every new screen, hers and the phone's, for the owner to look at before they go onto her.
- On her, with the owner beside her: volume by ear, brightness by eye, steps on the floor before the desk (length, angle, hand out of the way in time), one drawn desk
  with one undrawn thing on it, a phone on the hotspot with the home WiFi out of reach.
- Free internal memory on the display before and after each part; the hotspot needs some.

## Left to the builder

File format and storage layout, messages between page and display, how layers are kept in memory, code structure, exact positions
and sizes on the screens, how the worked-out colours are calculated, and the split into tasks. Parts share `net.c`,
`screens.c` and `page.html`, so two subagents must not edit those at the same time.

## Checked by a second reader (31 Dec)

A subagent read this against the code. Its points are worked in above: start points near an edge, what happens after "the
desk ends sooner", the shell's size, and a hand in front of her screen (the reason for tap for steps).
