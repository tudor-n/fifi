# What's in fifi: put in, take out, and Appy knows

_1 Jan 2027. Owner approved the approach and the design in chat ("Yes, on her"). Calls marked (call) are Claude's._

## Why
Owner: "she should remember it so that appy can know what's in her, what i take out/put in and have him in the future be able
to be told 'i put x,y,z into fifi and took out a,b,c' and change it/know it". She has no load sensor: she knows what she's told.

## Goals
- Hold two fingers on her screen for 1 s: a screen with what's in her. Tap to put in, tap to take out. No phone or PC needed.
- Three presets to start with: Drink, Tool, Snack. Presets can be added and removed.
- A thing can have a name of its own.
- Appy can read the list and the recent changes, and change the list, over the WiFi.

## Not now
- A message when she arrives; the rest of the Appy link (trips, `/appy/say`, events); Appy's own tool (his repo, after this).
- No change to how she drives, none on the Pico, no load sensor, no typing on her screen.

## Approaches
| | Trade-off | |
|---|---|---|
| **The list on her** | works without the PC, all see the same list; Appy needs one small tool | **picked by the owner** |
| The list in Appy | less on her, but nothing works with the PC off | |
| On her, and she reads Appy's sentences (`/appy/say`) | no change in Appy, but she'd need to understand free speech | |

## Design
- **A thing** = a name (may be empty) and a kind (a preset's name, may be empty), at least one of them. Up to 8. Shown by its
  name, else its kind. Two of the same are allowed.
- **Names:** at most 16 letters and 48 bytes, as map names are (call).
- **Presets:** up to 6, no two alike. Removing one leaves the things already put in with it alone.
- **Kept** in flash: things and presets, 1 s after the last change, never while she moves (as volume and brightness).
- **Changes:** the last 20: in or out, what, by her screen / the phone / Appy, seconds ago. She has no clock: lost when switched off.
- **Her screen** (only from her face, standing still; while she moves any touch stops her, as always): title "In me", a cross,
  things in two columns of four, presets along the bottom. More than four presets: three and "More", which shows the next three.
  A tap on a thing takes it out. Full: "She's full. Take something out first". Closes after 30 s untouched (call).
- **Status:** the row "Bottle: No sensor yet" becomes "Carrying" with the names, cut with "..." when too long, or "Nothing".
- **Phone page:** a row "In her" in Settings opens the same list: put in, take out, name a thing, add and remove presets (call: naming only here).
- **Appy**, plain HTTP, same shapes as `docs/APPY_LINK.md`:
  - `GET /appy/state`: the contract's keys + `carrying: [{name, kind}]` + `changes: [{what, in, by, ago_s}]`, newest first. `held` = the names
    joined with ", ", or null. `live` is false: she takes no orders from Appy yet.
  - `POST /appy/load {"in": ["x"], "out": ["a"]}` -> `{ok, carrying, not_found, no_room}`. Out first, then in. `ok` = both lists empty.
    "in": a preset's name = an unnamed thing of that kind, else a thing with that name. "out": a name wins over a kind; a kind takes one of that kind.
    Upper / lower case and accents don't matter.
  - `POST /appy/stop`: stops her, as the phone's Stop (call: with `FIFI_URL` set, Appy sends his "stop" here, so it has to work).
  - A request with an `Origin` header is refused: a website in the owner's browser can't change the list.

## How it gets checked
Tests on the PC for the list, her screen, the phone page and the addresses; pictures for the owner before anything goes on her.
Going on her is a separate yes.
