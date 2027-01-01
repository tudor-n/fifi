# fifi and Appy: the link (contract for the head firmware)

_12 Dec 2026. Written with Appy's robot control (Appy: `docs/superpowers/specs/2026-12-12-robots-design.md`).
When the head (Waveshare ESP32-S3-Touch-LCD-4) has Wi-Fi and its
web server, it should serve exactly this, and Appy will drive fifi with no change on its side: set
`FIFI_URL=http://fifi.local` in Appy's `.env`._

Dummy (the arm) already serves the same API (RobotArmControl `docs/APPY.md`). Appy's client
(`robots/link.py`) is shared by both, so **the shapes below are fixed**. What fifi does with them is
fifi's business.

## What she serves now (1 Jan 2027, `head/main/appy.c`)

`GET /appy/state`, `POST /appy/load` and `POST /appy/stop`. Not there yet: `/appy/say`, `/appy/events` and the rest, so `live` is always false.
She can't feel what's in her: she knows what she was told, on her screen, the phone page or by Appy.

**In `/appy/state`, besides the keys below:**

    "held": "Cola, Tool",                                     null when she's empty
    "carrying": [{"name": "Cola", "kind": "Drink"}, {"name": "", "kind": "Tool"}],
    "changes": [{"what": "Cola", "in": true, "by": "appy", "ago_s": 40}]

`changes`: the last 20, newest first, `by` = `screen`, `phone` or `appy`. She has no clock, so they start anew when she's switched on; `carrying` stays.

**`POST /appy/load`**: "I put a Cola and a screwdriver in fifi and took the hat out" =

    {"in": ["Cola", "screwdriver"], "out": ["hat"]}
    -> {"ok": true, "carrying": [...], "not_found": [], "no_room": []}

- Out goes first. `ok` is false when something in `out` wasn't in her (`not_found`) or didn't fit (`no_room`, she takes 8). The rest is done all the same.
- One of her presets in `in` ("drink") = one of these without a name. In `out` a name wins, else one of that kind goes, one without a name first.
- Capitals and accents don't matter. Names are cut to 16 letters. At most 16 each way, 1024 bytes.
- Not valid: 400 with `{"ok": false, "result": "why"}`. A request with an `Origin` header (a website): 403.
- Sent twice = in her twice. After no answer, read `/appy/state` first.

## Rules

- **The Pico keeps all the safety.** The head only asks; the Pico refuses anything unsafe, as it
  does today (tilt or lift, cliffs, stalls, battery). The head must never bypass it.
- **Stop always works.** `POST /appy/stop` goes to the Pico over UART at once (all IN pins low,
  then brake), whatever else is happening. It needs no other permission and nothing else is
  queued behind it.
- **A gate, like Dummy's Live.** Proposal (Tudor to confirm): a "remote" toggle on her touch menu,
  on by default after boot. While it's off, `/appy/say` answers only questions (`where are you`,
  `battery`) and refuses the rest with `"refused: remote is off"`. Appy never turns it on.
- **Appy is a client, not a screen.** Anything the head shows (the face, the mission buttons) stays
  the head's own UI. Appy only talks HTTP.

## Endpoints (HTTP, JSON)

| | |
|---|---|
| `GET /appy/state` | `{live, awake, limp, arm, page_open, busy, moving, held, voice_mode, appy_mode, seq}`. For fifi: `live` = the remote toggle; `awake` = the motors are enabled; `limp` = parked and off; `arm` = `"up"` when the Pico answers on UART, else `"lost"`; `page_open` = true (her face is her page); `held` = `"bottle"` when the well sensor sees one, else null. Extra keys are fine (`battery_pct`, `docked`, `mission`, `where`). |
| `POST /appy/say {text, need_wake, intent}` | A phrase, as Tudor would say it. Reply: `{id, kind, cmd, ok, result, pending}`. `kind` is `command`, `unknown`, `nowake` (with `need_wake`, her name wasn't said) or `wake` (only her name). A trip is `pending` and ends with a `done` event. |
| `POST /appy/stop` | Stop now. `{ok, result}`. |
| `POST /appy/talking {on}` | Optional: Appy is talking. Only matters once fifi has ears of her own (ignore what they hear meanwhile, a stop apart). Answer `{"ok": true}`. |
| `POST /appy/wake`, `POST /appy/sleep` | Optional: answer `{"ok": false, "result": "fifi has no wake-up"}` until there is one (she has a power switch, not a strip outlet). |
| `GET /appy/events?since=N&mode=banter\|focus&wait=S` | A long poll, at most 5 s: `{seq, events}`. Events: `done {id, cmd, ok, result, held}` when a job ends; `live {on}` when the remote toggle changes; `stopped {by}`; optionally `report {did, why}` (her reaction, for Appy to comment on). Each poll also means "Appy is here, in this mode". |

## The phrases (`/appy/say`)

At least these. fifi can match them with a small table, since there's no speech recognition on the head:

| Phrase | What it does |
|---|---|
| "bring it to desk 2", "take it to desk 2", "deliver it" | the delivery trip (desk 1 → desk 2) |
| "come to desk 1", "come here", "come back" | the return trip |
| "go home", "go to your dock", "park" | to the home corner (v1: the square start) |
| "stop", "wait", "freeze" | stop (same as `/appy/stop`) |
| "where are you", "what's your battery" | questions: answered in `result`, allowed with the remote toggle off |

`need_wake: true` means Appy's mic heard it in focus mode. Count it only if it says "fifi" (or how
Whisper writes it: "fi fi", "fee fee", "phi phi").

## Done events

A trip cut short by a stop is `ok: false` ("stopped before it got there"), never "done".

A trip's `done` is ok when she arrived. When she didn't, `result` says why in plain words, because
Appy says that line out loud. Examples: "stopped: a cliff ahead at the keyboard", "the battery is
low (6.7 V)", "lifted, so I stopped".
