# 28 Dec: both ends of every Pico wire. The number at each source = the pin on the new Pico -> ../renders/pico_h_from_to.png
# Sources: power_board_layout.png (as built 28 Nov), make_tof_hub_build.py, make_amp_wiring.py, Waveshare's terminal print, fifi.py TOF_XSHUT
import os
from PIL import Image, ImageDraw, ImageFont
def F(s, w="Regular"): return ImageFont.truetype("/usr/share/fonts/opentype/inter/Inter-%s.otf" % w, s)
BG, CARD, INK, MUT, RED, AMB = "#14171b", "#1f252b", "#eef2f1", "#98a1a8", "#ff6b5b", "#ffb547"
C = dict(red="#e53935", black="#050505", orange="#f57c00", green="#1fa37e", blue="#2f62d8", purple="#a24fc4", yellow="#f2c200", brown="#8f6b55", white="#ffffff", grey="#9a9a9a", none="#cfd6da")
PIN = {1:"none",2:"none",4:"white",5:"grey",8:"none",9:"green",10:"blue",11:"brown",13:"none",16:"yellow",17:"yellow",19:"grey",20:"orange",
       21:"none",22:"green",24:"none",25:"none",32:"none",26:"none",27:"yellow",29:"grey",31:"black",34:"purple",36:"orange",38:"black",39:"red"}
used = []
im = Image.new("RGB", (2600, 2760), BG); d = ImageDraw.Draw(im)
def T(x, y, s, f, c=INK, a="la"): d.text((x, y), s, font=f, fill=c, anchor=a)
def badge(x, y, p, r=30, src=True):
    c = PIN[p]; light = c in ("white", "none", "yellow", "orange", "grey")
    d.ellipse((x - r, y - r, x + r, y + r), fill=C[c], outline="#fff", width=4); T(x, y, str(p), F(int(r * 1.05), "Bold"), "#111" if light else "#fff", "mm")
    if src: used.append(p)
def card(x, y, w, h, t, s=""):
    d.rounded_rectangle((x, y, x + w, y + h), 20, fill=CARD); T(x + 28, y + 20, t, F(36, "Bold")); T(x + 28, y + 68, s, F(25), MUT)
