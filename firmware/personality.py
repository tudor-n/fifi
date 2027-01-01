# fifi's main program (17 Dec, phone + screen buttons 28 Dec). She sits still and listens:
#   1 tap on her body or her screen -> an emote: a small move + the voice clip that fits it (never the same twice in a row)
#   "Keyboard route" on her double-tap screen -> says "fifi", hands off 1.5 s, the FULL keyboard route + dock (test_10_dock)
#   sticks on the phone -> remote.py rc();  a drawn route -> remote.py path()
#   2+ taps on her body / not flat / distance sensors not working -> "fi?", nothing moves
#   something in front: only emotes that fit; nothing fits -> "fi?!", stays put (17 Dec owner: no lock-up)
#   a guard stops an emote part-way -> "fi?!", squares up + reverses what she drove (back into the guide).
# Any touch while she moves: soft stop, looks at you, "fi?"; touch again = carries on. RC: let go of the sticks first.
# Emotes run with all 3 ToF guards (17 Dec, owner): corner over a drop or something < 6 cm in front -> brake.
# Sounds and faces = the owner's design (sheets Main + Rules): her only voice is "fifi", driving itself is silent. See SOUND.
# Battery:  main_personality.py as :main.py (needs fifi.py, remote.py, head_link.py, sounds.py, voice/, test_10_dock.py, vl53l0x.py).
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
from machine import Pin, Timer
import fifi
import sounds
import remote
import head_link as hl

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
KNOCK_MS = 900        # a finger on her screen also knocks on her body: that's not a tap on the body
# event -> voice clip (the design's face sheet)
SOUND = {"boot": "fifi", "leave": "fifi", "arrived": "fifi_fi", "blocked": "fi_stut", "ask": "fi_q", "low": "fii_sleepy"}

HEAD_K = fifi.HEAD_K
led = Pin(25, Pin.OUT, value=0)


def _accel(i2c):
    d = i2c.readfrom_mem(fifi.IMU_ADDR, 0x3B, 6)
    return [fifi._s16(d[i], d[i + 1]) / 16384 for i in (0, 2, 4)]


def _dist(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def listen(f, bench, rem):
    """Blocks until something happens: ("taps", n) (n = 0: handled / picked up) or what the head asks, see Remote.poll()."""
    imu = f.imu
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
        if rem is not None:
            ev = rem.poll(f)
            if ev:
                led.value(0)
                return ev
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
                _calm(i2c, base, rem, f)
                return ("taps", 0)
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
            if rem is not None and time.ticks_diff(now, rem.touched) < KNOCK_MS:
                taps, peak, bounce = [], 0.0, 0.0      # a finger on the screen: the screen says itself what it was
                continue
            return ("taps", len(taps))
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


def _calm(i2c, base, rem, f):
    t = t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t) < QUIET_MS and time.ticks_diff(time.ticks_ms(), t0) < 10000:
        if rem is not None:
            rem.beat(f)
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


# (name, clip, moves, how far forward it goes in mm, face). Looking to HER right = the left side of her screen.
GESTURES = [("hello", "fifi", g_hello, 20, remote.HAPPY), ("curious", "fifi_q", g_curious, OUT, remote.IDLE),
            ("yay", "fifi_yay", g_yay, OUT, remote.HAPPY), ("giggle", "fififi", g_giggle, 10, remote.HAPPY),
            ("sleepy", "fii_sleepy", g_sleepy, 25, remote.ASLEEP), ("perk", "fii", g_perk, 30, remote.ARRIVED)]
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
    f.tof.things = False                  # back the way she came, away from it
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
        if f.tof is not None:
            f.tof.off()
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
    fifi.EDGE_RISE = EDGE_RISE            # the route's import overwrites these two
    fifi.HEAD_K = HEAD_K
    for n in f.tof.hits:
        f.tof.hits[n] = 0
        f.tof.armed[n] = True
    f.tof.things = True                   # a low thing at a corner stops an emote too (29 Dec)
    f.tof.near["left"] = f.tof.near["right"] = 0
    f.imu.t = time.ticks_ms()
    f.imu.heading = 0.0
    f.target = 0.0
    f.imu.roll = f.imu.pitch = 0.0
    f.imu.af = list(f.imu.a0)


