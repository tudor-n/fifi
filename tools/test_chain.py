"""The whole way on the PC: a phone's messages and a step of her own screen -> the display's real net.c (h_ws), step.c, map.c and link.c ->
   her real program (firmware/). Who may move her, and what stops her.
   python3 tools/test_chain.py      Played here: the wire, the touch chip, and the Drive screen's calls (screen_drive.c: head/sim/sim_drive.c has the real one)"""
import ctypes, itertools, json, subprocess, tempfile
B = tempfile.mkdtemp()
from sim_fifi import *
import sim_fifi
subprocess.run([FW + "/../head/sim/chain/build.sh", B], check=True)
S = 8.0; FWD, BACK, LEFT, RIGHT = range(4); WHAT = ["none", "on", "done", "touched", "blocked", "lost"]; NAV = ["none", "going", "there", "near", "no way", "gave up", "stopped", "short"]
so_n = itertools.count(); MEM = (ctypes.c_uint8 * 256).from_buffer(M)
class Her:
    """Her display. Every ms of the simulation runs its tasks up to now."""
    trial = 0      # 1 = it's a new firmware that nobody has confirmed yet
    def __init__(s):
        so = "%s/chain%d.so" % (B, next(so_n)); subprocess.run(["cp", B + "/chain.so", so]); s.c = c = ctypes.CDLL(so)      # own copy = fresh variables
        c.step_go.restype = c.step_held.restype = c.t_init.restype = c.t_ws.restype = c.map_go.restype = c.link_path.restype = c.t_put.restype = c.net_updating.restype = ctypes.c_bool; c.t_run.argtypes = [ctypes.c_int64]
        s.v("on_trial").value = Her.trial; assert c.t_init(MEM); s.out = ctypes.create_string_buffer(900); s.ended = []; s.was = None; s.next = {}; s.push = {}; s.ok = []
    def v(s, n): return ctypes.c_int.in_dll(s.c, n)
    def info(s): a = (ctypes.c_int * 5)(); s.c.t_info(a); return WHAT[a[0]], a[1], a[2]
    def nav(s): a = (ctypes.c_int * 5)(); s.c.t_info(a); return NAV[a[3]]
    def each(s):
        s.c.t_run(W.us); w = s.info()
        if w[0] not in ("none", "on") and s.was == "on": s.ended.append((W.us / 1e6 - S,) + w + (W.x, W.y, W.h))
        s.was = w[0]
        for p, m in s.push.items():      # a stick that's held: every 50 ms, as web/page.html
            if W.us >= s.next.get(p, 0): s.next[p] = W.us + 50000; s.say(m, p)
    def say(s, m, phone=5): assert s.c.t_ws(phone, m.encode(), s.out); s.last = json.loads(s.out.value); return s.last      # -> her state
    def open(s, on=True): s.c.t_open() if on else s.c.step_hold(False)      # as drive_open() / drive_closed()
    def tap(s): s.seen = s.c.step_stops()      # the last tap before go()
    def go(s, d, n): s.ok.append(s.c.step_go(d, n, getattr(s, "seen", s.c.step_stops()))); s.__dict__.pop("seen", None)
    def finger(s): s.c.step_stop(); s.c.link_pause(ctypes.c_int64(0))      # as drive_touch() while a step is on
def run(script, secs, each=None, **k):      # script: [(s after S, what(her))]
    h = Her()
    def e(): h.each(); each and each(h)
    go([(S + t, lambda f=f: f(h)) for t, f in [(-.6, lambda h: h.c.t_put())] + script], S + secs, each=e, **k); return h
t_ = lambda: W.us / 1e6 - S
def way(t0=0, t1=99): q = [q for q in W.trail if S + t0 <= q[0] <= S + t1]; return round(sum(math.hypot(b[1] - a[1], b[2] - a[2]) + abs(b[3] - a[3]) for a, b in zip(q, q[1:])), 3)      # mm + degrees, every bit of it
still_from = lambda t: all(abs(q[4]) < 2 for q in W.trail if q[0] > S + t)
ORDERS = ["d,100,0,1", "d,100,0,2", "d,-60,0,2", "d,0,100,1", "d,100,0,5", "d,100,0,%d" % (2 + 8 * 25), "r,1,0,0,300,0", "r,2,0,0,300,0", "g,1,300,0", "g,2,300,100", "h,1", "h,2"]      # every way a phone can move her
name = {"d": "stick", "r": "line", "g": "go there", "h": "into the dock"}

