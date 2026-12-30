"""How good are the ways she finds? 240 random desks (half of them with things too low for the front sensor), against the
shortest way for somebody who knows the desk.   python3 tools/bench_routes.py      (~15 s; 28 Dec: 20 s a trip, way x 1.25)"""
import heapq, json, math, os, random, subprocess, sys
if len(sys.argv) < 3:
    P = [(low, subprocess.Popen([sys.executable, os.path.abspath(__file__), str(seed), low], stdout=subprocess.PIPE, text=True)) for low in ("0", "0.5") for seed in range(1, 1 + int(os.environ.get("SEEDS", 6)))]
    A = {"0": [], "0.5": []}
    for low, p in P: A[low] += json.loads(p.communicate()[0].strip().split("\n")[-1])
    for low, R in A.items():
        there = [r for r in R if r[0] == "there"]; n = lambda *w: sum(r[0] in w for r in R)
        print("%-17s %d trips: there %d, next to it %d, gave up / no way %d, hung %d, FELL %d | %.0f s a trip, way %.2f x the shortest, %.1f stops, bumped into something on %d, ends %.0f mm from B" % ("half low things:" if low != "0" else "normal things:", len(R),
              len(there), n("near"), n("gave up", "no way"), n("going", "stopped"), sum(r[5] for r in R), sum(r[1] for r in R) / len(R), sum(r[2] for r in there) / sum(r[3] for r in there), sum(r[4] for r in R) / len(R), sum(r[6] > 0 for r in R), sum(r[7] for r in there) / len(there)))
    sys.exit(any(r[5] for R in A.values() for r in R))
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "test_map.py")).read().split("S = 8.0\n")[0])
S = 8.0; D = (-300, -500, 1300, 500); random.seed(int(sys.argv[1])); low = float(sys.argv[2]); R = []
def best(bs, b):
    c = 20; ok = lambda x, y: D[0] + 95 < x < D[2] - 95 and D[1] + 95 < y < D[3] - 95 and all(math.hypot(x - max(q[0], min(x, q[2])), y - max(q[1], min(y, q[3]))) > 85 for q in bs)
    g = (round(b[0] / c), round(b[1] / c)); d = {(0, 0): 0}; h = [(0, (0, 0))]
    if not ok(g[0] * c, g[1] * c): return None
    while h:
        q, a = heapq.heappop(h)
        if a == g: return q * c
        if q > d[a]: continue
        for i in range(-2, 3):
            for j in range(-2, 3):
                n = (a[0] + i, a[1] + j)
                if (i or j) and ok(n[0] * c, n[1] * c) and q + math.hypot(i, j) < d.get(n, 1e9): d[n] = q + math.hypot(i, j); heapq.heappush(h, (d[n], n))
while len(R) < 20:
    bs = [(x, y, x + random.randint(40, 200), y + random.randint(40, 200)) for x, y in [(random.randint(200, 1000), random.randint(-450, 300)) for _ in range(random.randint(2, 5))]]
    b = random.randint(400, 1150), random.randint(-380, 380); lows = [q for q in bs if random.random() < low]; L = best(bs, b)
    if L is None: continue
    st = random.getstate(); h = Head(); fin = []
    def each():
        if W.done // 1000 % 20 == 0: h.step()
        if W.done // 1000 % 100 == 0 and W.us > (S + 1) * 1e6 and h.info()["nav"] != 1 and not fin: fin.append(W.us / 1e6 - S); W.script[:] = [(W.us / 1e6, W.script[-1][1])]
    k = {}
    if os.environ.get("DRIFT"):           # gyro up to 0.3 % wrong (spin test 7 Dec: 0.07), wheels slip up to 4 % (endurance run 7 Dec: 2.5)
        q = random.Random(len(R)); k = {"gyro": 1 + q.uniform(-.003, .003), "slip": 1 - q.uniform(0, .04)}
    go([(S, lambda: h.c.map_go(b[0], b[1], 1))], S + 260, desk=D, boxes=bs, low=lows, each=each, **k)
    T = [q for q in W.trail if q[0] > S]; i = h.info()
    R.append((NAV[i["nav"]], fin[0] if fin else 260, sum(math.hypot(p[1] - q[1], p[2] - q[2]) for p, q in zip(T, T[1:])), L, i["tries"], bool(W.fell), W.hits, math.hypot(W.x - b[0], W.y - b[1]))); random.setstate(st)
out(json.dumps(R))
