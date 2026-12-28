#!/usr/bin/env python3
"""Set up a NEW, bare Pico (no wires on it, only USB): test it, load fifi's files, check them.
  tools/new_pico.py            test + load + check
  tools/new_pico.py --wired    load + check only: signal wires already on, but NO red (39) and NO orange (36)
  tools/new_pico.py --list     only show what would be loaded
main.py is left out on purpose: she must not be able to drive before the wires are checked. It goes on later over WiFi (tools/fifi.py body)."""
import hashlib, os, re, subprocess, sys
FW = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "firmware")
WANT = "1.29.0"

def files():
    out = [("boot.py", "boot.py"), ("updater.py", "updater.py")]
    for l in open(os.path.join(FW, "deploy.txt")):
        l = l.split("#")[0].strip()
        if l:
            d, s = [x.strip() for x in l.split("=")]
            if d != "main.py": out.append((d, s))
    return out + [("voice/" + n, "voice/" + n) for n in sorted(os.listdir(os.path.join(FW, "voice"))) if n.endswith(".pcm")]

def mp(*a, timeout=60):
    r = subprocess.run(["mpremote", "connect", PORT, *a], capture_output=True, text=True, timeout=timeout)
    if r.returncode: sys.exit("FAILED: mpremote %s\n%s%s" % (" ".join(a)[:80], r.stdout, r.stderr))
    return r.stdout.strip()

# every free pin must follow its own weak pull-up and pull-down, and not drag its neighbour along
PINS = """
import sys, os, machine, time
from machine import Pin, ADC
print("VER", sys.implementation.version[:3], os.uname().machine)
G = list(range(0, 23)) + [26, 27, 28]
bad = []
for g in G: Pin(g, Pin.IN, Pin.PULL_DOWN)
time.sleep_ms(20)
for g in G:
    if Pin(g, Pin.IN, Pin.PULL_DOWN).value(): bad.append("GP%d stuck high" % g)
    p = Pin(g, Pin.IN, Pin.PULL_UP); time.sleep_ms(2)
    if not p.value(): bad.append("GP%d stuck low" % g)
    for h in G:
        if h != g and Pin(h).value(): bad.append("GP%d and GP%d joined" % (g, h))
    Pin(g, Pin.IN, Pin.PULL_DOWN); time.sleep_ms(2)
print("PINS", "ok" if not bad else "; ".join(bad))
v = ADC(4); t = 27 - (sum(v.read_u16() for _ in range(50)) / 50 * 3.3 / 65535 - 0.706) / 0.001721
print("TEMP %.0f" % t)
print("FREE", os.statvfs("/")[0] * os.statvfs("/")[3] // 1024)
print("FILES", os.listdir("/"))
"""
SUMS = """
import hashlib, binascii
for n in %r:
    h = hashlib.sha256()
    with open(n, "rb") as f:
        while True:
            b = f.read(1024)
            if not b: break
            h.update(b)
    print("SUM", n, binascii.hexlify(h.digest()).decode())
"""

F = files()
if "--list" in sys.argv:
    for d, s in F: print("%-22s %6d bytes" % (d, os.path.getsize(os.path.join(FW, s))))
    print("NOT loaded: main.py"); sys.exit()
r = subprocess.run(["mpremote", "connect", "list"], capture_output=True, text=True).stdout
P = [l.split()[0] for l in r.splitlines() if re.search(r"\b2e8a:", l)]       # 2e8a = Raspberry Pi; the display is another maker
if len(P) != 1: sys.exit("FAILED: %s. Only the new Pico may be plugged in, with MicroPython on it.\n%s" % ("no Pico found" if not P else "more than one Pico", r))
PORT = P[0]
if "main.py" in mp("exec", "import os; print(os.listdir('/'))"): sys.exit("STOP: this Pico already has a main.py. Is it really the new one?")
W = "--wired" in sys.argv                     # with wires on, the pin test would complain about the wires
o = mp("exec", PINS if not W else "import sys, os; print('VER', sys.implementation.version[:3], os.uname().machine)"); print(o)
if "VER (1, 29, 0)" not in o: sys.exit("STOP: MicroPython is not v" + WANT)
if "RP2040" not in o: sys.exit("STOP: this is not a plain Pico (RP2040): her programs use RP2040 addresses")
if not W and "PINS ok" not in o: sys.exit("STOP: a pin does not behave. Nothing on the pins? Then this Pico may be faulty. Nothing was loaded.")
mp("exec", "import os\nif 'voice' not in os.listdir('/'): os.mkdir('voice')")
for d, s in F: mp("resume", "fs", "cp", os.path.join(FW, s), ":" + d); print("loaded", d)
got = dict(re.findall(r"SUM (\S+) (\w+)", mp("exec", SUMS % [d for d, _ in F])))
bad = [d for d, s in F if got.get(d) != hashlib.sha256(open(os.path.join(FW, s), "rb").read()).hexdigest()]
if bad: sys.exit("FAILED, these differ on the Pico: " + ", ".join(bad))
# mpremote soft-resets first, so boot.py has just run
o = mp("exec", "import updater; print('LINK', updater.link is not None, updater.mem[0] == 0xF1)")
print(o)
if "LINK True True" not in o: sys.exit("FAILED: boot.py did not start the display link")
print("OK: %d files on the new Pico, all checked. No main.py, so she cannot drive yet. Unplug the USB." % len(F))
