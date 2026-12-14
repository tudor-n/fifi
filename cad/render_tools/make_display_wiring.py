"""fifi - display (head) wiring: power + I2C link to the Pico. Same style as tof_speaker_wiring.png.
Terminal layout from Waveshare's ESP32-S3-Touch-LCD-4 schematic Rev 4.0 (silkscreen page)."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams["font.family"] = "DejaVu Sans"
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle

W, H = 1900, 2900
BG, FG, SUB, DIM, RED, ROW, PCB = "#16181c", "#f0f0f0", "#c8c8c8", "#8a8d93", "#f26464", "#22252a", "#1e7a3c"
TEAL, FREE = "#7ff0dc", "#6fb6ff"
C = {"red": "#e84040", "black": "#111111", "orange": "#f07818", "purple": "#a070e0", "yellow": "#e8c020",
     "white": "#ffffff", "grey": "#9a9a9a", "pink": "#f080b0", "cyan": "#30c8d8", "green": "#38a048",
     "blue": "#2f78d8", "brown": "#a8703c"}

fig = plt.figure(figsize=(W / 100, H / 100), dpi=100)
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, W); ax.set_ylim(H, 0); ax.axis("off")
fig.patch.set_facecolor(BG)


def T(x, y, s, size=14, color=FG, weight="normal", ha="left", va="baseline", **kw):
    ax.text(x, y, s, fontsize=size, color=color, fontweight=weight, ha=ha, va=va, **kw)


def num(x, y, n, col, r=13, dim=False):
    ax.add_patch(Circle((x, y), r, facecolor=col, edgecolor="#666" if dim else "#fff", lw=1.6,
                        alpha=0.35 if dim else 1, zorder=5))
    tc = "#111" if col in (C["white"], C["yellow"], C["cyan"], C["grey"], C["pink"]) else "#fff"
    ax.text(x, y + 1, str(n), fontsize=11, color=tc, fontweight="bold", ha="center", va="center",
            alpha=0.45 if dim else 1, zorder=6)


# ---------------------------------------------------------------- title
T(40, 58, "fifi - display (head) wiring: power + I2C link to the Pico  (13 Dec)", 30, weight="bold")
T(40, 92, "Adds wires 30-34. Wires 1-16 (pico_wiring.png) and 21-29 (tof_speaker_wiring.png) are drawn faint. Board: Waveshare ESP32-S3-Touch-LCD-4.", 15, SUB)
T(40, 118, "The head is the I2C MASTER (its own bus: touch, clock, IO chip); the Pico joins that bus as a listener on its 2nd I2C port (I2C1, GP2/GP3).", 15, SUB)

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
       16: (13, "yellow"), 17: (14, "yellow"), 19: (15, "yellow"), 20: (16, "yellow"),
       26: (21, "white"), 29: (22, "grey"), 21: (23, "pink"), 32: (24, "cyan"),
       22: (27, "green"), 24: (28, "blue"), 25: (29, "brown")}
new = {3: (34, "black"), 4: (32, "white"), 5: (33, "grey")}
dead = {14, 15, 27}
free = {1, 2, 34}

for row, pins, names, ypin, ynum in (("b", back, gp_back, by0 + 30, by0 + 52), ("f", front, gp_front, by1 - 30, by1 - 52)):
    for i, (p, nm) in enumerate(zip(pins, names)):
        x = px(i)
        if p in new:
            fc, ec, lab, lw = "#3fd0b8", "#fff", TEAL, 2
        elif p in dead:
            fc, ec, lab, lw = "#7a3434", RED, RED, 1.5
        elif p in free:
            fc, ec, lab, lw = "#2a4a70", FREE, FREE, 2
        elif p in old:
            fc, ec, lab, lw = "#d8b030", "#a08020", "#dddddd", 1
        else:
            fc, ec, lab, lw = "#8a8a8a", "#666", "#888", 1
        ax.add_patch(Rectangle((x - 8, ypin - 8), 16, 16, facecolor=fc, edgecolor=ec, lw=lw, zorder=3))
        T(x, ynum + 5 if row == "b" else ynum + 4, str(p), 11, FG if (p in new or p in old or p in free) else DIM,
          "bold" if p in new else "normal", ha="center", va="center")
        yl, vtop = (by0 - 10, "bottom") if row == "b" else (by1 + 10, "top")
        T(x, yl, nm, 11.5, lab, "bold" if (p in new or p in free) else "normal", ha="center", va=vtop, rotation=90)
        yn = 330 if row == "b" else 860
        if p in new:
            num(x, yn, new[p][0], C[new[p][1]], r=15)
        elif p in old:
            num(x, yn, old[p][0], C[old[p][1]], r=12, dim=True)
        elif p in dead:
            T(x, yn + 8, "X", 20, RED, "bold", ha="center", va="center")
        elif p in free:
            T(x, yn + 6, "free", 11, FREE, "bold", ha="center", va="center")
T(bx1 + 30, 300, "NEW on the front row:", 13.5, TEAL, "bold")
for k, s in enumerate(["pin 3 = 34 (GND)", "pin 4 = 32 (SDA, GP2)", "pin 5 = 33 (SCL, GP3)",
                       "pins 6 + 7 right next door are", "the IMU bus (wires 10, 11):", "count twice before plugging"]):
    T(bx1 + 30, 324 + k * 22, s, 12.5, SUB)
T(bx1 + 30, 480, "X = dead pins", 13.5, RED, "bold")
T(bx1 + 30, 502, "14, 15, 27 (GP10, GP11, GP21)", 12.5, RED)
T(bx1 + 30, 546, "blue = still free", 13.5, FREE, "bold")
T(bx1 + 30, 568, "pins 1, 2, 34 (GP0, GP1, GP28)", 12.5, FREE)
T(bx1 + 30, 612, "faint = already wired or", 12.5, DIM)
T(bx1 + 30, 632, "planned (1-16, 21-29)", 12.5, DIM)

# ---------------------------------------------------------------- PIN BUDGET
T(40, 940, "PIN BUDGET - all 26 GPIOs on the header (GP23/24/25/29 are inside the Pico: power mode, USB sense, LED, VSYS reading)", 19, weight="bold")
budget = [
    ("GP0", 1, "free (spare)", FREE), ("GP1", 2, "free (spare)", FREE),
    ("GP2", 4, "head I2C SDA - NEW wire 32", TEAL), ("GP3", 5, "head I2C SCL - NEW wire 33", TEAL),
    ("GP4", 6, "IMU + ToF SDA (wire 10)", SUB), ("GP5", 7, "IMU + ToF SCL (wire 11)", SUB),
    ("GP6", 9, "motor L (wire 4)", SUB), ("GP7", 10, "motor L (wire 5)", SUB),
    ("GP8", 11, "motor R (wire 6)", SUB), ("GP9", 12, "motor R (wire 7)", SUB),
    ("GP10", 14, "DEAD", RED), ("GP11", 15, "DEAD", RED),
    ("GP12", 16, "encoder (wire 13)", SUB),
    ("GP13", 17, "encoder (wire 14)", SUB), ("GP14", 19, "encoder (wire 15)", SUB),
    ("GP15", 20, "encoder (wire 16)", SUB), ("GP16", 21, "XSHUT front ToF (23) - freed by no button", SUB),
    ("GP17", 22, "I2S BCLK, amp (27)", SUB), ("GP18", 24, "I2S LRC, amp (28)", SUB),
    ("GP19", 25, "I2S DIN, amp (29)", SUB), ("GP20", 26, "XSHUT left ToF (21)", SUB),
    ("GP21", 27, "DEAD", RED), ("GP22", 29, "XSHUT right ToF (22)", SUB),
    ("GP26", 31, "battery voltage (wire 12)", SUB), ("GP27", 32, "XSHUT rear ToF (24) - reserved", SUB),
    ("GP28", 34, "free (can read volts) - v2 dock sense", FREE),
]
for k, (gp, pin, job, col) in enumerate(budget):
    cx, cy = (40 if k < 13 else 970), 985 + (k % 13) * 30
    if (k % 13) % 2 == 0:
        ax.add_patch(Rectangle((cx - 10, cy - 20), 900, 30, facecolor=ROW, edgecolor="none"))
    T(cx, cy, gp, 13.5, FG, "bold")
    T(cx + 80, cy, f"pin {pin}", 13, DIM)
    T(cx + 170, cy, job, 13.5, col, "bold" if col in (TEAL, FREE, RED) else "normal")
T(40, 1395, "Total: 20 used or planned, 3 dead, 3 free (GP0, GP1, GP28). Enough for v1 and the v2 dock sense; GP27 frees up too if the rear sensor never comes.", 14.5, FG, "bold")

# ---------------------------------------------------------------- DISPLAY TERMINAL
T(40, 1470, "DISPLAY BOARD - the green 10-pin plug-in terminal (3.5 mm) on its back. Fifi has the display UPSIDE DOWN: the terminal is at the TOP", 19, weight="bold")
T(40, 1496, "Drawn the way the print reads (Rev 4.0). The green plug pulls off the board: the wires stay screwed in it, so it's also how you unplug the head", 13.5, SUB)
T(40, 1518, "to take the shell off. Go by the white print on YOUR board.", 13.5, SUB)
tx0, ty0, pw = 170, 1600, 120
groups = [("DC 7-36V", ["VIN", "GND"]), ("RS485", ["A", "B"]), ("CAN", ["L", "H"]), ("I2C", ["VCC", "GND", "SDA", "SCL"])]
wires_on = {0: (30, "red"), 1: (31, "black"), 7: (34, "black"), 8: (32, "white"), 9: (33, "grey")}
ax.add_patch(FancyBboxPatch((tx0 - 30, ty0 - 70), 10 * pw + 60, 230, boxstyle="round,pad=0,rounding_size=10",
                            facecolor=PCB, edgecolor="#2a9a50", lw=2))
k = 0
for g, (gname, pins) in enumerate(groups):
    gx0 = tx0 + k * pw
    T(gx0 + len(pins) * pw / 2, ty0 - 40, gname, 15, "#fff", "bold", ha="center")
    for j, nm in enumerate(pins):
        x = tx0 + k * pw + pw / 2
        used = k in wires_on
        ax.add_patch(Rectangle((x - pw / 2 + 6, ty0), pw - 12, 90, facecolor="#2fa050" if used else "#257a40",
                               edgecolor="#fff" if used else "#3a8a55", lw=2 if used else 1))
        ax.add_patch(Circle((x, ty0 + 30), 16, facecolor="#c8c8c8", edgecolor="#777", lw=1.5))
        ax.plot([x - 10, x + 10], [ty0 + 30, ty0 + 30], color="#555", lw=2.5)
        T(x, ty0 + 78, nm, 14, "#fff", "bold", ha="center")
        if used:
            n, col = wires_on[k]
            ax.plot([x, x], [ty0 + 90, ty0 + 200], color=C[col] if col != "black" else "#555", lw=5, zorder=2)
            num(x, ty0 + 212, n, C[col], r=17)
        else:
            T(x, ty0 + 150, "empty", 12, DIM, ha="center")
        k += 1
    if g < 3:
        xs = tx0 + k * pw
        ax.plot([xs, xs], [ty0 - 60, ty0 + 150], color="#bfe8c8", lw=1.5, ls=":")
# I2C voltage jumper
jx, jy = tx0 + 10 * pw + 70, ty0 - 60
ax.add_patch(FancyBboxPatch((jx, jy), 250, 210, boxstyle="round,pad=0,rounding_size=10", facecolor=PCB,
                            edgecolor="#2a9a50", lw=2))
T(jx + 125, jy + 30, "I2C voltage jumper", 13.5, "#fff", "bold", ha="center")
T(jx + 125, jy + 52, "(H3, beside the terminal)", 11.5, "#d0f0d8", ha="center")
for i, lab in enumerate(["5V", "", "3V3"]):
    xx = jx + 65 + i * 60
    ax.add_patch(Rectangle((xx - 9, jy + 100), 18, 18, facecolor="#d8b030", edgecolor="#a08020"))
    T(xx, jy + 92, lab, 13, "#fff", "bold", ha="center")
ax.add_patch(Rectangle((jx + 65 + 60 - 22, jy + 93), 60 + 44, 32, facecolor="none", edgecolor=TEAL, lw=3, zorder=4))
T(jx + 125, jy + 160, "jumper on 3V3", 15, TEAL, "bold", ha="center")
T(jx + 125, jy + 184, "(check: step C)", 12, SUB, ha="center")
T(tx0, ty0 + 262, "30 / 31 = power from the battery side (after the switch).  32 / 33 / 34 = the link to the Pico.  "
  "RS485, CAN and I2C VCC stay EMPTY.", 14, FG, "bold")
T(tx0, ty0 + 288, "I2C VCC is the board's own 3.3 V OUT: the Pico has its own 3.3 V, never join them.", 13.5, SUB)

# ---------------------------------------------------------------- WIRE TABLE
ty = 1950
T(40, ty, "Every NEW wire", 22, weight="bold")
hdr = [("#", 50), ("Signal", 100), ("From", 330), ("To", 900), ("Pico pin", 1230), ("Name", 1350), ("Dupont colour (suggested)", 1460)]
for s, x in hdr:
    T(x, ty + 36, s, 14, "#bbbbbb", "bold")
rows = [
    (30, "red", "Head power +", "buck IN+ pin top, C12 R7 (battery, after switch)", "terminal DC 7-36V: VIN", "-", "-", "red"),
    (31, "black", "Head power GND", "buck GND pin top, C12 R8 (with wire 26)", "terminal DC 7-36V: GND", "-", "-", "black"),
    (32, "white", "Head I2C SDA", "terminal I2C: SDA", "Pico", "pin 4", "GP2", "white"),
    (33, "grey", "Head I2C SCL", "terminal I2C: SCL", "Pico", "pin 5", "GP3", "grey"),
    (34, "black", "Head I2C GND", "terminal I2C: GND", "Pico", "pin 3", "GND", "black (tape it '34')"),
]
y = ty + 70
for i, r in enumerate(rows):
    if i % 2 == 0:
        ax.add_patch(Rectangle((30, y - 22), 1840, 34, facecolor=ROW, edgecolor="none"))
    num(50, y - 5, r[0], C[r[1]], r=13)
    T(100, y, r[2], 14, FG, "bold"); T(330, y, r[3], 13.5, SUB); T(900, y, r[4], 13.5, SUB)
    T(1230, y, r[5], 14, FG, "bold"); T(1350, y, r[6], 13.5, SUB); T(1460, y, r[7], 13.5, SUB)
    y += 34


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


y = section(y + 30, "Wire + steps (cells OUT, shell off)", [
    "Wire: Dupont jumpers cut in half, like 1-16 (~26 AWG is fine for the head's ~0.3 A). Terminal end: strip 5 mm, twist, NO solder, screw it in.",
    "1  Check the I2C jumper (H3) is on 3V3. Pull the green plug off the display board.",
    "2  Screw 30 into VIN, 31 into the GND beside it (DC 7-36V). Screw 34 / 32 / 33 into the I2C GND / SDA / SCL. Tug each one.",
    "3  Board ends: 30 on top of the buck IN+ pin (C12 R7), 31 on top of the buck GND pin (C12 R8, next to wire 26). Quick joints.",
    "4  Pico ends (female): 34 -> pin 3, 32 -> pin 4, 33 -> pin 5. Leave ~5 cm slack so the shell lifts off before the plug comes out.",
])
y = section(y, "Do not trip up", [
    "!* 30 goes in VIN (DC 7-36V), NEVER in the I2C VCC terminal: 8 V there kills the display board.",
    "!* Jumper on 5V = 5 V on GP2 / GP3: kills those Pico pins. Measure (step C) before 32 / 33 touch the Pico.",
    "* 32 / 33 on pins 4 / 5, NOT 6 / 7 (wires 10 / 11, the IMU bus) right next to them.",
    "* The head runs on 7 V and up. Near empty (~6.9 V) it may reset: she stops driving there anyway. Dim or rebooting screen = charge her.",
    "* Flashing the display over its USB-C with the robot switched off is fine.",
])
y = section(y, "Checks, in this order", [
    "A  Cells out. Beep 30, 31 end to end. NO beep 30 <-> 31, nor 32 <-> 33, nor 32 / 33 <-> 34.",
    "B  Plug OFF the display, cells in, switch on: 30 <-> 31 at the plug = battery voltage (7-8.4 V). Switch off.",
    "C  Plug ON, 32-34 NOT on the Pico yet, switch on: the screen lights. At the female ends: 32 -> 34 and 33 -> 34 read ~3.3 V.",
    "    ~5 V = jumper on 5V: switch off and move it. Anything over 3.6 V never goes on the Pico.",
    "D  Switch off, plug 32-34 on the Pico. Firmware next: the Pico answers at address 0x42 (after a scan of the head's bus).",
])
y = section(y, "ESP32-WROOM stand-in (until the display is in)", [
    "Same 3 wires: any 2 WROOM pins (GPIO21 = SDA, GPIO22 = SCL) + GND -> Pico pins 4 / 5 / 3, plus 2 x 4.7 kOhm pull-ups from SDA",
    "  and SCL to the WROOM's 3V3 (the WROOM has none; the display board has its own). Power the WROOM from its USB. Same Pico code for both.",
])
print("content ends at", y)
fig.savefig("../renders/display_wiring.png", dpi=100, facecolor=BG)