# ---- who has the sticks ----
for m in ORDERS:
    push = m[0] == "d"
    do = lambda h: h.push.__setitem__(5, m) if push else setattr(h, "a", h.say(m))
    h = run([(0, do)], 4); moved = way(); check("arrows closed, %s (%s): she goes" % (name[m[0]], m), moved > 50 and h.last.get("scr") in (None, 0) and not h.last["no"], "%.0f" % moved)
    h = run([(-.2, Her.open), (0, do)], 4); check("  arrows open: 0 mm", way() == 0 and h.last.get("scr") == 1 and (push or h.a["no"] == 1) and h.nav() == "none", "%.1f" % way(), h.last if way() else "")
h = run([(0, Her.open), (1, lambda h: setattr(h, "a", h.say("p"))), (2, lambda h: h.open(False)), (2.1, lambda h: setattr(h, "b", h.say("p"))), (3, lambda h: setattr(h, "r", h.say("r,1,0,0,300,0")))], 6); check("closed again: a phone may drive her", h.a.get("scr") == 1 and h.b.get("scr") == 0 and not h.r["no"] and way(3) > 50)

# ---- a phone pushes all the time while steps are driven ----
for what, m in (("crawl", "d,100,0,1"), ("fast", "d,100,40,%d" % (2 + 8 * 25)), ("safety off", "d,100,0,5")):
    h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, m)), (.3, lambda h: h.push.__setitem__(6, m)), (1, lambda h: h.go(FWD, 100)), (6, lambda h: h.go(LEFT, 90)), (11, lambda h: h.go(BACK, 100))], 16); e = h.ended
    check("two phones push (%s), her own steps go as ever" % what, h.ok == [True] * 3 and [q[1] for q in e] == ["done"] * 3 and abs(e[0][4] - 100) < 10 and abs(e[1][6] - 90) < 5, [(round(q[0], 1),) + q[1:4] for q in e])
    got = [round(way(a + .5, b), 2) for a, b in ((-.5, 1), (e[0][0], 6), (e[1][0], 11), (e[2][0], 16))] if len(e) == 3 else [99]; check("  and 0 mm in between", got == [0] * 4, got)
# the finger after a step: her body still listens to sticks for 1.5 s, so the screen only takes it for a tap. A stick in there set her off under it
most = 0
for after in (.45, .7, 1.0, 1.4):
    for late in (0, .007, .014, .02):
        def each(h):
            if h.ended and not hasattr(h, "p") and t_() >= h.ended[0][0] + after: h.p = t_(); h.push[5] = "d,100,0,2"
        h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 100))], 7, each=each); most = max(most, way(h.p))
check("a stick 0 to 20 ms before a finger lands, 0.45 to 1.4 s after a step: 0 mm under it", most == 0, "%.1f mm" % most)

# ---- her screen takes the sticks while a phone drives ----
for what, m in (("crawl", "d,100,0,1"), ("200 mm/s", "d,100,0,2"), ("500 mm/s, safety off", "d,100,0,%d" % (6 + 8 * 25))):
    h = run([(0, lambda h: h.push.__setitem__(5, m)), (2, Her.open)], 6); far = way(2); check("she's driven (%s) as the arrows open: stops at once" % what, 0 < far < (40 if "500" not in what else 130) and still_from(2.6), "%.0f mm more" % far)
h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, "d,100,0,1")), (2, lambda h: h.open(False)), (5, lambda h: h.push.__setitem__(5, "d,0,0,1")), (5.3, lambda h: h.push.__setitem__(5, "d,100,0,1"))], 7)
check("the arrows close while a phone still pushes: she stays until that stick was let go", way(0, 5.3) == 0 and way(5.3) > 50, "%.0f, then %.0f" % (way(0, 5.3), way(5.3)))
h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, "d,100,0,1")), (2, lambda h: (h.push.clear(), h.open(False))), (4, lambda h: h.push.__setitem__(6, "d,100,0,1"))], 6); check("  another phone may", way(0, 4) == 0 and way(4) > 50)

