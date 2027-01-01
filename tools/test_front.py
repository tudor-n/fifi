"""The front sensor's bad readings (31 Dec: single 3-15 cm readings with nothing there): the real sensor driver on a pretend bus, then her real
   program on a simulated fifi.   python3 tools/test_front.py
   The sensor marks every reading: 11 = good, 4 = hardly anything came back, 6 / 9 = echo from too far off, 8 / 10 = too close to measure."""
import importlib.util
from sim_fifi import *
import sim_fifi
spec = importlib.util.spec_from_file_location("real_vl53l0x", FW + "/vl53l0x.py"); real = importlib.util.module_from_spec(spec); spec.loader.exec_module(real)
class Bus:                                       # only the registers of a finished reading
    def __init__(s, mark, mm): s.r = {0x13: 0x07, 0x14: mark << 3 | 1, 0x1E: mm >> 8, 0x1F: mm & 255}; s.cleared = 0
    def readfrom_mem(s, a, r, n): return bytes(s.r.get(r + i, 0) for i in range(n))
    def writeto_mem(s, a, r, d):
        if r == 0x0B: s.r[0x13] = 0; s.cleared += 1
def one(mark, mm): b = Bus(mark, mm); x = real.VL53L0X(b); return x.poll_mm(), x.mark, b.cleared, x.poll_mm()
check("driver: a good reading, with its mark", one(11, 312) == (312, 11, 1, None), one(11, 312))
check("driver: a bad one, with its mark", one(4, 90) == (90, 4, 1, None), one(4, 90))

# ---- what she makes of them ----
class One:                                       # one sensor that gives this
    def __init__(s, mark, mm): s.mark, s.mm = mark, mm
    def poll_mm(s): return s.mm
def front(mark, mm):
    t = object.__new__(fifi.Tofs); t.s = {"front": One(mark, mm), "left": One(4, 40), "right": One(11, 38)}; t.mm = {"front": None}; t.errors = 0; t.lows = {}; t.poll(); return t.mm["front"], t.mm["left"]
check("good: used", front(11, 90)[0] == 90)
for k in (0, 1, 2, 3, 4, 5, 6, 7, 9, 12, 13, 14): check("mark %d: nothing there" % k, front(k, 90)[0] >= 8190, front(k, 90))
for k in (8, 10): check("mark %d, too close to measure: still something" % k, front(k, 20)[0] == 20, front(k, 20))
check("corners: as ever, whatever the mark", front(4, 90)[1] == 40)

S = 8.0
seen = []
def look(): seen.append(M[29]) if W.us > S * 1e6 and W.done // 1000 % 20 == 0 else None
def drive(**k): seen.clear(); go(sticks(S, S + 6, 100, 0, 2), S + 8, each=look, **k)
drive(ghost=(.3, 4)); check("bad readings all the way: drives on", clips() == ["fifi"] and W.x > 900, "x %.0f" % W.x, clips()); check("  the phone and the map never get them", min(seen) == 255, min(seen))
drive(ghost=(.3, 11), alone=True); check("bad ones marked good, one at a time: drives on", clips() == ["fifi"] and W.x > 900, "x %.0f" % W.x, clips()); check("  the phone and the map never get them", min(seen) == 255, min(seen))
drive(ghost=(.3, 4), wall=700); check("a real wall: stops as ever", 545 < W.x + 65 < 660 and min(seen) < 12, "nose at %.0f, wall at 700" % (W.x + 65), min(seen))
sim_fifi.finish()
