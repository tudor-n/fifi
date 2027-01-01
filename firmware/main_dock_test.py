# fifi DOCK TEST (31 Dec): out of the dock and back in, dock.py. On her with:  tools/fifi.py body --main main_dock_test.py
# She stands in the dock. Tap her face: "fifi", hands off, 4 s later she goes. A touch or the phone's Stop stops her.
# Normal program back:  tools/fifi.py body   (log: tools/fifi.py get dock_log.txt)
from machine import Pin
import gc
import time


def run(forever=True):
    import fifi
    import remote
    import dock
    import sounds
    import head_link as hl

    def say(name):
        try:
            sounds.say(name, 1.0)
        except Exception as e:
            f.log("SOUND ERROR %s: %r" % (name, e))

    f = fifi.Fifi()
    f.LOG = "dock_log.txt"
    fifi.HEAD_K = 1.5                            # as on the keyboard route
    rem = remote.Remote(say)
    rem.set(hl.IDLE, remote.AUTO, remote.W_NONE)
    rem.wait_volume()
    say("fifi")
    n = 0
    while True:
        ev = rem.poll(f)
        if not ev or ev[0] != "tap":
            time.sleep_ms(20)
            continue
        n += 1
        gc.collect()
        f.log("==== run %d" % n)
        rem.set(hl.ROUTE, remote.DRIVING, remote.W_NONE)
        say("fifi")
        end = None
        try:
            rem.begin()
            t = time.ticks_ms()
            while time.ticks_diff(time.ticks_ms(), t) < 1500:       # hands off
                rem.beat(f)
                c = rem.link.command()
                if c and c[0] in (hl.CMD_PAUSE, hl.CMD_STOP, hl.CMD_TOUCH):
                    raise fifi.SafetyStop("TOUCH: before she left")
                time.sleep_ms(20)
            f.start(cal_s=2.0, tof=True)
            rem.of = None                        # the gyro's heading starts at 0 again: not a turn of hers
            rem.odo(f)
            rem.home(f, 0, 0, 0)
            rem.begin()
            fifi.hook = rem
            dock.test(f, rem)
        except Exception as e:
            f.stop()
            end = remote.why(e)
            f.log("STOPPED: %r at x %.0f y %.0f heading %.0f" % (e, rem.x, rem.y, rem.h))
        fifi.hook = None
        f.off()
        f.flush_log()
        if end is None:
            rem.set(hl.DOCKED, remote.ARRIVED, remote.W_DONE)
            say("fifi_fi")
        elif end in (remote.W_TOUCH, remote.W_PHONE):
            rem.set(hl.IDLE, remote.IDLE, end)
            say("fi_q")
        else:
            rem.set(hl.STOPPED, remote.STARTLED, end)
            say("fi_stut")
        if not forever:
            return


if __name__ == "__main__" and not Pin(24, Pin.IN).value():          # USB in = nothing
    try:
        run()
    except Exception as e:
        from machine import PWM
        for gp in (17, 18, 19, 27):
            PWM(Pin(gp)).duty_u16(0)
        with open("boot_log.txt", "a") as fl:
            fl.write("dock test error: %r\n" % e)
