#!/usr/bin/env python3
"""fifi over WiFi. Python only, nothing to install.
  status                 is she there, versions, battery, link quality
  head [--no-build]      build + send the display firmware, check it runs, keep it (otherwise she goes back by herself)
  head-rollback          previous display firmware
  body [file ...]        send changed files (firmware/deploy.txt) to the Pico; she then WAITS with her motors off
  body --main FILE       the same with another main program (firmware/FILE) for a test; plain body puts the normal one back
  start                  leave the updater and run main.py (she may move, depending on main.py!)
  body-rollback          previous Pico files (then: start)
  ls | get FILE | log    files on the Pico / copy one here / the display's log
  face NAME              idle happy driving turn-left turn-right edge lift arrived love startled low boop-left
                         boop-right asleep | tour | trip | bubble | menu status settings delivery debug | close | themes | theme NAME
Options: --host IP, --force (ignore a low battery), --dry (body: only show what would change)"""
import argparse, ast, hashlib, hmac, http.client, json, os, re, socket, struct, subprocess, sys, time
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
FW, HEAD = os.path.join(ROOT, "firmware"), os.path.join(ROOT, "head")
CACHE = os.path.join(HEAD, "build", "fifi_ip")
STATES = "boot idle gesture route docked stopped low-battery updater driving".split()
MIN_MV = 7000


class Fail(Exception): pass


class Fifi:
    def __init__(self, host=None):
        self.key = re.search(r'FIFI_KEY "(.*)"', open(os.path.join(HEAD, "main", "secrets.h")).read()).group(1).encode()
        self.host, self.c = host, None

    def hosts(self):
        if self.host: return [self.host]
        out = []
        if os.path.exists(CACHE): out.append(open(CACHE).read().strip())
        try: out.append(socket.getaddrinfo("fifi.local", 80, socket.AF_INET)[0][4][0])
        except OSError: pass
        return list(dict.fromkeys(out))

    def raw(self, method, uri, body=b"", head={}, timeout=15):
        if self.c is None:
            err = "fifi not found on the WiFi"
            for h in self.hosts():
                try:
                    c = http.client.HTTPConnection(h, 80, timeout=4); c.connect()
                    self.c, self.ip = c, h
                    break
                except OSError as e: err = "%s: %s" % (h, e)
            if self.c is None: raise ConnectionError(err)
        try:
            self.c.sock.settimeout(timeout)
            self.c.request(method, uri, body, head)
            r = self.c.getresponse(); d = r.read()
            if r.getheader("Connection") == "close" or r.will_close: self.drop()
            return r.status, d, r.getheader("X-Link")
        except (OSError, http.client.HTTPException) as e:
            self.drop(); raise ConnectionError(repr(e))

    def drop(self):
        if self.c: self.c.close()
        self.c = None

    def signed(self, method, uri, body=b"", timeout=30):
        """One signed request. Raises ConnectionError (may be repeated) or Fail (she said no)."""
        st, nonce, _ = self.raw("GET", "/nonce")
        sha = hashlib.sha256(body).hexdigest()
        auth = hmac.new(self.key, b"\n".join((nonce, uri.encode(), sha.encode())), hashlib.sha256).hexdigest()
        st, d, link = self.raw(method, uri, body, {"X-Sha": sha, "X-Auth": auth}, timeout)
        if st != 200: raise Fail("%s: %s" % (uri, d.decode(errors="replace")))
        if link: raise Relink(d)
        return d

    def tries(self, *a, n=6, **k):
        for i in range(n):
            try: return self.signed(*a, **k)
            except ConnectionError as e:
                if i == n - 1: raise Fail("connection: %s" % e)
                time.sleep(min(1 + i, 4))

    def status(self, n=1):
        for i in range(n):
            try:
                s = json.loads(self.raw("GET", "/status", timeout=5)[1])
                # not on her own network: that address would only be in the way at home
                if not s["ip"].startswith("-") and s.get("net") != "hotspot" and os.path.isdir(os.path.dirname(CACHE)): open(CACHE, "w").write(s["ip"])
                return s
            except (ConnectionError, ValueError) as e:
                if i == n - 1: raise Fail("she doesn't answer (%s)" % e)
                time.sleep(1)

    # ---- Pico ----
    def rpc(self, reqs):
        """Send requests to the Pico's updater, in order. Returns their answers."""
        out, i, lost = [], 0, 0
        while i < len(reqs):
            body, j = b"", i
            while j < len(reqs) and j - i < 60 and len(body) + 1 + len(reqs[j]) <= 8000:
                body += bytes([len(reqs[j])]) + reqs[j]; j += 1
            try: d = self.signed("POST", "/body", body, timeout=90); gone = False
            except Relink as e: d, gone = e.args[0], True
            got, p = [], 0
            while p < len(d): got.append(d[p + 1:p + 1 + d[p]]); p += 1 + d[p]
            for g in got:
                if g[:1] != b"\0": raise Fail("Pico: " + g[1:].decode(errors="replace"))
                out.append(g[1:])
            i += len(got)
            if gone: raise ConnectionError("link to the Pico lost")
        return out

    def enter(self):
        self.tries("POST", "/body/enter", timeout=40)


