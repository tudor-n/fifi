# Lays the PETG phase-2 parts on one Bambu A1 plate (256 x 256): print_plate_petg_12dec.3mf (one named
# object per part, so per-object supports can be set) + .stl (same layout, one mesh). Re-run after changing a part.
import re, struct, zipfile

def load(p):
    d = open(p, 'rb').read()
    if d[:5] == b'solid' and b'facet' in d[:300]:
        v = [tuple(map(float, m.split())) for m in re.findall(rb'vertex\s+([^\n]+)', d)]
    else:
        n = struct.unpack('<I', d[80:84])[0]; v = []
        for i in range(n):
            f = struct.unpack('<12f', d[84 + 50 * i:84 + 50 * i + 48]); v += [f[3:6], f[6:9], f[9:12]]
    return [v[i:i + 3] for i in range(0, len(v), 3)]

def bbox(tris):
    pts = [p for t in tris for p in t]
    return [min(p[k] for p in pts) for k in range(3)], [max(p[k] for p in pts) for k in range(3)]

L = [("print_mid_deck", "mid_deck", 12, 12),
     ("print_tof_holders", "tof_holders_SUPPORTS", 142, 12),
     ("print_wheel_tub", "wheel_tub_L", 180, 12),
     ("print_wheel_tub_R", "wheel_tub_R", 180, 66),
     ("print_deck_spacers", "deck_spacers_x2", 180, 122),
     ("print_tof_front_clip", "tof_front_clip", 210, 122)]
objs = []
for f, name, x0, y0 in L:
    t = load(f + ".stl"); mn, mx = bbox(t)
    dx, dy, dz = x0 - mn[0], y0 - mn[1], -mn[2]
    t = [[(p[0] + dx, p[1] + dy, p[2] + dz) for p in tri] for tri in t]
    mn, mx = bbox(t); assert mx[0] <= 246 and mx[1] <= 246, (name, mx)
    objs.append((name, t))
bb = [(n, bbox(t)) for n, t in objs]
for i in range(len(bb)):
    for j in range(i + 1, len(bb)):
        a, b = bb[i][1], bb[j][1]
        assert not (a[0][0] < b[1][0] + 5 and b[0][0] < a[1][0] + 5 and a[0][1] < b[1][1] + 5 and b[0][1] < a[1][1] + 5), (bb[i][0], bb[j][0])
alltri = [tri for _, t in objs for tri in t]
with open("print_plate_petg_12dec.stl", "wb") as fo:
    fo.write(b"fifi PETG plate 12 Dec".ljust(80, b" ")); fo.write(struct.pack("<I", len(alltri)))
    for a, b, c in alltri:
        fo.write(struct.pack("<12fH", 0, 0, 0, *a, *b, *c, 0))
parts = []
for i, (name, t) in enumerate(objs, 1):
    idx = {}; verts = []; tris = []
    for tri in t:
        ids = []
        for p in tri:
            k = tuple(round(c, 4) for c in p)
            if k not in idx:
                idx[k] = len(verts); verts.append(k)
            ids.append(idx[k])
        if len(set(ids)) == 3:
            tris.append(ids)
    v = "".join('<vertex x="%.4f" y="%.4f" z="%.4f"/>' % p for p in verts)
    tr = "".join('<triangle v1="%d" v2="%d" v3="%d"/>' % tuple(x) for x in tris)
    parts.append('<object id="%d" name="%s" type="model"><mesh><vertices>%s</vertices><triangles>%s</triangles></mesh></object>' % (i, name, v, tr))
model = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
         'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><resources>%s</resources><build>%s</build></model>'
         % ("".join(parts), "".join('<item objectid="%d"/>' % i for i in range(1, len(objs) + 1))))
with zipfile.ZipFile("print_plate_petg_12dec.3mf", "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("[Content_Types].xml", '<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
    z.writestr("_rels/.rels", '<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    z.writestr("3D/3dmodel.model", model)
print("plate written: %d objects, %d triangles" % (len(objs), len(alltri)))