def cross(x, y, r=17): d.line((x-r, y-r, x+r, y+r), fill=RED, width=7); d.line((x-r, y+r, x+r, y-r), fill=RED, width=7)
T(60, 36, "Where every wire starts, and its Pico pin (version 3)", F(58, "Bold"))
T(60, 112, "The number in the circle is the PIN ON THE NEW PICO. Circle colour = the wire's colour; light grey-blue = colour not confirmed.", F(31), MUT)
# --- the Pico, small
T(1300, 172, "NEW PICO, seen from her front: pins up, USB on your right", F(28, "SemiBold"), MUT, "ma")
x1, x2, t, b = 130, 2400, 222, 440; st = 112
d.rounded_rectangle((x1, t, x2, b), 16, fill="#1d6b3a"); d.rectangle((x2 - 40, t + 62, x2 + 60, b - 62), fill="#c4c4c4"); T(x2 + 12, (t + b) // 2, "USB", F(30, "Bold"), "#111", "mm")
for pins, y in ((range(40, 20, -1), t + 48), (range(1, 21), b - 48)):
    for i, p in enumerate(pins):
        x = x2 - 95 - i * st
        if p in PIN: badge(x, y, p, 30, False)
        else:
            T(x, y, str(p), F(26, "SemiBold"), "#8fb59f", "mm")
            if p in (37, 40): cross(x, y, 24)
# --- power board
card(60, 480, 1560, 1010, "POWER BOARD, front face", "As you see it from her front. Her right side is on your left. The top row is the IMU's pins.")
g = 78; ox, oy = 190, 680
X = lambda c: ox + (c - 1) * g
Y = lambda r: oy + (r - 1) * g
d.rectangle((ox - 60, oy - 45, X(18) + 45, Y(10) + 20), fill="#d9bd86")
for r in range(1, 11):
    for c in range(1, 19): d.ellipse((X(c) - 6, Y(r) - 6, X(c) + 6, Y(r) + 6), fill="#f7efe0", outline="#9c8353")
d.line((X(1), Y(2), X(10), Y(2)), fill="#000", width=10); d.line((X(1), Y(3), X(11), Y(3)), fill=C["orange"], width=10)
T(X(12) - 10, Y(2), "ground rail", F(26, "SemiBold"), "#222", "lm"); T(X(12) - 10, Y(3), "3.3 V rail", F(26, "SemiBold"), "#8a4200", "lm")
d.rounded_rectangle((X(1) - 34, Y(4) - 36, X(8) + 36, Y(9) + 36), 10, fill="#b9a274", outline="#333", width=4); T(X(4) + 20, Y(6) + 20, "MOTOR DRIVER", F(32, "Bold"), "#222", "mm"); T(X(4) + 20, Y(7) + 5, "DRV8833", F(26), "#222", "mm")
d.rounded_rectangle((X(12) - 36, Y(4) - 36, X(17) + 36, Y(9) + 36), 10, fill="#9fbb8b", outline="#2e6b32", width=4); T(X(15) - 10, Y(6) + 20, "BUCK (5 V)", F(32, "Bold"), "#1f4a22", "mm")
IMU = {2:"VCC",3:"GND",4:"SCL",5:"SDA",6:"EDA",7:"ECL",8:"AD0",9:"INT",10:"NCS",11:"FSY"}
for c, n in IMU.items():
    T(X(c), Y(1) - 62, n, F(23, "Bold"), INK if c in (2, 4, 5) else MUT, "mm")
    if c not in (2, 4, 5): d.ellipse((X(c) - 13, Y(1) - 13, X(c) + 13, Y(1) + 13), fill="#777")
badge(X(2), Y(1), 36); badge(X(4), Y(1), 27); badge(X(5), Y(1), 34); badge(X(4), Y(2), 38)
for r, n, p in ((4, "IN4", 32), (5, "IN3", 25), (6, "GND", 0), (7, "VCC", 0), (8, "IN2", 24), (9, "IN1", 22)):
    if p: badge(X(8), Y(r), p)
    else: d.ellipse((X(8) - 14, Y(r) - 14, X(8) + 14, Y(r) + 14), fill="#777")
    T(X(8) - 40, Y(r), n, F(26, "Bold"), "#111", "rm")
for r, n in ((4, "EEP"), (9, "ULT")): cross(X(1), Y(r)); T(X(1) + 30, Y(r), n + ": cut, nothing", F(23, "Bold"), "#a01c10", "lm")
for r, n in ((6, "EN"), (7, "IN+"), (8, "GND")): d.ellipse((X(12) - 14, Y(r) - 14, X(12) + 14, Y(r) + 14), fill="#777"); T(X(12) + 26, Y(r), n, F(24), "#223", "lm")
badge(X(12), Y(9), 39); T(X(12) + 40, Y(9), "VO+", F(26, "Bold"), "#111", "lm")
d.line((X(10), Y(5), X(11), Y(5)), fill="#888", width=14); badge(int((X(10) + X(11)) / 2), Y(5), 31)
T(90, 1452, "36 is fixed to the IMU's VCC pin, 38 anywhere on the ground rail, 31 on the bridge between the two resistors (battery sense).", F(24), MUT)
# --- hub
card(1660, 480, 880, 470, "SENSOR HUB, on the deck", "Small board with 4 rows. Trunk wires at the end of the rows.")
for i, (n, p) in enumerate((("3V3", 0), ("GND", 0), ("SCL", 2), ("SDA", 1))):
    y = 640 + i * 72; d.rounded_rectangle((1860, y - 24, 2200, y + 24), 8, fill="#d9bd86")
    for k in range(4): d.rectangle((1925 + k * 75 - 9, y - 9, 1925 + k * 75 + 9, y + 9), fill="#8a6b1d")
    T(1690, y, n, F(30, "Bold"), INK if p else MUT, "lm")
    if p: badge(1830, y, p)
    else: T(2225, y, "goes to the IMU,", F(23), MUT, "lm") if i == 0 else T(2225, y - 30, "not to the Pico", F(23), MUT, "lm")
# --- XSHUT
card(1660, 980, 880, 510, "3 DISTANCE SENSORS: the XSHUT pin", "One wire straight from each sensor. Left / right = HER left / right.")
for i, (n, w, p) in enumerate((("RIGHT corner", "on your left", 26), ("FRONT", "middle, low", 29), ("LEFT corner", "on your right", 21))):
    x = 1690 + i * 282; d.rounded_rectangle((x, 1110, x + 256, 1450), 12, fill="#54308a")
    T(x + 128, 1130, n, F(28, "Bold"), INK, "ma"); T(x + 128, 1168, w, F(22), "#cdb9ef", "ma")
    for k, s in enumerate(("VIN", "GND", "SCL", "SDA", "GPIO1")): T(x + 24, 1206 + k * 32, s, F(22), "#b59fdc")
    T(x + 24, 1396, "XSHUT", F(28, "Bold"), INK, "lm"); badge(x + 200, 1396, p)
# --- amp
card(60, 1530, 1240, 400, "SPEAKER AMP, on the deck (back left)", "Blue board, MAX98357A. Its pins in a row:")
d.rounded_rectangle((100, 1650, 1260, 1890), 14, fill="#25327d")
for i, (n, p) in enumerate((("LRC", 10), ("BCLK", 9), ("DIN", 11), ("GAIN", 0), ("SD", 0), ("GND", 13), ("VIN", -1))):
    x = 185 + i * 165; T(x, 1790, n, F(30, "Bold"), INK if p else MUT, "mm")
    if p > 0: badge(x, 1712, p)
    elif p == 0: d.ellipse((x - 14, 1698, x + 14, 1726), fill="#777")
    else: d.ellipse((x - 18, 1694, x + 18, 1730), fill=C["red"], outline="#fff", width=3); T(x, 1830, "5 V splitter", F(22), AMB, "mm"); T(x, 1858, "not a Pico pin", F(22), AMB, "mm")
# --- display
card(1340, 1530, 1200, 400, "DISPLAY, green plug on its back", "In the order printed on the board. Use the GND between VCC and SDA.")
d.rounded_rectangle((1375, 1650, 2505, 1890), 14, fill="#3a9a46")
for i, (n, p) in enumerate((("VIN", -1), ("GND", -1), ("A", 0), ("B", 0), ("L", 0), ("H", 0), ("VCC", 0), ("GND", 8), ("SDA", 4), ("SCL", 5))):
    x = 1435 + i * 112; T(x, 1790, n, F(28, "Bold"), INK if p else "#bfe3c4", "mm")
    if p > 0: badge(x, 1712, p)
    else: d.ellipse((x - 14, 1698, x + 14, 1726), fill="#1f5c28")
    if p < 0: T(x, 1828, "power", F(22), "#fff2b0", "mm")
T(1435 + 56, 1862, "leave as they are", F(22), "#fff2b0", "mm")
# --- wheels
card(60, 1970, 1240, 380, "4 WHEEL SENSORS", "Yellow at the wheel, other colours at the plug. Right: grey + orange. Left: not confirmed.")
for x, n, a, bb in ((100, "RIGHT wheel (your left)", 19, 20), (690, "LEFT wheel (your right)", 16, 17)):
    d.rounded_rectangle((x, 2090, x + 560, 2310), 14, fill="#2c343b"); T(x + 280, 2110, n, F(30, "Bold"), INK, "ma")
    for k, (l, p) in enumerate((("sensor A", a), ("sensor B", bb))): T(x + 50 + k * 270, 2230, l, F(27), INK, "lm"); badge(x + 208 + k * 270, 2230, p)
# --- rules
card(1340, 1970, 1200, 380, "Before you plug one in", "")
for i, (s, c) in enumerate((("Same number at both ends = right.", INK), ("Red (39) starts at the buck's VO+. It goes on last.", RED), ("Orange (36) starts at the IMU's VCC. Second to last.", AMB),
                            ("Unsure? Beep it: one probe on the plug, one on the source.", INK), ("A and B of one wheel swapped: harmless. Left and right: not.", INK))): T(1375, 2050 + i * 56, "•  " + s, F(29, "SemiBold"), c)
# --- text list by pin
T(60, 2386, "Quick list", F(34, "Bold"))
L = ["1  hub SDA","2  hub SCL","4  display SDA","5  display SCL","8  display GND","9  amp BCLK","10  amp LRC","11  amp DIN","13  amp GND","16  left wheel A","17  left wheel B","19  right wheel A","20  right wheel B",
     "21  left XSHUT","22  driver IN1","24  driver IN2","25  driver IN3","26  right XSHUT","27  IMU SCL","29  front XSHUT","31  battery sense","32  driver IN4","34  IMU SDA","36  IMU VCC (3.3 V)","38  ground rail","39  buck VO+ (5 V)"]
for i, s in enumerate(L): c, r = divmod(i, 6); T(60 + c * 510, 2440 + r * 48, s, F(31, "SemiBold"), RED if s[:2] == "39" else AMB if s[:2] == "36" else INK)
assert sorted(used) == sorted(PIN), (sorted(used), sorted(PIN))
assert sorted(int(s.split()[0]) for s in L) == sorted(PIN)
im.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../renders/pico_h_from_to.png")); print("each of", len(used), "wires drawn exactly once")
