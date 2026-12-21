#!/usr/bin/env python3
"""Generates the rendered (non-pixel-art) artwork + audio. Run: python3 tools/make_assets.py
You can replace any nitrofs/scene_*.bin etc. with your own converted photos (see README)."""
import numpy as np, random, math, os, struct, wave
from PIL import Image, ImageDraw, ImageFilter
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
NF = os.path.join(ROOT, 'nitrofs'); AU = os.path.join(ROOT, 'audio')
os.makedirs(NF, exist_ok=True); os.makedirs(AU, exist_ok=True)
SS = 3; W, H = 256 * SS, 192 * SS
rnd = random.Random(11); nr = np.random.default_rng(11)
def S(v): return int(round(v * SS))
def vgrad(w, h, c1, c2):
    t = np.linspace(0, 1, h)[:, None, None]
    a = np.array(c1, np.float32)[None, None, :] * (1 - t) + np.array(c2, np.float32)[None, None, :] * t
    return np.repeat(a, w, axis=1)
def newimg(c1, c2):
    a = vgrad(W, H, c1, c2).astype('uint8')
    im = Image.fromarray(a, 'RGB').convert('RGBA'); return im
def comp(img, tile, x0, y0):
    x0, y0 = int(x0), int(y0); sx, sy = max(0, -x0), max(0, -y0); dx, dy = max(0, x0), max(0, y0)
    w = min(tile.width - sx, img.width - dx); h = min(tile.height - sy, img.height - dy)
    if w <= 0 or h <= 0: return
    img.alpha_composite(tile.crop((sx, sy, sx + w, sy + h)), (dx, dy))
def ball(img, cx, cy, rx, ry, c, hl=0.35, tex=0.0):
    cx, cy, rx, ry = S(cx), S(cy), max(S(rx), 2), max(S(ry), 2)
    x0, y0 = cx - rx - 2, cy - ry - 2; w, h = 2 * rx + 4, 2 * ry + 4
    yy, xx = np.mgrid[0:h, 0:w]; nx = (xx + x0 - cx) / rx; ny = (yy + y0 - cy) / ry
    d = np.sqrt(nx * nx + ny * ny)
    mask = np.clip((1 - d) * min(rx, ry), 0, 1)
    sh = 1.12 - 0.55 * d ** 1.5 + hl * np.exp(-(((nx + 0.35) ** 2 + (ny + 0.4) ** 2) / 0.12))
    if tex: sh = sh + (nr.random((h, w)) - 0.5) * tex
    sh = np.clip(sh, 0.2, 1.5)
    arr = np.zeros((h, w, 4), np.float32)
    for i in range(3): arr[..., i] = np.clip(c[i] * sh, 0, 255)
    arr[..., 3] = mask * 255
    comp(img, Image.fromarray(arr.astype('uint8'), 'RGBA'), x0, y0)
def leaf(img, cx, cy, L, Wd, ang, c1, c2):
    L, Wd = max(S(L), 4), max(S(Wd), 2); sz = L * 2 + 4; h = sz // 2
    m = Image.new('L', (sz, sz), 0); d = ImageDraw.Draw(m); R, Lf = [], []
    for i in range(17):
        u = i / 16; w = Wd * math.sin(math.pi * u ** 0.8) / 2
        R.append((h + w, h - L * u)); Lf.append((h - w, h - L * u))
    d.polygon(R + Lf[::-1], fill=255)
    xs = np.abs(np.arange(sz) - h)[None, :] / max(Wd / 2, 1); ys = np.linspace(1, 0, sz)[:, None]
    k = np.clip(1 - xs * 0.7 - ys * 0.15, 0, 1)[..., None]
    arr = np.array(c2, np.float32)[None, None, :] * (1 - k) + np.array(c1, np.float32)[None, None, :] * k
    ma = np.array(m, np.float32) / 255
    im = np.dstack([arr, ma * 255]).astype('uint8'); t = Image.fromarray(im, 'RGBA')
    dd = ImageDraw.Draw(t); dd.line([(h, h), (h, h - L)], fill=tuple(int(v * 0.8) for v in c2) + (200,), width=max(1, SS // 2))
    t = t.rotate(-ang, resample=Image.BICUBIC, center=(h, h)); comp(img, t, S(cx) - h, S(cy) - h)
def thick(img, pts, w, c, taper=0.0):
    d = ImageDraw.Draw(img); n = len(pts)
    for i in range(n - 1):
        ww = max(1, int(S(w) * (1 - taper * i / n)))
        d.line([(S(pts[i][0]), S(pts[i][1])), (S(pts[i + 1][0]), S(pts[i + 1][1]))], fill=c, width=ww)
        r = ww // 2; x, y = S(pts[i][0]), S(pts[i][1]); d.ellipse([x - r, y - r, x + r, y + r], fill=c)
def curve(p0, p1, p2, n=14):
    return [((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0], (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]) for t in [i / n for i in range(n + 1)]]
def overlay(img, box, c, a0, a1):
    x0, y0, x1, y1 = [S(v) for v in box]; h = y1 - y0; w = x1 - x0
    t = np.linspace(a0, a1, h)[:, None, None] * np.ones((1, w, 1))
    arr = np.dstack([np.ones((h, w, 3)) * np.array(c)[None, None, :], t * 255]).astype('uint8')
    comp(img, Image.fromarray(arr, 'RGBA'), x0, y0)
def blur_layer(fn, radius):
    l = Image.new('RGBA', (W, H), (0, 0, 0, 0)); fn(l); return l.filter(ImageFilter.GaussianBlur(S(radius)))
def room(c1=(205, 190, 165), c2=(120, 90, 66)):
    im = newimg(c1, c2)
    def b(l):
        d = ImageDraw.Draw(l)
        for _ in range(30):
            x, y, r = rnd.randint(0, 256), rnd.randint(0, 150), rnd.randint(6, 18)
            d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], fill=(255, 245, 215, rnd.randint(25, 70)))
    comp(im, blur_layer(b, 7), 0, 0); return im
