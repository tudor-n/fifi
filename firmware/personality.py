# fifi PERSONALITY TEST (17 Dec): she sits in her corner guide and listens for taps on her body (IMU).
#   1 tap  -> a gesture + a voice clip that fits it (random, never the same twice in a row)
#   2 taps -> says "fifi", 1.5 s hands-off, then the FULL keyboard route + dock (test_10_dock), then listens again
#   3+ taps / picked up / not flat / distance sensors not working -> "hmm" chirp, nothing moves
#   something in front: only gestures that fit; nothing fits -> "uh-oh", stays put (17 Dec owner: no lock-up)
#   a guard stops a gesture part-way -> "uh-oh", squares up + reverses what she drove (back into the guide).
#   Only if THAT fails: every tap = "hmm" until she's put back + switched off/on
# Gestures run with all 3 ToF guards (17 Dec, owner): corner over a drop or something < 6 cm in front
# (forward moves) -> brake, "uh-oh", stays put.
# Battery:  main_personality.py as :main.py (needs fifi.py, sounds.py, voice/, test_10_dock.py, vl53l0x.py).
# Bench (USB, wheels never move - taps, sounds and which gesture it WOULD do are printed, tap peaks too):
#   mpremote exec "import personality; personality.run(motors=False)"
#
# Room in the guide: fence on her RIGHT ~4 mm away, back stop behind -> no turning in place there. Gestures
# that turn first drive OUT 55 mm (her flank is then past the fence's end; nose ~6 cm short of the mat), turn
# to her RIGHT only (a left turn swings her tail into the fence), come back to 0 and reverse into the guide.
import time
import math
import random
import sys
import gc
from machine import Pin
import fifi
import sounds

# ---- tap detection (MPU-6500 accelerometer) ----
TAP_G = 0.33          # g: jump away from resting gravity that starts a tap (17 Dec bench: typing next to her <= 0.24,
                      #    real first taps 0.38-3.3)
TAP2_G = 0.45         # g: every FOLLOWING tap must clear this: a hard tap bounces ~150 ms later at 0.30-0.34 g - at
                      #    0.30 a single tap counted as a double (= would start the route). Real 2nd/3rd taps >= 0.50.
TAP_GAP_MS = 150      # one tap rings for a while: ignore further crossings this long
TAP_WINDOW_MS = 450   # a second tap within this of the last one = double tap
HANDLED_MS = 250      # above TAP_G/2 for longer than this = being handled / picked up, not a tap
QUIET_MS = 1000       # ... then wait this long of calm before listening again
FLAT_G = 0.08         # g: gravity must be within this of where she was at boot to move (still in her guide)
ACC_DLPF_TAP = 0x01   # ACCEL_CONFIG2 while listening: 184 Hz (a tap is a few ms; the drive setting 41 Hz smears it)
ACC_DLPF_DRIVE = 0x03 # what fifi.Imu uses for driving

OUT = 55              # mm out of the guide before any turn
EDGE_RISE = {"left": 25, "right": 25}   # gestures: corner guard trips 25 mm over the desk reading (the route sets
                                        # its own, looser 40/70: it drives along the edge on purpose; gestures never)
VOL = 1.0

led = Pin(25, Pin.OUT, value=0)
_tap_log = []


def _accel(i2c):
    d = i2c.readfrom_mem(fifi.IMU_ADDR, 0x3B, 6)
    return [fifi._s16(d[i], d[i + 1]) / 16384 for i in (0, 2, 4)]