# ---- a phone's Stop ----
for t in (.02, .1, .3, 1.5):
    h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 300)), (t, lambda h: (setattr(h, "x", W.x), h.say("s")))], t + 5); check("a phone's Stop %.2f s into a step: over, she stands" % t, h.info()[0] == "touched" and W.x - h.x < 20 and still_from(t + .6) and h.last["scr"] == 1, h.info(), "%.0f mm more" % (W.x - h.x))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 300)), (1, lambda h: h.say("s")), (3.5, lambda h: h.go(FWD, 100))], 9); check("  and the next step goes", [q[1] for q in h.ended] == ["touched", "done"], h.ended)

for t in (.9, .5, .05, 0):
    h = run([(-1.5, Her.open), (-1, Her.tap), (-t, lambda h: h.say("s")), (0, lambda h: h.go(FWD, 300)), (4, Her.tap), (5, lambda h: h.go(FWD, 100))], 10)
    check("a phone's Stop %.2f s before a step starts, after the last tap: 0 mm" % t, h.ok[0] is False and way(-1, 5) < .1, h.ok, "%.0f mm" % way(-1, 5)); check("  tapped again: she goes", h.ok[1] and [q[1] for q in h.ended] == ["done"] and way(5) > 90, h.ended)

# ---- a phone's order that was already past the check as the arrows opened ----
for m in ORDERS:
    for n in (1, 2):
        def order(h): h.v("opens_in").value = n; h.a = h.say(m)
        h = run([(0, order), (4, lambda h: h.go(FWD, 100))], 9); check("%s (%s), the arrows open %s: she stays" % (name[m[0]], m, "before it's carried out" if n == 1 else "right after"), h.a["scr"] == 1 and way(0, 4) < .1 and h.nav() in ("none", "stopped"), "%.0f mm" % way(0, 4), h.nav())
        if m in ("d,100,0,2", "r,1,0,0,300,0"): check("  her own step goes after it", [q[1] for q in h.ended] == ["done"], h.ended)

# ---- the steps, over the real link ----
for what, d, n in (("10 cm", FWD, 100), ("50 cm", FWD, 500), ("20 cm back", BACK, 200), ("90 degrees to her left", LEFT, 90), ("180 to her right", RIGHT, 180)):
    h = run([(-.5, Her.open), (0, lambda h: h.go(d, n))], 9); real = W.x if d < LEFT else W.h; want = n if d in (FWD, LEFT) else -n
    check(what, h.info()[0] == "done" and abs(real - want) < (10 if d < LEFT else 5) and still_from(h.ended[0][0] + .5), h.info(), "%.1f" % real)
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: (setattr(h, "x", W.x), h.finger()))], 6); check("a finger: over", h.info()[0] == "touched" and W.x - h.x < 20 and still_from(2), "%.0f mm more" % (W.x - h.x))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: h.open(False) or h.c.step_stop())], 6); check("the screen closes: over", h.info()[0] == "touched" and still_from(2))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500))], 9, desk=(-500, -500, 265, 500)); check("an edge: over, she says which", h.info()[0] == "blocked" and h.info()[1] in (1, 2) and not W.fell and way(h.ended[0][0] + .5) < .1, h.info())
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("touch_ok"), "value", 0))], 6); check("the touch chip goes silent: over", h.info()[:2] == ("lost", 8) and still_from(2), h.info())
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("cut"), "value", 1))], 6); check("the wire is off: over in 0.4 s, also without one heartbeat", h.info()[0] == "lost" and h.ended[0][0] < 1.95 and still_from(2.1), h.ended)
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("cut"), "value", 1)), (3, lambda h: setattr(h.v("cut"), "value", 0))], 7); check("  back after 1.5 s: she stays", h.info()[0] == "lost" and way(2.3) == 0, way(2.3))

