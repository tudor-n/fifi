#!/usr/bin/env python3
"""Asks for the WiFi name + password and writes head/main/secrets.h (git ignores it). Run it in a normal terminal."""
import getpass, os, re, secrets
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "head", "main", "secrets.h")
key = secrets.token_hex(32)
if os.path.exists(p):
    old = re.search(r'FIFI_KEY "([0-9a-f]{64})"', open(p).read())    # she already knows this one
    key = old.group(1) if old else key
c = lambda s: '"' + "".join("\\%03o" % b if b < 32 or b > 126 or b in b'"\\?' else chr(b) for b in s.encode()) + '"'
nets = []
print("2.4 GHz WiFi for fifi. Add a phone hotspot as a second one if you like. Empty name = done.")
while True:
    n = input("WiFi name: ").strip()
    if not n: break
    w = getpass.getpass("Password (not shown): ")
    if len(n.encode()) > 32 or not 8 <= len(w.encode()) <= 63:
        print("  name up to 32, password 8-63 characters - try again"); continue
    nets.append("{%s, %s}" % (c(n), c(w)))
if nets:
    with open(os.open(p, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:
        f.write("#pragma once\n#define WIFI_NETWORKS { %s }\n#define FIFI_KEY \"%s\"\n" % (", ".join(nets), key))
    os.chmod(p, 0o600)
    print("saved %d network(s)" % len(nets))
else:
    print("nothing changed")
