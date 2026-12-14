# fifi test 15 (14 Dec): the ToF GUARDS by hand - NO motors. USB in is fine.
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote run firmware/test_15_guards.py
# First 1 s: she stands flat on the desk, away from edges (baselines). Then for SECONDS:
#   slide her sideways to a bare desk edge, right side first, slowly, keeping her square -> the LED lights
#   and an EDGE event is logged when the guard would have stopped her; look where the wheel is.
#   Same with the left side. Then hold a hand/box in front of her nose (< 6 cm) -> OBSTACLE.
import time
import fifi

SECONDS = 45

tof = fifi.Tofs()
led = fifi.Pin(25, fifi.Pin.OUT, value=0)
tof.calibrate(1000)
print("baselines: left %d  right %d  front %d mm -> edge at +%d, obstacle < %d"
      % (tof.base["left"], tof.base["right"], tof.base["front"], fifi.EDGE_RISE["left"], fifi.FRONT_STOP))
events = []
peak = {"left": 0, "right": 0}
t0 = time.ticks_ms()
led_off = 0
while time.ticks_diff(time.ticks_ms(), t0) < SECONDS * 1000:
    t = time.ticks_diff(time.ticks_ms(), t0) / 1000
    try:
        tof.check(forward=True)
    except fifi.SafetyStop as e:
        if not events or t - events[-1][0] > 1.0 or str(e).split(":")[0] != events[-1][1].split(":")[0]:
            events.append((t, str(e)))
            print("%5.1f s  %s" % (t, e))
        led.value(1)
        led_off = time.ticks_add(time.ticks_ms(), 600)
    for n in ("left", "right"):
        if tof.mm[n] is not None:
            peak[n] = max(peak[n], tof.mm[n])
    if led.value() and time.ticks_diff(time.ticks_ms(), led_off) > 0:
        led.value(0)
    time.sleep_ms(5)
led.value(0)
tof.off()
print("%d events, peaks left %d right %d mm, I2C errors %d" % (len(events), peak["left"], peak["right"], tof.errors))