def _dist(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def listen(imu, bench):
    """Blocks until a tap gesture: returns the number of taps (1, 2, 3...), or 0 = handled / picked up."""
    i2c = imu.i2c
    i2c.writeto_mem(fifi.IMU_ADDR, 0x1D, bytes([ACC_DLPF_TAP]))
    time.sleep_ms(20)
    base = [0.0, 0.0, 0.0]
    for _ in range(20):
        a = _accel(i2c)
        for i in range(3):
            base[i] += a[i] / 20
        time.sleep_ms(5)
    taps = []
    last_tap = 0
    peak = 0.0
    bounce = 0.0
    loud_since = None
    beat = time.ticks_ms()
    while True:
        now = time.ticks_ms()
        try:
            a = _accel(i2c)
        except OSError:
            time.sleep_ms(5)
            continue
        d = _dist(a, base)
        if d < TAP_G / 3:
            for i in range(3):
                base[i] += 0.02 * (a[i] - base[i])     # follows slow changes only
        # handled / picked up: a long disturbance, not a knock
        if d > TAP_G / 2:
            if loud_since is None:
                loud_since = now
            elif time.ticks_diff(now, loud_since) > HANDLED_MS:
                led.value(0)
                if bench:
                    print("  being handled (%.2f g for > %d ms) - ignoring" % (d, HANDLED_MS))
                _calm(i2c, base)
                return 0
        else:
            loud_since = None
        if taps:
            peak = max(peak, d)
        if d > (TAP2_G if taps else TAP_G) and time.ticks_diff(now, last_tap) > TAP_GAP_MS:
            if bench:
                print("  tap %d (%.2f g)%s" % (len(taps) + 1, d,
                      " %d ms after the last" % time.ticks_diff(now, last_tap) if taps else ""))
            taps.append(now)
            last_tap = now
            led.value(1)
        elif bench and taps and d > TAP_G and time.ticks_diff(now, last_tap) > TAP_GAP_MS and d > bounce:
            bounce = d                         # strongest hit ignored as a bounce (printed at the end)
        if taps and time.ticks_diff(now, taps[-1]) > TAP_WINDOW_MS:
            led.value(0)
            if bench and bounce:
                print("  (ignored a %.2f g hit as a bounce)" % bounce)
            _tap_log.append("%d taps, peak %.2f g" % (len(taps), peak))
            return len(taps)
        if bench and d > 0.08 and not taps:
            print("  (bump %.2f g, under the %.2f tap level)" % (d, TAP_G))
            time.sleep_ms(60)
        # heartbeat: short blink every 2 s = listening
        if not taps:
            el = time.ticks_diff(now, beat)
            led.value(1 if el < 40 else 0)
            if el > 2000:
                beat = now
        time.sleep_ms(2)


def _calm(i2c, base):
    t = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t) < QUIET_MS:
        try:
            if _dist(_accel(i2c), base) > TAP_G / 3:
                t = time.ticks_ms()
        except OSError:
            pass
        time.sleep_ms(10)


# ---- gestures: (voice clip, moves) ----
def _out(f):
    f.drive(OUT, 120, 300)
    f.pause(200)


def _in(f):
    f.pause(200)
    f.drive(-OUT, 80, 250)


def g_hello(f):          # "fifi" + a little nod: forward and back, twice
    for _ in range(2):
        f.drive(20, 120, 600)
        f.drive(-20, 120, 600)


def g_curious(f):        # "fifi?" + looks to her right, holds, looks back
    _out(f)
    f.turn(-25, 90, 300, tries=1)
    f.pause(700)
    f.turn(25, 90, 300, tries=1)
    _in(f)


def g_yay(f):            # "fifi!" + happy wiggle
    _out(f)
    for _ in range(2):
        f.turn(-15, 150, 600, tries=0)
        f.turn(15, 150, 600, tries=0)
    f.pause(200)
    f.turn(0, 60, 200, tries=2)          # square up again before backing in
    _in(f)


def g_giggle(f):         # "fififi" + shiver: quick little shuffles
    for _ in range(3):
        f.drive(10, 150, 1500)
        f.drive(-10, 150, 1500)


def g_sleepy(f):         # sleepy "fiii" + slow drowsy lean forward, then back
    f.drive(25, 25, 60)
    f.pause(900)
    f.drive(-25, 40, 80)


def g_perk(f):           # "fii" + perks up: a quick hop forward, settles back slowly
    f.drive(30, 250, 1200)
    f.pause(400)
    f.drive(-30, 70, 200)


