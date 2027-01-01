"""Into the dock from anywhere, and out again (31 Dec): her real program, the display's real map code and the walls of cad/dock.scad.
   python3 tools/test_map_dock.py [how many random trips]      REAL=1 in front: motors like hers.  SHOW=1: logs of what failed
   World = the dock's frame (test_dock.py). Her map has another frame: the dock is at DOCK on it."""
import ctypes, subprocess, sys, tempfile          # before the simulator: it puts its own clock in
N = int(sys.argv[1]) if len(sys.argv) > 1 else 40
sys.argv = sys.argv[:1]
import sim_fifi, personality
real_run = personality.run
import test_dock as td                    # the walls, the gyro near them. It puts its own program in: hers back
personality.run = real_run
from sim_fifi import *
src = open(os.path.join(FW, "..", "tools", "test_map.py")).read().split("def show(h):")[0]        # its Head: the display
exec(compile(src.replace("from sim_fifi import *\n", ""), "test_map.py", "exec"))
DESK = (-73, -1308, 627, 88)              # 70 deep, 140 wide
DOCK = (500, -300, 1800)                  # on her map: she comes out of it facing the front, "down"
class DHead(Head):
    def load(s, shapes=None, learn=1, cells=None): d = s.d(shapes, learn); return s.c.t_load(d, len(d), cells, len(cells or b""))
    def d(s, shapes, learn): return mapdef(shapes, learn)[:-1] + b"\1" + struct.pack("<hhh", *DOCK)
def on_map(x, y, h):                      # world -> map
    a = math.radians(DOCK[2] / 10); return round(DOCK[0] + x * math.cos(a) - y * math.sin(a)), round(DOCK[1] + x * math.sin(a) + y * math.cos(a)), round(((h * 10 + DOCK[2] + 1800) % 3600) - 1800)
def trip(at_, off=(0, 0, 0), b=None, secs=150, dock=(0, 0, 0), scrub=.2, after=None, script=(), head=None, desk=DESK, mode=1, **k):
    """at_ = where she really stands; off = how wrong the map is about it. b None = into the dock, else (x, y) to go to (world)."""
    h = Head.now = head or DHead(); res = {}
    W.stop_l = W.stop_r = False; W.rate = W.read = W.back0 = None; W.tail = 0; td.DESK = desk
    if os.path.exists("pers_log.txt"): os.remove("pers_log.txt")
    def put(): assert h.put(*on_map(at_[0] + off[0], at_[1] + off[1], at_[2] + off[2])), "not put"; begin(b)
    def begin(b): assert h.c.map_dock(mode) if b is None else h.c.map_go(*on_map(*b, 0)[:2], mode), "refused"
    def each():
        td.walls()
        if W.done // 1000 % 20 == 0:
            h.step()
            if h.info()["nav"] != 1 and W.us > (S + 1) * 1e6 and "t" not in res:
                res["t"] = W.us / 1e6 - S; res["nav"] = NAV[h.info()["nav"]]; res["pos"] = W.x, W.y, W.h; res["map"] = h.info()
                if after: after(h, begin, res)
                else: W.script[:] = [(W.us / 1e6 + 1, W.script[-1][1])]
    go([(S, put)] + [(S + t, f) for t, f in script], S + secs, x=at_[0], y=at_[1], h=at_[2], dock=dock, scrub=scrub, shove=0, desk=desk, each=each, **k)
    res["head"] = h; res.setdefault("nav", NAV[h.info()["nav"]]); return res
S = 8.0
log = lambda: open("pers_log.txt").read() if os.path.exists("pers_log.txt") else ""
lines = lambda w: [l for l in log().split("\n") if w in l]
def told(r, dock=(0, 0, 0)): return "nav %s, really %.0f %.0f %.0f, %.0f s, %s" % (r["nav"], W.x - dock[0], W.y - dock[1], W.h, r.get("t", -1), W.fell or "")
ctypes_bool = ctypes.c_bool
_init = Head.__init__
def init(s, *a, **k): _init(s, *a, **k); s.c.map_dock.restype = ctypes_bool
Head.__init__ = init
def show(what, ok, r, *more):
    check(what, ok, told(r), *more)
    if not ok and os.environ.get("SHOW"): out(log())
