"""fifi - ToF sensors + speaker wiring diagram (phase 2), same style as pico_wiring.png."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams["font.family"] = "DejaVu Sans"
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle, Polygon

W, H = 1900, 3630
BG = "#16181c"
FG = "#f0f0f0"
SUB = "#c8c8c8"
DIM = "#8a8d93"
RED = "#f26464"
ROW = "#22252a"
BOARD = "#e8cf9c"
PCB = "#1e7a3c"

C = {  # suggested Dupont colours
    "red": "#e84040", "black": "#111111", "orange": "#f07818", "purple": "#a070e0",
    "yellow": "#e8c020", "white": "#ffffff", "grey": "#9a9a9a", "pink": "#f080b0",
    "cyan": "#30c8d8", "green": "#38a048", "blue": "#2f78d8", "brown": "#a8703c",
}

fig = plt.figure(figsize=(W / 100, H / 100), dpi=100)
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, W); ax.set_ylim(H, 0); ax.axis("off")
fig.patch.set_facecolor(BG)


def T(x, y, s, size=14, color=FG, weight="normal", ha="left", va="baseline", **kw):
    ax.text(x, y, s, fontsize=size, color=color, fontweight=weight, ha=ha, va=va, **kw)


def num(x, y, n, col, r=13, dim=False):
    edge = "#ffffff" if col == C["black"] else "#ffffff"
    ax.add_patch(Circle((x, y), r, facecolor=col, edgecolor=edge if not dim else "#666",
                        lw=1.6, alpha=0.35 if dim else 1, zorder=5))
    tc = "#111" if col in (C["white"], C["yellow"], C["cyan"], C["grey"], C["pink"]) else "#fff"
    ax.text(x, y + 1, str(n), fontsize=11 if len(str(n)) < 3 else 9, color=tc, fontweight="bold",
            ha="center", va="center", alpha=0.45 if dim else 1, zorder=6)


# ---------------------------------------------------------------- title
T(40, 58, "fifi - ToF sensors + speaker wiring  (LATEST VERSION, 13 Dec)", 30, weight="bold")
T(40, 92, "Phase 2 add-on to pico_wiring.png. Wires 1-16 are already there (drawn faint); the NEW wires are 17-29. Same views as pico_wiring.png.", 15, SUB)
T(40, 118, "Numbers in circles = the wires, same number at both ends. Colours = suggested Dupont colours (see the table). Wires 8 + 9 (EEP / ULT) are gone for good.", 15, SUB)

# ---------------------------------------------------------------- PICO
T(40, 180, "PICO - seen from ABOVE, header pins up (same drawing as pico_wiring.png)", 19, weight="bold")
T(40, 206, "back row (pins 21-40) on top, front row (pins 1-20) below. As built your Pico is mirrored (USB end to the robot's LEFT): go by the pin NUMBERS.", 13.5, SUB)

bx0, bx1, by0, by1 = 470, 1395, 470, 740
ax.add_patch(FancyBboxPatch((bx0, by0), bx1 - bx0, by1 - by0, boxstyle="round,pad=0,rounding_size=8",
                            facecolor=PCB, edgecolor="#2a9a50", lw=2))
ax.add_patch(Rectangle((428, 572), 46, 66, facecolor="#c0c0c0", edgecolor="#888", lw=1.5))
T(451, 610, "USB", 12, "#fff", "bold", ha="center")
ax.add_patch(Rectangle((885, 560), 90, 90, facecolor="#222", edgecolor="#333"))
T(930, 610, "RP2040", 12, "#fff", "bold", ha="center")

px = lambda i: 515 + i * 44.5
back = [40 - i for i in range(20)]
front = [i + 1 for i in range(20)]
gp_back = ["VBUS", "VSYS", "GND", "3V3_EN", "3V3(OUT)", "ADC_VREF", "GP28", "AGND", "GP27", "GP26",
           "RUN", "GP22", "GND", "GP21", "GP20", "GP19", "GP18", "GND", "GP17", "GP16"]
gp_front = ["GP0", "GP1", "GND", "GP2", "GP3", "GP4", "GP5", "GND", "GP6", "GP7", "GP8", "GP9", "GND",
            "GP10", "GP11", "GP12", "GP13", "GND", "GP14", "GP15"]

old = {39: (1, "red"), 38: (2, "black"), 36: (3, "orange"), 31: (12, "brown"), 6: (10, "purple"),
       7: (11, "yellow"), 9: (4, "green"), 10: (5, "green"), 11: (6, "blue"), 12: (7, "blue"),
       16: (13, "yellow"), 17: (14, "yellow"), 19: (15, "yellow"), 20: (16, "yellow")}
new = {26: (21, "white"), 29: (22, "grey"), 21: (23, "pink"), 32: (24, "cyan"),
       22: (27, "green"), 24: (28, "blue"), 25: (29, "brown")}
dead = {14, 15, 27}

for row, pins, names, ypin, ynum in (("b", back, gp_back, by0 + 30, by0 + 52), ("f", front, gp_front, by1 - 30, by1 - 52)):
    for i, (p, nm) in enumerate(zip(pins, names)):
        x = px(i)
        if p in new:
            fc, ec, lab, lw = "#3fd0b8", "#fff", "#7ff0dc", 2
        elif p in dead:
            fc, ec, lab, lw = "#7a3434", RED, RED, 1.5
        elif p in old:
            fc, ec, lab, lw = "#d8b030", "#a08020", "#dddddd", 1
        else:
            fc, ec, lab, lw = "#8a8a8a", "#666", "#888", 1
        ax.add_patch(Rectangle((x - 8, ypin - 8), 16, 16, facecolor=fc, edgecolor=ec, lw=lw, zorder=3))
        T(x, ynum + 5 if row == "b" else ynum + 4, str(p), 11, FG if (p in new or p in old) else DIM,
          "bold" if p in new else "normal", ha="center", va="center")
        if row == "b":
            T(x, by0 - 10, nm, 11.5, lab, "bold" if p in new else "normal", ha="center", va="bottom", rotation=90)
            if p in new:
                num(x, 330, new[p][0], C[new[p][1]], r=15)
            elif p in old:
                num(x, 330, old[p][0], C[old[p][1]], r=12, dim=True)
            elif p in dead:
                T(x, 338, "X", 20, RED, "bold", ha="center", va="center")
        else:
            T(x, by1 + 10, nm, 11.5, lab, "bold" if p in new else "normal", ha="center", va="top", rotation=90)
            if p in new:
                num(x, 860, new[p][0], C[new[p][1]], r=15)
            elif p in old:
                num(x, 860, old[p][0], C[old[p][1]], r=12, dim=True)
            elif p in dead:
                T(x, 862, "X", 20, RED, "bold", ha="center", va="center")
T(bx1 + 30, 300, "NEW on the back row:", 13.5, "#7ff0dc", "bold")
for k, s in enumerate(["21-24 = ToF XSHUT (one per sensor)", "27-29 = speaker amp (I2S)",
                       "pins 23 + 28 (GND) sit between them:", "count twice before plugging"]):
    T(bx1 + 30, 324 + k * 22, s, 12.5, SUB)
T(bx1 + 30, 470, "X = dead pins", 13.5, RED, "bold")
T(bx1 + 30, 492, "14, 15, 27 (GP10, GP11, GP21)", 12.5, RED)
T(bx1 + 30, 514, "nothing ever goes on them", 12.5, RED)
T(bx1 + 30, 560, "faint = already wired (1-16)", 12.5, DIM)
T(bx1 + 30, 582, "teal pin = gets a new wire", 12.5, "#7ff0dc")
T(40, 905, "The ToF data lines do NOT go on the Pico: they share the IMU's I2C bus (GP4/GP5), tapped on the power board (wires 19, 20).", 13.5, SUB)

# ---------------------------------------------------------------- POWER BOARD
T(40, 965, "POWER BOARD - front face (as in power_board_layout.png): 6 new solder points", 19, weight="bold")
gx = lambda c: 560 + (c - 1) * 40
gy = lambda r: 1035 + (r - 1) * 38
ax.add_patch(Rectangle((530, 1010), 740, 368, facecolor=BOARD, edgecolor="#a08050", lw=2))
ax.add_patch(Rectangle((530, 1378), 740, 34, facecolor="#c4ab7c", edgecolor="#a08050", lw=1))
T(900, 1400, "in the slot", 12, "#555", ha="center")
for c in range(1, 19):
    T(gx(c), 1000, f"C{c}", 11, DIM, ha="center")
    for r in range(1, 11):
        ax.add_patch(Circle((gx(c), gy(r)), 3.5, facecolor="#fff", edgecolor="#bbb", lw=0.5, zorder=2))
for r in range(1, 11):
    T(505, gy(r) + 4, f"R{r}", 11, DIM, ha="right")
ax.plot([gx(1), gx(10)], [gy(2), gy(2)], color="#111", lw=4, zorder=3)
ax.plot([gx(1), gx(11)], [gy(3), gy(3)], color=C["orange"], lw=4, zorder=3)
T(470, gy(2) + 5, "GND rail", 13, FG, "bold", ha="right")
T(470, gy(3) + 5, "3.3 V rail", 13, C["orange"], "bold", ha="right")
ax.add_patch(Rectangle((gx(1) - 16, gy(4) - 16), gx(8) - gx(1) + 32, gy(9) - gy(4) + 32, fill=False, edgecolor="#333", lw=2))
T((gx(1) + gx(8)) / 2, gy(6) + 10, "DRV8833", 20, "#555", "bold", ha="center")
ax.add_patch(Rectangle((gx(12) - 16, gy(4) - 16), gx(17) - gx(12) + 32, gy(9) - gy(4) + 32, fill=False, edgecolor="#2a8a3a", lw=2))
T((gx(12) + gx(17)) / 2 + 40, gy(6) + 10, "BUCK", 20, "#2a8a3a", "bold", ha="center")
T(gx(13) + 4, gy(8) + 5, "GND pin", 11, "#2a6a3a")
T(gx(13) + 4, gy(9) + 5, "VO+ (5 V) pin", 11, "#2a6a3a")
# existing points (faint)
for (c, r, n, col) in [(2, 1, 3, "orange"), (4, 2, 2, "black"), (11, 5, 12, "brown"), (12, 9, 1, "red")]:
    num(gx(c), gy(r), n, C[col], r=11, dim=True)
for c in (6, 7, 9, 10):
    ax.add_patch(Circle((gx(c), gy(2)), 6, facecolor="#a8703c", alpha=0.4, zorder=4))
    ax.add_patch(Circle((gx(c), gy(3)), 6, facecolor="#e84040", alpha=0.4, zorder=4))
# new points
pts = [(5, 1, 19, "purple"), (4, 1, 20, "yellow"), (11, 3, 17, "orange"), (8, 2, 18, "black"),
       (12, 9, 25, "red"), (12, 8, 26, "black")]
off = {19: (0, -34), 20: (0, -34), 17: (0, -30), 18: (0, -30), 25: (-44, 0), 26: (-44, 0)}
for c, r, n, col in pts:
    x, y = gx(c), gy(r)
    ax.add_patch(Circle((x, y), 8, facecolor="none", edgecolor="#3fd0b8", lw=2.5, zorder=6))
    dx, dy = off[n]
    ax.plot([x, x + dx], [y, y + dy], color="#3fd0b8", lw=1.5, zorder=5)
    num(x + dx, y + dy, n, C[col], r=14)
T(1300, 1040, "19 + 20 = ON the IMU pin stubs, C5 R1 (SDA)", 13, "#7ff0dc", "bold")
T(1300, 1062, "and C4 R1 (SCL), beside wires 10 / 11", 13, "#7ff0dc", "bold")
T(1300, 1098, "17 = 3.3 V rail, free spot at its end (C11)", 13, SUB)
T(1300, 1120, "18 = GND rail, free spot (C8)", 13, SUB)
T(1300, 1142, "any free spot on the right rail is fine", 12, DIM)
T(1300, 1190, "25 = top of the buck VO+ pin (with wire 1)", 13, SUB)
T(1300, 1212, "26 = top of the buck GND pin (C12 R8)", 13, SUB)
T(1300, 1234, "the amp's ground goes straight to the buck,", 12, DIM)
T(1300, 1254, "not through the R2 rail link", 12, DIM)
T(1300, 1300, "faint = already there (1, 2, 3, 12,", 12, DIM)
T(1300, 1320, "sensor reds + browns)", 12, DIM)

# ---------------------------------------------------------------- MODULES
T(40, 1475, "THE MODULES", 19, weight="bold")

# ToF board
T(40, 1510, "ONE ToF board (GY-VL53L0XV2), all 4 the same", 14.5, FG, "bold")
tx0, ty0 = 70, 1540
ax.add_patch(FancyBboxPatch((tx0, ty0), 330, 128, boxstyle="round,pad=0,rounding_size=6",
                            facecolor="#6a3aa8", edgecolor="#9a6ad8", lw=2))
ax.add_patch(Rectangle((tx0 + 147, ty0 + 30), 36, 22, facecolor="#111", edgecolor="#444"))
T(tx0 + 165, ty0 + 70, "chip", 11, "#ddd", ha="center")
tof_pins = [("VIN", C["orange"]), ("GND", C["black"]), ("SCL", C["yellow"]), ("SDA", C["purple"]),
            ("GPIO1", None), ("XSHUT", None)]
for i, (nm, col) in enumerate(tof_pins):
    x = tx0 + 45 + i * 48
    ax.add_patch(Circle((x, ty0 + 108), 7, facecolor="#d8b030", edgecolor="#a08020", zorder=3))
    T(x, ty0 + 90, nm, 9.5, "#fff", ha="center")
    if col:
        ax.plot([x, x], [ty0 + 115, ty0 + 215], color=col if col != C["black"] else "#555", lw=3, zorder=2)
# xshut wire
xx = tx0 + 45 + 5 * 48
ax.plot([xx, xx, xx + 40], [ty0 + 115, ty0 + 190, ty0 + 190], color=C["white"], lw=3)
T(xx + 48, ty0 + 195, "XSHUT -> Pico", 12.5, FG, "bold")
T(xx + 48, ty0 + 215, "wire 21 / 22 / 23 / 24", 12, SUB)
T(tx0 + 45 + 4 * 48, ty0 + 145, "empty", 11, DIM, ha="center")
T(tx0, ty0 + 240, "4 leads -> the hub, the row", 12.5, SUB)
T(tx0, ty0 + 260, "with the same name", 12.5, SUB)
T(tx0, ty0 + 290, "pin order as on most of these boards:", 11.5, DIM)
T(tx0, ty0 + 308, "go by the white print on yours", 11.5, DIM)

# hub
T(640, 1510, "ToF HUB (new: perfboard + headers)", 14.5, FG, "bold")
hx0, hy0 = 700, 1560
ax.add_patch(Rectangle((hx0, hy0), 465, 230, facecolor=BOARD, edgecolor="#a08050", lw=2))
rails = [("3V3", C["orange"], 17), ("GND", "#111", 18), ("SCL", C["yellow"], 20), ("SDA", C["purple"], 19)]
dark = {"3V3": "#a04800", "GND": "#111", "SCL": "#7a5c00", "SDA": "#5a2a98"}
cols = ["trunk", "T1 L", "T2 R", "T3 F", "T4 rear"]
for j, nm in enumerate(cols):
    T(hx0 + 90 + j * 72, hy0 - 8, nm, 11.5, FG if j else "#7ff0dc", "bold", ha="center")
for i, (nm, col, n) in enumerate(rails):
    y = hy0 + 40 + i * 50
    ax.plot([hx0 + 90, hx0 + 90 + 4 * 72], [y, y], color=col, lw=5, zorder=2)
    T(hx0 + 405, y + 5, nm, 12.5, dark[nm], "bold", ha="left")
    num(hx0 - 30, y, n, C["black"] if n == 18 else col, r=14)
    ax.plot([hx0 - 16, hx0 + 90], [y, y], color=col if col != "#111" else "#555", lw=2.5, zorder=1)
    for j in range(1, 5):
        x = hx0 + 90 + j * 72
        ax.add_patch(Rectangle((x - 7, y - 7), 14, 14, facecolor="#222", edgecolor="#000", zorder=3))
        ax.add_patch(Rectangle((x - 2, y - 2), 4, 4, facecolor="#d8b030", zorder=4))
    ax.add_patch(Circle((hx0 + 90, y), 6, facecolor="#bbb", edgecolor="#777", zorder=3))
T(hx0, hy0 + 258, "4 rows of 4 male header pins; each row bridged on the back", 12, SUB)
T(hx0, hy0 + 278, "= 4 rails. Trunk 17-20 soldered in the first column.", 12, SUB)
T(hx0, hy0 + 298, "The sensors' female ends just plug on. Rows never touch.", 12, SUB)
T(hx0, hy0 + 324, "Hot-glue it on the CHASSIS (not the deck), where all 4 reach.", 12, "#7ff0dc", "bold")

# amp
T(1200, 1510, "SPEAKER AMP (MAX98357A), on the deck", 14.5, FG, "bold")
ax0, ay0 = 1220, 1610
ax.add_patch(FancyBboxPatch((ax0, ay0), 330, 190, boxstyle="round,pad=0,rounding_size=6",
                            facecolor="#24307a", edgecolor="#4a5ac0", lw=2))
T(ax0 + 165, ay0 + 112, "MAX98357A", 14, "#cfd6ff", "bold", ha="center")
amp_pins = [("LRC", 28, "blue"), ("BCLK", 27, "green"), ("DIN", 29, "brown"), ("GAIN", None, None),
            ("SD", None, None), ("GND", 26, "black"), ("VIN", 25, "red")]
for i, (nm, n, col) in enumerate(amp_pins):
    x = ax0 + 45 + i * 40
    ax.add_patch(Circle((x, ay0 + 22), 7, facecolor="#d8b030", edgecolor="#a08020", zorder=3))
    T(x, ay0 + 50, nm, 9.5, "#fff", ha="center")
    if n:
        ax.plot([x, x], [ay0 + 15, ay0 - 25], color=C[col] if col != "black" else "#555", lw=3)
        num(x, ay0 - 40, n, C[col], r=14)
T(ax0 + 45 + 3.5 * 40, ay0 - 12, "empty", 10.5, DIM, ha="center")
T(ax0 + 165, ay0 + 135, "GAIN + SD stay empty", 10.5, "#cfd6ff", ha="center")
# cap
cx, cy = ax0 + 330 + 70, ay0 + 60
ax.add_patch(FancyBboxPatch((cx - 22, cy - 38), 44, 76, boxstyle="round,pad=0,rounding_size=6",
                            facecolor="#2a2a2a", edgecolor="#777", lw=1.5))
ax.add_patch(Rectangle((cx + 8, cy - 38), 10, 76, facecolor="#bbb"))
T(cx, cy + 62, "470 uF", 12, FG, "bold", ha="center")
T(cx, cy + 80, "stripe = minus", 11, SUB, ha="center")
T(cx, cy + 96, "-> GND pin", 11, SUB, ha="center")
T(cx + 34, cy - 20, "legs on the", 11, DIM)
T(cx + 34, cy - 4, "amp's VIN /", 11, DIM)
T(cx + 34, cy + 12, "GND pads", 11, DIM)
# speaker outputs
for i, (nm, col) in enumerate([("+", "red"), ("-", "black")]):
    x = ax0 + 125 + i * 80
    ax.add_patch(Rectangle((x - 14, ay0 + 150), 28, 28, facecolor="#2a8a3a", edgecolor="#1a5a2a"))
    T(x, ay0 + 166, nm, 14, "#fff", "bold", ha="center", va="center")
    yy = ay0 + 233 + i * 14
    ax.plot([x, x, 1600], [ay0 + 178, yy, yy], color=C[col] if col != "black" else "#666", lw=3)
ax.add_patch(Rectangle((1600, ay0 + 222), 44, 36, facecolor="#eee", edgecolor="#999"))
T(1622, ay0 + 280, "2-pin plug", 11.5, FG, "bold", ha="center")
ax.plot([1644, 1680], [ay0 + 233, ay0 + 233], color=C["red"], lw=3)
ax.plot([1644, 1680], [ay0 + 247, ay0 + 247], color="#666", lw=3)
ax.add_patch(Circle((1740, ay0 + 240), 52, facecolor="#333", edgecolor="#999", lw=2))
ax.add_patch(Circle((1740, ay0 + 240), 24, facecolor="#555", edgecolor="#888", lw=1))
T(1740, ay0 + 318, "26 mm speaker", 12.5, FG, "bold", ha="center")
T(1740, ay0 + 336, "(in the shell)", 11.5, SUB, ha="center")
T(ax0, ay0 + 345, "S+ / S- twisted.", 12, SUB)
T(ax0 + 140, ay0 + 345, "Neither one is ground.", 12, RED, "bold")

# ---------------------------------------------------------------- TABLE
ty = 2010
T(40, ty, "Every NEW wire", 22, weight="bold")
hdr = [("#", 50), ("Signal", 100), ("From", 340), ("To", 860), ("Pico pin", 1200), ("Name", 1320), ("Dupont colour (suggested)", 1440)]
for s, x in hdr:
    T(x, ty + 36, s, 14, "#bbbbbb", "bold")
rows = [
    (17, "orange", "ToF 3.3 V trunk", "3.3 V rail R3, free spot (C11)", "hub 3V3 row, trunk column", "-", "-", "orange"),
    (18, "black", "ToF GND trunk", "GND rail R2, free spot (C8)", "hub GND row, trunk column", "-", "-", "black"),
    (19, "purple", "ToF SDA trunk", "IMU SDA pin stub C5 R1 (beside wire 10)", "hub SDA row, trunk column", "-", "(GP4)", "purple"),
    (20, "yellow", "ToF SCL trunk", "IMU SCL pin stub C4 R1 (beside wire 11)", "hub SCL row, trunk column", "-", "(GP5)", "yellow"),
    (21, "white", "XSHUT left edge", "T1 = left corner sensor, XSHUT", "Pico", "pin 26", "GP20", "white"),
    (22, "grey", "XSHUT right edge", "T2 = right corner sensor, XSHUT", "Pico", "pin 29", "GP22", "grey"),
    (23, "pink", "XSHUT front", "T3 = front clip sensor, XSHUT", "Pico", "pin 21", "GP16", "pink (or any spare)"),
    (24, "cyan", "XSHUT rear (docking)", "T4 = rear sensor, XSHUT (run it now, sensor later)", "Pico", "pin 32", "GP27", "cyan (or any spare)"),
    (25, "red", "Amp 5 V", "buck VO+ pin top, C12 R9 (with wire 1)", "amp VIN", "-", "-", "red"),
    (26, "black", "Amp GND", "buck GND pin top, C12 R8", "amp GND", "-", "-", "black"),
    (27, "green", "I2S BCLK", "amp BCLK", "Pico", "pin 22", "GP17", "green"),
    (28, "blue", "I2S LRC (word select)", "amp LRC", "Pico", "pin 24", "GP18", "blue"),
    (29, "brown", "I2S DIN (data)", "amp DIN", "Pico", "pin 25", "GP19", "brown"),
]
y = ty + 70
for i, r in enumerate(rows):
    if i % 2 == 0:
        ax.add_patch(Rectangle((30, y - 22), 1840, 34, facecolor=ROW, edgecolor="none"))
    num(50, y - 5, r[0], C[r[1]], r=13)
    T(100, y, r[2], 14, FG, "bold")
    T(340, y, r[3], 13.5, SUB)
    T(860, y, r[4], 13.5, SUB)
    T(1200, y, r[5], 14, FG, "bold")
    T(1320, y, r[6], 13.5, SUB)
    T(1440, y, r[7], 13.5, SUB)
    y += 34
for s in ["+ per sensor (T1-T4): 4 short leads VIN / GND / SCL / SDA from the sensor to the hub row with the same name (orange / black / yellow / purple).",
          "+ speaker: 2 wires from the amp's + / - terminal through a 2-pin plug to the speaker in the shell (red / black, twisted)."]:
    T(40, y + 8, s, 14, FG, "bold")
    y += 28

# ---------------------------------------------------------------- TEXT SECTIONS
def section(y, title, lines):
    T(40, y, title, 22, weight="bold")
    y += 32
    for ln in lines:
        col, wt = SUB, "normal"
        if ln.startswith("!"):
            ln, col, wt = ln[1:], RED, "bold"
        T(50, y, ln, 14, col, wt)
        y += 25
    return y + 22


y = section(y + 40, "Wire to use", [
    "Signals + sensor leads: Dupont jumper wire (~26 AWG), made from FEMALE-FEMALE jumpers cut in half, like wires 1-16.",
    "  Female end on the Pico / hub / amp header, bare end soldered (sensor holes, power board, hub trunk column).",
    "  27-29 can be whole F-F jumpers (Pico pin -> amp header). No 18 AWG anywhere here: the amp takes well under 1 A at 5 V.",
    "Lengths: lay each run with the deck OFF, sensor in its holder / amp on its pegs, then + 2 cm. Amp leads go up through the",
    "  deck's left wire pass (back left). Label every wire at both ends with tape: 17-29, and the sensor leads T1-T4.",
])
y = section(y, "What you need", [
    "4 x VL53L0X (3 now, the rear one later)  |  ~16 F-F jumpers  |  scrap perfboard ~6 x 6 holes + 16 male header pins (4 strips of 4)",
    "MAX98357A + its header strip  |  470 uF (16 V or more)  |  2-pin plug (Dupont housing or JST-XH)  |  heat shrink, tape, hot glue.",
])
y = section(y, "Steps (cells OUT)", [
    "1  Hub: 4 header strips into the perfboard in 4 rows, solder, bridge each row on the back with a bare wire. Solder trunks 17-20 into",
    "    the first column (17 -> 3V3 row, 18 -> GND row, 19 -> SDA row, 20 -> SCL row). Beep: no row touches another.",
    "2  Trunk board ends: 17 on the 3.3 V rail (C11), 18 on the GND rail (C8), 19 / 20 on top of the IMU SDA / SCL stubs, next to the",
    "    joints of wires 10 / 11 (quick, don't reflow those). Hot-glue the hub on the chassis.",
    "3  Each sensor: solder 5 half-jumpers into VIN, GND, SCL, SDA, XSHUT from the back, low and flat (GPIO1 stays empty).",
    "    VIN / GND / SCL / SDA female ends -> its hub column, XSHUT -> its Pico pin (21-24). Run wire 24 + hub column 4 now, rear sensor later.",
    "4  Amp: solder its header + the 470 uF on VIN / GND (stripe to GND). 25 / 26 bare ends on the buck pins, female ends on VIN / GND.",
    "    27-29 Pico -> BCLK / LRC / DIN. Speaker: 2 wires from + / - to the 2-pin plug.",
    "5  Everything on the Pico + hub BEFORE the deck goes on. Then deck, amp onto its pegs, sensors into the holders, shell last.",
])
y = section(y, "Do not trip up", [
    "!* ToF VIN ONLY to 3.3 V (the hub's 3V3 row). On 5 V their pull-ups put 5 V on GP4/GP5: kills the Pico pins and the IMU.",
    "!* Amp VIN ONLY to the buck's 5 V. Never the battery: 8.4 V kills the MAX98357A (max 5.5 V).",
    "!* Speaker wires are NOT ground: both outputs swing (bridged). Never tie S- to GND, the 470 uF or the chassis.",
    "* 470 uF: stripe (minus) to GND. Backwards it pops.",
    "* Dead pins 14, 15, 27 (GP10, GP11, GP21): nothing ever on them. Pins 23 and 28 are GND between the new ones: count twice.",
    "* GPIO1 on the sensors, GAIN and SD on the amp: leave them empty (default address 0x29, gain 9 dB, mono).",
    "* All 4 sensors start at the same address (0x29): that's normal, the XSHUT wires sort them out at boot.",
])
y = section(y, "Checks, in this order", [
    "A  Cells out. Beep each numbered wire end to end. NO beep between hub rows, nor 17 <-> 18, nor 25 <-> 26 (the cap may chirp once).",
    "B  Sensors + amp unplugged, cells in, switch on: hub 3V3 row ~3.3 V, wire 25's end ~5.0 V to 26's end. Nothing warm. Switch off.",
    "C  Plug everything, USB: all XSHUT low -> i2c.scan() on I2C0 shows only 0x68 (IMU). Raise one XSHUT -> 0x29 appears, firmware moves it",
    "    to 0x30, then the next (0x31, 0x32, 0x33). A sensor that never shows up = its 4 hub leads or its XSHUT wire.",
    "D  Short 440 Hz beep, low volume (I2S: sck=GP17, ws=GP18, sd=GP19). Silent = BCLK / LRC swapped (27 / 28), or the speaker plug.",
])
print("content ends at", y)
fig.savefig("../renders/tof_speaker_wiring.png", dpi=100, facecolor=BG)
