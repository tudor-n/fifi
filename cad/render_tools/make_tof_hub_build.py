"""fifi - how to build the ToF hub (5 x 5 perfboard, 4 rails). Same style as the other wiring diagrams."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams["font.family"] = "DejaVu Sans"
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle

W, H = 1900, 1560
BG, FG, SUB, DIM, RED, OK = "#16181c", "#f0f0f0", "#c8c8c8", "#8a8d93", "#f26464", "#7ff0dc"
BOARD, PAD, GOLD, PLAST, SILVER = "#c9a86a", "#c87533", "#e0b030", "#1a1a1a", "#d8d8dc"
RAILS = [("3V3", "#f07818", 17), ("GND", "#111111", 18), ("SCL", "#e8c020", 20), ("SDA", "#a070e0", 19)]
COLS = ["trunk", "T1\nleft", "T2\nright", "T3\nfront", "T4\nrear\n(spare)"]

fig = plt.figure(figsize=(W / 100, H / 100), dpi=100)
ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, W); ax.set_ylim(H, 0); ax.axis("off")
fig.patch.set_facecolor(BG)


def T(x, y, s, size=14, color=FG, weight="normal", ha="left", va="baseline", **kw):
    ax.text(x, y, s, fontsize=size, color=color, fontweight=weight, ha=ha, va=va, **kw)


def num(x, y, n, col, r=14):
    ax.add_patch(Circle((x, y), r, facecolor=col, edgecolor="#fff", lw=1.6, zorder=8))
    ax.text(x, y + 1, str(n), fontsize=11, color="#111" if col == "#e8c020" else "#fff", fontweight="bold",
            ha="center", va="center", zorder=9)


P = 62  # hole pitch on the drawing


def board(x0, y0):
    ax.add_patch(FancyBboxPatch((x0, y0), 5 * P, 5 * P, boxstyle="round,pad=0,rounding_size=6",
                                facecolor=BOARD, edgecolor="#8a7040", lw=2))
    return lambda c, r: (x0 + P / 2 + c * P, y0 + P / 2 + r * P)


T(40, 58, "fifi - building the ToF hub: 5 x 5 holes of perfboard, 4 rails", 30, weight="bold")
T(40, 92, "A rail = one row of holes joined together on the back. Every sensor needs the same 4 wires, so they all share the 4 rails.", 15, SUB)

# ------------------------------------------------ 1. TOP (pin side)
T(40, 160, "1  TOP (pin side)", 20, weight="bold")
x0, y0 = 250, 300
h = board(x0, y0)
for r, (nm, col, n) in enumerate(RAILS):
    cx, cy = h(0, r)
    ax.plot([cx, cx - 150], [cy, cy], color=col if col != "#111111" else "#555", lw=6, zorder=3)
    ax.add_patch(Circle((cx, cy), 9, facecolor="#333", edgecolor="#666", zorder=4))
    num(cx - 165, cy, n, col)
    T(cx - 195, cy + 6, nm, 15, FG, "bold", ha="right")
    lx, _ = h(1, r)
    ax.add_patch(Rectangle((lx - P / 2 + 4, cy - 14), 4 * P - 8, 28, facecolor=PLAST, edgecolor="#444", zorder=4))
    for c in range(1, 5):
        px_, py_ = h(c, r)
        ax.add_patch(Rectangle((px_ - 6, py_ - 6), 12, 12, facecolor=GOLD, edgecolor="#a08020", zorder=5))
for c in range(5):
    px_, py_ = h(c, 4)
    ax.add_patch(Circle((px_, py_), 8, facecolor="#7a6040", edgecolor="#5a4830", zorder=3))
for c, lab in enumerate(COLS):
    px_, _ = h(c, 0)
    T(px_, y0 - 12, lab, 12.5, OK if c else SUB, "bold" if c else "normal", ha="center", va="bottom")
T(x0 + 5 * P / 2, y0 + 5 * P + 30, "row 5: empty (margin)", 12, DIM, ha="center")
T(40, 720, "4 strips of 4 male header pins (snap them off a long strip),", 13.5, SUB)
T(40, 742, "plastic on top, pins up. Trunk wires 17-20 go in column 1", 13.5, SUB)
T(40, 764, "from the top. Rows in the SAME order as the sensor's own pins:", 13.5, SUB)
T(40, 786, "VIN, GND, SCL, SDA -> the leads plug on without crossing.", 13.5, OK, "bold")

# ------------------------------------------------ 2. BACK (solder side)
T(700, 160, "2  BACK (solder side) - flipped over like a page", 20, weight="bold")
x0, y0 = 760, 300
h = board(x0, y0)
for r in range(5):
    for c in range(5):
        px_, py_ = h(c, r)
        ax.add_patch(Circle((px_, py_), 17, facecolor=PAD, edgecolor="#9a5a20", zorder=3))
for r, (nm, col, n) in enumerate(RAILS):
    # mirrored: the trunk column is now on the RIGHT
    for c in range(5):
        px_, py_ = h(4 - c, r)
        ax.add_patch(Circle((px_, py_), 13, facecolor="#e6e6ea", edgecolor="#999", zorder=4))
    xa, ya = h(0, r); xb, _ = h(4, r)
    ax.plot([xa - 14, xb + 14], [ya, ya], color=SILVER, lw=7, solid_capstyle="round", zorder=6)
    ax.plot([xa - 14, xb + 14], [ya - 2, ya - 2], color="#ffffff", lw=1.5, alpha=0.7, zorder=7)
    T(xb + 60, ya + 6, f"{nm}  (trunk {n})", 14, FG, "bold")
for r in range(3):
    _, ya = h(0, r); xm, _ = h(2, r)
    T(x0 - 60, ya + P / 2 + 6, "NO", 13, RED, "bold", ha="center")
T(x0 - 60, y0 + 5 * P + 30, "", 10)
px_, _ = h(4, 0); T(px_, y0 - 12, "trunk", 12.5, SUB, ha="center", va="bottom")
T(x0, y0 + 5 * P + 30, "silver bar = the rail wire (a cut resistor leg), soldered to all 5 joints", 13, SUB)
T(x0, y0 + 5 * P + 52, "NO = rows must never touch: keep each bar on its own row", 13, RED, "bold")
T(x0, y0 + 5 * P + 74, "Flipped over, the trunk column is on the RIGHT now. Rows stay in order.", 13, SUB)

# ------------------------------------------------ 3. SIDE (one row)
T(40, 880, "3  SIDE VIEW of one row", 20, weight="bold")
sx, sy = 120, 1050
ax.add_patch(Rectangle((sx, sy), 5 * P, 16, facecolor=BOARD, edgecolor="#8a7040", lw=1.5))
ax.add_patch(Rectangle((sx + P + 4, sy - 26), 4 * P - 8, 26, facecolor=PLAST, edgecolor="#444"))
for c in range(5):
    cx = sx + P / 2 + c * P
    if c:
        ax.add_patch(Rectangle((cx - 4, sy - 90), 8, 120, facecolor=GOLD, edgecolor="#a08020", zorder=3))
    ax.add_patch(FancyBboxPatch((cx - 16, sy + 16), 32, 14, boxstyle="round,pad=0,rounding_size=7",
                                facecolor="#e6e6ea", edgecolor="#999", zorder=4))
cx0 = sx + P / 2
ax.plot([cx0, cx0, cx0 - 40, cx0 - 120], [sy + 22, sy - 40, sy - 90, sy - 90], color="#f07818", lw=6, zorder=2)
num(cx0 - 135, sy - 90, 17, "#f07818")
ax.plot([sx + P / 2 - 18, sx + P / 2 + 4 * P + 18], [sy + 34, sy + 34], color=SILVER, lw=7, solid_capstyle="round", zorder=5)
T(sx + 5 * P + 30, sy - 60, "header pins: the sensor leads plug on here", 13, SUB)
T(sx + 5 * P + 30, sy + 8, "board", 13, SUB)
T(sx + 5 * P + 30, sy + 40, "solder joints + the rail wire lying across them", 13, SUB)
T(sx - 10, sy - 110, "trunk wire, in through hole 1 from the top", 13, SUB)

# ------------------------------------------------ 4. A SENSOR ON THE HUB
T(1000, 880, "4  PLUGGING A SENSOR ON (each sensor = one column)", 20, weight="bold")
x0, y0 = 1480, 960
h = board(x0, y0)
for r, (nm, col, n) in enumerate(RAILS):
    _, cy = h(0, r)
    T(x0 + 5 * P + 14, cy + 6, nm, 13, FG, "bold")
    for c in range(1, 5):
        px_, py_ = h(c, r)
        ax.add_patch(Rectangle((px_ - 6, py_ - 6), 12, 12, facecolor=GOLD, edgecolor="#a08020", zorder=5))
    px_, py_ = h(0, r)
    ax.add_patch(Circle((px_, py_), 9, facecolor="#333", edgecolor="#666", zorder=4))
# the sensor
bx, by = 1000, 1000
ax.add_patch(FancyBboxPatch((bx, by), 150, 250, boxstyle="round,pad=0,rounding_size=8", facecolor="#6a3aa0", edgecolor="#b090e0", lw=2))
ax.add_patch(Rectangle((bx + 20, by + 105), 40, 30, facecolor="#111", edgecolor="#333"))
T(bx + 40, by + 175, "ToF\nT3\nfront", 12, "#e8dcff", "bold", ha="center")
pins = [("VIN", 0), ("GND", 1), ("SCL", 2), ("SDA", 3), ("GPIO1", None), ("XSHUT", "pico")]
for k, (nm, r) in enumerate(pins):
    yy = by + 25 + k * 40
    ax.add_patch(Circle((bx + 150, yy), 7, facecolor=GOLD, edgecolor="#a08020", zorder=5))
    T(bx + 135, yy + 5, nm, 11, "#fff", ha="right")
    if isinstance(r, int):
        col = RAILS[r][1] if RAILS[r][1] != "#111111" else "#555"
        tx, ty = h(3, r)
        ax.plot([bx + 157, bx + 230 + r * 8, tx - 20, tx], [yy, yy, ty, ty], color=col, lw=4, zorder=6)
        ax.add_patch(Rectangle((tx - 10, ty - 10), 20, 20, facecolor="#222", edgecolor=col, lw=2, zorder=7))
    elif r == "pico":
        ax.plot([bx + 157, bx + 300], [yy, yy], color="#f080b0", lw=4)
        ax.plot([bx + 300, bx + 300], [yy, yy + 40], color="#f080b0", lw=4)
        T(bx + 300, yy + 65, "XSHUT -> straight to the PICO (wire 23, pin 21)", 13, "#f080b0", "bold")
        T(bx + 300, yy + 87, "never on the hub: it's the one wire each sensor has to itself", 12, SUB)
    else:
        T(bx + 165, yy + 5, "empty", 11, DIM)

# ------------------------------------------------ checks
T(40, 1420, "Check with the meter (beep mode) before anything plugs on:", 17, weight="bold")
T(40, 1452, "each row beeps from its trunk wire to its last pin.   Row 1 vs 2, 2 vs 3, 3 vs 4: NO beep.   A beep there = a solder whisker between rows: clean it off.", 14, SUB)
T(40, 1482, "If your offcut has copper STRIPS on the back (stripboard) instead of round pads, the rows are already joined: pins along the strips, no rail wires.", 14, SUB)
fig.savefig("../renders/tof_hub_build.png", dpi=100, facecolor=BG)
print("ok")