_log = print                              # run() makes it her log file


def _say(name):
    t = time.ticks_ms()
    try:
        sounds.say(name, VOL)
        _log("said %s, %d ms" % (name, time.ticks_diff(time.ticks_ms(), t)))
    except Exception as e:
        _log("SOUND ERROR %s: %r" % (name, e))


def _route(f, rem):
    """The keyboard route + dock. True = it got to the end."""
    at = rem.x, rem.y, rem.h              # in her corner guide: the route only works from there
    rem.set(hl.ROUTE, remote.DRIVING, remote.W_NONE)
    _say(SOUND["leave"])
    led.value(1)
    t0 = time.ticks_ms()                  # hands off
    while time.ticks_diff(time.ticks_ms(), t0) < 1500:
        rem.beat(f)
        c = rem.link.command()
        if c and c[0] in (hl.CMD_PAUSE, hl.CMD_STOP):     # touched / Stop: she hasn't left, so no trip at all
            led.value(0)
            rem.of = None              # run() zeroes the gyro's heading next: not a turn of hers
            _ended(rem, remote.W_TOUCH if c[0] == hl.CMD_PAUSE else remote.W_PHONE)
            return False
        time.sleep_ms(20)
    led.value(0)
    try:
        keep_history()
    except Exception:
        pass
    sys.modules.pop("test_10_dock", None)
    gc.collect()
    rem.begin()
    fifi.hook = rem
    # loading the route and saving its trace take seconds without a tick(): keep the head from thinking she's gone
    alive = Timer(period=700, mode=Timer.PERIODIC, callback=lambda t: rem.beat())
    try:
        import test_10_dock               # runs the route (own log + trace, safety stops, motors off at the end)
    except Exception as e:
        f.log("route didn't run: %r" % e)
        f.flush_log()
    finally:
        fifi.hook = None
        alive.deinit()
    sys.modules.pop("test_10_dock", None)
    gc.collect()
    f.stop()
    f.encL, f.encR = fifi.Enc(12, 13), fifi.Enc(14, 15)    # the route's own Fifi took the wheel sensors over (28 Dec)
    ok, end, touched = False, remote.W_OTHER, False
    try:
        with open("fifi_log.txt") as fl:
            for line in fl:
                if line.startswith("crawl: "):
                    touched = "no contact felt" not in line
                if line.startswith("DONE"):
                    ok = True
                if line.startswith("SAFETY STOP: "):
                    ok, end = False, remote.why(line[13:])
                    break
                if line.startswith("ERROR"):
                    ok = False
                    break
    except OSError:
        pass
    if ok and touched:
        rem.home(f, *at)                  # against the back stop: exactly where she began, whatever the wheels counted
    else:
        rem.lost()                        # the climbs over the mat slip: her x, y are off by centimetres after it
    _ended(rem, None if ok else end)
    return ok


def _ended(rem, end):
    """A trip is over: the design's face + sound. end = None: she's there, else why she stopped (remote.W_*)."""
    if end is None:
        rem.set(hl.DOCKED, remote.ARRIVED, remote.W_DONE)
        _say(SOUND["arrived"])
    elif end in (remote.W_PHONE, remote.W_TOUCH):
        rem.set(hl.IDLE, remote.IDLE, end)                 # you stopped her: nothing to be startled about
        _say(SOUND["ask"])
    elif end == remote.W_BATTERY:
        rem.set(hl.LOWBATT, remote.LOW, end)
        _say(SOUND["low"])
    else:
        rem.set(hl.STOPPED, remote.STARTLED, end)
        _say(SOUND["blocked"])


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


