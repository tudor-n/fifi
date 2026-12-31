"""A pretend fifi on the PC: fake Pico hardware + rough physics, runs her real program (firmware/). Used by test_drive.py, test_map.py."""
import binascii, math, os, random, struct, sys, tempfile, types
FW = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "firmware")
sys.path.insert(0, FW); sys.dont_write_bytecode = True
os.chdir(tempfile.mkdtemp())
random.seed(3)

class World:
    def reset(s):
        s.us = s.done = 0; s.x = s.y = s.h = 0.0; s.vl = s.vr = 0.0; s.pl = s.pr = 0.0; s.duty = {}; s.pins = {}; s.timers = []
        s.desk = (-5000, -5000, 5000, 5000); s.wall = None; s.script = []; s.said = []; s.level = 100; s.levels = []; s.faces = []; s.trail = []; s.knock = 0
        s.held = False; s.roll = 0.0; s.volt = 7.6; s.pushed = False; s.stuck = False; s.boxes = []; s.low = []; s.fell = None; s.fell_t = 0; s.hits = 0; s.each = None; s.queue = []; s.cmd_at = 0
        s.real = True if os.environ.get("REAL") else None              # True or {what differs from REAL}: her measured motors instead of perfect ones (test_straight.py)
        s.deaf = s.spin = s.blind = s.blip = False; s.drop = 850; s.pitch = 0.0; s.acc = s.body = 0.0      # deaf: right encoder disc fell off. spin: stuck on something, the wheels turn and count, she doesn't move. blind: the distance sensors don't answer. blip: one wild corner reading. drop: mm further away what's under the edge reads (30 Dec: 55, a low step). pitch: deg, + = nose up
        s.ghost = None; s.alone = False      # ghost: (how often, mark) the front sensor says something near with nothing there; alone: never two in a row
        s.gyro = s.slip = 1.0; s.soft = 0; s.base = {"left": 52, "right": 38}; s.guide = None      # gyro reads x this / she gets this far per counted mm / mm over which an edge comes into view / x of her corner guide's back stop
W = World(); W.reset()
# left 113 / right 91.5 rpm at 45 % (6 Dec), start to turn at ~29 %, sensor edges bunched in pairs. Guessed: drag that changes over a wheel turn, tau = how slowly they answer
REAL = dict(KL=900, KR=740, drag=.17, start=.29, uneven=.015, tau=.06, late=.02)

