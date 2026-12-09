# fifi FULL KEYBOARD ROUTE (out, turn 180, back) on battery, NO cable (the USB cable pulled her off course twice, 9 Dec).
#   mpremote fs cp firmware/test_9_keyboard_round.py :test_9_keyboard_round.py
#   mpremote fs cp firmware/main_keyboard_round.py :main.py
# Runs on every BATTERY-ONLY power-up (USB in = nothing). Place her in the start guide, switch ON,
# hands off: 0.3 s LED flash, 1.5 s wait, 2 s gyro calibration (LED blinks), then she drives.
# Afterwards plug in USB:  mpremote fs cat :fifi_log.txt   (trace: :trace_run.csv)
# Disarm:  mpremote exec "import os; os.rename('main.py','main_keyboard_round.py')"
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot keyboard_round vbus=%d\n" % vbus.value())
except Exception:
    pass

def keep_history(keep=5):
    """Every battery run overwrites fifi_log.txt / the trace: keep the last `keep` runs as run_<n>_* (traces are ~50 kB each - flash is small).
    (9 Dec: a rare failure - the return run climbed the keyboard once in 5 - left no log to read.)"""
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
    for name in os.listdir():                 # drop the oldest
        if name.startswith("run_"):
            try:
                if int(name[4:name.index("_", 4)]) <= n + 1 - keep:
                    os.remove(name)
            except (ValueError, OSError):
                pass


if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    try:
        keep_history()
    except Exception:
        pass
    time.sleep_ms(1500)                       # hands off
    import test_9_keyboard_round              # the run itself (logs + trace, safety stops, motors off at the end)
