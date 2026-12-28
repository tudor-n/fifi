# fifi test 13 (14 Dec): the keyboard OUT-run (test 10's out leg) to the end of the keyboard wall, with the
# three ToF sensors RECORDING the whole way. Observe only: the sensors don't steer or stop her yet - this run
# shows what they see along the route so the thresholds come from data.
#   mpremote fs cp firmware/vl53l0x.py :vl53l0x.py
#   mpremote run firmware/test_13_keyboard_tof.py      (USB in is fine; she stops at x 934)
#   mpremote fs cp :tof_run.csv tof_run.csv
# START: in the FL corner guide, as for test 7/10 (facing the right end).
# ToF bus: SoftI2C SDA GP0, SCL GP1; XSHUT front GP22, left GP16, right GP20 (28 Dec). Going out, the desk's FRONT
# EDGE is on her RIGHT: the right corner spot (~4 mm outside her side) runs along the drop.
import fifi
import time
import gc
import math
from array import array
from machine import Pin, SoftI2C
from vl53l0x import VL53L0X

X0 = 73
START_C = 35 + 59
LANE = 65.0
DASH_V, DASH_A = 420, 700
DIAG_OUT = 10
CORNER_CLEAR = 30
SLIDE_V = 100
CLIMB_END_OUT = 340
WALL_L, WALL_R = 514, 934
fifi.HEAD_K = 1.5

# ---- ToF sensors, continuous ranging (20 ms budget: ~50 readings/s each)
NAMES = ("front", "left", "right")
SENS = [("front", 22, 0x30), ("left", 16, 0x31), ("right", 20, 0x32)]   # AS BUILT 28 Dec: pin 29 front, 21 LEFT, 26 RIGHT
tbus = SoftI2C(sda=Pin(0), scl=Pin(1), freq=400000)
xs = [Pin(g, Pin.OUT, value=0) for _, g, _ in SENS]
time.sleep_ms(20)
tofs = []
for i, (n, g, a) in enumerate(SENS):
    xs[i].value(1)
    time.sleep_ms(10)
    s = VL53L0X(tbus)
    s.set_address(a)
    s.init()
    s.set_timing_budget_us(20000)
    tofs.append(s)
for s in tofs:
    s.start_continuous()