class Done(BaseException): pass
def step(ms): adv(int(ms) * 1000)
def adv(us):                      # time and physics always move together, 1 ms at a time
    end = W.us + us
    while W.done + 1000 <= end:
        W.done += 1000; W.us = max(W.us, W.done); dt = 0.001
        def wheel(v, f, b, gain):
            df, db = W.duty.get(f, 0), W.duty.get(b, 0)
            if df > .99 and db > .99: return v * math.exp(-dt / .015)
            u = df - db
            t = 0 if abs(u) < .2 or W.stuck else math.copysign((abs(u) - .2) / .0016 * gain, u)
            return v + (t - v) * dt / .06
        def real(v, f, b, K, pos, ph):
            df, db = W.duty.get(f, 0), W.duty.get(b, 0)
            if df > .99 and db > .99: return v * math.exp(-dt / .015)
            u = df - db; drag = R["drag"] + R["uneven"] * math.sin(pos / 21 + ph)
            t = 0 if W.stuck or abs(u) < (R["start"] if abs(v) < 4 else drag) else math.copysign((abs(u) - drag) * K, u)
            return v + (t - v) * dt / R["tau"]
        if W.real:
            R = dict(REAL, **(W.real if W.real is not True else {}))
            W.vl, W.vr = real(W.vl, 17, 18, R["KL"], W.pl, 0), real(W.vr, 27, 19, R["KR"], W.pr, 2)
        else: W.vl, W.vr = wheel(W.vl, 17, 18, 1.0), wheel(W.vr, 27, 19, .8)
        if W.guide is not None and W.x <= W.guide and W.vl + W.vr < 0: W.vl = W.vr = 0.0
        ol, orr = W.pl, W.pr
        W.pl += W.vl * dt; W.pr += W.vr * dt
        for a, b, old, new in ((12, 13, ol, W.pl), (14, 15, orr, W.pr)):
            for at, n in ((0, a), (.25, a), (.29, b), (.54, b)) if W.real else ():
                if math.floor(old / 5.4978 - at) != math.floor(new / 5.4978 - at) and not (W.deaf and a == 14):
                    p = W.pins[n]; p.v ^= 1
                    if p.cb: p.cb(p)
            if W.real: continue
            if math.floor(old / 1.3744) != math.floor(new / 1.3744) and not (W.deaf and a == 14):
                p = W.pins[a if math.floor(max(old, new) / 1.3744) % 2 else b]; p.v ^= 1
                if p.cb: p.cb(p)
        body = 0.0
        if not W.held and not W.spin:
            W.h += math.degrees((W.vr - W.vl) * dt / 107) * .97
            v = (W.vl + W.vr) / 2 * W.slip
            nx, ny = W.x + v * dt * math.cos(math.radians(W.h)), W.y + v * dt * math.sin(math.radians(W.h))
            if any(math.hypot(nx - max(b[0], min(nx, b[2])), ny - max(b[1], min(ny, b[3]))) < 62 for b in W.boxes):          # W.low = those too low for the front sensor
                W.vl *= .3; W.vr *= .3; W.hits += 1          # blocked: the wheels slip a little
            else: W.x, W.y, body = nx, ny, v
            c, q = math.cos(math.radians(W.h)), math.sin(math.radians(W.h))
            for n, f, l in (("left wheel", 0, 58), ("right wheel", 0, -58), ("front caster", 41, 0), ("rear caster", -41, 0)):
                X, Y = W.x + f * c - l * q, W.y + f * q + l * c
                if not (W.desk[0] < X < W.desk[2] and W.desk[1] < Y < W.desk[3]) and not W.fell: W.fell = "%s at %.0f, %.0f" % (n, X, Y); W.fell_t = W.us / 1e6
        W.acc += (max(-9810, min(9810, (body - W.body) / dt)) - W.acc) * dt / .004; W.body = body        # her chip's own 41 Hz filter
        if W.done // 1000 % 20 == 0:
            W.trail.append((W.us / 1e6, W.x, W.y, W.h, (W.vl + W.vr) / 2))
            f = M[4], M[3]
            if not W.faces or W.faces[-1][1:] != f: W.faces.append((W.us / 1e6,) + f)
        if W.queue and M[18] == M[8] and W.done // 1000 % 20 == 0: W.queue.pop(0)[1]()
        if W.each: W.each()
        for t in W.timers:
            if W.done // 1000 % t.p == 0: t.cb(t)
        while W.script and W.script[0][0] <= W.us / 1e6: W.script.pop(0)[1]()
    W.us = max(W.us, end)
class T(types.ModuleType):
    def ticks_ms(s): adv(20); return W.us // 1000
    def ticks_us(s): return W.us
    ticks_diff = staticmethod(lambda a, b: a - b); ticks_add = staticmethod(lambda a, b: a + b)
    sleep_ms = staticmethod(lambda n: step(max(1, n) + (12 if W.real and random.random() < REAL["late"] else 0))); sleep_us = staticmethod(lambda n: None)
    sleep = staticmethod(lambda n: step(n * 1000))
sys.modules["time"] = T("time")
class Pin:
    IN = OUT = PULL_UP = IRQ_RISING = IRQ_FALLING = 1
    def __init__(s, n, *a, value=0): s.n, s.v, s.cb = n, value, None; W.pins[n] = s
    def value(s, *a):
        if a: s.v = a[0]
        return s.v
    def irq(s, cb, *_): s.cb = cb
    def toggle(s): s.v ^= 1
