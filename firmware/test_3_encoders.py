# fifi bring-up 3: optical encoders (4 x TCST2103, 24-slot discs, quadrature).
# Run over USB (bench mode: main.py does not drive). Battery can stay OFF: the sensors run on the
# Pico's 3.3 V. Motors are never touched (driver kept asleep). Turn each wheel SLOWLY BY HAND.
# Ctrl+C / Thonny Stop ends it.
#
# Per wheel it prints:  A B   count   err   phase
#   A, B   : 1 = disc blocks the sensor, 0 = light through a slot
#   count  : quadrature count. One full wheel turn should give about +/-96 (24 slots x 4).
#   err    : "jumps" where A and B changed at the same moment (bad: B sits on top of A's edges)
#   phase  : where B's edges fall between A's edges, averaged. 50 % = perfect quarter-step.
#            Near 0 % or 100 % = B too close to A -> slide sensor B a little in its pocket.
from machine import Pin
import time

Pin(20, Pin.OUT, value=0)                      # DRV8833 asleep (EEP on GP20 since 7 Dec)
for gp in (17, 18, 19, 27):
    Pin(gp, Pin.OUT, value=0)

# valid quadrature steps: (old_state << 2 | new_state) -> +1 / -1 ; both bits changed -> error
STEP = {0b0001: +1, 0b0111: +1, 0b1110: +1, 0b1000: +1,
        0b0010: -1, 0b1011: -1, 0b1101: -1, 0b0100: -1}


class Wheel:
    def __init__(self, name, a, b):
        self.name = name
        self.a = Pin(a, Pin.IN, Pin.PULL_UP)
        self.b = Pin(b, Pin.IN, Pin.PULL_UP)
        self.state = (self.a.value() << 1) | self.b.value()
        self.count = 0
        self.err = 0
        self.t_a = None                         # time of the last A edge
        self.gap_a = None                       # last A-to-A interval
        self.phase_sum = 0.0
        self.phase_n = 0
        self.a.irq(self._isr, Pin.IRQ_RISING | Pin.IRQ_FALLING)
        self.b.irq(self._isr, Pin.IRQ_RISING | Pin.IRQ_FALLING)

    def _isr(self, pin):
        new = (self.a.value() << 1) | self.b.value()
        if new == self.state:
            return
        now = time.ticks_us()
        key = (self.state << 2) | new
        if key in STEP:
            self.count += STEP[key]
        else:
            self.err += 1
        a_changed = (new >> 1) != (self.state >> 1)
        if a_changed:
            if self.t_a is not None:
                self.gap_a = time.ticks_diff(now, self.t_a)
            self.t_a = now
        elif self.t_a is not None and self.gap_a:
            frac = time.ticks_diff(now, self.t_a) / self.gap_a   # where B's edge falls in the A interval
            if 0 < frac < 1.5:
                self.phase_sum += min(frac, 1.0)
                self.phase_n += 1
        self.state = new

    def line(self):
        ph = "  --" if self.phase_n < 8 else "%3d%%" % int(100 * self.phase_sum / self.phase_n)
        return "%s: A%d B%d  count %+5d  err %3d  phase %s" % (
            self.name, self.state >> 1, self.state & 1, self.count, self.err, ph)

    def reset(self):
        self.count = 0
        self.err = 0
        self.phase_sum = 0.0
        self.phase_n = 0


L = Wheel("LEFT ", 12, 13)    # wire 13 = L-A (pin 16), wire 14 = L-B (pin 17)
R = Wheel("RIGHT", 14, 15)    # wire 15 = R-A (pin 19), wire 16 = R-B (pin 20)

print("\n=== fifi encoder test: turn each wheel slowly by hand ===")
print("Still wheel: A/B should NOT flicker. Mark the tyre, turn exactly one revolution: count ~ +/-96.")
print("Forward roll should count UP on both wheels (if not, it's swapped in software later - just tell Claude).")
try:
    while True:
        print(L.line(), "   |   ", R.line())
        time.sleep(0.3)
except KeyboardInterrupt:
    pass
finally:
    print("\nfinal:", L.line(), "|", R.line())
