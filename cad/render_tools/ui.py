# fifi screen UIs (from the owner's face & overlay designs), drawn at 1920 px (panel is 480 px)
from PIL import Image, ImageDraw, ImageFont
import math
S = 1920; k = S / 480
BG = (30, 30, 31); CARD = (44, 45, 47); WHITE = (242, 242, 240); GREY = (150, 150, 152)
EYE = (234, 246, 244); TEAL = (52, 196, 176); AMBER = (240, 168, 48)
F = '/usr/share/fonts/opentype/inter/'
def font(w, px): return ImageFont.truetype(F + {'r': 'Inter-Regular.otf', 'm': 'Inter-Medium.otf', 's': 'Inter-SemiBold.otf', 'b': 'Inter-Bold.otf'}[w], int(px * k))
def P(*v): return [int(x * k) for x in v]
def canvas(): im = Image.new('RGB', (S, S), BG); return im, ImageDraw.Draw(im)
def eyes(d, cx, cy, w, h, gap, col=EYE):
    for sx in (-1, 1): d.ellipse(P(cx + sx * gap / 2 - w / 2, cy - h / 2, cx + sx * gap / 2 + w / 2, cy + h / 2), fill=col)
def half_eyes(d, cx, cy, w, h, gap):   # lower halves (looking down, half size)
    for sx in (-1, 1):
        x0 = cx + sx * gap / 2 - w / 2
        d.pieslice(P(x0, cy - h, x0 + w, cy + h), 0, 180, fill=EYE)
def label(d, xy, t, f, col, anchor='la'): d.text(P(*xy), t, font=f, fill=col, anchor=anchor)

def idle():
    im, d = canvas(); eyes(d, 240, 236, 92, 168, 118); return im
def where_to():
    im, d = canvas()
    label(d, (26, 24), 'fifi', font('s', 17), WHITE)
    half_eyes(d, 240, 62, 64, 52, 82)
    rows = [('My seat', '20 s'), ('Desk 2 front', '55 s'), ('Arm desk', '1 min')]
    for i, (a, b) in enumerate(rows):
        y = 150 + i * 104
        d.rounded_rectangle(P(22, y, 458, y + 92), radius=int(14 * k), fill=CARD)
        label(d, (48, y + 46), a, font('s', 30), WHITE, 'lm'); label(d, (432, y + 46), b, font('r', 19), GREY, 'rm')
    return im
def status():
    im, d = canvas()
    label(d, (26, 24), 'fifi', font('s', 17), WHITE)
    eyes(d, 404, 74, 44, 70, 54)
    label(d, (24, 196), '82', font('b', 150), WHITE, 'ls'); label(d, (214, 196), '%', font('m', 48), GREY, 'ls')
    label(d, (30, 236), 'Charging', font('m', 24), TEAL, 'lm')
    d.rounded_rectangle(P(22, 282, 458, 458), radius=int(14 * k), fill=CARD)
    for i, (a, b, dot) in enumerate([('Bottle', 'None', False), ('Lift', 'Ready', True), ('Safety', 'All good', True)]):
        y = 312 + i * 58
        label(d, (46, y), a, font('r', 22), GREY, 'lm'); label(d, (434, y), b, font('m', 22), WHITE, 'rm')
        if dot:
            tw = d.textlength(b, font=font('m', 22)) / k
            d.ellipse(P(434 - tw - 22, y - 5, 434 - tw - 12, y + 5), fill=TEAL)
        if i < 2: d.line(P(46, y + 29, 434, y + 29), fill=(58, 59, 61), width=int(1.5 * k))
    return im
def delivery():
    im, d = canvas()
    # countdown ring round the panel edge: done part dim, remaining bright
    m = 8; r = 26
    d.rounded_rectangle(P(m, m, 480 - m, 480 - m), radius=int(r * k), outline=(70, 70, 72), width=int(6 * k))
    per = [(m + r, m), (480 - m - r, m)]   # bright arc: top edge from the left to ~70 % round
    d.line(P(m + r, m + 3, 480 - m - r, m + 3), fill=WHITE, width=int(6 * k))
    d.line(P(480 - m - 3, m + r, 480 - m - 3, 480 - m - r), fill=WHITE, width=int(6 * k))
    d.line(P(480 - m - r, 480 - m - 3, 150, 480 - m - 3), fill=WHITE, width=int(6 * k))
    for c, a0 in [((480 - m - r, m + r), 270), ((480 - m - r, 480 - m - r), 0)]:
        d.arc(P(c[0] - r + 3, c[1] - r + 3, c[0] + r - 3, c[1] + r - 3), a0, a0 + 90, fill=WHITE, width=int(6 * k))
    for sx in (-1, 1):   # happy closed eyes (arcs)
        cx = 240 + sx * 46; d.arc(P(cx - 34, 66, cx + 34, 134), 180, 360, fill=EYE, width=int(14 * k))
    label(d, (240, 214), '0:24', font('b', 96), WHITE, 'mm')
    label(d, (240, 290), "Your bottle's here. Then she heads home.", font('r', 19), GREY, 'mm')
    d.rounded_rectangle(P(40, 346, 226, 430), radius=int(42 * k), fill=CARD); label(d, (133, 388), 'Stay', font('s', 26), WHITE, 'mm')
    d.rounded_rectangle(P(244, 346, 440, 430), radius=int(42 * k), fill=(236, 236, 232)); label(d, (342, 388), 'Send back', font('s', 26), (24, 24, 26), 'mm')
    return im
def edge_watch():
    im, d = canvas()
    for sx in (-1, 1):
        cx = 240 + sx * 62; x0, y0, x1, y1 = cx - 46, 150, cx + 46, 318
        d.ellipse(P(x0, y0, x1, y1), fill=EYE)
        d.rectangle(P(x0 - 2, y0 - 2, x1 + 2, y0 + 70), fill=BG)               # heavy lid: top cut flat
        d.line(P(x0 + 6, y0 + 70, x1 - 6, y0 + 70), fill=(60, 60, 62), width=int(3 * k))
    for x in range(70, 412, 18): d.rectangle(P(x, 392, x + 10, 397), fill=AMBER)
    return im
def arrived():
    im, d = canvas(); eyes(d, 240, 240, 112, 190, 134)
    def star(cx, cy, r):
        pts = []
        for i in range(8):
            a = math.pi / 4 * i; rr = r if i % 2 == 0 else r * 0.28
            pts += [cx + rr * math.cos(a), cy + rr * math.sin(a)]
        d.polygon(P(*pts), fill=TEAL)
    star(96, 92, 22); star(398, 118, 15); star(390, 386, 11)
    return im
FACES = {'idle': idle, 'where_to': where_to, 'status': status, 'delivery': delivery, 'edge_watch': edge_watch, 'arrived': arrived}
if __name__ == '__main__':
    import sys
    tiles = []
    for n, f in FACES.items():
        im = f(); im.save(f'/home/claude/ui/{n}.png'); tiles.append(im.resize((360, 360), Image.LANCZOS))
    sheet = Image.new('RGB', (3 * 380 + 20, 2 * 380 + 20), (22, 24, 28))
    for i, t in enumerate(tiles): sheet.paste(t, (20 + (i % 3) * 380, 20 + (i // 3) * 380))
    sheet.save('/home/claude/ui/_sheet.png')
