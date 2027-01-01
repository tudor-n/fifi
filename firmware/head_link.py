# fifi body <-> head link (22 Dec): the Pico is an I2C TARGET (addr 0x42) on the display's bus: SDA GP2 (pin 4),
# SCL GP3 (pin 5), GND pin 3. The hardware serves a small shared memory by itself, also while she's driving.
# The head (ESP32-S3, master) polls the status and writes commands. Same layout in head/main/link.h.
#   0 magic 0xF1   1 version, +128 = she has asked "fi?" and waits (remote.py)   2 heartbeat (+1 per update)   3 state   4 mood (255 = head decides)
#   5-6 battery mV (real, little endian)   7 flags (bit 0 ToF ok, bit 1 USB in)   8 ack = seq of the last command taken
#   16 command   17 argument   18 seq - the head writes 16+17 first, then a NEW seq
#   9-15, 19, 24-31, 40-253: driving from the phone, see remote.py
#   254 volume % (0-100), +128 = "say it"; 255 = byte 254 ^ 0x5A (head writes, remote.py reads)
import struct
import updater                   # boot.py already runs the link: same memory, so WiFi updates keep working

ADDR = 0x42
BOOT, IDLE, GESTURE, ROUTE, DOCKED, STOPPED, LOWBATT, UPDATE, DRIVE = range(9)
# TOUCH = a finger just landed (ignore the knock), TAP = one tap on the screen, GO 1 = keyboard route, PATH = drawn route,
# PAUSE = touched while moving: argument 0 = stop, 1 = carry on (pressed while byte 1 said she waits)
CMD_NONE, CMD_TAP, CMD_GO, CMD_STOP, CMD_VOLUME, CMD_TOUCH, CMD_PATH, CMD_PAUSE = range(8)


class HeadLink:
    def __init__(self):
        self.mem = updater.mem
        if updater.link is None:
            updater.boot()

    def status(self, state=None, mood=None, vbat=None, flags=None):
        """Update what the head sees. vbat = Pico reading in V (real = x 1.062, by meter 1 Jan)."""
        m = self.mem
        if state is not None:
            m[3] = state
        if mood is not None:
            m[4] = mood
        if vbat is not None:
            struct.pack_into("<H", m, 5, int(vbat * 1062))
        if flags is not None:
            m[7] = flags
        m[2] = (m[2] + 1) & 255

    def command(self):
        """A new command from the head -> (command, argument), else None. Every command is taken exactly once."""
        m = self.mem
        if m[18] == m[8]:
            return None
        c = (m[16], m[17])
        m[8] = m[18]
        return c
