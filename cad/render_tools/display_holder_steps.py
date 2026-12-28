# usage: display_holder_steps.py <folder with a2.png b.png c.png from display_holder_steps.scad>
import sys, os, math
from PIL import Image, ImageDraw, ImageFont
S = sys.argv[1]
F = lambda s, w="SemiBold": ImageFont.truetype("/usr/share/fonts/opentype/inter/Inter-%s.otf" % w, s)
INK, BG = "#16191d", "#f8f8f8"
W = Image.new("RGB", (1500, 3 * 1270 + 20), BG); d = ImageDraw.Draw(W)
def arrow(a, b, c="#d6202a", w=12):
    d.line((*a, *b), fill=c, width=w); t = math.atan2(b[1] - a[1], b[0] - a[0])
    d.polygon([(b[0] + 26 * math.cos(t), b[1] + 26 * math.sin(t))] + [(b[0] + 30 * math.cos(t + k), b[1] + 30 * math.sin(t + k)) for k in (2.0, -2.0)], fill=c)
def lab(x, y, s, c=INK, f=30):
    for i, l in enumerate(s.split("\n")): d.text((x, y + i * (f + 8)), l, font=F(f), fill=c)
def step(n, img, title, sub):
    y = (n - 1) * 1270 + 20; im = Image.open(os.path.join(S, img)).convert("RGB").crop((0, 70, 1500, 1090)); W.paste(im, (0, y + 210))
    d.ellipse((40, y + 16, 124, y + 100), fill=INK); d.text((82, y + 58), str(n), font=F(50, "Bold"), fill="#fff", anchor="mm")
    d.text((150, y + 14), title, font=F(50, "Bold"), fill=INK)
    for i, l in enumerate(sub): d.text((150, y + 84 + i * 44), l, font=F(32, "Regular"), fill="#454c54")
    if n > 1: d.line((40, y - 12, 1460, y - 12), fill="#c9ced3", width=3)
    return y + 140                                   # add to a pixel y of the render
o = step(1, "a2.png", "Around the display (seen from her front)", ["Orange and blue = the new pieces. Green = the frame you already had.", "The halves come in from the sides, the frame from behind, then 4 screws."])
arrow((400, o + 560), (510, o + 560)); arrow((1130, o + 640), (1040, o + 640))
lab(40, o + 985, "ORANGE, on YOUR LEFT: the one with the extra square window (for the USB-C plug)", "#c65f00"); lab(1130, o + 800, "BLUE, on YOUR RIGHT:\nno square window", "#1c66b0")
lab(640, o + 905, "Short arms with a round post underneath = bottom"); lab(880, o + 120, "terminal at the top")
o = step(2, "b.png", "Onto the towers", ["The slot at the back of each half slides over a tower.", "Push it back while holding it about 3 mm high, then let it down."])
arrow((655, o + 560), (600, o + 560)); arrow((655, o + 700), (655, o + 770))
lab(500, o + 285, "tower")
o = step(3, "c.png", "2 screws in each tower, from the outside", ["First slide it on, mark the 4 holes on the towers, take it off, drill them 3.2 mm.", "Then slide it on again and put in the 4 screws (all 8 screws are M3x10)."])
W.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../renders/display_holder_steps.png")); print(W.size)