class Relink(Exception): pass


def show(s):
    b = s["body"]
    print("display  firmware %s, slot %s%s, up %d s, WiFi %d dBm, %s" % (s["app"], s["slot"],
          " ON TRIAL" if s["trial"] else "", s["up_s"], s["rssi"], s["ip"]))
    print("Pico     %s, battery %.2f V, link reads %d ok / %d failed, %d resent" % (
          STATES[b["state"]] if b["online"] else "her program doesn't report (normal for now)" if b["answers"] else "NOT ANSWERING",
          b["mv"] / 1000, b["reads_ok"], b["reads_bad"], b["resent"]))


def bin_id(p):
    d = open(p, "rb").read(256)
    if struct.unpack("<I", d[32:36])[0] != 0xABCD5432: raise Fail("not a firmware file: " + p)
    return d[176:184].hex()


def head(f, a):
    p = os.path.join(HEAD, "build", "fifi_head.bin")
    if not a.no_build:
        print("building ...")
        r = subprocess.run([os.path.join(HEAD, "build.sh")], capture_output=True, text=True)
        if r.returncode: raise Fail("build failed:\n" + "\n".join(r.stdout.splitlines()[-25:]))
    want, data, s = bin_id(p), open(p, "rb").read(), f.status(5)
    if s["app"] == want and not s["trial"]: print("she already runs this one (%s)" % want); return
    mv = s["body"]["mv"]
    if 5500 < mv < MIN_MV and not a.force: raise Fail("battery %.2f V - charge first (or --force)" % (mv / 1000))
    if s["app"] != want:
        print("sending %s, %d KB ..." % (want, len(data) // 1024)); t = time.time()
        for i in range(4):
            try: f.signed("POST", "/ota", data, timeout=60); break
            except ConnectionError as e:
                time.sleep(3); f.drop()
                if f.status(30)["app"] == want: break       # it did arrive, only the answer got lost
                if i == 3: raise Fail("sending failed 4 times: %s" % e)
                print("  connection dropped, again")
        print("  sent in %.1f s, she restarts" % (time.time() - t))
        f.drop(); time.sleep(3)
    s = f.status(60)
    if s["app"] != want: raise Fail("she's back on the old firmware (%s): the new one didn't start" % s["app"])
    for _ in range(5):                                      # really well, not just once
        time.sleep(1); s = f.status(5)
    f.tries("POST", "/ota/confirm")
    s = f.status(5)
    if s["app"] != want or s["trial"]: raise Fail("could not confirm - she'll go back by herself")
    print("OK, new firmware runs and is kept"); show(s)


def body(f, a):
    files = {}
    for l in open(os.path.join(FW, "deploy.txt")):
        l = l.split("#")[0].strip()
        if l:
            dst, src = (x.strip() for x in l.split("="))
            files[dst] = open(os.path.join(FW, a.main if dst == "main.py" and a.main else src), "rb").read()
    if a.args:
        bad = [x for x in a.args if x not in files]
        if bad: raise Fail("not in firmware/deploy.txt: " + ", ".join(bad))
        files = {k: v for k, v in files.items() if k in a.args}
    for n, d in files.items():
        if n.endswith(".py"):
            try: ast.parse(d, n)
            except SyntaxError as e: raise Fail("syntax error, nothing sent: %s" % e)
    f.enter()
    mv = f.status(5)["body"]["mv"]
    if 5500 < mv < MIN_MV and not a.force: raise Fail("battery %.2f V - charge first (or --force)" % (mv / 1000))
    for i in range(5):                          # after a dropped connection: the whole set again, nothing is swapped yet
        try:
            f.enter()
            names = sorted(files)
            on = dict(zip(names, f.rpc([b"H" + n.encode() for n in names])))
            todo = [n for n in names if on[n] != hashlib.sha256(files[n]).digest()]
            if not todo: print("Pico is up to date" if i == 0 else "OK, swapped in"); break
            size = sum(len(files[n]) for n in todo)
            for n in todo: print("  %-22s %6d bytes%s" % (n, len(files[n]), "" if on[n] else "  (new)"))
            if a.dry: break
            free = struct.unpack("<BHB", f.rpc([b"P"])[0])[1]
            if size // 1024 + 40 > free: raise Fail("only %d KB free on the Pico" % free)
            t = time.time(); q = [b"X"]
            for n in todo:
                q.append(b"O" + n.encode())
                q += [b"W" + struct.pack("<I", k) + files[n][k:k + 120] for k in range(0, len(files[n]), 120)]
                q.append(b"C" + hashlib.sha256(files[n]).digest())
            f.rpc(q); f.rpc([b"K"])
            on = f.rpc([b"H" + n.encode() for n in todo])
            if on != [hashlib.sha256(files[n]).digest() for n in todo]: raise Fail("files differ after the swap")
            print("OK, %d file(s), %.0f KB in %.0f s, checked on the Pico" % (len(todo), size / 1024, time.time() - t)); break
        except ConnectionError as e:
            if i == 4: raise Fail("gave up after 5 tries (her old files are still in place): %s" % e)
            print("  %s - again" % e); time.sleep(2)
    print("She waits in the updater, motors off.  tools/fifi.py start  runs main.py")


def retry(fn):
    for i in range(5):
        try: return fn()
        except ConnectionError as e:
            if i == 4: raise Fail(str(e))
            time.sleep(1 + i)


def start(f):
    f.enter() if not f.status(5)["body"]["online"] else None
    try: retry(lambda: f.rpc([b"S"]))
    except Fail:
        if STATES[f.status(5)["body"]["state"]] == "updater": raise
    print("started main.py")


def ls(f):
    f.enter(); i = 0; done = False
    while not done:
        for d in retry(lambda: f.rpc([b"L" + struct.pack("<H", k) for k in range(i, i + 20)])):
            if not d: done = True; break
            print("%7d  %s" % (struct.unpack("<I", d[:4])[0], d[4:].decode()))
        i += 20


def get(f, path):
    f.enter(); out = b""
    sha = retry(lambda: f.rpc([b"H" + path.encode()]))[0]
    if not sha: raise Fail("no such file: " + path)
    while True:
        r = retry(lambda: f.rpc([b"R" + struct.pack("<I", len(out) + 78 * k) + path.encode() for k in range(40)]))
        out += b"".join(r)
        if len(r[-1]) < 78: break
    if hashlib.sha256(out).digest() != sha: raise Fail("damaged on the way, try again")
    open(os.path.basename(path), "wb").write(out); print("%s, %d bytes" % (os.path.basename(path), len(out)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("cmd"); p.add_argument("args", nargs="*")
    p.add_argument("--host"); p.add_argument("--no-build", action="store_true")
    p.add_argument("--main")
    p.add_argument("--force", action="store_true"); p.add_argument("--dry", action="store_true")
    a = p.parse_args(); f = Fifi(a.host)
    if a.cmd == "status": show(f.status(3))
    elif a.cmd == "head": head(f, a)
    elif a.cmd == "head-rollback": f.tries("POST", "/ota/rollback", n=1); f.drop(); time.sleep(4); show(f.status(60))
    elif a.cmd == "body": body(f, a)
    elif a.cmd == "body-rollback":
        f.enter(); f.rpc([b"B"]); print("previous files are back. She waits;  start  runs main.py")
    elif a.cmd == "start": start(f)
    elif a.cmd == "ls": ls(f)
    elif a.cmd == "get" and a.args: get(f, a.args[0])
    elif a.cmd == "face" and a.args: f.tries("POST", "/face", " ".join(a.args).encode()); print("ok")
    elif a.cmd == "log": sys.stdout.write(f.tries("GET", "/log").decode(errors="replace"))
    else: p.print_help(); return 2


if __name__ == "__main__":
    try: sys.exit(main())
    except (Fail, ConnectionError) as e: sys.exit("FAILED: %s" % e)
