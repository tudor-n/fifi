# fifi test 8 (9 Dec): the keyboard run the OTHER way - from the desk's RIGHT end, facing the LEFT end.
# Mirror of test_7_keyboard_run.py. Positions are "u" = mm from the desk's RIGHT end along the front edge.
#   USB:      mpremote run firmware/test_8_keyboard_back.py
#   battery:  mpremote fs cp firmware/test_8_keyboard_back.py :test_8_keyboard_back.py
#             mpremote fs cp firmware/main_keyboard_back.py :main.py
# START: the FL corner guide turned 90 deg onto the FRONT-RIGHT corner: its long arm (35 mm) along the right
# end, its short arm (14 mm) along the front edge. She sits in it facing the LEFT end: back against the long
# arm (centre u0 = 35 + 59 = 94), LEFT flank against the short arm (centre 14 + 59 = 73 mm from the front
# edge). The front edge (drop) is on her LEFT, the keyboard on her RIGHT.
#   A  climb the mat's right end (u ~256) with the out-run's speed profile, stop at u 341
#   B  sideways tracking -> 10 deg diagonal to her LEFT onto the 65 mm line, turn back (one slow try each)
#   C  straight past the keyboard's right slanted corner ("/", before u 462)
#   D  100 mm/s along the wall (u 462 -> 882), no lean
#   E  150 mm/s to u 1090 (front caster stays on the mat, which ends at u ~1146)
import fifi
import time
import gc
import math
from array import array

MODE = "run"
U0 = 94              # her centre from the RIGHT end at the start
MAT_U = 256          # the mat's right end (1396 - 1140)
WALL0, WALL1 = 462, 882        # keyboard wall in u (out-run 934 / 514)
END = 1090
DASH_V, DASH_A = 420, 700
PLACE_SIDE = 14      # her left flank from the front edge in the turned guide
CLIMB_C = PLACE_SIDE + 59      # 73 mm
APPROACH_C = 65.0    # same lane as the out-run (63 too close to the drop, 69 into the wall)
# Out-run: caster met the step 141 mm in, wheels ~182, stop at 267 -> wheels climb while slowing (~345 mm/s).
# Here the caster meets it at 256-41-94 = 121, wheels 162 -> same 85 mm of braking after the wheels: stop 247 in.
CLIMB_END = 341
DIAG = 10
CORNER_CLEAR = 30
SLIDE_V = 100
END_V = 150
DIAG_COS = math.cos(math.radians(DIAG))


class Dash:
    """Accelerate to v, hold v to the end: no slowing before the mat. The reference then simply stops at
    dist and the position loop brakes her onto it (~2 cm overshoot, pulled back)."""
    def __init__(self, dist, v, acc):
        self.ta = v / acc
        self.sa = 0.5 * acc * self.ta * self.ta
        self.v, self.a, self.d = v, acc, dist
        self.T = self.ta + (dist - self.sa) / v

    def at(self, t):
        if t <= 0:
            return 0.0, 0.0
        if t < self.ta:
            return 0.5 * self.a * t * t, self.a * t
        if t < self.T:
            return self.sa + self.v * (t - self.ta), self.v
        return self.d, 0.0