def h_stop(): Head.now.c.map_stop()
def basics():
    r = trip((350, -600, 0)); show("from the middle of the desk: docked", r["nav"] == "there" and td.really() and not W.fell, r, lines("edge:"), lines("dock:"))
    i = r["head"].info(); show("  and her map says she's exactly there", (abs(i["x"] - DOCK[0]) <= 1 and abs(i["y"] - DOCK[1]) <= 1 and abs(abs(i["h"]) - 1800) <= 10), r, i)
    # docked, then a tap: no turning in there
    turned = []
    def tapped(begin): turned.append((W.x, W.y, W.h)); W.knock = W.us + 8000; cmd(hl.CMD_TAP)
    def hold(h, begin, res):
        if res.get("n"): return
        res["n"] = 1; W.script.insert(0, (W.us / 1e6 + 6, lambda: tapped(begin))); W.script[-1] = (W.us / 1e6 + 14, W.script[-1][1])
    r = trip((350, -600, 0), after=hold); show("docked, tapped: says something, doesn't move", bool(turned) and td.really() and math.hypot(W.x - turned[0][0], W.y - turned[0][1]) < 2 and clips()[-1] == "fifi_fi", r, clips())
    for what, b in (("out of the dock to a spot", (330, -700)), ("out to a spot right beside it", (150, -300))):
        r = trip((0, 0, 0), b=b); swing = max(abs(q[3]) for q in W.trail if q[1] < 105 and q[2] > -60)
        show(what, r["nav"] in ("there", "near") and math.hypot(W.x - b[0], W.y - b[1]) < 60 and swing < 8 and not W.fell, r, "in the dock's arms she turned up to %.1f deg" % swing)
    r = trip((0, 0, 0)); show("already in it: stays, says so", r["nav"] == "there" and td.really() and max(q[1] for q in W.trail) < 5, r)
    r = trip((160, 5, 4)); show("half in from a try before: out and in again", r["nav"] == "there" and td.really() and not W.fell, r)
    r = trip((350, -600, 0), dock=None); show("no dock there: her tail drops, she stops and says so", r["nav"] == "stopped" and (not W.fell or W.fell.startswith("rear caster")) and W.tail > -50 and M[9] == remote.W_DOCK and W.x > -10, r, "wheels %.0f mm from the back edge at worst" % (73 + W.tail), lines("route stopped"))
    r = trip((350, -600, 0), boxes=[(150, -420, 260, -330)]); show("something on the way: round it and in", r["nav"] == "there" and td.really() and not W.fell, r)
    for t in (3, 9, 13, 17, 20):
        pos = {}
        def t_(): press(); pos["p"] = W.x, W.y
        r = trip((350, -600, 0), script=[(t, t_)], secs=t + 8); d = math.hypot(W.x - pos["p"][0], W.y - pos["p"][1]); show("touched after %d s: stands still" % t, d < 20 and not W.fell and M[3] in (hl.ROUTE, hl.IDLE, hl.DOCKED), r, "%.0f mm further" % d)
    r = trip((350, -600, 0), script=[(19, lambda: (h_stop(), cmd(hl.CMD_STOP)))]); show("Stop on the phone at the dock: stops", r["nav"] == "stopped" and not W.fell and not td.really(), r)
if __name__ == "__main__":
    basics() if "ONLY" not in os.environ else None
    # anywhere, and the map wrong about where she is
    q = random.Random(5); why = {}; n = {"in": 0, "lied": 0, "fell": 0}; far = [0, 0]; T = []
    for k in range(N):
        a = q.uniform(150, 480), q.uniform(-1150, -250), q.uniform(-180, 180); o = q.uniform(-40, 40), q.uniform(-40, 40), q.uniform(-4, 4); dock = 0, q.uniform(-3, 3), q.uniform(-.6, .6)
        if os.environ.get("ONLY") and k != int(os.environ["ONLY"]): [q.uniform(0, 1) for _ in range(5)]; continue
        r = trip(a, o, dock=dock, scrub=q.uniform(0, .4), slip=q.uniform(.98, 1.02), gyro=q.uniform(.995, 1.005), soft=q.uniform(0, 6), volt=q.uniform(7, 7.9))
        ok = r["nav"] == "there" and td.really(dock) and not W.fell; n["in"] += ok; n["fell"] += bool(W.fell); n["lied"] += r["nav"] == "there" and not td.really(dock); T.append(r.get("t", 0))
        if not ok:
            w = (lines("route stopped") or [r["nav"]])[-1][-60:] + (W.fell or ""); why[w] = why.get(w, 0) + 1
            out("   no", k, "from %.0f %.0f %.0f, map off %.0f %.0f %.1f:" % (a + o), told(r, dock), w)
            if os.environ.get("SHOW"): out(log())
    check("%d trips from anywhere, the map up to 4 cm and 4 deg off: docked" % N, n["in"] >= .93 * N, n, "%.0f s on average" % (sum(T) / max(1, len(T))), why)
    check("  never off the desk, never a wrong \"docked\"", not n["fell"] and not n["lied"], n)
    finish()
