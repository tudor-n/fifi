# fifi TRICKS v2 (11 Dec): ONE tap on her top -> a cute wiggle, TWO taps -> an 85 cm circle.
# v1 (5 tricks via fast in-place turns) felt buggy: fast short turns overshoot (asked 30, got 62) and
# each next turn chased the last one's miss -> 60-80 deg swings. Now the wiggle is ONE smooth wave
# (no stops, nothing to overshoot) and the circle is a real arc (both wheels rolling, gyro keeps it round).
# !! The circle needs ~1 m x 1 m: FLOOR ONLY (desk 1 is only 60 cm deep). She curves to her LEFT:
# the circle's centre is 42.5 cm to her left, and she comes back to where she started.
# Armed via main_tricks.py (battery only). Log: tricks_log.txt
# Bench tap test (USB in, NO motors): put TAP_TEST = True at the top and mpremote run it.
import math
import time
import fifi

try:
    TAP_TEST
except NameError:
    TAP_TEST = False

TAP_G = 0.40          # g: sudden change in acceleration that counts as a tap (11 Dec test: taps 0.47-2.0, knocks <= 0.25)
TAP_GAP_MIN = 100     # ms between the two taps of a double tap
TAP_GAP_MAX = 600     # ms: no 2nd tap within this -> it was a single tap
TAP_DEAD = 80         # ms: ignore the ringing right after a tap
QUIET_MS = 1500       # after a trick: ignore taps this long (the body is still rocking)
IDLE_END_S = 300      # no tap for this long -> the show is over
WIGGLE_DEG = 12       # each way
WIGGLE_HZ = 2.0
WIGGLE_CYCLES = 3
CIRCLE_R = 425        # mm: radius of her centre's path (85 cm circle)
CIRCLE_V = 150        # mm/s (outer wheel ~170, well under her top speed)


class Taps:
    """Taps on her top = short spikes in acceleration. Tracks a slow average and flags big jumps."""
    def __init__(self, imu):
        self.imu = imu
        self.slow = list(imu.read()[0])
        self.t_last = None
        self.dead_until = time.ticks_ms()
        self.peak = 0.0

    def poll(self):
        """Call right after imu.update() (every ~10 ms). Returns "double", "single" (only once no
        2nd tap came within TAP_GAP_MAX), "tap" (a first tap, undecided yet) or None."""
        a = self.imu.last[0]
        d = sum((a[i] - self.slow[i]) ** 2 for i in range(3)) ** 0.5
        for i in range(3):
            self.slow[i] += 0.05 * (a[i] - self.slow[i])
        self.peak = max(self.peak, d)
        now = time.ticks_ms()
        if self.t_last is not None and time.ticks_diff(now, self.t_last) > TAP_GAP_MAX:
            self.t_last = None
            return "single"
        if time.ticks_diff(now, self.dead_until) < 0:
            return None
        if d > TAP_G:
            self.dead_until = time.ticks_add(now, TAP_DEAD)
            if self.t_last is not None and time.ticks_diff(now, self.t_last) >= TAP_GAP_MIN:
                self.t_last = None
                return "double"
            self.t_last = now
            return "tap"
        return None


def wait_taps(f, taps, timeout_s):
    """Motors off, LED heartbeat, until "single" / "double" (or None on timeout)."""
    t0 = time.ticks_ms()
    quiet_until = time.ticks_add(t0, QUIET_MS)
    n = 0
    while time.ticks_diff(time.ticks_ms(), t0) < timeout_s * 1000:
        f.imu.update()
        r = taps.poll()
        n += 1
        f.led.value(1 if n % 150 < 8 else 0)          # short blink every ~1.5 s: "I'm listening"
        if time.ticks_diff(time.ticks_ms(), quiet_until) < 0:
            taps.t_last = None                          # still settling from the last trick
        elif r == "tap":
            f.led.value(1)
        elif r in ("single", "double"):
            return r
        time.sleep_ms(10)
    return None


class Wave:
    """Profile for the wiggle: s(t) = A sin(pi t / T) sin(2 pi f t) - starts and ends still, at 0."""
    def __init__(self, amp, hz, cycles):
        self.a, self.w = amp, 2 * math.pi * hz
        self.T = cycles / hz

    def at(self, t):
        if t >= self.T:
            return 0.0, 0.0
        e = math.sin(math.pi * t / self.T)
        de = math.pi / self.T * math.cos(math.pi * t / self.T)
        return (self.a * e * math.sin(self.w * t),
                self.a * (de * math.sin(self.w * t) + e * self.w * math.cos(self.w * t)))


def wiggle(f):
    amp = (fifi.TRACK / 2) * math.radians(WIGGLE_DEG)     # wheel travel for WIGGLE_DEG of body turn
    mL, mR, emax = f._follow(Wave(amp, WIGGLE_HZ, WIGGLE_CYCLES), "turn")
    err = f.target - f.imu.heading
    f.log("wiggle: ended %+.1f deg off, max err %d counts" % (-err, emax))
    if abs(err) > 3:
        f.turn(0, 40, 150, tries=1)


def circle(f):
    f.arc(2 * math.pi * CIRCLE_R, CIRCLE_R, CIRCLE_V, 300)
    f.pause(300)
    f.turn(0, 60, 300, tries=2)                        # face exactly where she started


def tap_test(secs=30):
    imu = fifi.Imu()
    imu.calibrate(1.0)
    taps = Taps(imu)
    print("tap test %d s, NO motors: single taps and double taps (TAP_G = %.2f g)" % (secs, TAP_G))
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < secs * 1000:
        imu.update()
        r = taps.poll()
        if r in ("single", "double"):
            print("  %s (peak %.2f g)" % (r, taps.peak))
            taps.peak = 0.0
        time.sleep_ms(10)
    print("done")


if TAP_TEST:
    tap_test()
else:
    f = fifi.Fifi()
    f.LOG = "tricks_log.txt"
    try:
        f.start(cal_s=2.0)
        taps = Taps(f.imu)
        f.log("TRICKS v2: 1 tap = wiggle, 2 taps = circle (r %d mm)" % CIRCLE_R)
        i = 0
        while True:
            r = wait_taps(f, taps, IDLE_END_S)
            if r is None:
                f.log("no tap for %d s - show over" % IDLE_END_S)
                break
            i += 1
            name = "wiggle" if r == "single" else "circle"
            f.log("@ %d: %s tap -> %s (battery %.2f V Pico)" % (i, r, name, f.vbat()))
            f.pause(300)                               # the tap rocked her: settle (+ gyro bias update)
            f.target = f.imu.heading                   # start from wherever she's looking now
            try:
                wiggle(f) if name == "wiggle" else circle(f)
            except fifi.SafetyStop as e:
                f.off()
                f.log("  safety stop: %s" % e)
                for _ in range(3):
                    f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
            f.flush_log()
            if f.vbat() < fifi.MIN_VBAT_REST:
                f.log("battery low - show over")
                break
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
