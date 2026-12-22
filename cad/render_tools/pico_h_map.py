# Wire map for the Pico H mounted chip-DOWN (22 Dec) -> ../renders/pico_h_wiring.png
from PIL import Image, ImageDraw, ImageFont
I = "/usr/share/fonts/opentype/inter/Inter-%s.otf"
def F(s, w="Regular"): return ImageFont.truetype(I % w, s)
BG, INK, MUT, RED, TEAL, AMB, CARD = "#14171b", "#eef2f1", "#98a1a8", "#ff6b5b", "#2ec4b6", "#ffb547", "#1f252b"
COL = dict(red="#e53935", black="#0b0b0b", orange="#f57c00", green="#2e8b3d", blue="#1e6fd6", purple="#a468d8", yellow="#e8b800",
           brown="#a9713d", white="#ffffff", grey="#8c8c8c", pink="#f48fb1")
GP = {1:"GP0",2:"GP1",3:"GND",4:"GP2",5:"GP3",6:"GP4",7:"GP5",8:"GND",9:"GP6",10:"GP7",11:"GP8",12:"GP9",13:"GND",14:"GP10",15:"GP11",16:"GP12",
      17:"GP13",18:"GND",19:"GP14",20:"GP15",21:"GP16",22:"GP17",23:"GND",24:"GP18",25:"GP19",26:"GP20",27:"GP21",28:"GND",29:"GP22",30:"RUN",
      31:"GP26",32:"GP27",33:"AGND",34:"GP28",35:"VREF",36:"3V3",37:"3V3_EN",38:"GND",39:"VSYS",40:"VBUS"}
# pin: (tape label, what, colour planned)
W = {38:("GND","Ground","black"), 8:("D-GND","Display ground (now on 3, 8 or 33: put it on 8)","black"), 23:("A-GND","Speaker amp ground","black"),
     1:("T-SDA","Distance sensors, data","purple"), 2:("T-SCL","Distance sensors, clock","yellow"),
     4:("D-SDA","Display, data (unplugged now)","white"), 5:("D-SCL","Display, clock (unplugged now)","grey"),
     6:("I-SDA","IMU, data","purple"), 7:("I-SCL","IMU, clock","yellow"),
     9:("ML1","Left motor 1","green"), 10:("ML2","Left motor 2","green"), 11:("MR1","Right motor 1","blue"), 12:("MR2","Right motor 2","blue"),
     16:("LA","Left wheel sensor A","yellow"), 17:("LB","Left wheel sensor B","yellow"), 19:("RA","Right wheel sensor A","yellow"), 20:("RB","Right wheel sensor B","yellow"),
     21:("XF","Front distance sensor, XSHUT","pink"), 26:("XR","Right corner sensor, XSHUT","white"), 29:("XL","Left corner sensor, XSHUT","grey"),
     22:("BCLK","Speaker amp BCLK","green"), 24:("LRC","Speaker amp LRC","blue"), 25:("DIN","Speaker amp DIN","brown"),
     31:("BAT","Battery sense","brown"), 36:("3V3","3.3 V out to the sensors","orange"), 39:("5V","5 V supply","red")}
im = Image.new("RGB", (1900, 2700), BG); d = ImageDraw.Draw(im)
def T(x, y, s, f=F(26), c=INK, a="la"): d.text((x, y), s, font=f, fill=c, anchor=a)
T(50, 36, "fifi: wires on the new Pico H", F(54, "Bold"))
T(50, 106, "Seen from ABOVE, display towards you, so her LEFT is on your right. The USB end stays on her LEFT, as now.", F(27), MUT)
def rot(x, y, s, f, c, up):
    b = Image.new("L", (int(f.getlength(s)) + 4, f.size + 10)); ImageDraw.Draw(b).text((2, 2), s, font=f, fill=255); b = b.rotate(90, expand=True)
    im.paste(c, (int(x - b.width / 2), int(y - b.height if up else y)), b)
