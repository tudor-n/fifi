# fifi KEYBOARD RUN BACK (right end -> left) on battery, NO cable (the USB cable pulled her off course twice, 9 Dec).
#   mpremote fs cp firmware/test_8_keyboard_back.py :test_8_keyboard_back.py
#   mpremote fs cp firmware/main_keyboard_back.py :main.py
# Runs on every BATTERY-ONLY power-up (USB in = nothing). Place her in the start guide, switch ON,
# hands off: 0.3 s LED flash, 1.5 s wait, 2 s gyro calibration (LED blinks), then she drives.
# Afterwards plug in USB:  mpremote fs cat :fifi_log.txt   (trace: :trace_back.csv)
# Disarm:  mpremote exec "import os; os.rename('main.py','main_keyboard_back.py')"
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot keyboard_back vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    time.sleep_ms(1500)                       # hands off
    import test_8_keyboard_back               # the run itself (logs + trace, safety stops, motors off at the end)
