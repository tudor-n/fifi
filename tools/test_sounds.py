#!/usr/bin/env python3
"""Her sounds with a chopped-up memory (PC). After a drive her biggest free piece is only ~4-5 kB (29 Dec): sounds.py
must play every clip to its end without ever asking for a big block. MicroPython's driver: write() returns while up to
ibuf bytes still wait in its buffer, and deinit() drops them."""
import array as real_array, builtins, os, sys, types
FW = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "firmware")
PIECE = 3000                    # biggest block she gets once she has driven

big = [10 ** 9]
def need(n):
    if n > big[0]: raise MemoryError("memory allocation failed, allocating %d bytes" % n)

class I2S:
    TX, MONO, last = 1, 0, None
    def __init__(s, *a, ibuf, **k):
        need(ibuf); s.ibuf, s.got, s.played = ibuf, b"", None; I2S.last = s
    def write(s, b): s.got += builtins.bytes(b)
    def deinit(s): s.played = s.got[:max(0, len(s.got) - (s.ibuf - 1))]

m = types.ModuleType("machine"); m.I2S, m.Pin = I2S, lambda *a, **k: None
sys.modules["machine"] = m
os.chdir(FW); sys.path.insert(0, FW)
import sounds
def lim_bytes(*a):
    if a and isinstance(a[0], int): need(a[0])
    return builtins.bytes(*a)
def lim_array(t, x=()):
    r = real_array.array(t, x); need(len(r) * r.itemsize); return r
sounds.bytes, sounds.array = lim_bytes, lim_array          # start-up is over: from here on memory is chopped up

bad = 0
def check(what, ok, more=""):
    global bad
    bad += not ok; print("ok  " if ok else "FAIL", what, "" if ok else more)

names = sorted(f[:-4] for f in os.listdir("voice") if f.endswith(".pcm"))
for state, piece in (("just switched on", 10 ** 9), ("a short drive", 9000), ("after a drive", PIECE)):
    for n in names:
        for vol in (1.0, 0.5):
            big[0], I2S.last, err = piece, None, ""
            try: sounds.say(n, vol)
            except MemoryError as e: err = str(e)
            clip = open("voice/%s.pcm" % n, "rb").read()
            if vol < 1: clip = real_array.array("h", [(q * 128) >> 8 for q in real_array.array("h", clip)]).tobytes()
            p = I2S.last.played if I2S.last else b""
            check("%-16s %-11s vol %.1f" % (state, n, vol), not err and p.startswith(clip) and len(p) >= len(clip) + 1600 and not any(p[len(clip):]),
                  "played %d of %d ms %s" % (min(len(p), len(clip)) // 32, len(clip) // 32, err))
big[0] = 10 ** 9
for p, k in ((100, 256), (50, 64), (10, 3), (1, 1)):
    sounds.set_level(p); I2S.last = None; sounds.say("fifi")
    want = real_array.array("h", [(q * k) >> 8 for q in real_array.array("h", open("voice/fifi.pcm", "rb").read())]).tobytes()
    check("level %d" % p, I2S.last.played.startswith(want))
sounds.set_level(0); I2S.last = None; sounds.say("fifi"); check("level 0: silent, amp not opened", I2S.last is None)
sounds.set_level(50)
for n in names:
    for vol, k in ((1.0, 64), (0.5, 32)):
        big[0], I2S.last, err = PIECE, None, ""
        try: sounds.say(n, vol)
        except MemoryError as e: err = str(e)
        want = real_array.array("h", [(q * k) >> 8 for q in real_array.array("h", open("voice/%s.pcm" % n, "rb").read())]).tobytes()
        check("after a drive, level 50 %-11s vol %.1f" % (n, vol), not err and I2S.last.played.startswith(want), err)
sounds.set_level(100); big[0] = 10 ** 9
sounds.play("hello"); b = sounds.render(sounds.SOUNDS["hello"]).tobytes()
check("play() to its end", I2S.last.played.startswith(b))
print("all ok" if not bad else "%d FAILED" % bad); sys.exit(bad > 0)