# ---- an update of the display: nothing starts her meanwhile, and she stands before the display restarts (then nothing could stop her for 4 s) ----
OTA, BACK_TO_OLD, ENTER, KEEP = range(4)      # t_req(), 2 s for the whole firmware
step = lambda h: h.go(FWD, 300)
past = {      # a start that had its look at the update before it came: nothing refuses it any more
    "a line": lambda h: h.c.link_path((ctypes.c_int16 * 4)(0, 0, 900, 0), 2, 1), "go there": lambda h: h.c.map_go(600, 0, 1), "her own step": lambda h: h.c.t_step_past(500), "a phone's stick": lambda h: h.c.link_drive(ctypes.c_int8(100), ctypes.c_int8(0), ctypes.c_uint8(2)), "an emote": lambda h: h.c.link_send(1, 0)}
def watch(h):      # when the display went, and how she stood then
    if h.v("dead").value and not hasattr(h, "gone"): h.gone = t_()
said = lambda h: h.c and ctypes.string_at(ctypes.addressof(ctypes.c_char.in_dll(h.c, "said"))).decode()
req = lambda n: lambda h: (h.c.t_req(n), setattr(h, "r", said(h)))
late = lambda m: lambda h: h.c.t_ws(5, m.encode(), h.out)      # a phone's message that has to wait its turn
off = lambda h: setattr(h.v("cut_off"), "value", 1)

h = run([(0, req(OTA)), (1, step)], 9, each=watch); check("an update comes in: her own step is refused, she stands", h.ok == [False] and way(0) < .1 and 2 < h.gone < 3, h.ok, "%.0f mm" % way(0), getattr(h, "gone", None))
for m in ORDERS:
    push = m[0] == "d"
    h = run([(0, req(OTA)), (1.9, late(m)), (2.2, lambda h: setattr(h, "a", h.say(m)))], 7, each=watch); check("  %s (%s), during it and right before the restart: 0 mm" % (name[m[0]], m), way(0) < .1 and h.a["no"] == (not push) and hasattr(h, "gone"), "%.0f mm" % way(0))
for what, f in past.items():
    worst = 0; gone = []
    for at in (1.2, 1.9, 2.02, 2.1, 2.2, 2.3, 2.4, 2.5):
        h = run([(0, req(OTA)), (at, f)], 10, each=watch); gone.append(h.gone); worst = max(worst, way(h.gone))
    check("%s right before the restart: she stands by then, and stays" % what, worst < .1 and max(gone) < 4.6, "%.0f mm after it" % worst, gone)
h = run([(0, req(OTA)), (1, off), (1.3, step)], 5); check("an upload that's cut off: her own step goes at once", said(h).startswith("400") and h.ok == [True] and way(1.3) > 200, said(h), h.ok)
for m in ORDERS:
    push = m[0] == "d"
    h = run([(0, req(OTA)), (.5, late(m)), (1, off)], 5); check("  %s (%s) that waited meanwhile: too old, 0 mm" % (name[m[0]], m), way(0) < .1 and h.nav() == "none", "%.0f mm" % way(0))
    do = lambda h: h.push.__setitem__(5, m) if push else setattr(h, "a", h.say(m))
    h = run([(0, req(OTA)), (1, off), (3.3, do)], 8); check("    a new one 2 s later: she goes", way(3.3) > 50, "%.0f" % way(3.3), h.last)
h = run([(0, req(OTA)), (.2, lambda h: [late("d,100,0,2")(h) for _ in range(30)]), (1, off), (3.5, lambda h: h.push.__setitem__(5, "d,100,0,2")), (5, lambda h: h.push.__setitem__(5, "d,0,0,2")), (5.3, lambda h: h.push.__setitem__(5, "d,100,0,2"))], 8)
check("  a stick held all the time: not before it was let go", way(0, 5.3) < .1 and way(5.3) > 50, "%.0f, then %.0f" % (way(0, 5.3), way(5.3)))

