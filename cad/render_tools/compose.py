import cv2, numpy as np, sys
BG = np.array([0x1c, 0x18, 0x16], np.uint8)   # #16181c in BGR
def corners(quad):
    q = quad.astype(int); b, g, r = q[..., 0], q[..., 1], q[..., 2]
    cols = {'TL': (g > r + 30) & (g > b + 30), 'TR': (r > g + 30) & (r > b + 30),
            'BL': (b > r + 30) & (b > g + 30), 'BR': (r > b + 30) & (g > b + 30) & (np.abs(r - g) < 50)}
    allm = np.zeros(q.shape[:2], np.uint8)
    for m in cols.values(): allm[m] = 255
    cnts, _ = cv2.findContours(allm, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    c = max(cnts, key=cv2.contourArea)
    hull = cv2.convexHull(c)
    for eps in np.linspace(0.005, 0.05, 40):
        ap = cv2.approxPolyDP(hull, eps * cv2.arcLength(hull, True), True)
        if len(ap) == 4: break
    pts = ap.reshape(-1, 2).astype(np.float32)
    cent = {k: np.argwhere(m).mean(0)[::-1] for k, m in cols.items()}
    out = {}
    for k, cxy in cent.items(): out[k] = pts[np.argmin(((pts - cxy) ** 2).sum(1))]
    return np.array([out['TL'], out['TR'], out['BR'], out['BL']], np.float32)
def compose(name, face):
    fin = cv2.imread(f'/tmp/rv/{name}_final.png'); msk = cv2.imread(f'/tmp/rv/{name}_mask.png'); qd = cv2.imread(f'/tmp/rv/{name}_quad.png')
    # background: OpenSCAD's #1d1f21 -> #16181c
    bgm = (np.abs(fin.astype(int) - [0x21, 0x1f, 0x1d]).sum(2) < 6); fin[bgm] = BG
    # soft floor shadow under the robot (silhouette from the mask pass)
    sil = (np.abs(msk.astype(int) - [0x21, 0x1f, 0x1d]).sum(2) >= 6)
    ys, xs = np.nonzero(sil)
    if len(ys):
        cx, by, wd2 = (xs.min() + xs.max()) / 2, ys.max(), (xs.max() - xs.min()) * 0.56
        sh = np.zeros(sil.shape, np.float32)
        cv2.ellipse(sh, (int(cx), int(by - wd2 * 0.05)), (int(wd2), int(wd2 * 0.16)), 0, 0, 360, 1.0, -1)
        sh = cv2.GaussianBlur(sh, (0, 0), wd2 * 0.12) * 0.55
        sh[sil] = 0
        fin = (fin.astype(np.float32) * (1 - sh[..., None])).astype(np.uint8)
    dst = corners(qd)
    w = int(max(np.linalg.norm(dst[1] - dst[0]), np.linalg.norm(dst[2] - dst[3])) * 2)
    ui = cv2.resize(cv2.imread(f'/home/claude/ui/{face}.png'), (w, w), interpolation=cv2.INTER_AREA)
    src = np.array([[0, 0], [w, 0], [w, w], [0, w]], np.float32)
    warped = cv2.warpPerspective(ui, cv2.getPerspectiveTransform(src, dst), (fin.shape[1], fin.shape[0]), flags=cv2.INTER_LINEAR)
    vis = (msk.max(2) > 40).astype(np.uint8) * 255
    vis = cv2.GaussianBlur(vis, (3, 3), 0).astype(np.float32)[..., None] / 255
    # glass sheen: faint diagonal highlight across the screen
    h, wd = fin.shape[:2]; yy, xx = np.mgrid[0:h, 0:wd]
    sheen = np.clip(1 - np.abs((xx - wd * 0.62) * 0.9 + (yy - h * 0.35)) / (wd * 0.16), 0, 1)[..., None] * 18
    scr = np.clip(warped.astype(np.float32) * 1.0 + sheen, 0, 255)
    out = fin.astype(np.float32) * (1 - vis) + scr * vis
    cv2.imwrite(f'/tmp/rv/{name}_out.png', out.astype(np.uint8))
for name, face in [('hero', 'idle'), ('face', 'where_to'), ('status', 'status'), ('delivery', 'delivery'), ('edge', 'edge_watch'), ('arrived', 'arrived')]:
    compose(name, face); print(name, 'ok')
