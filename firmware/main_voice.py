# fifi VOICE DEMO on battery (17 Dec): switch ON with USB out -> she says her 6 voice clips, no motors.
#   mpremote cp firmware/main_voice.py :main.py
# USB in = nothing (bench mode). Back to the route:  mpremote cp firmware/main_dock.py :main.py
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot voice vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not playing")
else:
    import sounds
    time.sleep_ms(700)
    for name in ("fifi", "fii", "fifi_q", "fifi_yay", "fififi", "fii_sleepy"):
        led.value(1)
        try:
            sounds.say(name)
        except Exception as e:
            try:
                with open("boot_log.txt", "a") as fl:
                    fl.write("voice error %s: %r\n" % (name, e))
            except Exception:
                pass
        led.value(0)
        time.sleep_ms(1200)
