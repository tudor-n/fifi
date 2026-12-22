"""PC test of firmware/updater.py's file handling, with a power cut simulated at EVERY file operation of an update."""
import hashlib, os, shutil, sys, tempfile, types
m = types.ModuleType("machine")
m.I2CTarget = m.Pin = m.ADC = object; m.mem16 = m.mem32 = {}
sys.modules["machine"] = m
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "firmware"))
import updater as u

class Cut(BaseException): pass
real = {k: getattr(os, k) for k in ("rename", "remove", "mkdir")}
left = [10**9]
def wrap(k):
    def f(*a):
        if left[0] <= 0: raise Cut()
        left[0] -= 1
        return real[k](*a)
    return f
for k in real: setattr(os, k, wrap(k))

root = tempfile.mkdtemp()
fix = lambda p: root + p if p.startswith("/") and not p.startswith(root) else p
class Os:                                  # updater sees `root` as "/"
    def __getattr__(self, k):
        g = getattr(os, k)
        return lambda *a: g(*[fix(x) if isinstance(x, str) else x for x in a])
u.os = Os()
u.open = lambda p, *a: open(fix(p), *a)

OLD = {"a.py": b"old a", "voice/x.pcm": b"old x" * 999, "gone.py": b"bye"}
NEW = {"a.py": b"new a!", "voice/x.pcm": b"new x" * 700, "sub/new.py": b"hello"}
def reset():
    shutil.rmtree(root); os.makedirs(root + "/voice")
    for p, d in OLD.items(): open(root + "/" + p, "wb").write(d)
def state():
    return {os.path.relpath(os.path.join(d, f), root): open(os.path.join(d, f), "rb").read()
            for d, _, fs in os.walk(root) for f in fs if "/_" not in d}
def stage(s):
    s.handle(b"X")
    for p, d in NEW.items():
        s.handle(b"O" + p.encode())
        for i in range(0, len(d), 120): s.handle(b"W" + i.to_bytes(4, "little") + d[i:i + 120])
        s.handle(b"C" + hashlib.sha256(d).digest())
    s.handle(b"Dgone.py")
def powerup():
    if u._exists("/_up/journal"): u._apply()

seen = set()
for op, before, after in ((b"K", OLD, NEW), (b"B", NEW, OLD)):
    n = 0
    while True:
        left[0] = 10**9; reset(); s = u.Server(); stage(s)
        if op == b"B": s.handle(b"K"); s = u.Server()
        left[0] = n
        try: s.handle(op); done = True
        except Cut: done = False
        for again in (1, 2, 10**9):         # power fails again during recovery, twice
            left[0] = again
            try: powerup()
            except Cut: pass
        st = state()
        assert st in (before, after), (op, n, st)
        if done: assert st == after; break
        seen.add((op, st == after)); n += 1
    print(op.decode(), "cut at each of", n, "steps: always the complete old or new set")
assert len(seen) == 4
for bad in (b"Oboot.py", b"O/updater.py", b"O../x", b"O_up/1", b"Dboot.py"):
    try: u.Server().handle(bad); sys.exit("accepted %r" % bad)
    except ValueError: pass
left[0] = 10**9; s = u.Server(); s.handle(b"X"); s.handle(b"Oa.py"); s.handle(b"W\0\0\0\0junk")
try: s.handle(b"C" + b"\0" * 32); sys.exit("bad checksum accepted")
except ValueError: print("bad checksum and protected files refused")
shutil.rmtree(root)