def board(y, back, front, title, sub, new):
    T(50, y, title, F(36, "Bold"), TEAL if new else MUT); T(50, y + 48, sub, F(25), INK if new else MUT)
    T(950, y + 100, "back: power board side", F(22), MUT, "ma")
    x1, x2, t = 130, 1720, y + 330; b = t + 250
    d.rounded_rectangle((x1, t, x2, b), 14, fill="#1d6b3a" if new else "#24382c")
    d.rectangle((x2 - 40, t + 78, x2 + 36, b - 78), fill="#c4c4c4" if new else "#666", outline="#eee" if new else "#777", width=2)
    T(x2 - 2, (t + b) // 2, "USB", F(20, "Bold"), "#111", "mm")
    T((x1 + x2) // 2, (t + b) // 2, "plain underside up (GP names printed on it); chip, USB and BOOTSEL face DOWN" if new else "chip side up", F(24, "SemiBold"), "#d8f3e2" if new else MUT, "mm")
    for pins, top in ((back, 1), (front, 0)):
        for i, p in enumerate(pins):
            x = x2 - 62 - i * 77; py = t + 24 if top else b - 24; w = W.get(p)
            col = COL[w[2]] if w else ("#454b50")
            d.rectangle((x - 12, py - 12, x + 12, py + 12), fill=col, outline="#fff" if w else "#5a6166", width=2)
            T(x, py + (30 if top else -30), str(p), F(21, "Bold"), INK if w else "#7d868c", "mm")
            hot = p in (36, 39)
            s = w[0] if w else ("x" if p in (37, 40) else "")
            rot(x, t - 10 if top else b + 10, s, F(27, "Bold") if new else F(23), RED if hot or s == "x" else (INK if new else MUT), top)
    T(950, b + 118, "front: display side", F(22), MUT, "ma")
board(160, range(1, 21), range(40, 20, -1), "NOW: the old Pico", "Pins 1-20 are at the back.", False)
board(880, range(40, 20, -1), range(1, 21), "NEW: the Pico H, upside down",
      "The two rows have swapped sides. Same pin numbers, same distance from the USB end. x = leave empty.", True)
y = 1610
d.rounded_rectangle((50, y, 1850, y + 122), 16, fill="#3a1d1b", outline=RED, width=3)
T(76, y + 16, "Never plug a wire back into the SPOT it came from. Go by the pin number.", F(31, "Bold"), RED)
T(76, y + 64, "Where the red 5 V wire sits now, the new Pico has pin 2 (GP1): 5 V there kills it. Where orange 3V3 sat, it has pin 5 (GP3).", F(26))
y += 150
T(50, y, "Every wire, in the order to plug them", F(34, "Bold")); T(50, y + 46, "Colours are the planned ones and may differ on yours: trust the tape label, not the colour.", F(24), MUT)
order = [38, 8, 23, 6, 7, 1, 2, 4, 5, 16, 17, 19, 20, 21, 26, 29, 22, 24, 25, 31, 9, 10, 11, 12, 36, 39]
y += 96
for i, p in enumerate(order):
    c, r = divmod(i, 13); x = 50 + c * 910; yy = y + r * 44; l, what, col = W[p]
    d.rounded_rectangle((x, yy, x + 890, yy + 39), 7, fill=CARD if r % 2 == 0 else BG)
    d.ellipse((x + 12, yy + 9, x + 34, yy + 31), fill=COL[col], outline="#fff", width=2)
    T(x + 50, yy + 20, l, F(24, "Bold"), RED if p in (36, 39) else INK, "lm")
    T(x + 160, yy + 20, "pin %d" % p, F(25, "Bold"), TEAL, "lm"); T(x + 255, yy + 20, GP[p], F(22), MUT, "lm"); T(x + 345, yy + 20, what, F(23), INK, "lm")
y += 13 * 44 + 26
for s, c in (("Empty: 3, 13, 18, 28, 33 (spare grounds), 14, 15, 27, 30, 32, 34, 35. Never use 37 and 40.", INK),
             ("White and grey from the motor driver (EEP, ULT) stay taped off, never on the Pico: EEP carries about 6.7 V.", RED),
             ("Do it with the switch OFF, charger and both USB cables out. Orange and red go on LAST, after the meter checks in PICO_H_SWAP.md.", INK)):
    T(50, y, s, F(26, "SemiBold"), c); y += 42
im.crop((0, 0, 1900, y + 30)).save("../renders/pico_h_wiring.png")
# self-check: 26 wires, all placed once, same as the firmware's pins
assert len(W) == len(set(order)) == len(order) == 26 and set(order) == set(W)