X0, Y0, X1, Y1 = 22, 22, 234, 142
def glass(img, frame=(30, 34, 36)):
    d = ImageDraw.Draw(img)
    for (a, b, c_, e) in [(X0 - 3, Y0 - 3, X1 + 3, Y0), (X0 - 3, Y1, X1 + 3, Y1 + 4), (X0 - 3, Y0, X0, Y1), (X1, Y0, X1 + 3, Y1)]:
        d.rectangle([S(a), S(b), S(c_), S(e)], fill=frame + (255,))
    def refl(l):
        d2 = ImageDraw.Draw(l)
        d2.polygon([(S(X0 + 18), S(Y0)), (S(X0 + 55), S(Y0)), (S(X0 + 20), S(Y1)), (S(X0 - 10), S(Y1))], fill=(255, 255, 255, 38))
        d2.polygon([(S(X0 + 80), S(Y0)), (S(X0 + 90), S(Y0)), (S(X0 + 55), S(Y1)), (S(X0 + 45), S(Y1))], fill=(255, 255, 255, 22))
        d2.rectangle([S(X0), S(Y0), S(X0 + 3), S(Y1)], fill=(255, 255, 255, 60))
    comp(img, blur_layer(refl, 1.2), 0, 0)
def soil(img, ytop, c1, c2, peb=True, x0=X0, x1=X1, y1=Y1):
    w, h = S(x1 - x0), S(y1 - ytop)
    n = np.asarray(Image.fromarray((nr.random((h // 4 + 2, w // 4 + 2)) * 255).astype('uint8')).resize((w, h), Image.BICUBIC), np.float32) / 255
    g = nr.random((h, w)) * 0.35
    t = np.linspace(0, 1, h)[:, None]; k = np.clip(t * 0.8 + n * 0.5 + g * 0.3, 0, 1)[..., None]
    arr = np.array(c1, np.float32)[None, None, :] * (1 - k) + np.array(c2, np.float32)[None, None, :] * k
    ed = (np.sin(np.arange(w) / SS / 5.0) * 2 + n[0] * 4)[None, :] * SS
    msk = (np.arange(h)[:, None] > ed).astype(np.float32) * 255
    comp(img, Image.fromarray(np.dstack([arr, msk]).astype('uint8'), 'RGBA'), S(x0), S(ytop))
    if peb:
        for _ in range(int((x1 - x0) * (y1 - ytop) / 28)):
            x, y = rnd.uniform(x0, x1), rnd.uniform(ytop + 3, y1)
            v = rnd.randint(70, 150); ball(img, x, y, rnd.uniform(.7, 1.7), rnd.uniform(.6, 1.3), (v, int(v * .85), int(v * .7)), 0.2)
def moss(img, region, c, count, rr=(1.4, 3.0), seed=0):
    x0, y0, x1, y1 = region
    for _ in range(count):
        x, y = rnd.uniform(x0, x1), rnd.uniform(y0, y1); k = rnd.uniform(.7, 1.25); r = rnd.uniform(*rr)
        ball(img, x, y, r, r * .85, (c[0] * k, c[1] * k, c[2] * k), 0.15, 0.25)
def fern(img, bx, by, size, n, lean=0):
    for i in range(n):
        a = (i - (n - 1) / 2) * 26 + lean; tx = bx + math.sin(math.radians(a)) * size; ty = by - math.cos(math.radians(a)) * size * .9
        pts = curve((bx, by), (bx + (tx - bx) * .2, by - size * .75), (tx, ty), 12)
        thick(img, pts, 0.5, (70, 95, 45, 255))
        for j in range(2, 13):
            px, py = pts[j]; ln = size * .32 * (1 - j / 16)
            for s_ in (-1, 1): leaf(img, px, py, ln, ln * .45, a + s_ * 70, (96, 160, 70), (38, 90, 40))
def water(img, ytop, c1=(120, 205, 210), c2=(10, 70, 105), a0=.33, a1=.62):
    x0, y0, x1, y1 = S(X0), S(ytop), S(X1), S(Y1); h, w = y1 - y0, x1 - x0
    t = np.linspace(0, 1, h)[:, None, None]
    col = np.array(c1)[None, None, :] * (1 - t) + np.array(c2)[None, None, :] * t
    al = (a0 + (a1 - a0) * t) * 255
    arr = np.dstack([np.repeat(col, w, 1), np.repeat(al, w, 1)]).astype('uint8')
    comp(img, Image.fromarray(arr, 'RGBA'), x0, y0)
    def rays(l):
        d = ImageDraw.Draw(l)
        for _ in range(7):
            x = rnd.randint(X0, X1); d.polygon([(S(x), S(ytop)), (S(x + 8), S(ytop)), (S(x - 14 + rnd.randint(-8, 8)), S(Y1)), (S(x - 28 + rnd.randint(-8, 8)), S(Y1))], fill=(255, 255, 240, 34))
    comp(img, blur_layer(rays, 3), 0, 0)
    d = ImageDraw.Draw(img); d.line([(x0, y0), (x1, y0)], fill=(235, 250, 255, 255), width=SS)
def bubbles(img, n, ymin, ymax):
    for _ in range(n):
        x, y, r = rnd.uniform(X0 + 6, X1 - 6), rnd.uniform(ymin, ymax), rnd.uniform(.8, 2.2)
        ball(img, x, y, r, r, (210, 240, 255), 0.8)
        d = ImageDraw.Draw(img); d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], outline=(255, 255, 255, 140))
def fish(img, x, y, sz, c, face=1):
    ball(img, x - face * sz * .55, y, sz * .55, sz * .45, tuple(int(v * .8) for v in c), 0.1)
    ImageDraw.Draw(img).polygon([(S(x - face * sz * .9), S(y)), (S(x - face * sz * 1.6), S(y - sz * .55)), (S(x - face * sz * 1.5), S(y + sz * .55))], fill=tuple(int(v * .75) for v in c) + (255,))
    ball(img, x, y, sz, sz * .5, c, 0.5); ball(img, x + face * sz * .55, y - sz * .12, sz * .13, sz * .13, (10, 10, 10), 0.9)
def bars(img):
    for (a, b, a0, a1) in [(0, 16, .95, .0), (144, 192, .0, .96)]:
        overlay(img, (0, a, 256, b), (6, 12, 10), a0, a1)
    overlay(img, (0, 0, 256, 6), (6, 12, 10), 1, .95); overlay(img, (0, 160, 256, 192), (6, 12, 10), .93, .98)
def draw_scene(t, s):  # s=-1 -> empty interior
    amt = [0.35, 0.7, 1.0][max(s, 0)]; live = s >= 0
    if t == 0:
        im = room(); overlay(im, (X0, Y0, X1, Y1), (200, 225, 205), .0, .0); 
        comp(im, Image.fromarray(np.dstack([vgrad(S(X1 - X0), S(Y1 - Y0), (176, 205, 182), (84, 128, 90)), np.full((S(Y1 - Y0), S(X1 - X0)), 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0))
        soil(im, 116, (92, 64, 42), (50, 34, 24))
        if live:
            for x in (60, 150, 205): ball(im, x, 116, rnd.uniform(6, 11), rnd.uniform(4, 7), (118, 112, 104), .3, .3)
            moss(im, (X0 + 4, 100, X1 - 4, 118), (60, 118, 50), int(260 * amt))
            fern(im, 82, 116, 26 + 18 * amt, 3 + int(3 * amt)); 
            if s > 0: fern(im, 178, 116, 22 + 14 * amt, 4, 8)
            for x in (120, 140): 
                for k_ in range(int(8 * amt)): leaf(im, x, 114, 14, 3, -30 + k_ * 9, (150, 190, 120), (70, 110, 60))
            for _ in range(int(60 * amt)): ball(im, rnd.uniform(X0, X1), rnd.uniform(Y0 + 4, 112), .9, 1.2, (230, 245, 250), .9)
    elif t == 1:
        im = room(); water(im, Y0 + 2, (100, 190, 205), (14, 70, 106), .5, .78)
        soil(im, 118, (214, 190, 142), (160, 134, 96)); 
        if live:
            for x in (48, 190): 
                for k in range(int(5 + 6 * amt)): leaf(im, x + rnd.uniform(-6, 6), 118, 36 + 20 * amt, 8, -50 + k * 12, (90, 170, 80), (30, 100, 50))
            for x in range(30, 226, 8):
                if rnd.random() < amt: thick(im, curve((x, 118), (x + rnd.uniform(-8, 8), 100), (x + rnd.uniform(-10, 10), 86 - 10 * amt), 8), 0.7, (60, 150, 60, 255))
            ball(im, 120, 116, 16, 9, (104, 98, 92), .3, .3); ball(im, 134, 118, 9, 6, (126, 118, 108), .3, .3)
            for i in range(1 + s * 2): fish(im, rnd.uniform(60, 200), rnd.uniform(44, 100), rnd.uniform(4.5, 7), rnd.choice([(230, 110, 60), (80, 140, 230), (220, 60, 90), (240, 200, 70)]), rnd.choice([-1, 1]))
            bubbles(im, int(14 * amt), 34, 110)
        else: bubbles(im, 8, 34, 110)
    elif t == 2:
        im = room(); im.alpha_composite(Image.fromarray(np.dstack([vgrad(S(X1 - X0), S(Y1 - Y0), (150, 190, 160), (60, 100, 70)), np.full((S(Y1 - Y0), S(X1 - X0)), 255)]).astype('uint8'), 'RGBA'), (S(X0), S(Y0)))
        cl = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(cl)
        d.polygon([(S(138), S(Y1)), (S(138), S(60)), (S(150), S(40)), (S(176), S(34)), (S(X1), S(40)), (S(X1), S(Y1))], fill=(96, 84, 72, 255)); comp(im, cl, 0, 0)
        ball(im, 190, 58, 40, 20, (92, 74, 54), .2, .5); soil(im, 120, (70, 56, 44), (40, 32, 28), x0=X0, x1=X1)
        water(im, 90, (110, 190, 200), (12, 72, 96), .55, .78)
        if live:
            moss(im, (140, 34, X1 - 4, 62), (60, 120, 48), int(240 * amt)); fern(im, 186, 56, 22 + 12 * amt, 4)
            def wf(l):
                d3 = ImageDraw.Draw(l)
                for i in range(7): d3.line([(S(136 + i % 3), S(52)), (S(135 + i % 3 + rnd.uniform(-1, 1)), S(92))], fill=(255, 255, 255, 120), width=S(1.2))
            comp(im, blur_layer(wf, .8), 0, 0)
            for k in range(int(4 + 4 * amt)): leaf(im, 70, 120, 28, 9, -40 + k * 12, (80, 160, 70), (28, 90, 40))
            for i in range(1 + s): fish(im, rnd.uniform(40, 120), rnd.uniform(96, 114), 5, (230, 130, 60), 1)
            bubbles(im, 8, 92, 116)
    elif t == 3:
        im = room((190, 170, 140), (90, 66, 48)); arr = vgrad(S(X1 - X0), S(Y1 - Y0), (92, 74, 54), (46, 36, 28))
        n = nr.random(arr.shape[:2]).astype('float32') * 22
        comp(im, Image.fromarray(np.dstack([np.clip(arr + n[..., None], 0, 255), np.full(arr.shape[:2], 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0))
        soil(im, 122, (88, 62, 40), (48, 34, 24)); 
        l = blur_layer(lambda l: ImageDraw.Draw(l).ellipse([S(150), S(-10), S(240), S(60)], fill=(255, 210, 120, 120)), 14); comp(im, l, 0, 0)
        if live:
            thick(im, curve((30, 118), (60, 70), (130, 50), 14), 5, (86, 62, 42, 255), .4); thick(im, curve((220, 118), (190, 80), (130, 70), 14), 4, (94, 68, 46, 255), .4)
            ball(im, 70, 118, 16, 10, (110, 104, 98), .3, .3); ball(im, 58, 120, 11, 8, (96, 92, 86), .3, .3)
            for i in range(int(8 * amt) + 2): leaf(im, rnd.uniform(60, 200), rnd.uniform(36, 70), 16, 6, rnd.uniform(-60, 60) + 180, (100, 170, 80), (40, 100, 44))
            for k in range(int(6 * amt) + 2): leaf(im, 140 + k * 6, 52 + k * 3, 14, 5, 130 + k * 10, (110, 180, 80), (40, 110, 50))
    elif t == 4:
        im = room(); water(im, 52, (120, 200, 200), (20, 82, 96), .45, .7)
        soil(im, 124, (150, 126, 96), (100, 84, 62))
        if live:
            for x in range(40, 220, 22):
                if rnd.random() < .45 + amt * .5:
                    pts = curve((x, 40), (x + rnd.uniform(-12, 12), 80), (x + rnd.uniform(-14, 14), 112), 10); thick(im, pts, 0.5, (235, 230, 210, 255))
                    for k in range(int(8 * amt) + 3): leaf(im, x, 34 + k * 2, 22, 8, -90 + k * 22, (60, 140, 50), (24, 90, 40))
            for k in range(int(10 * amt) + 3): ball(im, rnd.uniform(X0 + 8, X1 - 8), 53, rnd.uniform(3, 5), 1.6, (90, 170, 70), .5)
            for x in (70, 160): 
                for k in range(int(4 * amt) + 3): thick(im, curve((x, 52), (x + 5, 90), (x + rnd.uniform(-6, 6), 124), 8), 1.3, (110, 160, 70, 255))
            for i in range(1 + s): fish(im, rnd.uniform(50, 190), rnd.uniform(70, 110), 5, (180, 200, 220), 1)
            bubbles(im, 8, 60, 118)
    elif t == 5:
        im = room((200, 190, 170), (110, 90, 70)); 
        arr = vgrad(S(X1 - X0), S(Y1 - Y0), (214, 176, 118), (176, 136, 86)); n = nr.random(arr.shape[:2]).astype('float32') * 36
        comp(im, Image.fromarray(np.dstack([np.clip(arr - n[..., None], 0, 255), np.full(arr.shape[:2], 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0))
        overlay(im, (X0, Y0, X1, 34), (190, 215, 235), 1, .0)
        if live:
            tun = Image.new('RGBA', (W, H), (0, 0, 0, 0))
            for k in range(int(3 + 5 * amt)):
                x = rnd.uniform(40, 210); pts = [(x, 34)]
                for j in range(6): pts.append((pts[-1][0] + rnd.uniform(-18, 18), pts[-1][1] + rnd.uniform(12, 20)))
                thick(tun, pts, 4.5, (60, 38, 24, 255))
                for p in pts[2::2]: ImageDraw.Draw(tun).ellipse([S(p[0] - 9), S(p[1] - 6), S(p[0] + 9), S(p[1] + 6)], fill=(54, 34, 22, 255))
            sh = tun.filter(ImageFilter.GaussianBlur(SS * 1.2)); comp(im, sh, 0, 0)
            for k in range(int(10 + 40 * amt)): ball(im, rnd.uniform(60, 200), rnd.uniform(50, 130), 1.2, .9, (20, 14, 10), .4)
            ball(im, 120, 100, 3, 2.4, (80, 30, 20), .5)
        else: pass
    elif t == 6:
        im = room((180, 200, 190), (70, 90, 76)); 
        jar = Image.new('RGBA', (W, H), (0, 0, 0, 0)); ImageDraw.Draw(jar).ellipse([S(48), S(24), S(208), S(142)], fill=(200, 225, 220, 70)); comp(im, jar, 0, 0)
        cx_, cy_ = 128, 83
        for _ in range(int(40 + 200 * (amt if live else 0.1) * 3)):
            x, y = rnd.uniform(60, 196), rnd.uniform(96, 134)
            if ((x - cx_) / 78) ** 2 + ((y - cy_) / 56) ** 2 < 1:
                k = rnd.uniform(.7, 1.3); c = rnd.choice([(70, 130, 56), (96, 150, 60), (50, 100, 52)]); ball(im, x, y, rnd.uniform(1.5, 3.2), rnd.uniform(1.3, 2.7), tuple(v * k for v in c), .15, .3)
        soil(im, 132, (80, 60, 44), (50, 38, 28), x0=70, x1=186, y1=140)
        if live:
            for x in (90, 150): ball(im, x, 112, 8, 5, (120, 116, 108), .3, .3)
            for k in range(int(14 * amt) + 3): ball(im, rnd.uniform(70, 186), rnd.uniform(86, 112), rnd.uniform(5, 10) * amt + 2, rnd.uniform(3, 6) * amt + 2, (74 * (1 + k % 3 * .1), 140, 62), .25, .3)
        d = ImageDraw.Draw(im); d.ellipse([S(48), S(24), S(208), S(142)], outline=(235, 245, 245, 230), width=S(1.6))
        l = blur_layer(lambda l: ImageDraw.Draw(l).ellipse([S(60), S(32), S(110), S(80)], fill=(255, 255, 255, 70)), 3); comp(im, l, 0, 0)
    elif t == 7:
        im = room((190, 175, 200), (60, 50, 70))
        comp(im, Image.fromarray(np.dstack([vgrad(S(X1 - X0), S(Y1 - Y0), (210, 230, 220), (96, 130, 110)), np.full((S(Y1 - Y0), S(X1 - X0)), 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0))
        l = blur_layer(lambda l: ImageDraw.Draw(l).rectangle([S(X0), S(Y0), S(X1), S(Y0 + 8)], fill=(255, 190, 240, 160)), 5); comp(im, l, 0, 0)
        thick(im, [(60, 30), (60, 138)], 9, (100, 72, 50, 255)); thick(im, [(190, 30), (190, 138)], 8, (92, 68, 46, 255)); soil(im, 134, (90, 70, 52), (60, 44, 34))
        if live:
            for (x, y, cc) in [(60, 118, (240, 240, 245)), (190, 112, (235, 150, 190)), (128, 120, (245, 220, 80))]:
                for k in range(int(3 + 3 * amt)): leaf(im, x + rnd.uniform(-10, 10), y, 24, 10, -70 + k * 28, (60, 130, 66), (24, 80, 40))
                for fl in range(1 + int(3 * amt)):
                    p = curve((x, y), (x + 18, y - 34), (x + 12 + fl * 10, y - 62 + fl * 8), 8); thick(im, p, .6, (70, 110, 50, 255))
                    for q in p[3::2]:
                        for a in range(5): leaf(im, q[0], q[1], 9, 7, a * 72, (255, 255, 255), cc)
                        ball(im, q[0], q[1], 1.8, 1.8, (255, 210, 60), .5)
            overlay(im, (X0, Y0, X1, Y1), (255, 255, 255), .06, .0)
    elif t == 8:
        im = room((200, 190, 160), (90, 70, 50)); arr = vgrad(S(X1 - X0), S(Y1 - Y0), (118, 140, 110), (62, 84, 64)); 
        comp(im, Image.fromarray(np.dstack([arr, np.full(arr.shape[:2], 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0)); soil(im, 124, (206, 186, 142), (150, 126, 90))
        if live:
            thick(im, curve((30, 124), (70, 40), (200, 36), 16), 5, (96, 70, 46, 255), .5); thick(im, curve((150, 36), (170, 70), (214, 120), 12), 4, (92, 66, 44, 255), .5)
            for k in range(int(8 * amt) + 3): leaf(im, 70 + k * 16, 60 - (k % 3) * 6, 22, 9, -40 + k * 14, (96, 170, 78), (36, 100, 46))
            for k in range(int(5 * amt) + 1): ball(im, 60 + k * 30, 120, 6, 4, (70, 52, 38), .4, .3)
    else:
        im = room((222, 210, 188), (140, 104, 70)); 
        comp(im, Image.fromarray(np.dstack([vgrad(S(X1 - X0), S(Y1 - 96), (232, 224, 205), (200, 186, 160)), np.full((S(Y1 - 96), S(X1 - X0)), 255)]).astype('uint8'), 'RGBA'), S(X0), S(Y0 - 8))
        tb = vgrad(W, S(60), (150, 104, 62), (96, 64, 38)); tb = tb + nr.random((S(60), W, 1)) * 18
        comp(im, Image.fromarray(np.dstack([np.clip(tb, 0, 255), np.full(tb.shape[:2], 255)]).astype('uint8'), 'RGBA'), 0, S(118))
        ball(im, 128, 124, 52, 5, (40, 30, 20), 0, 0)
        p = Image.new('RGBA', (W, H), (0, 0, 0, 0)); ImageDraw.Draw(p).polygon([(S(94), S(104)), (S(162), S(104)), (S(152), S(130)), (S(104), S(130))], fill=(70, 100, 120, 255)); comp(im, p, 0, 0)
        ball(im, 128, 104, 34, 4, (200, 215, 225), .6); ball(im, 128, 107, 31, 3, (60, 42, 30), .1, .4)
        if live:
            h_ = 18 + 40 * amt
            thick(im, curve((128, 106), (112, 90 - h_ * .3), (126, 104 - h_), 14), 2 + 3 * amt, (92, 66, 46, 255), .5)
            thick(im, curve((124, 90), (150, 86), (172, 80 - h_ * .4), 10), 1 + 1.5 * amt, (92, 66, 46, 255), .5)
            for (x, y, r) in [(126, 104 - h_, 14 + 14 * amt), (172, 80 - h_ * .4, 9 + 9 * amt), (96, 84 - h_ * .3, 8 + 7 * amt)]:
                for k in range(int(10 + 40 * amt)):
                    ball(im, x + rnd.gauss(0, r * .55), y + rnd.gauss(0, r * .4), rnd.uniform(2, 4.2), rnd.uniform(1.6, 3), (rnd.randint(30, 60) , rnd.randint(100, 150), rnd.randint(40, 70)), .35, .3)
    if t not in (9,): glass(im)
    return im
def to15(img): 
    a = np.asarray(img.resize((256, 192), Image.LANCZOS).convert('RGB'), np.uint16)
    return (((a[..., 0] >> 3) | ((a[..., 1] >> 3) << 5) | ((a[..., 2] >> 3) << 10)) | 0x8000).astype('<u2')
BRUSH = [(70, 48, 32), (112, 80, 54), (214, 190, 140), (128, 128, 128), (62, 110, 45), (70, 140, 190), (40, 100, 150), (255, 255, 255)]
def pal8(im, ncol=248):
    q = im.convert('RGB').quantize(colors=ncol, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    p = q.getpalette()[:ncol * 3]; p += [0] * (ncol * 3 - len(p))
    for c in BRUSH: p += list(c)
    return q, p
def write8(path, im):
    q, p = pal8(im)
    pal = b''.join(struct.pack('<H', (p[i * 3] >> 3) | ((p[i * 3 + 1] >> 3) << 5) | ((p[i * 3 + 2] >> 3) << 10)) for i in range(256))
    open(path, 'wb').write(pal + np.asarray(q, np.uint8).tobytes())
for t in range(10):
    for s in range(3):
        im = draw_scene(t, s); bars(im); open(f'{NF}/scene_{t}_{s}.bin', 'wb').write(to15(im).tobytes())
    e = draw_scene(t, -1)
    crop = e.crop((S(X0 - 2), S(Y0 - 2), S(X1 + 2), S(Y1 + 2))).resize((256, 168), Image.LANCZOS)
    full = Image.new('RGBA', (256, 192), (14, 18, 16, 255)); full.paste(crop, (0, 0)); ImageDraw.Draw(full).rectangle([0, 168, 255, 191], fill=(14, 18, 16, 255))
    write8(f'{NF}/int_{t}.bin', full); print('scene', t, flush=True)
# UI leather/wood background
n = nr.random((192 // 3 + 2, 256 // 3 + 2)); n = np.asarray(Image.fromarray((n * 255).astype('uint8')).resize((256, 192), Image.BICUBIC), np.float32) / 255
g = nr.random((192, 256)) * .25; k = (n * .5 + g)[..., None]; base = np.array([40, 46, 40], np.float32) * (0.7 + k * .6)
yy = np.linspace(1.15, .75, 192)[:, None, None]; ui = np.clip(base * yy, 0, 255).astype('uint8')
write8(f'{NF}/ui.bin', Image.fromarray(ui, 'RGB').convert('RGBA'))
# ---------- sprites (32x32, shared 255-colour palette) ----------
SP_N = 24; R = 4; SZ = 32 * R
def spr_draw(i):
    global W, H, SS
    im = Image.new('RGBA', (SZ, SZ), (0, 0, 0, 0)); old = (W, H, SS)
    W, H, SS = SZ, SZ, 1  # reuse helpers with 1px units
    c = SZ // 2
    def B(x, y, rx, ry, col, hl=.4): ball(im, x, y, rx, ry, col, hl, .05)
    def Lf(x, y, L, Wd, a, c1, c2): leaf(im, x, y, L, Wd, a, c1, c2)
    if i == 0:
        for a in range(-60, 61, 20): Lf(c, 118, 90, 26, a, (110, 180, 80), (36, 100, 44))
    elif i == 1:
        for _ in range(160): B(rnd.gauss(c, 24), rnd.gauss(92, 12), rnd.uniform(5, 9), rnd.uniform(4, 8), (rnd.randint(50, 90), rnd.randint(120, 170), rnd.randint(40, 70)), .2)
    elif i == 2:
        for k in range(3):
            for a in range(0, 360, 36 - k * 4): Lf(c, 80 + k * 4, 44 - k * 11, 20 - k * 4, a, (150, 200, 140), (70, 130, 90))
    elif i == 3:
        for a in range(-70, 71, 10): thick(im, curve((c, 120), (c + a * .4, 70), (c + a * 1.1, 24 + abs(a) * .5), 10), 4, (70 + abs(a), 150, 60, 255))
    elif i in (4, 5, 6):
        B(c, 86, 46 - (i - 4) * 6, 30 - (i - 4) * 4, (128 - (i - 4) * 14, 120 - (i - 4) * 10, 112), .45)
        B(c + 18, 98, 26, 18, (140, 132, 122), .4)
    elif i in (7, 8, 9):
        thick(im, curve((14, 96 + (i - 7) * 6), (60, 50 + (i - 7) * 10), (118, 80), 12), 11 - (i - 7) * 2, (96, 68, 44, 255), .5)
        thick(im, curve((50, 78), (66, 40), (94, 30), 8), 6, (104, 76, 50, 255), .3)
    elif i == 10:
        B(c, 112, 34, 12, (150, 150, 146), .4); B(c, 86, 22, 22, (170, 168, 160), .5); B(c, 60, 28, 10, (150, 148, 140), .4); B(c, 40, 10, 10, (170, 168, 160), .5)
    elif i == 11:
        B(c, 100, 26, 20, (180, 60, 40), .6); B(c, 70, 18, 18, (230, 200, 90), .7); B(c, 42, 24, 10, (150, 40, 30), .5)
    elif i == 12:
        for (x, y, r) in [(44, 98, 18), (74, 86, 24), (98, 100, 15)]:
            thick(im, [(x, y + 8), (x, y + 30)], 8, (236, 226, 200, 255)); B(x, y, r, r * .7, (200, 60, 50), .6)
            for _ in range(5): B(x + rnd.uniform(-r * .6, r * .6), y + rnd.uniform(-r * .3, r * .2), 2.5, 2.5, (250, 240, 230), .8)
    elif i == 13:
        B(c - 8, 66, 34, 20, (230, 120, 60), .6); ImageDraw.Draw(im).polygon([(c + 20, 66), (c + 46, 44), (c + 46, 88)], fill=(210, 90, 40, 255)); B(c - 26, 60, 4, 4, (10, 10, 10), .9)
    elif i == 14:
        B(c, 84, 32, 24, (90, 170, 70), .6); B(c - 14, 58, 9, 9, (110, 190, 80), .6); B(c + 14, 58, 9, 9, (110, 190, 80), .6); B(c - 14, 58, 4, 4, (10, 10, 10), .9); B(c + 14, 58, 4, 4, (10, 10, 10), .9)
        B(c - 28, 104, 12, 7, (80, 150, 64), .4); B(c + 28, 104, 12, 7, (80, 150, 64), .4)
    elif i == 15:
        thick(im, curve((24, 84), (60, 70), (104, 90), 12), 14, (170, 150, 90, 255), .5); B(30, 84, 14, 11, (190, 170, 100), .6); B(24, 80, 3, 3, (10, 10, 10), .9)
        for x in (50, 78): thick(im, [(x, 88), (x + 4, 106)], 5, (150, 130, 80, 255))
    elif i == 16:
        B(c + 10, 92, 30, 28, (170, 120, 70), .6); B(c - 12, 108, 30, 9, (206, 190, 150), .5); thick(im, [(c - 38, 106), (c - 44, 90)], 3, (190, 175, 140, 255))
    elif i == 17:
        B(c, 70, 34, 34, (255, 235, 150), .9); B(c, 70, 20, 20, (255, 250, 220), .9); thick(im, [(c, 100), (c, 124)], 6, (80, 70, 60, 255))
    elif i == 18:
        B(c - 22, 76, 12, 10, (30, 22, 18), .5); B(c, 76, 8, 7, (40, 30, 24), .5); B(c + 22, 76, 16, 12, (34, 26, 20), .5)
        for x in (-18, 0, 18): thick(im, [(c + x, 78), (c + x - 6, 108)], 3, (30, 22, 18, 255)); thick(im, [(c + x, 76), (c + x + 6, 46)], 3, (30, 22, 18, 255))
    elif i == 19:
        B(c, 76, 40, 28, (40, 36, 34), .7); B(c, 64, 30, 10, (90, 86, 84), .6); B(c + 38, 76, 10, 10, (30, 28, 26), .5)
    elif i == 20:
        thick(im, curve((30, 110), (50, 70), (90, 30), 10), 10, (120, 170, 70, 255), .5); B(96, 26, 13, 10, (130, 180, 80), .7); thick(im, [(100, 30), (116, 54)], 5, (110, 160, 64, 255)); thick(im, [(90, 30), (80, 54)], 5, (110, 160, 64, 255))
    elif i == 21:
        thick(im, curve((c, 124), (c - 10, 80), (c + 6, 30), 10), 4, (70, 110, 50, 255))
        for a in range(5): Lf(c + 6, 30, 28, 22, a * 72, (255, 255, 255), (230, 120, 180))
        B(c + 6, 30, 6, 6, (255, 210, 60), .6)
    elif i == 22:
        thick(im, curve((c, 124), (c - 20, 90), (c, 60), 10), 10, (96, 70, 48, 255), .5)
        for _ in range(60): B(rnd.gauss(c, 28), rnd.gauss(46, 16), rnd.uniform(4, 8), rnd.uniform(4, 7), (rnd.randint(30, 60), rnd.randint(100, 150), rnd.randint(40, 70)), .35)
        B(c, 124, 36, 8, (70, 100, 120), .5)
    else:
        B(c, 80, 40, 26, (200, 80, 50), .6)
        for x in (-1, 1): B(c + x * 46, 70, 14, 12, (210, 90, 56), .6); B(c + x * 14, 50, 4, 4, (10, 10, 10), .9)
    W, H, SS = old
    return im.resize((32, 32), Image.LANCZOS)
tiles = [spr_draw(i) for i in range(SP_N)]
sheet = Image.new('RGBA', (32 * SP_N, 32)); [sheet.paste(t, (32 * i, 0)) for i, t in enumerate(tiles)]
a = np.asarray(sheet); alpha = a[..., 3] > 110; rgb = Image.fromarray(a[..., :3].copy(), 'RGB'); rgb_arr = np.asarray(rgb).copy(); rgb_arr[~alpha] = (255, 0, 255)
qs = Image.fromarray(rgb_arr, 'RGB').quantize(colors=255, method=Image.MEDIANCUT, dither=Image.NONE)
pp = qs.getpalette()[:255 * 3]; pp += [0] * (255 * 3 - len(pp)); idx = np.asarray(qs, np.uint8) + 1; idx[~alpha] = 0
pal = [0, 0, 0] + pp
palb = b''.join(struct.pack('<H', (pal[i * 3] >> 3) | ((pal[i * 3 + 1] >> 3) << 5) | ((pal[i * 3 + 2] >> 3) << 10)) for i in range(256))
out = bytearray()
for i in range(SP_N):
    t = idx[:, 32 * i:32 * i + 32]
    for ty in range(4):
        for tx in range(4): out += t[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8].tobytes()
open(f'{NF}/sprites.bin', 'wb').write(palb + bytes(out)); print('sprites ok')
# ---------- audio ----------
def wav(name, data, sr=22050):
    d = np.clip(data, -1, 1); w = wave.open(f'{AU}/{name}.wav', 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
    w.writeframes((d * 30000).astype('<i2').tobytes()); w.close()
sr = 22050; tt = lambda d: np.linspace(0, d, int(sr * d), endpoint=False)
def lp(x, k): 
    y = np.zeros_like(x); a = 0
    for i, v in enumerate(x): a += (v - a) * k; y[i] = a
    return y
t_ = tt(.9); wav('water', lp(nr.standard_normal(len(t_)), .25) * (np.sin(np.pi * t_ / .9) ** .6) * (1 + .5 * np.sin(2 * np.pi * 9 * t_)) * .6)
t_ = tt(.18); wav('snip', (nr.standard_normal(len(t_)) * np.exp(-t_ * 60) * (t_ < .04) + nr.standard_normal(len(t_)) * np.exp(-(t_ - .09) * 70) * (t_ > .09)) * .7)
t_ = tt(.5); wav('splash', lp(nr.standard_normal(len(t_)), .35) * np.exp(-t_ * 6) * .9)
t_ = tt(.22); wav('bubble', np.sin(2 * np.pi * (500 + 1500 * t_) * t_) * np.exp(-t_ * 14) * .7)
t_ = tt(.3); wav('coin', (np.sin(2 * np.pi * 988 * t_) * (t_ < .08) + np.sin(2 * np.pi * 1318 * t_) * (t_ >= .08)) * np.exp(-t_ * 7) * .7)
t_ = tt(.05); wav('click', np.sin(2 * np.pi * 700 * t_) * np.exp(-t_ * 70) * .6)
# MOD music (relaxing pentatonic, 4 channels)
cyc = np.sin(2 * np.pi * np.arange(32) / 32) + .25 * np.sin(4 * np.pi * np.arange(32) / 32); cyc = (cyc / np.abs(cyc).max() * 100).astype(np.int8)
tri = (np.abs(np.arange(32) - 16) / 16 * 2 - 1); tri = (tri * 100).astype(np.int8)
per = {'C': 856, 'C#': 808, 'D': 762, 'D#': 720, 'E': 678, 'F': 640, 'F#': 604, 'G': 570, 'G#': 538, 'A': 508, 'A#': 480, 'B': 453}
def P(n, o): return int(per[n] / (2 ** (o - 1)))
def cell(period, smp, eff=0, par=0): return struct.pack('>HH', (smp & 0xF0) << 8 | period, (smp & 15) << 12 | (eff << 8) | par)
chords = [('A', 'C', 'E'), ('F', 'A', 'C'), ('C', 'E', 'G'), ('G', 'B', 'D')]; pent = [('A', 2), ('C', 3), ('D', 3), ('E', 3), ('G', 3), ('A', 3), ('C', 4)]
pats = []; rr = random.Random(5)
for pi in range(4):
    rows = []
    for r in range(64):
        ch = [b'\0\0\0\0'] * 4; ci = chords[(r // 16)]; 
        if r % 16 == 0:
            ch[1] = cell(P(ci[0], 1), 2, 0xC, 28); ch[2] = cell(P(ci[1], 2), 1, 0xC, 14); ch[3] = cell(P(ci[2], 2), 1, 0xC, 14)
        if r == 0 and pi == 0: ch[0] = cell(0, 0, 0xF, 7)
        if r % 4 == 0 and rr.random() < .8:
            n, o = rr.choice(pent); ch[0] = cell(P(n, o - 1) if o > 1 else P(n, 1), 1, 0xC, 40)
        elif r % 4 == 1 and ch[0] == b'\0\0\0\0': pass
        rows.append(b''.join(ch))
    pats.append(b''.join(rows))
hdr = b'Nature Ambient'.ljust(20, b'\0')
smp = [(cyc, 28), (cyc, 20), (tri, 26)]
sh = b''
for i in range(31):
    if i < 3: d, v = smp[i]; sh += b'Smp'.ljust(22, b'\0') + struct.pack('>HBBHH', len(d) // 2, 0, v, 0, len(d) // 2)
    else: sh += b'\0' * 22 + struct.pack('>HBBHH', 0, 0, 0, 0, 1)
order = [0, 1, 2, 3, 2, 1, 3, 0]; tab = bytes(order) + b'\0' * (128 - len(order))
mod = hdr + sh + bytes([len(order), 127]) + tab + b'M.K.' + b''.join(pats) + b''.join(bytes(d.tobytes()) for d, _ in smp)
open(f'{AU}/ambient.mod', 'wb').write(mod); print('audio ok', len(mod))