moves_ = {"she drives a line": lambda h: h.say("r,1,0,0,900,0"), "a phone drives her": lambda h: h.push.__setitem__(5, "d,100,0,1"), "her own step is on": lambda h: (h.open(), h.go(FWD, 500)), "her own step begins": None, "an arrow is tapped, she waits": None, "a way is being planned": None}
for what, f in moves_.items():
    for n, r in ((OTA, "a new firmware"), (BACK_TO_OLD, "back to the old one"), (ENTER, "the Pico into its updater")):
        script = [(0, f), (1.2, req(n))] if f else [(1.2, lambda h: (h.open() or h.go(FWD, 300) if "begins" in what else h.c.step_soon(True) if "waits" in what else h.c.map_go(600, 0, 1), req(n)(h)))]
        h = run(script, 2.5, each=watch); check("%s: %s is refused" % (what, r) , h.r == "409 Conflict: she's moving" and not hasattr(h, "gone") and (way(1.3) > 40 or "waits" in what or h.nav() == "going") and not h.c.net_updating(), h.r, "%.0f" % way(1.3))
h = run([(0, req(BACK_TO_OLD)), (.2, step), (.3, lambda h: setattr(h, "a", h.say("r,1,0,0,300,0")))], 6, each=watch); check("back to the old one: nothing starts before the restart", h.r == "ok" and h.ok == [False] and h.a["no"] == 1 and way(0) < .1 and .6 < h.gone < .8, h.r, h.ok)
h = run([(0, req(BACK_TO_OLD)), (.1, past["a line"])], 8, each=watch); check("  a line that got through just then: she stands at the restart", way(h.gone) < .1, "%.0f mm after it" % way(h.gone), h.gone)
h = run([(-.1, lambda h: setattr(h.v("no_rollback"), "value", 1)), (0, req(BACK_TO_OLD)), (1, step)], 5, each=watch); check("  it doesn't work: her steps go again", not hasattr(h, "gone") and h.ok == [True] and way(1) > 200, h.ok)
h = run([(0, req(ENTER)), (12.5, step)], 16); check("the Pico doesn't go into its updater: her steps go again", "didn't go" in said(h) and h.ok == [True] and way(12.5) > 200, said(h), h.ok)

# nobody confirmed the new firmware (after 180 s, here 12 s: she was switched on at -8)
def trial(script, secs, **k):
    Her.trial = 1
    try: return run(script, secs, each=watch, **k)
    finally: Her.trial = 0
for what, f in past.items():
    h = trial([({"a line": 0, "go there": 0, "an emote": 2.5}.get(what, 3), f)] + [(3 + i * .05, f) for i in range(20) if "stick" in what], 9); check("not confirmed in time, in the middle of %s: she stands, then the display restarts" % what, 3.9 < getattr(h, "gone", 99) < 6.6 and way(h.gone) < .1 and way(0, h.gone) > 5, getattr(h, "gone", None), "%.0f mm before, %.0f after" % (way(0, getattr(h, "gone", 0)), way(getattr(h, "gone", 0))))
h = trial([(3, req(KEEP)), (3.5, step)], 9); check("confirmed: no restart, her steps go", h.r == "ok" and not hasattr(h, "gone") and h.ok == [True])
h = trial([(4.3, req(KEEP))], 9); check("  too late: said so", h.r == "409 Conflict: she's about to restart" and hasattr(h, "gone"), h.r)
c = ctypes.CDLL(subprocess.run(["sh", "-c", 'cp %s/chain.so %s/bare.so; echo %s/bare.so' % (B, B, B)], capture_output=True, text=True).stdout.strip()); c.link_send(3, 0); check("no memory for her map, so no link: a stop before the restart is harmless", True)

# ---- an old stop never ends what comes after it ----
got = []
for n in range(0, 14):
    h = run([(0, lambda h: (setattr(h.v("no_sticks"), "value", n), h.say("s"))), (.12, lambda h: setattr(h, "a", h.say("r,1,0,0,200,0")))], 9)
    if h.a["no"] or abs(W.x - 200) > 25: got.append((n, "%.0f mm" % W.x))
check("Stop, then a line 0.12 s later, while 0 to 13 stick messages get lost: she drives all of it", not got, got)
sim_fifi.finish()