class Trace:
    """Wraps imu.read: every sample -> t ms, accel (g*4096), gyro (deg/s*50), wheel counts."""
    def __init__(self, f, n):
        self.f = f
        self.n = n
        self.i = 0
        # bytearray initialiser = raw memory in MicroPython (bytes would be iterated element by element).
        # On a battery boot (main.py imports this file) the heap is fragmented: 9 Dec a 36 kB block
        # failed -> try smaller buffers until they fit (fewer samples = the trace ends earlier, run goes on).
        while True:
            try:
                gc.collect()
                self.t = array("i", bytearray(4 * n))
                gc.collect()
                self.c = array("i", bytearray(8 * n))
                gc.collect()
                self.s = array("h", bytearray(12 * n))
                gc.collect()
                break
            except MemoryError:
                self.t = self.c = self.s = None
                if n <= 200:
                    raise
                n = n * 2 // 3
        self.n = n
        self.marks = []
        self.t0 = time.ticks_ms()
        self.read0 = f.imu.read
        f.imu.read = self.read
        # sideways tracking: + = towards the keyboard, from heading (0 = along the desk edge, set by the
        # start guide) x distance driven. Turns in place add ~0 (the wheels cancel).
        self.y = 0.0
        self.lc = (f.encL.pos, f.encR.pos)

    def read(self):
        a, g = self.read0()
        i = self.i
        if i < self.n:
            self.t[i] = time.ticks_diff(time.ticks_ms(), self.t0)
            self.c[2 * i] = self.f.encL.pos
            self.c[2 * i + 1] = self.f.encR.pos
            for k in range(3):
                self.s[6 * i + k] = max(-32768, min(32767, int(a[k] * 4096)))
                self.s[6 * i + 3 + k] = max(-32768, min(32767, int(g[k] * 50)))
            self.i = i + 1
        cL, cR = self.f.encL.pos, self.f.encR.pos
        ds = ((cL - self.lc[0]) + (cR - self.lc[1])) * 0.5 * fifi.MM_PER_COUNT
        self.lc = (cL, cR)
        self.y += ds * math.sin(math.radians(self.f.imu.heading))
        return a, g

    def mark(self, label):
        self.marks.append((self.i, label))
        self.f.log("@%d %s" % (self.i, label))

    def save(self, name):
        with open(name, "w") as fo:
            fo.write("# marks: %s\n" % ";".join("%d=%s" % m for m in self.marks))
            fo.write("t_ms,ax,ay,az,gx,gy,gz,encL,encR\n")
            for i in range(self.i):
                s = self.s
                fo.write("%d,%d,%d,%d,%d,%d,%d,%d,%d\n" % (
                    self.t[i], s[6 * i], s[6 * i + 1], s[6 * i + 2], s[6 * i + 3], s[6 * i + 4], s[6 * i + 5],
                    self.c[2 * i], self.c[2 * i + 1]))
        print("saved %d samples to %s" % (self.i, name))


def buffer_size():
    gc.collect()
    return max(500, min(2000, (gc.mem_free() - 40000) // 36))


fifi.HEAD_K = 1.5    # as in test 7
f = fifi.Fifi()
tr = None
try:
    f.start(cal_s=2.0)
    tr = Trace(f, buffer_size())
    f.log("KEYBOARD RUN BACK: start u %d (left flank %d mm from the front edge), climb at %d mm/s to u %d, "
          "lane %.1f mm, wall u %d-%d, end u %d" % (U0, PLACE_SIDE, DASH_V, CLIMB_END, APPROACH_C, WALL0, WALL1, END))
    u = U0
    tr.mark("A climb")
    mL, mR = f.drive(CLIMB_END - u, DASH_V, DASH_A)
    u += (mL + mR) / 2
    f.pause(400)
    tr.mark("B diagonal (to her LEFT)")
    # tr.y is + to her LEFT = towards the front edge here: centre = CLIMB_C - y
    here = CLIMB_C - tr.y
    need = here - APPROACH_C               # > 0: move left (towards the front edge)
    room = (WALL0 - 5 - u) / DIAG_COS
    d = abs(need) / math.sin(math.radians(DIAG))
    f.log("sideways: tracked %+.1f mm (left +) -> centre ~%.1f mm from the edge, needs %+.1f mm -> diagonal %.0f mm (room %.0f)"
          % (tr.y, here, need, d, room))
    d = min(d, room)
    side = 1 if need > 0 else -1           # + = turn left
    if d > 8:
        f.turn(side * DIAG, 40, 150, tries=0)
        f.pause(300)
        mL, mR = f.drive(d, 150, 300)
        u += (mL + mR) / 2 * DIAG_COS
        f.pause(300)
        f.turn(-side * DIAG, 40, 150, tries=0)
        f.pause(300)
    f.log("sideways after the diagonal: centre ~%.1f mm from the edge (aim %.1f)" % (CLIMB_C - tr.y, APPROACH_C))
    tr.mark("C straight past the keyboard corner")
    mL, mR = f.drive(max(10, WALL0 + CORNER_CLEAR - u), 100, 300)
    u += (mL + mR) / 2
    tr.mark("D wall slide")
    mL, mR = f.drive(WALL1 - u, SLIDE_V, 300)
    u += (mL + mR) / 2
    f.pause(300)
    tr.mark("E on")
    mL, mR = f.drive(END - u, END_V, 300)
    u += (mL + mR) / 2
    tr.mark("done")
    f.log("DONE at u %.0f mm (counted), heading %+.1f vs target %+.1f, I2C errors %d, flicker L %d R %d"
          % (u, f.imu.heading, f.target, f.imu.errors, f.encL.glitch, f.encR.glitch))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
    for _ in range(3):
        f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
except Exception as e:
    f.log("ERROR: %r" % e)
    for _ in range(6):
        f.led.value(1); time.sleep_ms(150); f.led.value(0); time.sleep_ms(150)
finally:
    f.off()
    f.log("=== motors off ===")
    f.save_log()
    if tr is not None:
        tr.save("trace_back.csv")