def _emote(f, rem, last, bench):
    """One tap: a random emote that fits in front of her. Returns (its name or last, still where she started)."""
    if rem.in_dock():                     # its walls hold her: she only says something
        rem.set(hl.GESTURE, remote.HAPPY, remote.W_NONE)
        _say(SOUND["arrived"])
        return last, True
    room = front_room(f)
    fits = [g for g in GESTURES if g[3] + fifi.FRONT_STOP + ROOM_MARGIN < room]
    choices = [g for g in fits if g[0] != last] or fits
    if not choices:
        # 17 Dec (owner): something in front -> only gestures that fit; none fit -> stays put (no lock)
        f.log("tap: front %d mm - no room, stays put" % room)
        rem.set(hl.STOPPED, remote.STARTLED, remote.W_FRONT)
        _say(SOUND["blocked"])
        return last, True
    name, clip, move, _, face = choices[random.getrandbits(8) % len(choices)]
    f.log("tap -> %s (front %d mm)" % (name, room))
    rem.set(hl.GESTURE, face, remote.W_NONE)
    _say(clip)
    if bench:
        return name, True
    rem.odo(f)
    _ready_to_move(f)
    rem.of = None                         # the gyro's heading starts at 0 again: not a turn of hers (found 29 Dec)
    L0, R0 = f.encL.pos, f.encR.pos
    rem.begin()
    fifi.hook = rem
    try:
        move(f)
        return name, True
    except Exception as e:
        f._halt()
        f.log("STOPPED in %s: %r" % (name, e))
        end = remote.why(e)
        _ended(rem, end)
        if end == remote.W_LIFTED:
            rem.lost()
        if end in (remote.W_PHONE, remote.W_TOUCH, remote.W_LIFTED) or not rem.go:
            return name, False                # your hands are on it (or she waits after a touch): she stays where she is
        st, face = rem.state, rem.m[4]
        rem.set(hl.GESTURE, face)             # moving again: a touch must reach her as PAUSE, not as a TOUCH on a standing robot
        rem.begin()
        home = go_back(f, L0, R0)
        rem.set(st, face)
        return name, home
    finally:
        fifi.hook = None
        f.stop()


def run(motors=True):
    global _log
    bench = not motors
    f = fifi.Fifi(bench=bench)
    f.LOG = "pers_log.txt"                # don't touch the route's fifi_log.txt
    _log = f.log
    rem = remote.Remote(_say)
    led.value(1)
    time.sleep_ms(1500)                   # hands off for the gyro calibration
    while True:
        try:
            f.start(cal_s=2.0)
            break
        except fifi.SafetyStop as e:      # moved during calibration / battery low
            print(e)
            if "battery" in str(e):
                rem.set(hl.LOWBATT, remote.LOW, remote.W_BATTERY)
                rem.wait_volume()
                _say(SOUND["low"])
                f.off()
                while True:               # stays awake so her screen and the phone show it
                    rem.volts(f)
                    rem.beat()
                    time.sleep_ms(100)
            time.sleep_ms(1000)
    f.led.value(0)
    f.tof = None
    tof_ok = _tof_restart(f)
    f.flush_log()
    odd = f.tof.odd() if tof_ok else None
    if odd:
        f.log("%s corner reads %d mm, normal is %d-%d: at an edge, or has the sensor moved?" % ((odd, f.tof.base[odd]) + fifi.CORNER_NORMAL[odd]))
        f.flush_log()
    rem.set(hl.IDLE, remote.AUTO, remote.W_SENSOR if not tof_ok else remote.W_LODD if odd == "left" else remote.W_RODD if odd else remote.W_NONE)
    rem.wait_volume()
    _say(SOUND["boot" if tof_ok and not odd else "ask"])
    last = None
    home = True                           # False: she couldn't get back to where an emote started
    while True:
        ev = listen(f, bench, rem)
        what, n = ev[0], (ev[1] if len(ev) > 1 else 0)
        if what == "low":
            rem.set(hl.LOWBATT, remote.LOW, remote.W_BATTERY)
            _say(SOUND["low"])
            continue
        if what == "hear":                # volume picked on her screen: that's how loud
            _say(SOUND["boot"])
            continue
        if what == "taps" and n == 0:
            home = True                   # picked up: wherever she is now is a new start
            rem.lost()
            continue
        if f.vbat() < fifi.MIN_VBAT_REST:
            rem.set(hl.LOWBATT, remote.LOW, remote.W_BATTERY)
            _say(SOUND["low"])
            continue
        flat = _flat(f.imu)               # also puts the accelerometer back to its drive setting
        if not tof_ok:
            tof_ok = _tof_restart(f)
        free = what == "rc" and rem.first[2] & remote.FREE          # the phone's safety switch is off: she drives anyway
        if (what == "taps" and n > 1) or not (flat and tof_ok or free):
            if what == "rc":
                _drop_frames(rem)         # the sticks repeat it 20 times a second: say it once
            rem.set(hl.IDLE, remote.AUTO, remote.W_NONE if flat and tof_ok else remote.W_LIFTED if not flat else remote.W_SENSOR)
            _say(SOUND["ask"])
            continue
        gc.collect()
        if bench and what in ("rc", "path", "go"):
            print("  would do:", what)
            _drop_frames(rem)
            continue
        if what == "rc":
            fifi.HEAD_K = HEAD_K
            end = rem.rc(f)
            rem.set(hl.STOPPED if end else hl.IDLE, remote.STARTLED if end else remote.AUTO)
            if end:
                _drop_frames(rem)
            if end == remote.W_LIFTED:
                rem.lost()
            home = True
        elif what == "path":
            _start_path(f, rem, ev[1], ev[2])
            home = True
        elif what == "go":
            _route(f, rem)
            tof_ok = _tof_restart(f)      # the route switched the sensors off
            _ready_to_move(f) if tof_ok else None
            home = True
        elif not home:                    # an emote left her somewhere odd: no more of them until she's been moved
            _say(SOUND["ask"])
            continue
        else:
            last, home = _emote(f, rem, last, bench)
            if rem.state == hl.GESTURE:
                rem.set(hl.IDLE)
        f.stop()
        f.flush_log()
        time.sleep_ms(400)                # let her settle before listening again (her own stop is a bump)