# (name, clip, moves, how far forward it goes in mm)
GESTURES = [("hello", "fifi", g_hello, 20), ("curious", "fifi_q", g_curious, OUT), ("yay", "fifi_yay", g_yay, OUT),
            ("giggle", "fififi", g_giggle, 10), ("sleepy", "fii_sleepy", g_sleepy, 25), ("perk", "fii", g_perk, 30)]
ROOM_MARGIN = 20      # mm on top of a gesture's reach + the front guard's 60 mm (braking, the guard needs 4 readings)


def front_room(f):
    """Median front reading over ~0.2 s (mm; 8190 = nothing in range)."""
    vals = []
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < 200:
        if "front" in f.tof.poll():
            vals.append(f.tof.mm["front"])
        time.sleep_ms(10)
    if not vals:
        return 0
    vals.sort()
    return vals[len(vals) // 2]


def go_back(f, L0, R0):
    """After a guard stopped a gesture part-way: face the start heading again, then reverse what she drove
    (counted by the wheels) - retraces her way back into the guide. True = home."""
    try:
        f.pause(300)
        if abs(f.imu.heading) > 2:
            f.target = 0.0
            f.turn(0, 60, 200, tries=2)
            f.pause(200)
        d = ((f.encL.pos - L0) + (f.encR.pos - R0)) / 2 * fifi.MM_PER_COUNT
        if abs(d) > 3:
            f.drive(-d, 60, 200)
        f.log("  back where she started (reversed %+.0f mm)" % -d)
        return True
    except Exception as e:
        f._halt()
        f.log("  couldn't get back: %r" % e)
        return False


def _flat(imu):
    """Still sitting like at boot (not picked up / tipped)?"""
    imu.i2c.writeto_mem(fifi.IMU_ADDR, 0x1D, bytes([ACC_DLPF_DRIVE]))
    time.sleep_ms(30)
    a = [0.0, 0.0, 0.0]
    for _ in range(10):
        x = _accel(imu.i2c)
        for i in range(3):
            a[i] += x[i] / 10
        time.sleep_ms(5)
    return _dist(a, imu.a0) < FLAT_G


def _tof_restart(f):
    """(Re)start the ToF guards and take the desk readings here. After a route run its own f.off() stopped
    the sensors, so ours would just go blind - always restart after one. False = don't move."""
    try:
        f.tof = fifi.Tofs()
        f.tof.calibrate()
        f.log("ToF guards on: desk under the corners L %d R %d mm, front %d mm"
              % (f.tof.base["left"], f.tof.base["right"], f.tof.base["front"]))
        return True
    except Exception as e:
        f.log("ToF guards not working: %r" % e)
        f.tof = None
        return False


def _ready_to_move(f):
    """Fresh heading for this gesture (the IMU wasn't integrated while listening)."""
    fifi.EDGE_RISE = EDGE_RISE            # the route's import overwrites it
    for n in f.tof.hits:
        f.tof.hits[n] = 0
        f.tof.armed[n] = True
    f.imu.t = time.ticks_ms()
    f.imu.heading = 0.0
    f.target = 0.0
    f.imu.roll = f.imu.pitch = 0.0
    f.imu.af = list(f.imu.a0)


def _say(name):
    try:
        sounds.say(name, VOL)
    except Exception as e:
        print("sound error %s: %r" % (name, e))


def _chirp(name):
    try:
        sounds.play(name, VOL)
    except Exception as e:
        print("sound error %s: %r" % (name, e))


def _route(f):
    _say("fifi")
    led.value(1)
    time.sleep_ms(1500)                   # hands off
    led.value(0)
    try:
        keep_history()
    except Exception:
        pass
    sys.modules.pop("test_10_dock", None)
    gc.collect()
    try:
        import test_10_dock               # runs the route (own log + trace, safety stops, motors off at the end)
    except Exception as e:
        f.log("route didn't run: %r" % e)
        f.flush_log()
    sys.modules.pop("test_10_dock", None)
    gc.collect()
    ok = False
    try:
        with open("fifi_log.txt") as fl:
            for line in fl:
                if line.startswith("DONE"):
                    ok = True
                if "SAFETY STOP" in line or line.startswith("ERROR"):
                    ok = False
                    break
    except OSError:
        pass
    time.sleep_ms(300)
    if ok:
        _say("fifi_yay")
    else:
        _chirp("uhoh")


def keep_history(keep=5):
    """Same as main_dock.py: keep the last `keep` route logs/traces as run_<n>_*."""
    import os
    files = os.listdir()
    n = 0
    for name in files:
        if name.startswith("run_") and "_" in name[4:]:
            try:
                n = max(n, int(name[4:name.index("_", 4)]))
            except ValueError:
                pass
    for src in ("fifi_log.txt", "trace_run.csv", "trace_back.csv"):
        if src in files:
            try:
                os.rename(src, "run_%d_%s" % (n + 1, src))
            except OSError:
                pass
    for name in os.listdir():
        if name.startswith("run_"):
            try:
                if int(name[4:name.index("_", 4)]) <= n + 1 - keep:
                    os.remove(name)
            except (ValueError, OSError):
                pass


def run(motors=True):
    bench = not motors
    f = fifi.Fifi(bench=bench)
    f.LOG = "pers_log.txt"                # don't touch the route's fifi_log.txt
    led.value(1)
    time.sleep_ms(1500)                   # hands off for the gyro calibration
    while True:
        try:
            f.start(cal_s=2.0)
            break
        except fifi.SafetyStop as e:      # moved during calibration / battery low
            print(e)
            if "battery" in str(e):
                _say("fii_sleepy")
                f.off()
                return
            time.sleep_ms(1000)
    f.led.value(0)
    tof_ok = _tof_restart(f)
    f.flush_log()
    _say("fifi" if tof_ok else "fii")
    last = None
    moved_off = False                     # a stopped gesture couldn't reverse home: she's not in her guide any more
    while True:
        n = listen(f.imu, bench)
        if n == 0:
            continue
        print("%d tap(s)" % n)
        if moved_off:
            print("  stopped out of her guide earlier - put her back + switch off/on; just a 'hmm'")
            _chirp("hmm")
            continue
        if n >= 3 or not _flat(f.imu):
            print("  3+ taps or not sitting flat - just a 'hmm'")
            _chirp("hmm")
            continue
        if f.vbat() < fifi.MIN_VBAT_REST:
            print("  battery low - sleepy, no moving")
            _say("fii_sleepy")
            continue
        if n == 2:
            if bench:
                print("  would run the full route + dock now (bench: no)")
                _say("fifi")
                continue
            _route(f)
            tof_ok = _tof_restart(f)       # the route switched the sensors off; she's (hopefully) back in the guide
            f.flush_log()
            continue
        if not tof_ok:
            tof_ok = _tof_restart(f)
            if not tof_ok:
                print("  distance sensors not working - not moving")
                _chirp("hmm")
                continue
        # 17 Dec (owner): something in front -> only gestures that fit; none fit -> "uh-oh", stays put (no lock)
        room = front_room(f)
        fits = [g for g in GESTURES if g[3] + fifi.FRONT_STOP + ROOM_MARGIN < room]
        choices = [g for g in fits if g[0] != last] or fits
        if not choices:
            print("  something %d mm in front - no room for any gesture" % room)
            f.log("tap: front %d mm - no room, stays put" % room)
            f.flush_log()
            _chirp("uhoh")
            continue
        name, clip, move, _ = choices[random.getrandbits(8) % len(choices)]
        last = name
        print("  gesture: %s (%s), front %d mm" % (name, clip, room))
        f.log("tap -> %s (front %d mm)" % (name, room))
        _say(clip)
        if bench:
            continue
        _ready_to_move(f)
        L0, R0 = f.encL.pos, f.encR.pos
        try:
            move(f)
        except Exception as e:
            f._halt()
            f.log("STOPPED in %s: %r" % (name, e))
            _chirp("uhoh")
            if not go_back(f, L0, R0):
                moved_off = True           # lost: only a restart in the guide clears this
        finally:
            f.stop()
            f.flush_log()
        time.sleep_ms(400)                # let her settle before listening again (her own stop is a bump)
