# 28 Dec: the one picture to wire the Pico H from (new position only, colours as seen in the owner's photo) -> ../renders/pico_h_plug.png
import os
from PIL import Image, ImageDraw, ImageFont
def F(s, w="Regular"): return ImageFont.truetype("/usr/share/fonts/opentype/inter/Inter-%s.otf" % w, s)
BG, INK, MUT, RED, AMB = "#14171b", "#eef2f1", "#98a1a8", "#ff6b5b", "#ffb547"
COL = dict(red="#e53935", black="#050505", orange="#f57c00", green="#1fa37e", blue="#2f62d8", purple="#a24fc4", yellow="#f2c200", brown="#8f6b55", white="#ffffff", grey="#9a9a9a")
GP = {1:"GP0",2:"GP1",3:"GND",4:"GP2",5:"GP3",6:"GP4",7:"GP5",8:"GND",9:"GP6",10:"GP7",11:"GP8",12:"GP9",13:"GND",14:"GP10",15:"GP11",16:"GP12",17:"GP13",18:"GND",19:"GP14",20:"GP15",
      21:"GP16",22:"GP17",23:"GND",24:"GP18",25:"GP19",26:"GP20",27:"GP21",28:"GND",29:"GP22",30:"RUN",31:"GP26",32:"GP27",33:"AGND",34:"GP28",35:"VREF",36:"3V3",37:"3V3_EN",38:"GND",39:"VSYS",40:"VBUS"}
W = {1:("Sensors SDA",0),2:("Sensors SCL",0),4:("Display SDA","white"),5:("Display SCL","grey"),8:("Display GND",0),
     9:("Speaker BCLK","green"),10:("Speaker LRC","blue"),11:("Speaker DIN","brown"),13:("Speaker GND",0),16:("Left wheel A","yellow"),17:("Left wheel B","yellow"),19:("Right wheel A","grey"),20:("Right wheel B","orange"),
     21:("Left XSHUT",0),22:("Motor IN1","green"),24:("Motor IN2",0),25:("Motor IN3",0),32:("Motor IN4",0),26:("Right XSHUT",0),27:("IMU SCL","yellow"),29:("Front XSHUT","grey"),34:("IMU SDA","purple"),31:("Battery sense","black"),
     36:("3V3: 2nd last","orange"),38:("GND","black"),39:("5V: LAST","red")}
im = Image.new("RGB", (2600, 1560), BG); d = ImageDraw.Draw(im)
def T(x, y, s, f, c=INK, a="la"): d.text((x, y), s, font=f, fill=c, anchor=a)
def rot(x, y, s, f, c, up):
    b = Image.new("L", (int(f.getlength(s)) + 6, f.size + 14)); ImageDraw.Draw(b).text((3, 3), s, font=f, fill=255); b = b.rotate(90, expand=True)
    im.paste(c, (int(x - b.width / 2), int(y - b.height if up else y)), b)
T(60, 40, "Wiring the new Pico H", F(60, "Bold"))
T(60, 118, "You look at her from the FRONT (display side), from above. Pins up, chip down. USB is on your RIGHT (her left).", F(32), MUT)
x1, x2, t, b, step = 110, 2430, 640, 960, 114
T(1270, 190, "BACK ROW (towards the battery)", F(30, "SemiBold"), MUT, "ma"); T(1270, 1375, "FRONT ROW (towards the display, nearest to you)", F(30, "SemiBold"), MUT, "ma")
d.rounded_rectangle((x1, t, x2, b), 18, fill="#1d6b3a")
d.rectangle((x2 - 60, t + 100, x2 + 60, b - 100), fill="#c4c4c4", outline="#eee", width=3); T(x2, (t + b) // 2, "USB", F(34, "Bold"), "#111", "mm")
T(1230, (t + b) // 2, "Count from the USB end", F(34, "SemiBold"), "#d8f3e2", "mm")
for pins, top in ((range(40, 20, -1), 1), (range(1, 21), 0)):
    for i, p in enumerate(pins):
        x = x2 - 100 - i * step; py = t + 34 if top else b - 34; w = W.get(p); s = -1 if top else 1; ye = (t if top else b) + s * 84
        if w:
            c = COL.get(w[1])
            if c:
                d.line((x, py, x, ye), fill="#ffffff" if w[1] == "black" else c, width=22); d.line((x, py, x, ye), fill=c, width=16)
            else:
                for q in range(0, abs(ye - py), 18): d.line((x, py + s * q, x, py + s * (q + 9)), fill="#cfd6da", width=10)
            d.rectangle((x - 17, py - 17, x + 17, py + 17), fill=c or "#cfd6da", outline="#fff", width=3)
            rot(x, ye + s * 14, w[0], F(38, "Bold"), RED if p == 39 else AMB if p == 36 else INK, top)
        else:
            d.rectangle((x - 17, py - 17, x + 17, py + 17), fill="#1a3324", outline="#5f8a70", width=2)
            if p in (37, 40): d.line((x - 15, py - 15, x + 15, py + 15), fill=RED, width=6); d.line((x - 15, py + 15, x + 15, py - 15), fill=RED, width=6); rot(x, ye + s * 14, "NOTHING", F(32, "Bold"), RED, top)
        T(x, py - s * 42, str(p), F(30, "Bold"), INK if w else "#8fb59f", "mm"); T(x, py - s * 74, GP[p], F(22, "SemiBold"), INK if w else "#8fb59f", "mm")
T(60, 1440, "VERSION 3: motors and speaker traded. Solid line = known colour.   Dashed = colour not confirmed.   Dark green square = leave empty.   Orange 3V3, then red, go on last.", F(29))
T(60, 1490, "Old habit to avoid: where red used to sit there is now pin 2 (GP1). 5 V there kills the Pico.", F(31, "Bold"), RED)
im.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../renders/pico_h_plug.png"))
