# fifi test 7 (9 Dec): STEP 0 data + the keyboard wall slide, run WITH USB IN so the PC watches live.
#   run:   mpremote run firmware/test_7_keyboard_run.py                  (drives! switch ON, catch hand ready)
#   hang:  mpremote exec "MODE='hang'" run firmware/test_7_keyboard_run.py   (motors never run)
#   fetch: mpremote fs cp :trace_run.csv /tmp/...   (or trace_hang.csv)
# RUN: forward only along the front strip, no turns (the USB cable can't follow a turn):
#   place her facing the desk's RIGHT end, path centre 72.5 mm from the front edge (her front-edge side
#   13.5 mm from the edge), her centre 120 mm from the desk's left end (her back 61 mm from it).
#   A  dash at 420 mm/s onto the mat (mat edge at 250 mm), stop with both wheels ~20 mm onto the mat
#   B  straighten with the gyro
#   C  200 mm/s to 500 mm (just before the keyboard wall at 514)
#   D  crawl 100 mm/s leaning 1.5 deg into the wall (her LEFT) to 934 mm (wall end): wheel rim scrubs it
#   E  straighten, 150 mm/s to 1080 mm (front caster stays on the mat, which ends at 1140)
# Every IMU read (~100 Hz) + both wheel counts go to trace_run.csv (step 0 data: forward axis, climb
# signature). HANG: calibrates still 2 s, then records 20 s while you tip her over an edge BY HAND.
import fifi
import time
import gc
from array import array

try:
    MODE
except NameError:
    MODE = "run"

X0 = 120             # mm from the desk's left end: her centre at the start
MAT = 250            # mat edge
WALL0, WALL1 = 514, 934
END = 1080
DASH_V, DASH_A = 420, 1000
LEAN = 1.5           # deg into the wall (+ = her left)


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
        # bytearray initialiser = raw memory in MicroPython (bytes would be iterated element by element)
        self.t = array("i", bytearray(4 * n))
        gc.collect()
        self.c = array("i", bytearray(8 * n))
        gc.collect()
        self.s = array("h", bytearray(12 * n))
        gc.collect()
        self.marks = []
        self.t0 = time.ticks_ms()
        self.read0 = f.imu.read
        f.imu.read = self.read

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
    return max(500, min(3000, (gc.mem_free() - 40000) // 36))


f = fifi.Fifi()
tr = None
try:
    if MODE == "hang":
        f.start(cal_s=2.0)
        tr = Trace(f, buffer_size())
        f.log("HANG: recording 20 s - tip her over an edge by hand now (wheel over, body on the edge), "
              "then back, a few times. Motors stay OFF.")
        t0 = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t0) < 20000:
            rate, tilt = f.imu.update()
            if tr.i % 50 == 0:
                print("  t %4.1f s  tilt %.3f g  yaw rate %+6.1f" % (time.ticks_diff(time.ticks_ms(), t0) / 1000,
                                                                    tilt, rate))
            time.sleep_ms(10)
    else:
        f.start(cal_s=2.0)
        tr = Trace(f, buffer_size())
        f.log("KEYBOARD RUN: start at %d mm, dash %d mm/s onto the mat, wall slide %d-%d mm leaning %.1f deg, end %d mm"
              % (X0, DASH_V, WALL0, WALL1, LEAN, END))
        x = X0
        tr.mark("A dash")
        mL, mR, emax = f._follow(Dash(MAT + 20 - x, DASH_V, DASH_A), "drive", f.target)
        x += (mL + mR) / 2
        f.log("A dash: wheels L %+.0f R %+.0f mm, max err %d counts, heading %+.1f -> centre at %.0f mm"
              % (mL, mR, emax, f.imu.heading - f.target, x))
        f.pause(400)
        tr.mark("B straighten")
        f.turn(0, 60, 200)
        f.pause(300)
        tr.mark("C to the wall")
        mL, mR = f.drive(WALL0 - 14 - x, 200, 400)
        x += (mL + mR) / 2
        f.pause(300)
        tr.mark("D wall slide")
        f.target += LEAN
        mL, mR = f.drive(WALL1 - x, 100, 300)
        x += (mL + mR) / 2
        f.target -= LEAN
        f.pause(300)
        tr.mark("E straighten + on")
        f.turn(0, 60, 200)
        f.pause(300)
        mL, mR = f.drive(END - x, 150, 300)
        x += (mL + mR) / 2
        tr.mark("done")
        f.log("DONE at %.0f mm (counted), heading %+.1f vs target %+.1f, I2C errors %d, flicker L %d R %d"
              % (x, f.imu.heading, f.target, f.imu.errors, f.encL.glitch, f.encR.glitch))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
except Exception as e:
    f.log("ERROR: %r" % e)
finally:
    f.off()
    f.log("=== motors off ===")
    f.save_log()
    if tr is not None:
        tr.save("trace_hang.csv" if MODE == "hang" else "trace_run.csv")
