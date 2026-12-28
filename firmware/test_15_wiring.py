# fifi wiring check (28 Dec), runs as main.py. Motors: all four inputs held LOW, never PWM.
from machine import Pin
M = [Pin(g, Pin.OUT, value=0) for g in (17, 18, 19, 27)]
import time, sys
from machine import ADC, SoftI2C
LOG = "diag.txt"
open(LOG, "w").close()
def say(*a):
    with open(LOG, "a") as f: f.write(" ".join(str(x) for x in a) + "\n")
def hx(l): return " ".join("0x%02x" % x for x in l) or "nothing"
led = Pin(25, Pin.OUT, value=1)
def vb():
    a = ADC(26); return sum(a.read_u16() for _ in range(64)) / 64 * 3.3 / 65535 * 147 / 47 * 1.048
S = []
try:
    say("battery %.2f V" % vb())
    x = {n: Pin(g, Pin.OUT, value=0) for n, g in (("front", 22), ("left", 16), ("right", 20))}
    time.sleep_ms(50)
    def bus(name, sda, scl, want):
        b = SoftI2C(sda=Pin(sda), scl=Pin(scl), freq=100000); r = b.scan()
        say(name, "bus:", hx(r))
        if want and want not in r:
            r2 = SoftI2C(sda=Pin(scl), scl=Pin(sda), freq=100000).scan(); say("  with SDA/SCL swapped:", hx(r2))
        return SoftI2C(sda=Pin(sda), scl=Pin(scl), freq=400000)
    im = bus("IMU", 28, 21, 0x68)
    try:
        say("IMU id 0x%02x" % im.readfrom_mem(0x68, 0x75, 1)[0])
        im.writeto_mem(0x68, 0x6B, b"\0"); time.sleep_ms(100)
        import struct
        v = struct.unpack(">hhhhhhh", im.readfrom_mem(0x68, 0x3B, 14))
        say("accel g %.2f %.2f %.2f  gyro dps %.1f %.1f %.1f" % tuple([q / 16384 for q in v[:3]] + [q / 131 for q in v[4:]]))
    except Exception as e: say("IMU error", repr(e))
    tb = bus("distance (all off, want nothing)", 0, 1, 0)
    from vl53l0x import VL53L0X
    for n, ad in (("front", 0x30), ("left", 0x31), ("right", 0x32)):
        try:
            x[n].value(1); time.sleep_ms(20); r = tb.scan()
            if 0x29 not in r: say("distance", n, "NOT answering, bus:", hx(r)); continue
            s = VL53L0X(tb); s.set_address(ad); s.init(); S.append((n, s))
            say("distance", n, "ok", [s.range_mm() for _ in range(5)])
        except Exception as e: say("distance", n, "error", repr(e))
    W = [("L-A 16", 12), ("L-B 17", 13), ("R-A 19", 14), ("R-B 20", 15)]
    P = [Pin(g, Pin.IN, Pin.PULL_UP) for _, g in W]
    say("wheel sensors now", [p.value() for p in P]); say("PART 1 DONE")
    try:
        import sounds; sounds.say("fifi"); say("sound: played, no error")
    except Exception as e: say("sound error", repr(e))
    # part 2: 240 s, hands turn the wheels / cover the sensors
    lo = {n: 9999 for n, _ in S}; hi = {n: 0 for n, _ in S}
    import _thread
    c = [0] * 4; stop = [False]
    old = [p.value() for p in P]; tl = [0] * 4; ev = []
    def tick():
        t = time.ticks_ms()
        for i in range(4):
            q = P[i].value()
            if q != old[i] and time.ticks_diff(t, tl[i]) > 1: old[i] = q; tl[i] = t; c[i] += 1
    hist = []
    t0 = time.ticks_ms(); k = 0; last = [0] * 4; ts = t0; near = {n: [] for n, _ in S}
    for n, s in S: s.set_timing_budget_us(20000); s.start_continuous()
    while time.ticks_diff(time.ticks_ms(), t0) < 240000:
        tick()
        if S and time.ticks_diff(time.ticks_ms(), ts) > 60:
            ts = time.ticks_ms(); n, s = S[k % len(S)]; k += 1
            try: m = s.poll_mm()
            except OSError: m = None
            if m is not None: lo[n] = min(lo[n], m); hi[n] = max(hi[n], m); near[n].append(m)
        el = time.ticks_diff(time.ticks_ms(), t0) // 5000
        if el > len(hist):
            hist.append(1)
            say("t%03d edges" % (el * 5), [c[i] - last[i] for i in range(4)], " ".join("%s %d-%d" % (n, min(v), max(v)) for n, v in near.items() if v))
            last = c[:]; near = {n: [] for n, _ in S}; led.toggle()
    say("total edges", c, "min", lo, "max", hi); say("battery %.2f V" % vb())
    say("PART 2 DONE")
except Exception as e:
    say("STOPPED", repr(e))
for m in M: m.value(0)
led.value(0)
