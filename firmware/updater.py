# fifi body updater (22 Dec). The display (WiFi) passes messages from the PC (tools/fifi.py) on over the head link.
# - boot() runs from boot.py: finishes an update that lost power half-way, starts the link (I2C target 0x42, GP2/3).
# - While her program runs, a "reset into the updater" write is taken by a hard interrupt, so it also works when main.py
#   hangs or crashed. Refused while a motor is powered.
# - In updater mode main.py does NOT run: motors stay unpowered until "start" or a power cycle.
# - Files land in /_up, are checked (sha256), then swapped in together with a journal: a power cut leaves either the old
#   or the new set, never a mix. The previous versions stay in /_bak ("rollback").
# Shared memory: 0-31 status (head_link.py) | 20-23 reset request | 32 seq 33 len 34-37 crc 40-167 request |
#                168 seq 169 len 170-173 crc 176-255 answer
import os
import struct
import time
import binascii
import hashlib
import machine
from machine import I2CTarget, Pin, ADC, mem16, mem32

VERSION = 1
ST_UPDATE = 7
PROTECTED = ("boot.py", "updater.py")
UP, BAK = "/_up", "/_bak"
_SCRATCH = 0x4005800C            # watchdog scratch 0: survives machine.reset(), cleared by a power cycle
_FLAG = 0x0F1F1
_D6, _D7 = 0x4005000E, 0x40050020   # PWM compare registers = duty of the motor pins GP17, GP18, GP19, GP27 (28 Dec; were GP6-9).
_D8, _D9 = 0x40050022, 0x40050072   # Ready-made: adding to numbers this big needs memory = dies in a hard interrupt.

mem = bytearray(256)
link = None


def _motors():
    return mem16[_D6] or mem16[_D7] or mem16[_D8] or mem16[_D9]


def _irq(t):                     # hard interrupt: no allocation in here
    if mem[20] == 0x55 and mem[21] == 0x50 and mem[22] == 0x44 and mem[23] == 0x54:   # "UPDT"
        mem[20] = 0
        if not _motors():
            mem32[_SCRATCH] = _FLAG
            machine.reset()


def boot():
    global link
    if _exists(UP + "/journal"):
        _apply()
    mem[0], mem[1], mem[4] = 0xF1, 1, 255
    link = I2CTarget(1, addr=0x42, mem=mem, scl=Pin(3), sda=Pin(2))
    link.irq(_irq, I2CTarget.IRQ_END_WRITE, hard=True)
    if mem32[_SCRATCH] == _FLAG:
        mem32[_SCRATCH] = 0
        serve()


# ---- files ----
def _exists(p):
    try:
        os.stat(p)
        return True
    except OSError:
        return False


def _wipe(d):
    if _exists(d):
        for n in os.listdir(d):
            os.remove(d + "/" + n)
    else:
        os.mkdir(d)


def _sha(p):
    h = hashlib.sha256()
    b = bytearray(1024)
    mv = memoryview(b)
    with open(p, "rb") as f:
        while True:
            n = f.readinto(b)
            if not n:
                return h.digest()
            h.update(mv[:n])


def _clean(p):
    p = p.strip("/")
    if not p or ".." in p or p in PROTECTED or p.startswith("_"):
        raise ValueError("path not allowed: " + p)
    return p


def _parents(p):
    parts = p.split("/")[:-1]
    d = ""
    for x in parts:
        d += "/" + x
        if not _exists(d):
            os.mkdir(d)


def _apply():
    """Swap the staged files in. Every step can be repeated, so it survives a power cut anywhere."""
    with open(UP + "/journal") as f:
        lines = f.read().split("\n")
    for i, l in enumerate(lines):
        if not l:
            continue
        new, bak, dst = "%s/%d" % (UP, i), "%s/%d" % (BAK, i), "/" + l[1:]
        if l[0] == "-":
            if _exists(dst) and not _exists(bak):
                os.rename(dst, bak)
        elif _exists(new):
            if _exists(dst) and not _exists(bak):
                os.rename(dst, bak)
            _parents(l[1:])
            os.rename(new, dst)
    os.rename(UP + "/journal", BAK + "/journal")


