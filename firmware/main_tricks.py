# fifi TRICKS on battery (11 Dec, v2): ONE tap on her top = cute wiggle, TWO taps = 85 cm circle (curves LEFT,
# needs ~1 m x 1 m: FLOOR ONLY). Log: mpremote fs cat :tricks_log.txt
#   mpremote fs cp firmware/test_11_tricks.py :test_11_tricks.py
#   mpremote fs cp firmware/main_tricks.py :main.py
# Runs on every BATTERY-ONLY power-up (USB in = nothing). Switch ON, hands off ~4 s (gyro calibration),
# then she blinks every 1.5 s = listening.
# Back to the route: mpremote fs cp firmware/main_dock.py :main.py
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot tricks vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    time.sleep_ms(1500)                       # hands off
    import test_11_tricks
