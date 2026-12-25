"""Drawing for the games: shapes with light on them, for the page of a phone.
A picture is 800 x 560. `nearest` finds the colours a terminal has. Needs
numpy and pillow."""
import math, random
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont

W, H = 800, 560
YY, XX = np.mgrid[0:H, 0:W].astype(np.float32)

def rgb(c):
    if isinstance(c, str):
        c = c.lstrip('#'); return np.array([int(c[i:i+2], 16) for i in (0, 2, 4)], np.float32)
    return np.array(c, np.float32)

def curve(pts, closed=True, n=10):
    """A smooth line through the points."""
    p = [tuple(map(float, q)) for q in pts]; m = len(p); out = []
    for i in range(m if closed else m - 1):
        g = (lambda k: p[k % m]) if closed else (lambda k: p[max(0, min(m - 1, k))])
        a, b, c, d = g(i-1), g(i), g(i+1), g(i+2)
        for s in range(n):
            t = s / n
            out.append(tuple(.5*((2*b[k])+(-a[k]+c[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+(-a[k]+3*b[k]-3*c[k]+d[k])*t**3) for k in (0, 1)))
    if not closed: out.append(p[-1])
    return out

class Pic:
    def __init__(s, *stops):
        """A sky from top to bottom: colours at equal steps, or (place, colour)."""
        st = [(i/(max(1, len(stops)-1)), c) if not isinstance(c, tuple) else c for i, c in enumerate(stops or ['#000000'])]
        s.a = np.zeros((H, W, 3), np.float32)
        t = np.arange(H) / (H-1)
        for k in range(3): s.a[:, :, k] = np.interp(t, [q[0] for q in st], [rgb(q[1])[k] for q in st])[:, None]
        s.rnd = random.Random(7)
    # masks
    def m_poly(s, pts, blur=0):
        i = Image.new('L', (W, H)); ImageDraw.Draw(i).polygon([tuple(p) for p in pts], fill=255)
        if blur: i = i.filter(ImageFilter.GaussianBlur(blur))
        return np.asarray(i, np.float32) / 255
    def m_blob(s, pts, blur=0): return s.m_poly(curve(pts), blur)
    def m_oval(s, x, y, rx, ry, rot=0, blur=0):
        c, d = math.cos(math.radians(rot)), math.sin(math.radians(rot)); dx, dy = XX-x, YY-y
        u, v = (dx*c+dy*d)/rx, (-dx*d+dy*c)/ry
        m = np.clip((1-np.sqrt(u*u+v*v))*min(rx, ry)+.5, 0, 1)
        if blur: m = np.asarray(Image.fromarray((m*255).astype('uint8')).filter(ImageFilter.GaussianBlur(blur)), np.float32)/255
        return m
    def m_line(s, pts, w, w2=None, smooth=True, blur=0):
        """A stroke that may grow thinner."""
        i = Image.new('L', (W, H)); d = ImageDraw.Draw(i); w2 = w if w2 is None else w2
        q = curve(pts, False) if smooth else pts
        if not smooth and len(pts) == 2:
            q = [(pts[0][0]+(pts[1][0]-pts[0][0])*k/40, pts[0][1]+(pts[1][1]-pts[0][1])*k/40) for k in range(41)]
        for k, (x, y) in enumerate(q):
            r = (w+(w2-w)*k/max(1, len(q)-1))/2
            d.ellipse([x-r, y-r, x+r, y+r], fill=255)
            if k: d.line([q[k-1], (x, y)], fill=255, width=max(1, int(2*r)))
        if blur: i = i.filter(ImageFilter.GaussianBlur(blur))
        return np.asarray(i, np.float32)/255
    # paint
    def put(s, m, c, a=1.0, c2=None, way=(0, 1), light=None, rim=None, rimw=9, rimd=(-1, -1)):
        """Fill a mask: one colour, or two along [way]; [light]=(x,y,r,colour)
        falls on it from a point; [rim] is a bright edge on the side [rimd]."""
        col = np.ones((H, W, 3), np.float32) * rgb(c)
        if c2 is not None:
            yy, xx = np.where(m > .5)
            if len(xx):
                pr = XX*way[0] + YY*way[1]; v = pr[yy, xx]; lo, hi = v.min(), v.max()
                t = np.clip((pr-lo)/max(1, hi-lo), 0, 1)[..., None]
                col = rgb(c)*(1-t) + rgb(c2)*t
        if light:
            x, y, r, lc = light; f = np.exp(-(((XX-x)**2+(YY-y)**2)/(2*r*r)))[..., None]
            col = col*(1-f) + rgb(lc)*f
        if rim is not None:
            sh = np.roll(np.roll(m, -rimd[1]*rimw, 0), -rimd[0]*rimw, 1)
            e = np.clip(m-sh, 0, 1)[..., None]; col = col*(1-e) + rgb(rim)*e
        k = (m*a)[..., None]; s.a = s.a*(1-k) + col*k
        return m
    def poly(s, pts, c, **k): return s.put(s.m_poly(pts), c, **k)
    def blob(s, pts, c, **k): return s.put(s.m_blob(pts), c, **k)
    def oval(s, x, y, rx, ry, c, rot=0, blur=0, **k): return s.put(s.m_oval(x, y, rx, ry, rot, blur), c, **k)
    def line(s, pts, w, c, w2=None, smooth=True, blur=0, **k): return s.put(s.m_line(pts, w, w2, smooth, blur), c, **k)
    def rect(s, x, y, w, h, c, **k): return s.poly([(x, y), (x+w, y), (x+w, y+h), (x, y+h)], c, **k)
    def glow(s, x, y, r, c, a=1.0, ry=None):
        """Light that is added: a lamp, a moon, an eye."""
        f = np.exp(-(((XX-x)/r)**2+((YY-y)/(ry or r))**2))[..., None]*a
        s.a = 255-(255-s.a)*(1-f*rgb(c)/255)
    def dark(s, a=.6, x=W/2, y=H/2, rx=W*.62, ry=H*.72):
        """The corners fall into shadow."""
        f = np.clip(((XX-x)/rx)**2+((YY-y)/ry)**2-.35, 0, 1)[..., None]; s.a *= 1-a*f
    def stars(s, n, y1=H*.5, c='#ffffff', seed=3, r=2.6):
        q = random.Random(seed)
        for _ in range(n):
            x, y, z = q.random()*W, q.random()*y1, .5+q.random()
            s.oval(x, y, r*z, r*z, c, a=.5+.5*q.random())
    def soften(s, m, r):
        """Blur what the mask covers (what is far away)."""
        b = np.asarray(Image.fromarray(np.clip(s.a, 0, 255).astype('uint8')).filter(ImageFilter.GaussianBlur(r)), np.float32)
        s.a = s.a*(1-m[..., None]) + b*m[..., None]
    def image(s): return Image.fromarray(np.clip(s.a, 0, 255).astype('uint8'))

# ---- the colours of a terminal ----
LUM = np.array([.299, .587, .114], np.float32)
LEVEL = [0, 95, 135, 175, 215, 255]
XT = np.array([[LEVEL[i//36], LEVEL[i//6 % 6], LEVEL[i % 6]] for i in range(216)] + [[8+10*i]*3 for i in range(24)], np.float32)

def nearest(c, wc=2.2):
    """The closest of the 240 fixed colours of a terminal; its hue counts more
    than how light it is, or everything dark would turn grey."""
    def lab(x):
        l = x @ LUM; return np.stack([l, (x[:, 0]-l)*wc*.7, (x[:, 2]-l)*wc*.55], 1)
    a, b = lab(c.astype(np.float32)), lab(XT)
    return ((a[:, None]-b[None])**2).sum(2).argmin(1)+16