class Server:
    def __init__(self):
        self.staged = []         # "+path" = new content in /_up/<index>, "-path" = delete
        self.f = None
        self.pos = 0
        self.names = []

    def commit(self):
        if self.f or not self.staged:
            raise ValueError("nothing complete to commit")
        if _exists(BAK + "/journal"):
            os.remove(BAK + "/journal")
        _wipe(BAK)
        with open(UP + "/j", "w") as f:
            f.write("\n".join(self.staged))
        os.rename(UP + "/j", UP + "/journal")      # from here on the update is decided
        _apply()
        self.staged = []

    def rollback(self):
        with open(BAK + "/journal") as f:
            lines = f.read().split("\n")
        self.abort()
        b = bytearray(1024)
        mv = memoryview(b)
        for i, l in enumerate(lines):
            bak = "%s/%d" % (BAK, i)
            if _exists(bak):
                with open(bak, "rb") as s, open("%s/%d" % (UP, i), "wb") as d:
                    while True:
                        n = s.readinto(b)
                        if not n:
                            break
                        d.write(mv[:n])
                self.staged.append("+" + l[1:])
            else:
                self.staged.append("-" + l[1:])
        self.commit()

    def abort(self):
        if self.f:
            self.f.close()
            self.f = None
        self.staged = []
        _wipe(UP)

    def walk(self, d=""):
        for e in os.ilistdir(d or "/"):
            p = d + "/" + e[0]
            if e[1] & 0x4000:
                self.walk(p)
            else:
                self.names.append((p[1:], e[3]))

    def handle(self, q):
        op, a = chr(q[0]), q[1:]
        if op == "P":
            s = os.statvfs("/")
            return struct.pack("<BHB", VERSION, s[0] * s[3] // 1024, _exists(BAK + "/journal"))
        if op == "L":                               # list entry <index>: size, path
            i = struct.unpack("<H", a)[0]
            if i == 0:
                self.names = []
                self.walk()
            if i >= len(self.names):
                return b""
            return struct.pack("<I", self.names[i][1]) + self.names[i][0].encode()[:70]
        if op == "H":                               # sha256 of a file, empty = not there
            p = "/" + a.decode().strip("/")
            return _sha(p) if _exists(p) else b""
        if op == "R":                               # read <offset> <path>
            with open("/" + a[4:].decode().strip("/"), "rb") as f:
                f.seek(struct.unpack("<I", a[:4])[0])
                return f.read(78)
        if op == "X":
            self.abort()
            return b""
        if op == "O":
            p = _clean(a.decode())
            if self.f:
                raise ValueError("a file is still open")
            if not _exists(UP):
                os.mkdir(UP)
            self.f = open("%s/%d" % (UP, len(self.staged)), "wb")
            self.pos = 0
            self.staged.append("+" + p)
            return b""
        if op == "W":
            if self.f is None:
                raise ValueError("no file open")
            if struct.unpack("<I", a[:4])[0] != self.pos:
                raise ValueError("offset, expected %d" % self.pos)
            self.f.write(a[4:])
            self.pos += len(a) - 4
            return b""
        if op == "C":
            if self.f is None:
                raise ValueError("no file open")
            self.f.close()
            self.f = None
            if _sha("%s/%d" % (UP, len(self.staged) - 1)) != a:
                raise ValueError("checksum wrong")
            return b""
        if op == "D":
            p = _clean(a.decode())
            if self.f:
                raise ValueError("a file is still open")
            if not _exists(UP):
                os.mkdir(UP)
            self.staged.append("-" + p)
            return b""
        if op == "K":
            self.commit()
            return b""
        if op == "B":
            self.rollback()
            return b""
        raise ValueError("unknown request")


def _crc(seq, data):
    return binascii.crc32(data, binascii.crc32(bytes((seq, len(data)))))


def serve():
    led = Pin(25, Pin.OUT, value=1)
    adc = ADC(26)
    srv = Server()
    last = 0
    mem[3] = ST_UPDATE
    t = time.ticks_ms()
    while True:
        if time.ticks_diff(time.ticks_ms(), t) > 250:
            t = time.ticks_ms()
            led.toggle()
            v = sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47
            struct.pack_into("<H", mem, 5, int(v * 1048))
            mem[2] = (mem[2] + 1) & 255
        seq, n = mem[32], mem[33]
        if seq == last or n < 1 or n > 128:
            time.sleep_us(300)
            continue
        q = bytes(mem[40:40 + n])
        if _crc(seq, q) != struct.unpack_from("<I", mem, 34)[0]:
            time.sleep_ms(1)                        # half-written or damaged: the display repeats it
            continue
        last = seq
        start = q == b"S"
        try:
            r = b"\0" + (b"" if start else srv.handle(q))
        except Exception as e:
            r = b"\1" + repr(e).encode()[:78]
        mem[176:176 + len(r)] = r
        mem[169] = len(r)
        struct.pack_into("<I", mem, 170, _crc(seq, r))
        mem[168] = seq
        if start:
            time.sleep_ms(300)
            machine.reset()                         # scratch flag is clear: a normal start
