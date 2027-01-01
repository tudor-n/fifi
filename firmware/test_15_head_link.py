"""Test 15 - the head link, NO motors. Needs head_link.py on the Pico, wires 32-34 on pins 4 / 5 / 3, display powered.
Sends a changing status (the head's log / face shows it) and prints the commands the head sends (tap the screen)."""
import time
from machine import ADC, Pin
import head_link as hl
SECONDS = 25
link = hl.HeadLink()
adc = ADC(26)
t0 = time.ticks_ms()
n = 0
while time.ticks_diff(time.ticks_ms(), t0) < SECONDS * 1000:
    v = sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47
    link.status(state=hl.IDLE, vbat=v, flags=2 if Pin(24, Pin.IN).value() else 0)
    c = link.command()
    if c:
        n += 1
        print("%5.1f s  command %d, argument %d" % (time.ticks_diff(time.ticks_ms(), t0) / 1000, c[0], c[1]))
    time.sleep_ms(50)
print("done: %d commands, battery %.2f V" % (n, v * 1.062))
