"""fifi - speaker amp wiring, SPLICE plan (14 Dec): nothing new on the power board.
Same style as tof_speaker_wiring.png (which this replaces for the amp part)."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams["font.family"] = "DejaVu Sans"
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle

W, H = 1900, 2160
BG = "#16181c"
FG = "#f0f0f0"
SUB = "#c8c8c8"
DIM = "#8a8d93"
RED = "#f26464"
ROW = "#22252a"
BOARD = "#e8cf9c"
PCB = "#1e7a3c"
TEAL = "#7ff0dc"

C = {"red": "#e84040", "black": "#111111", "green": "#38a048", "blue": "#2f78d8", "brown": "#a8703c",
     "white": "#ffffff", "grey": "#9a9a9a", "pink": "#f080b0", "orange": "#f07818"}

fig = plt.figure(figsize=(W / 100, H / 100), dpi=100)
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, W); ax.set_ylim(H, 0); ax.axis("off")
fig.patch.set_facecolor(BG)


def T(x, y, s, size=14, color=FG, weight="normal", ha="left", va="baseline", **kw):
    ax.text(x, y, s, fontsize=size, color=color, fontweight=weight, ha=ha, va=va, **kw)


def num(x, y, n, col, r=14, dim=False):
    ax.add_patch(Circle((x, y), r, facecolor=col, edgecolor="#fff" if not dim else "#666",
                        lw=1.6, alpha=0.35 if dim else 1, zorder=6))
    tc = "#111" if col in (C["white"], C["grey"], C["pink"]) else "#fff"
    ax.text(x, y + 1, str(n), fontsize=11, color=tc, fontweight="bold", ha="center", va="center",
            alpha=0.45 if dim else 1, zorder=7)


def wire(xs, ys, col, lw=3.5, z=2, ls="-"):
    ax.plot(xs, ys, color=col if col != C["black"] else "#555", lw=lw, zorder=z, solid_capstyle="round", ls=ls)


# ---------------------------------------------------------------- title
T(40, 58, "fifi - speaker amp wiring  (SPLICE PLAN, 14 Dec)", 30, weight="bold")
T(40, 92, "Nothing new on the power board. 4 plugs side by side on the Pico (pins 22-25) + ONE splice into wire 1 (the buck's 5 V to the Pico).", 15, SUB)
T(40, 118, "Replaces the amp part of tof_speaker_wiring.png (wires 25 + 26 there went to the buck pins). Wire numbers 25-29 kept.", 15, SUB)

# ---------------------------------------------------------------- PICO back row
T(40, 180, "PICO back row (pins 21-40), header pins up. Go by the pin NUMBERS (yours is mirrored: USB end to the robot's LEFT).", 17, weight="bold")
bx0, bx1, by0, by1 = 230, 1180, 340, 420
ax.add_patch(FancyBboxPatch((bx0, by0), bx1 - bx0, by1 - by0, boxstyle="round,pad=0,rounding_size=8",
                            facecolor=PCB, edgecolor="#2a9a50", lw=2))
ax.add_patch(Rectangle((bx0 - 42, by0 + 14), 46, 52, facecolor="#c0c0c0", edgecolor="#888", lw=1.5))
T(bx0 - 19, by0 + 46, "USB", 11, "#fff", "bold", ha="center")
px = lambda p: bx0 + 30 + (40 - p) * 47        # as pico_wiring.png: pin 40 at the USB end (left) ... pin 21 right
names = {21: "GP16", 22: "GP17", 23: "GND", 24: "GP18", 25: "GP19", 26: "GP20", 27: "GP21", 28: "GND",
         29: "GP22", 30: "RUN", 31: "GP26", 32: "GP27", 33: "AGND", 34: "GP28", 35: "VREF", 36: "3V3",
         37: "3V3_EN", 38: "GND", 39: "VSYS", 40: "VBUS"}
new = {22: (27, "green", "BCLK"), 23: (26, "black", "amp GND"), 24: (28, "blue", "LRC"), 25: (29, "brown", "DIN")}
old = {21: (23, "pink", "XSHUT F"), 26: (21, "white", "XSHUT L"), 29: (22, "grey", "XSHUT R"),
       31: (12, "brown", ""), 36: (3, "orange", ""), 38: (2, "black", ""), 39: (1, "red", "5 V in")}
for p in range(21, 41):
    x, y = px(p), by0 + 26
    if p in new:
        fc, ec, lab = "#3fd0b8", "#fff", TEAL
    elif p == 27:
        fc, ec, lab = "#7a3434", RED, RED
    elif p in old:
        fc, ec, lab = "#d8b030", "#a08020", "#dddddd"
    else:
        fc, ec, lab = "#8a8a8a", "#666", "#888"
    ax.add_patch(Rectangle((x - 8, y - 8), 16, 16, facecolor=fc, edgecolor=ec, lw=2 if p in new else 1, zorder=3))
    T(x, by0 + 56, str(p), 11, FG if (p in new or p in old) else DIM, "bold" if p in new else "normal", ha="center", va="center")
    T(x, by0 - 10, names[p], 11.5, lab, "bold" if p in new else "normal", ha="center", va="bottom", rotation=90)
    if p in new:
        num(x, 250, new[p][0], C[new[p][1]], r=15)
    elif p in old:
        num(x, 250, old[p][0], C[old[p][1]], r=12, dim=True)
    elif p == 27:
        T(x, 258, "X", 20, RED, "bold", ha="center", va="center")
ax.add_patch(Rectangle((px(25) - 20, by0 + 6), px(22) - px(25) + 40, 40, fill=False, edgecolor=TEAL, lw=2.5, ls="--", zorder=4))
T(px(23.5), by1 + 30, "pins 22-25: all 4 amp plugs", 13, TEAL, "bold", ha="center")
T(px(23.5), by1 + 50, "(a 4-pin Dupont housing fits)", 12, SUB, ha="center")
T(bx1 + 70, 250, "faint = already there", 12.5, DIM)
T(bx1 + 70, 272, "(XSHUTs 21-23, wires 1-3, 12)", 12.5, DIM)
T(bx1 + 70, 306, "X = pin 27 (GP21) dead", 12.5, RED, "bold")
T(bx1 + 70, 340, "pin 39 keeps wire 1 as it is:", 12.5, SUB)
T(bx1 + 70, 362, "the splice is out along the wire,", 12.5, SUB)
T(bx1 + 70, 384, "not at the pin", 12.5, SUB)

# ---------------------------------------------------------------- the circuit
T(40, 560, "HOW IT CONNECTS", 19, weight="bold")
# buck box
ax.add_patch(FancyBboxPatch((60, 640), 250, 150, boxstyle="round,pad=0,rounding_size=6", facecolor=BOARD, edgecolor="#a08050", lw=2))
T(185, 680, "POWER BOARD", 13, "#555", "bold", ha="center")
T(185, 705, "(untouched)", 12, "#555", ha="center")
ax.add_patch(Rectangle((110, 725), 150, 50, fill=False, edgecolor="#2a8a3a", lw=2))
T(185, 757, "buck  VO+ 5 V", 12, "#2a6a3a", "bold", ha="center")
# wire 1 from buck to Pico pin 39 with the splice
wire([260, 700, 990], [750, 750, 750], C["red"])
num(420, 750, 1, C["red"], r=13)
T(990, 728, "-> Pico pin 39", 13, SUB, ha="right")
T(990, 782, "(VSYS; wire 1 as before)", 12, DIM, ha="right")
ax.add_patch(Circle((700, 750), 13, facecolor="#ffd84a", edgecolor="#fff", lw=2, zorder=8))
T(700, 718, "SPLICE", 13, "#ffd84a", "bold", ha="center")
T(330, 800, "anywhere you can reach along wire 1,", 12, SUB)
T(330, 820, ">= 2 cm from both ends, heat-shrink", 12, SUB)
T(330, 840, "or a window splice + hot glue over", 12, SUB)
wire([700, 700, 1330.0], [750, 870, 870], C["red"])
num(880, 870, 25, C["red"])
# amp board
ax0, ay0 = 1010, 900
ax.add_patch(FancyBboxPatch((ax0, ay0), 360, 200, boxstyle="round,pad=0,rounding_size=6", facecolor="#24307a", edgecolor="#4a5ac0", lw=2))
T(ax0 + 180, ay0 + 120, "MAX98357A amp", 14, "#cfd6ff", "bold", ha="center")
T(ax0 + 180, ay0 + 142, "on the deck, back-left pegs", 11.5, "#cfd6ff", ha="center")
amp = [("LRC", 28, "blue"), ("BCLK", 27, "green"), ("DIN", 29, "brown"), ("GAIN", None, None),
       ("SD", None, None), ("GND", 26, "black"), ("VIN", 25, "red")]
ampx = {}
for i, (nm, n, col) in enumerate(amp):
    x = ax0 + 45 + i * 46
    ampx[nm] = x
    ax.add_patch(Circle((x, ay0 + 26), 7, facecolor="#d8b030", edgecolor="#a08020", zorder=3))
    T(x, ay0 + 56, nm, 9.5, "#fff", ha="center")
T(ampx["GAIN"] + 23, ay0 + 76, "GAIN, SD: empty", 10.5, DIM, ha="center")
# VIN pin gets the splice branch
wire([ampx["VIN"], ampx["VIN"]], [870, ay0 + 19], C["red"], z=4)
# signal + GND wires up to the Pico row (drawn as a bundle going up)
sig = [("LRC", 28, "blue", 24), ("BCLK", 27, "green", 22), ("DIN", 29, "brown", 25), ("GND", 26, "black", 23)]
for k, (nm, n, col, pin) in enumerate(sig):
    x = ampx[nm]
    ytop = 600 + k * 18
    wire([x, x], [ay0 + 19, ytop], C[col], lw=3)
    wire([x, 1500 + k * 20], [ytop, ytop], C[col], lw=3)
    wire([1500 + k * 20, 1500 + k * 20], [ytop, 470], C[col], lw=3)
for k, (nm, n, col, pin) in enumerate(sig):
    num(1500 + k * 20 + (0 if k % 2 == 0 else 0), 470 - 26 - (k % 2) * 30, n, C[col], r=13)
T(1600, 480, "-> Pico 24 / 22 / 25 / 23", 13, TEAL, "bold")
T(1600, 502, "(LRC / BCLK / DIN / GND)", 12, SUB)
T(1600, 530, "one bundle, ~30 cm, up through", 12, SUB)
T(1600, 550, "the deck's back-left wire pass", 12, SUB)
# cap
cx, cy = ax0 + 470, ay0 + 70
ax.add_patch(FancyBboxPatch((cx - 22, cy - 38), 44, 76, boxstyle="round,pad=0,rounding_size=6", facecolor="#2a2a2a", edgecolor="#777", lw=1.5))
ax.add_patch(Rectangle((cx + 8, cy - 38), 10, 76, facecolor="#bbb"))
T(cx, cy + 62, "470 uF", 12, FG, "bold", ha="center")
T(cx, cy + 80, "stripe (-) -> GND", 11, SUB, ha="center")
T(cx + 34, cy - 20, "legs on the amp's", 11, DIM)
T(cx + 34, cy - 4, "VIN / GND pins:", 11, DIM)
T(cx + 34, cy + 12, "covers the peaks so", 11, DIM)
T(cx + 34, cy + 28, "the Pico never dips", 11, DIM)
# speaker
for i, (nm, col) in enumerate([("+", "red"), ("-", "black")]):
    x = ax0 + 140 + i * 80
    ax.add_patch(Rectangle((x - 14, ay0 + 158), 28, 28, facecolor="#2a8a3a", edgecolor="#1a5a2a"))
    T(x, ay0 + 174, nm, 14, "#fff", "bold", ha="center", va="center")
    yy = ay0 + 250 + i * 14
    wire([x, x, 1420], [ay0 + 186, yy, yy], C[col], lw=3)
ax.add_patch(Rectangle((1420, ay0 + 240), 44, 36, facecolor="#eee", edgecolor="#999"))
T(1442, ay0 + 298, "2-pin plug", 11.5, FG, "bold", ha="center")
wire([1464, 1520], [ay0 + 250, ay0 + 250], C["red"], lw=3)
wire([1464, 1520], [ay0 + 264, ay0 + 264], C["black"], lw=3)
ax.add_patch(Circle((1580, ay0 + 257), 52, facecolor="#333", edgecolor="#999", lw=2))
ax.add_patch(Circle((1580, ay0 + 257), 24, facecolor="#555", edgecolor="#888", lw=1))
T(1580, ay0 + 335, "26 mm speaker", 12.5, FG, "bold", ha="center")
T(1580, ay0 + 353, "(cup in the shell's back wall)", 11.5, SUB, ha="center")
T(ax0, ay0 + 300, "S+ / S- twisted, 12-15 cm.", 12, SUB)
T(ax0, ay0 + 320, "Neither one is ground.", 12, RED, "bold")
# why box
T(60, 900, "Why this way", 15, FG, "bold")
for k, s in enumerate(["* 5 V: the only 5 V near the Pico is wire 1", "  (buck -> VSYS), so the amp tees off it.",
                       "* GND: Pico pin 23 sits right between the", "  I2S pins - one plug, no splice, and the", "  signals get their ground beside them.",
                       "* The 470 uF at the amp feeds the sound", "  peaks locally (a small speaker takes", "  ~0.2-0.5 A in short bursts)."]):
    T(60, 930 + k * 24, s, 12.5, SUB)

# ---------------------------------------------------------------- TABLE
ty = 1340
T(40, ty, "The 5 amp wires", 22, weight="bold")
hdr = [("#", 50), ("Signal", 100), ("From", 330), ("To", 900), ("Pico pin", 1200), ("Name", 1330), ("Colour / length", 1460)]
for s, x in hdr:
    T(x, ty + 36, s, 14, "#bbbbbb", "bold")
rows = [
    (25, "red", "Amp 5 V", "SPLICE on wire 1 (buck 5 V -> Pico 39)", "amp VIN", "-", "-", "red, ~25 cm"),
    (26, "black", "Amp GND", "amp GND", "Pico", "pin 23", "GND", "black, ~30 cm"),
    (27, "green", "I2S BCLK", "amp BCLK", "Pico", "pin 22", "GP17", "green, ~30 cm"),
    (28, "blue", "I2S LRC", "amp LRC", "Pico", "pin 24", "GP18", "blue, ~30 cm"),
    (29, "brown", "I2S DIN (data)", "amp DIN", "Pico", "pin 25", "GP19", "brown, ~30 cm"),
]
y = ty + 70
for i, r in enumerate(rows):
    if i % 2 == 0:
        ax.add_patch(Rectangle((30, y - 22), 1840, 34, facecolor=ROW, edgecolor="none"))
    num(50, y - 5, r[0], C[r[1]], r=13)
    T(100, y, r[2], 14, FG, "bold")
    T(330, y, r[3], 13.5, SUB)
    T(900, y, r[4], 13.5, SUB)
    T(1200, y, r[5], 14, FG, "bold")
    T(1330, y, r[6], 13.5, SUB)
    T(1460, y, r[7], 13.5, SUB)
    y += 34
T(40, y + 8, "+ speaker: 2 wires from the amp's + / - terminal through a 2-pin plug to the speaker (red / black, twisted). The plug lets the shell come off.", 14, FG, "bold")
y += 28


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


y = section(y + 40, "Steps (switch OFF, USB out)", [
    "1  Amp: solder its header strip, and the 470 uF on the VIN / GND pins (stripe = minus -> GND). Speaker terminals: + / - wires to a 2-pin plug.",
    "2  Wires 26-29: F-F jumpers (or a 4-pin housing) from Pico pins 22-25 to the amp header: 22 -> BCLK, 23 -> GND, 24 -> LRC, 25 -> DIN.",
    "3  Splice: find a reachable stretch of wire 1 (red, buck -> Pico pin 39), >= 2 cm from both ends. Window-strip ~8 mm, wrap wire 25's bare",
    "    end round it, solder, heat-shrink or hot glue over (check for stray strands). Wire 25's female end -> amp VIN.",
    "4  Amp onto its pegs on the deck (back-left), bundle up through the back-left wire pass. Speaker into its cup, plug together.",
])
y = section(y, "Do not trip up", [
    "!* The amp's VIN only from wire 1 (5 V). NEVER the display's feed or anything on the battery side: 7.6-8.4 V kills it (max 5.5 V).",
    "!* Speaker wires are NOT ground: both outputs swing (bridged). Never tie S- to GND, the 470 uF or the chassis.",
    "* 470 uF backwards pops: stripe to GND.   * Pin 27 (GP21) is dead - pins 22-25 end before it; 26 is the left XSHUT, leave it.",
    "* GAIN and SD stay empty (9 dB, mono, always on). If it's too loud later: firmware volume first.",
])
y = section(y, "Checks", [
    "A  Switch off, USB out: beep 25's amp end to Pico pin 39 (beeps), 26's amp end to pin 38 (any GND, beeps), 25 <-> 26: NO beep (the cap may chirp once).",
    "B  Switch on, amp unplugged from the speaker: amp VIN to GND ~5.0 V. Nothing warm. Then plug the speaker.",
    "C  USB in: I play a short quiet 440 Hz beep (I2S: sck GP17, ws GP18, sd GP19). Silent = BCLK / LRC swapped (27 / 28) or the plug.",
])
print("content ends at", y)
fig.savefig("../renders/amp_wiring.png", dpi=100, facecolor=BG)