class Rec:
    """Wraps imu.read (called every control tick): tracks her sideways position and polls the ToFs.
    Row = t ms, wheel counts L/R, heading x10, centre-from-edge x10, sensor index, mm."""
    def __init__(self, f, n):
        while True:
            try:
                gc.collect()
                self.t = array("i", bytearray(4 * n))
                self.cl = array("h", bytearray(2 * n))
                self.cr = array("h", bytearray(2 * n))
                self.h = array("h", bytearray(2 * n))
                self.y = array("h", bytearray(2 * n))
                self.s = bytearray(n)
                self.mm = array("h", bytearray(2 * n))
                break
            except MemoryError:
                n = n * 2 // 3
        self.n, self.i, self.f = n, 0, f
        self.marks = []
        self.ys = 0.0
        self.lc = (f.encL.pos, f.encR.pos)
        self.t0 = time.ticks_ms()
        self.read0 = f.imu.read
        f.imu.read = self.read
        self.errs = 0

    def read(self):
        a, g = self.read0()
        f = self.f
        cL, cR = f.encL.pos, f.encR.pos
        ds = ((cL - self.lc[0]) + (cR - self.lc[1])) * 0.5 * fifi.MM_PER_COUNT
        self.lc = (cL, cR)
        self.ys += ds * math.sin(math.radians(f.imu.heading))
        for k in range(3):
            try:
                mm = tofs[k].poll_mm()
            except OSError:
                self.errs += 1
                continue
            if mm is not None and self.i < self.n:
                i = self.i
                self.t[i] = time.ticks_diff(time.ticks_ms(), self.t0)
                self.cl[i], self.cr[i] = cL, cR
                self.h[i] = int(f.imu.heading * 10)
                self.y[i] = int((START_C + self.ys) * 10)
                self.s[i] = k
                self.mm[i] = min(mm, 32767)
                self.i = i + 1
        return a, g

    def mark(self, label):
        self.marks.append((self.i, label))
        self.f.log("@%d %s" % (self.i, label))

    def save(self, name):
        with open(name, "w") as fo:
            fo.write("# marks: %s\n" % ";".join("%d=%s" % m for m in self.marks))
            fo.write("t_ms,encL,encR,heading,centre,sensor,mm\n")
            for i in range(self.i):
                fo.write("%d,%d,%d,%.1f,%.1f,%s,%d\n" % (self.t[i], self.cl[i], self.cr[i], self.h[i] / 10,
                                                        self.y[i] / 10, NAMES[self.s[i]], self.mm[i]))

    def summary(self):
        bounds = [m[0] for m in self.marks] + [self.i]
        for j, (start, label) in enumerate(self.marks):
            print("  %s" % label)
            for k in range(3):
                v = sorted(self.mm[i] for i in range(start, bounds[j + 1]) if self.s[i] == k)
                if v:
                    print("     %-5s n %3d  min %4d  median %4d  max %4d" % (NAMES[k], len(v), v[0], v[len(v) // 2], v[-1]))


def centre():
    return START_C + rec.ys


def step_over(x, wall_x, ang, lane=LANE):
    """test 10's out-run diagonal onto the lane (front edge on her right)."""
    here = centre()
    need = here - lane
    room = (abs(wall_x - x) - 5) / math.cos(math.radians(ang))
    d = min(abs(need) / math.sin(math.radians(ang)), room)
    f.log("sideways: centre ~%.1f mm from the edge, needs %+.1f -> diagonal %.0f mm" % (here, need, d))
    if d > 8:
        side = -1 if need > 0 else 1
        h0 = f.target
        f.turn(side * ang, 40, 150, tries=0)
        f.pause(300)
        got = f.imu.heading - h0
        if abs(got) >= 0.5 * ang and got * side > 0:
            f.target = h0 + got
            a = math.radians(abs(got))
            room = (abs(wall_x - x) - 5) / math.cos(a)
            d = min(abs(centre() - lane) / math.sin(a), room)
            f.log("  turned %+.1f (asked %+d): diagonal re-sized to %.0f mm" % (got, side * ang, d))
        else:
            a = math.radians(ang)
        if d > 3:
            mL, mR = f.drive(d, 150, 300)
            x += (mL + mR) / 2 * math.cos(a)
            f.pause(300)
        f.turn(h0 - f.target, 40, 150, tries=0)
        f.pause(300)
        err = f.target - f.imu.heading
        if abs(err) > 4:
            f.log("  turn-back missed by %+.1f deg - one slow fix" % err)
            f.turn(0, 30, 120, tries=0)
            f.pause(300)
    f.log("sideways after the diagonal: centre ~%.1f mm (aim %.1f)" % (centre(), lane))
    return x


f = fifi.Fifi()
rec = None
try:
    f.start(cal_s=2.0)
    rec = Rec(f, 3500)
    f.log("KEYBOARD OUT + ToF recording (%d rows): to the end of the wall, x %d" % (rec.n, WALL_R))
    x = X0
    rec.mark("in the guide (still)")
    f.pause(400)
    rec.mark("OUT climb")
    mL, mR = f.drive(CLIMB_END_OUT - x, DASH_V, DASH_A)
    x += (mL + mR) / 2
    f.pause(400)
    rec.mark("OUT step-over")
    x = step_over(x, WALL_L, DIAG_OUT)
    rec.mark("OUT past the corner")
    mL, mR = f.drive(WALL_L + CORNER_CLEAR - x, 100, 300)
    x += (mL + mR) / 2
    rec.mark("OUT along the wall")
    mL, mR = f.drive(WALL_R - x, SLIDE_V, 300)
    x += (mL + mR) / 2
    f.pause(400)
    rec.mark("stopped at the wall's end")
    f.pause(600)
    f.log("DONE at x %.0f (counted), centre ~%.1f mm, heading %+.1f, I2C errors IMU %d ToF %d"
          % (x, centre(), f.imu.heading, f.imu.errors, rec.errs))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
except Exception as e:
    f.log("ERROR: %r" % e)
finally:
    f.off()
    f.log("=== motors off ===")
    for s in tofs:
        try:
            s.stop_continuous()
        except OSError:
            pass
    f.save_log()
    if rec is not None:
        rec.summary()
        gc.collect()
        try:
            rec.save("tof_run.csv")
            print("saved tof_run.csv (%d rows)" % rec.i)
        except Exception as e:
            print("save failed: %r" % e)