class PWM:
    def __init__(s, p): s.n = p.n
    def freq(s, *_): pass
    def duty_u16(s, d): W.duty[s.n] = d / 65535
class ADC:
    def __init__(s, *_): pass
    def read_u16(s): return int(W.volt / (3.3 / 65535 * 147 / 47))
class I2C:
    def __init__(s, *a, **k): pass
    def writeto_mem(s, *a): pass
    def readfrom_mem(s, a, r, n):
        adv(600)
        k = lambda q: struct.pack(">h", max(-32768, min(32767, int(q + random.gauss(0, 20)))))
        knock = 0
        if W.knock > W.us: knock = 1.2
        acc = k(16384 * (math.sin(math.radians(W.pitch)) + W.acc / 9810)) + k(16384 * math.sin(math.radians(W.roll))) + k(16384 * (1 + knock))
        if n == 6: return acc
        rate = 0 if W.held or W.spin else math.degrees((W.vr - W.vl) / 107) * .97 * W.gyro
        return acc + k(0) + k(0) + k(0) + k(rate * 65.5)
class Timer:
    PERIODIC = 1
    def __init__(s, period, mode, callback): s.p, s.cb = period, callback; W.timers.append(s)
    def deinit(s): W.timers.remove(s)
m = types.ModuleType("machine"); m.Pin, m.PWM, m.ADC, m.I2C, m.SoftI2C, m.Timer = Pin, PWM, ADC, I2C, I2C, Timer
sys.modules["machine"] = m
v = types.ModuleType("vl53l0x")
class VL:
    n = 0
    mark = 11                                          # what the sensor says about its last reading (11 = good)
    def __init__(s, bus): s.name = ("front", "left", "right")[VL.n % 3]; VL.n += 1; s.next = 0; s.was = False
    def set_address(s, a): pass
    def init(s):
        if W.blind: raise OSError(5)
    def set_timing_budget_us(s, b): pass
    def start_continuous(s): pass
    def stop_continuous(s): pass
    def poll_mm(s):
        adv(200)
        if W.blind: raise OSError(5)
        if W.us < s.next: return None
        s.next = W.us + 22000
        c, q = math.cos(math.radians(W.h)), math.sin(math.radians(W.h))
        at = lambda f, l: (W.x + f * c - l * q, W.y + f * q + l * c)
        if s.name == "front":
            best = 8190; s.mark = 11
            for a in (-10, -5, 0, 5, 10):                  # her cone
                a = math.radians(W.h + a); X, Y = at(65, 0); dx, dy = math.cos(a), math.sin(a)
                for b in W.boxes:
                    if b in W.low: continue
                    lo, hi = 0, 1200
                    for p, e, m0, m1 in ((X, dx, b[0], b[2]), (Y, dy, b[1], b[3])):
                        if abs(e) < 1e-9: hi = hi if m0 < p < m1 else -1
                        else: u = sorted(((m0 - p) / e, (m1 - p) / e)); lo, hi = max(lo, u[0]), min(hi, u[1])
                    if lo < hi: best = min(best, lo)
            if best < 8190: return max(5, int(best + random.gauss(0, 3)))
            if not W.wall or W.ghost and c * (W.wall - at(65, 0)[0]) > 400:
                s.was = W.ghost is not None and not (W.alone and s.was) and random.random() < W.ghost[0]
                if s.was: s.mark = W.ghost[1]; return random.randint(5, 150)
                s.mark = 4; return 8190
            nx, ny = at(65, 0)
            if c < .2: return 8190
            return max(5, int((W.wall - nx) / c + random.gauss(0, 2)))
        px, py = at(70, 62 if s.name == "left" else -62); d = W.desk
        if W.held: return 400
        if W.blip and s.name == "left": W.blip = False; return 8190
        on = d[0] < px < d[2] and d[1] < py < d[3]
        thing = min((math.hypot(px - max(b[0], min(px, b[2])), py - max(b[1], min(py, b[3]))) for b in W.boxes), default=99)
        if thing < 8: return max(8, int(W.base[s.name] * (.35 + .04 * thing) + random.gauss(0, 2)))       # she looks at its side or top
        near = min(px - d[0], d[2] - px, py - d[1], d[3] - py)
        return int(W.base[s.name] + (max(0, 1 - near / W.soft) * 60 if W.soft else 0) + random.gauss(0, 1.5)) if on else int(W.base[s.name] + W.drop + random.gauss(0, 4))
