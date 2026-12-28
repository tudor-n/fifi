# fifi bring-up 5: encoder POSITION moves - proves the counts match the real wheel.
# WHEELS OFF THE TABLE, battery switch ON (USB may stay in).
#   mpremote run firmware/test_5_encoder_moves.py              (both wheels)
#   mpremote exec "ONLY='L'" run firmware/test_5_encoder_moves.py
# Put a pen mark on each tyre at the top. Per wheel: 4 x quarter turn forward (pause between),
# then 1 full turn back. Watch the mark: each step ~90 deg, and it ends back at the top.
# Counting: every A and B edge (96 per turn), direction from the motor command, plus a 1 ms
# per-channel debounce and max 2 edges in a row per channel against slot-edge flicker. Per move it prints A and B edges separately:
# they must be about EQUAL - a dead/blocked sensor shows as 0 on one channel (and the wheel
# then turns ~2x too far).
from machine import Pin, PWM, ADC
import time

try:
    ONLY
except NameError:
    ONLY = "LR"

MAX_DUTY = 0.80
CRUISE = 0.35          # start duty; raised in 0.05 steps if the wheel doesn't move
START_MAX = 0.55
SLOW_ZONE = 8          # counts before the target: slow down
SLOW_DROP = 0.07
CPR = 96               # counts per wheel turn (24 slots x 4 edges)
QUARTER = CPR // 4
DEBOUNCE_US = 1000
FREQ = 20000
MIN_VBAT = 6.6         # Pico reading
STEP_TIMEOUT_MS = 4000

eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # ULT on GP21 since 7 Dec (GP11 shorted to GND)
pwm = {}
for gp in (17, 18, 19, 27):
    p = PWM(Pin(gp))
    p.freq(FREQ)
    p.duty_u16(0)
    pwm[gp] = p


class Enc:
    def __init__(self, name, a, b):
        self.name = name
        self.pos = 0
        self.dir = 1
        self.glitch = 0
        self.n = [0, 0]
        self.pins = (Pin(a, Pin.IN, Pin.PULL_UP), Pin(b, Pin.IN, Pin.PULL_UP))
        self.lv = [p.value() for p in self.pins]
        self.lt = [0, 0]
        self.last_ch = -1
        self.run = 0
        self.pins[0].irq(lambda p: self._e(0), Pin.IRQ_RISING | Pin.IRQ_FALLING)
        self.pins[1].irq(lambda p: self._e(1), Pin.IRQ_RISING | Pin.IRQ_FALLING)

    def _e(self, ch):
        v = self.pins[ch].value()
        if v == self.lv[ch]:
            return
        now = time.ticks_us()
        d = time.ticks_diff(now, self.lt[ch])
        # only 0 <= d < 1 ms is a bounce; d < 0 = last edge too long ago (ticks_us wraps every
        # ~18 min, ticks_diff only spans +/-9 min) - that was a bug: it rejected every edge
        if 0 <= d < DEBOUNCE_US:
            self.glitch += 1
            return
        self.lv[ch] = v
        self.lt[ch] = now
        # Real order per slot: A up, A down, B up, B down (or interleaved) -> never more than
        # 2 edges in a row on one channel. A sensor flickering at a slot edge (wheel stopped,
        # vibration) gives A,A,A,A...: accept only 2, so a stop can't drift by more than 2.
        if ch == self.last_ch:
            if self.run >= 2:
                self.glitch += 1
                return
            self.run += 1
        else:
            self.last_ch = ch
            self.run = 1
        self.n[ch] += 1
        self.pos += self.dir


L = Enc("LEFT ", 12, 13)
R = Enc("RIGHT", 14, 15)
WHEELS = {"L": (L, 17, 18), "R": (R, 27, 19)}     # (encoder, fwd pin, back pin) - map from 28 Nov


def stop():
    for p in pwm.values():
        p.duty_u16(0)


def brake(a, b):
    pwm[a].duty_u16(65535)                    # both inputs high = DRV8833 brake
    pwm[b].duty_u16(65535)
    time.sleep_ms(200)
    stop()


def vbat():
    adc = ADC(26)
    return sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47


def move(key, counts):
    enc, f, b = WHEELS[key]
    d = 1 if counts > 0 else -1
    on, off = (f, b) if d > 0 else (b, f)
    enc.dir = d
    start = enc.pos
    n0 = list(enc.n)
    g0 = enc.glitch
    target = start + counts
    duty = CRUISE
    t0 = tlast = time.ticks_ms()
    plast = enc.pos
    pwm[off].duty_u16(0)
    while (target - enc.pos) * d > 0:
        if fault.value() == 0:
            raise RuntimeError("DRIVER FAULT (ULT low)")
        rem = (target - enc.pos) * d
        dd = duty - SLOW_DROP if rem <= SLOW_ZONE else duty
        pwm[on].duty_u16(int(min(dd, MAX_DUTY) * 65535))
        now = time.ticks_ms()
        if enc.pos != plast:
            plast = enc.pos
            tlast = now
        elif time.ticks_diff(now, tlast) > 400:
            if duty < START_MAX:
                duty += 0.05                  # stalled: push a little harder
                tlast = now
            else:
                raise RuntimeError("%s: no counts at %d %% - wheel stuck or BOTH sensors dead"
                                   % (enc.name.strip(), duty * 100))
        if time.ticks_diff(now, t0) > STEP_TIMEOUT_MS:
            raise RuntimeError("%s: step timeout - counts far too slow (a sensor dead?)" % enc.name.strip())
        time.sleep_ms(1)
    brake(on, off)
    time.sleep_ms(300)                        # coast/brake edges still count in direction d
    moved = enc.pos - start
    na, nb = enc.n[0] - n0[0], enc.n[1] - n0[1]
    flag = "" if abs(na - nb) <= 2 else "   <-- A/B UNEQUAL"
    print("%s %+4d target -> moved %+4d (%+4.0f deg; overshoot %+d)  edges A %2d B %2d  glitches %d  max duty %d%%%s"
          % (enc.name, counts, moved, moved * 360 / CPR, moved - counts, na, nb,
             enc.glitch - g0, dd * 100, flag))
    return moved


try:
    print("\n=== fifi encoder position moves (wheels OFF the table) ===")
    v = vbat()
    print("battery %.2f V (Pico reading)" % v)
    if v < MIN_VBAT:
        raise SystemExit("battery low / switch OFF - motors NOT run")
    eep.value(1)
    time.sleep_ms(5)
    for key in ONLY:
        enc = WHEELS[key][0]
        print("\n--- %s: 4 x quarter turn forward, then 1 turn back ---" % enc.name.strip())
        p0 = enc.pos
        for i in range(4):
            move(key, QUARTER)
            time.sleep_ms(1000)
        fwd = enc.pos - p0
        print("%s after 4 quarters: %+d counts = %.2f turns (mark should be back at the TOP)"
              % (enc.name, fwd, fwd / CPR))
        time.sleep_ms(1500)
        move(key, -CPR)
        print("%s net from start: %+d counts (%+.0f deg)" % (enc.name, enc.pos - p0,
                                                             (enc.pos - p0) * 360 / CPR))
        time.sleep_ms(800)
finally:
    stop()
    eep.value(0)
    print("\n=== motors off, driver asleep ===")