def _park(f, rem):
    """She stands in front of the dock: in. Loaded only for that, memory is tight."""
    # loading takes ~1 s without a tick(): a display that hears nothing calls the trip off
    alive = Timer(period=300, mode=Timer.PERIODIC, callback=lambda t: rem.beat())
    try:
        gc.collect()
        import dock
    finally:
        alive.deinit()
    was = rem.go
    rem.begin()
    rem.go = was
    rem.face(remote.DRIVING)
    try:
        dock.park(f, rem, rem.dock)
        rem.beat(f, 0, True)              # exactly in the dock: the head's map hears that before "I'm there"
    finally:
        del dock
        sys.modules.pop("dock", None)
        gc.collect()


def _start_path(f, rem, pts, mode):
    rem.set(hl.ROUTE, remote.DRIVING, remote.W_NONE)
    if not mode & remote.GOES_ON:
        _say(SOUND["leave"])
    f.imu.t = time.ticks_ms()
    try:
        f.pause(300)                        # standing, but ROUTE: the head's map sees it, then why she stopped
        if rem.called_off and mode & remote.GOES_ON:
            raise fifi.SafetyStop("TOUCH: stopped by hand")
        rem.path(f, pts, mode)
        if rem.dock:
            _park(f, rem)
        _ended(rem, None)
    except Exception as e:
        f._halt()
        f.log("drawn route stopped: %r" % e)
        end = remote.why(e)
        if end not in (remote.W_LEFT, remote.W_RIGHT, remote.W_STUCK, remote.W_LTHING, remote.W_RTHING):
            if end == remote.W_LIFTED:
                rem.lost()
            _ended(rem, end)
            return
        rem.set(hl.ROUTE, remote.STARTLED, end)            # an edge, stuck, a thing at a corner: "fi?!", then back the way she came
        rem.beat(f, 0, True)
        _say(SOUND["blocked"])
        try:
            rem.begin()
            rem.back_off(f)
        except Exception as e2:
            f._halt()
            f.log("backing off stopped: %r" % e2)
            if rem.edge:
                end = remote.W_HELP
            if remote.why(e2) in (remote.W_TOUCH, remote.W_PHONE, remote.W_LIFTED):
                end = remote.why(e2)
        if rem.edge and end in (remote.W_LEFT, remote.W_RIGHT):
            end = remote.W_HELP                            # no way back she knows: somebody has to pull her back
        rem.set(hl.IDLE if end in (remote.W_TOUCH, remote.W_PHONE) else hl.STOPPED, remote.IDLE, end)


def _drop_frames(rem):
    """Wait until the sticks are let go (or the phone is gone)."""
    t = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t) < 500:
        fr = rem.frame()
        if fr and (fr[0] or fr[1]):
            t = time.ticks_ms()
        rem.beat()
        time.sleep_ms(10)