v.VL53L0X = VL; sys.modules["vl53l0x"] = v
so = types.ModuleType("sounds")
def say(n, vol=1): assert os.path.exists(FW + "/voice/%s.pcm" % n), n; W.said.append((round(W.us / 1e6, 1), n)); W.levels.append(W.level); step(os.path.getsize(FW + "/voice/%s.pcm" % n) / 32 + 100)
def set_level(p): W.level = p
so.say, so.set_level = say, set_level; sys.modules["sounds"] = so
u = types.ModuleType("updater"); M = u.mem = bytearray(256); u.link = 1; sys.modules["updater"] = u
import builtins, gc, traceback
def _hook(t, e, tb):
    while tb: sys.stderr.write('%s:%d %s\n' % (tb.tb_frame.f_code.co_filename, tb.tb_lineno, tb.tb_frame.f_code.co_name)); tb = tb.tb_next
    sys.stderr.write('%s: %s\n' % (t.__name__, e))
sys.excepthook = _hook
gc.mem_free = lambda: 100000
builtins.print, out = (lambda *a, **k: None), print
import fifi, remote, personality, head_link as hl

seq = [0]
def frame(t, s, mode):
    seq[0] = seq[0] % 255 + 1; b = [seq[0], t & 255, s & 255, mode]; M[24:29] = bytes(b + [b[0] ^ b[1] ^ b[2] ^ b[3] ^ 0x5A])
def cmd(c, a=0): W.cmd_at = W.us; M[16], M[17] = c, a; M[18] = (M[18] + 1) & 255
def sticks(t0, t1, t, s, mode=1): return [(t0 + i * .05, lambda: frame(t, s, mode)) for i in range(int((t1 - t0) / .05))]
def route(pts, mode=1):
    M[40], M[41] = len(pts), mode; d = b"".join(struct.pack("<hh", int(x), int(y)) for x, y in pts); M[46:46 + len(d)] = d
    struct.pack_into("<I", M, 42, binascii.crc32(d, binascii.crc32(bytes(M[40:42])))); cmd(hl.CMD_PATH)
def vol(p, say=False): M[254] = p | 128 * say; M[255] = M[254] ^ 0x5A      # the display's volume bytes
def tap(): W.knock = W.us + 8000
def send(do, start=False): W.queue.append((start, do))      # as link.c: queued, one command at a time
def press():      # a finger on her screen while she moves. 1 = carry on, only when she's seen waiting and nothing is about to start her (link.c)
    on = M[1] >> 7 and not any(s for s, _ in W.queue) and not (M[18] != M[8] and M[16] in (hl.CMD_GO, hl.CMD_TAP, hl.CMD_PATH))
    send(lambda: cmd(hl.CMD_PAUSE, int(on)))
def go(script, secs, novol=False, **k):
    W.reset(); M[:] = bytes(256); novol or vol(100); seq[0] = 0; VL.n = 0; fifi.hook = None
    for a, b in k.items(): setattr(W, a, b)
    def end(): W.script.append((0, end)); raise Done          # again and again: her emergency brake swallows one
    W.script = sorted(script + [(secs, end)], key=lambda e: e[0])
    try: personality.run(True)
    except Done: pass
bad = 0
def check(what, ok, *info):
    global bad; bad += not ok; out("ok  " if ok else "FAIL", what, *info)
clips = lambda: [n for _, n in W.said]
at = lambda t: min(W.trail, key=lambda q: abs(q[0] - t))
def finish(): out("ALL OK" if not bad else "%d FAILED" % bad); sys.exit(bad > 0)
