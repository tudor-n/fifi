# fifi PERSONALITY TEST on battery (17 Dec): switch ON with USB out, in her corner guide, hands off ~4 s
# (LED on, then gyro calibration blinks), she says "fifi", then a short LED blink every 2 s = listening.
#   1 tap = an emote; the keyboard route is a button on her double-tap screen; phone = http://fifi.local.  See personality.py.
#   mpremote cp firmware/personality.py :personality.py
#   mpremote cp firmware/main_personality.py :main.py
# USB in = nothing (bench mode). Back to the plain route:  mpremote cp firmware/main_dock.py :main.py
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot personality vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    try:
        import personality
        personality.run(motors=True)
    except Exception as e:
        try:
            with open("boot_log.txt", "a") as fl:
                fl.write("personality error: %r\n" % e)
        except Exception:
            pass
        from machine import PWM
        for gp in (17, 18, 19, 27):
            PWM(Pin(gp)).duty_u16(0)
