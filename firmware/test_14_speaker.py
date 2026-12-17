# fifi test 14 (14 Dec): speaker amp check - a short, QUIET 440 Hz beep. No motors. USB in is fine.
#   mpremote run firmware/test_14_speaker.py
# MAX98357A on I2S: BCLK GP17 (pin 22), LRC GP18 (pin 24), DIN GP19 (pin 25), GND pin 23,
# VIN spliced into wire 1 (buck 5 V). Wiring: cad/renders/amp_wiring.png.
# RP2040 I2S runs on PIO: ws must be sck + 1 (GP18 = GP17 + 1).
# Silent: BCLK / LRC swapped (wires 27 / 28), the speaker plug, or no 5 V on VIN (switch on?).
import math
import struct
from machine import I2S, Pin

RATE = 16000
FREQ = 440
VOLUME = 0.08        # of full scale: quiet
SECONDS = 0.6

n = RATE // 10                           # 0.1 s = 44 whole periods of 440 Hz: loops without a click
                                         # (was RATE // FREQ * 8 = 7.92 periods -> ~55 Hz buzz, 17 Dec)
buf = bytearray(2 * n)
for i in range(n):
    struct.pack_into("<h", buf, 2 * i, int(32767 * VOLUME * math.sin(2 * math.pi * FREQ * i / RATE)))

audio = I2S(0, sck=Pin(17), ws=Pin(18), sd=Pin(19), mode=I2S.TX, bits=16, format=I2S.MONO,
            rate=RATE, ibuf=4000)
try:
    for _ in range(int(SECONDS * RATE / n) + 1):
        audio.write(buf)
    audio.write(bytearray(2000))         # silence so it ends cleanly
finally:
    audio.deinit()
print("beep done (%d Hz, volume %d %%)" % (FREQ, VOLUME * 100))
