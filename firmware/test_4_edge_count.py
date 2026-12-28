# fifi bring-up 4: encoders as EDGE COUNTERS, direction from the motor command.
# Why: each sensor reads "blocked" only ~20 % of a slot pitch (any light leak = "lit"), so A and B are
# never blocked together and classic quadrature can't decode. Counting every edge still gives 96/turn.
#   hand test (motors never run):   mpremote exec "MODE='hand'; SECS=40" run firmware/test_4_edge_count.py
#   motor test (WHEELS OFF THE TABLE, battery ON):  mpremote exec "MODE='motor'" run firmware/test_4_edge_count.py
# Counts per wheel:
#   raw : every A and B edge (4 per slot -> ~96 per wheel turn)
#   alt : an edge counts only if it is on the OTHER sensor than the last counted one (2 per slot ->
#         ~48 per turn). Immune to flicker on one sensor sitting at a slot edge.
#   blk : % of the time each sensor reads blocked (expected ~20 %).
from machine import Pin, PWM, ADC
import time

try:
    MODE
except NameError:
    MODE = "hand"
try:
    SECS
except NameError:
    SECS = 40

MAX_DUTY = 0.80
DUTY = 0.45
RUN_S = 1.5
COAST_S = 0.4         # edges after the stop still belong to the last direction
FREQ = 20000
MIN_VBAT = 6.6        # Pico reading (reads ~5 % low)

eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # ULT on GP21 since 7 Dec (GP11 shorted to GND)


class Wheel:
    def __init__(self, name, a, b):
        self.name = name
        self.a = Pin(a, Pin.IN, Pin.PULL_UP)
        self.b = Pin(b, Pin.IN, Pin.PULL_UP)
        self.raw = 0
        self.alt = 0
        self.last = None            # channel of the last alt-counted edge
        self.dir = 1                # +1 / -1 from the motor command (hand test: +1)
        self.a.irq(lambda p: self._edge(0), Pin.IRQ_RISING | Pin.IRQ_FALLING)
        self.b.irq(lambda p: self._edge(1), Pin.IRQ_RISING | Pin.IRQ_FALLING)
        self.n = self.blk_a = self.blk_b = 0

    def _edge(self, ch):
        self.raw += self.dir
        if ch != self.last:
            self.alt += self.dir
            self.last = ch

    def sample(self):
        self.n += 1
        self.blk_a += self.a.value()
        self.blk_b += self.b.value()

    def reset(self):
        self.raw = self.alt = 0
        self.n = self.blk_a = self.blk_b = 0

    def line(self):
        ba = "%3d%%" % (100 * self.blk_a // self.n) if self.n else "  --"
        bb = "%3d%%" % (100 * self.blk_b // self.n) if self.n else "  --"
        return "%s raw %+5d (%.2f turns)  alt %+4d  blk A %s B %s" % (
            self.name, self.raw, self.raw / 96, self.alt, ba, bb)


L = Wheel("LEFT ", 12, 13)
R = Wheel("RIGHT", 14, 15)


def vbat():
    adc = ADC(26)
    return sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47


if MODE == "hand":
    print("\n=== edge-count test, BY HAND (%d s): turn each wheel one full turn forward ===" % SECS)
    print("Direction can't be seen by hand: all counts are shown as +. Expect raw ~96, alt ~48 per turn.")
    t0 = time.ticks_ms()
    tp = t0
    while time.ticks_diff(time.ticks_ms(), t0) < SECS * 1000:
        L.sample()
        R.sample()
        if time.ticks_diff(time.ticks_ms(), tp) >= 1000:
            tp = time.ticks_ms()
            print(L.line(), " | ", R.line())
        time.sleep_ms(1)
    print("\nfinal:", L.line(), " | ", R.line())

elif MODE == "motor":
    pwm = {}
    for gp in (17, 18, 19, 27):
        p = PWM(Pin(gp))
        p.freq(FREQ)
        p.duty_u16(0)
        pwm[gp] = p

    def stop():
        for p in pwm.values():
            p.duty_u16(0)

    def brake(a, b):
        pwm[a].duty_u16(65535)      # both inputs high = DRV8833 brake
        pwm[b].duty_u16(65535)
        time.sleep_ms(150)
        stop()

    # (wheel, fwd pin, back pin) - direction map from 28 Nov
    STEPS = [(L, 17, 18, +1), (L, 17, 18, -1), (R, 27, 19, +1), (R, 27, 19, -1)]
    try:
        print("\n=== edge-count test, MOTORS (wheels off the table) ===")
        v = vbat()
        print("battery %.2f V (Pico reading)" % v)
        if v < MIN_VBAT:
            raise SystemExit("battery low / switch OFF - motors NOT run")
        eep.value(1)
        time.sleep_ms(5)
        for w, fwd, back, d in STEPS:
            w.reset()
            w.dir = d
            on, off = (fwd, back) if d > 0 else (back, fwd)
            pwm[off].duty_u16(0)
            pwm[on].duty_u16(int(min(DUTY, MAX_DUTY) * 65535))
            t0 = time.ticks_ms()
            while time.ticks_diff(time.ticks_ms(), t0) < RUN_S * 1000:
                if fault.value() == 0:
                    raise RuntimeError("DRIVER FAULT (ULT low)")
                w.sample()
                time.sleep_ms(1)
            run_raw = w.raw
            brake(on, off)
            t1 = time.ticks_ms()
            while time.ticks_diff(time.ticks_ms(), t1) < COAST_S * 1000:
                time.sleep_ms(1)
            rpm = abs(run_raw) / 96 / RUN_S * 60
            print("%s %s: %s   ~%.0f rpm while driven, coast/brake adds %+d" % (
                w.name, "FWD " if d > 0 else "BACK", w.line(), rpm, w.raw - run_raw))
            time.sleep_ms(300)
    finally:
        stop()
        eep.value(0)
        print("=== motors off, driver asleep ===")
