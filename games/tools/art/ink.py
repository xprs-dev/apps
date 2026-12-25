"""Drawing for the games: shapes with light on them, and their conversion to
coloured text. Needs numpy and pillow.

A picture is drawn at 800 x 560, for the page of a phone as it is, and for a
terminal with INK set: on black, where only what matters is lit. `cells` turns
that into letters. Only plain ASCII signs are used: the font of a phone
terminal has no blocks."""
import math, random
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont

W, H = 800, 560
INK = [False]          # drawing for letters: the sky is black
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
    def __init__(s, *stops, ink=None):
        """A sky from top to bottom: colours at equal steps, or (place, colour).
        For letters it is black, or what [ink] says."""
        if INK[0]: stops = ink or ['#000000']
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

# ---- into letters ----
SIGNS = " .'`,:;-_~=+*\"^/\\|()<>[]{}!ivxcoOnuszT7LJYXVAUHN08#%&@MW$"
CW, CH = 8, 16
LUM = np.array([.299, .587, .114], np.float32)
LEVEL = [0, 95, 135, 175, 215, 255]
XT = np.array([[LEVEL[i//36], LEVEL[i//6 % 6], LEVEL[i % 6]] for i in range(216)] + [[8+10*i]*3 for i in range(24)], np.float32)

def _soft(m):
    q = m.reshape(-1, CH, CW)
    for _ in range(2): q = (q+np.roll(q, 1, 1)+np.roll(q, -1, 1)+np.roll(q, 1, 2)+np.roll(q, -1, 2))/5
    return q.reshape(len(m), -1)
def _signs():
    out = []
    f = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', 52)
    for ch in SIGNS:
        i = Image.new('L', (31, 62)); ImageDraw.Draw(i).text((0, 0), ch, font=f, fill=255)
        out.append(np.asarray(i.resize((CW, CH), Image.BOX), np.float32)/255)
    return _soft(np.stack(out).reshape(len(SIGNS), -1)/.62)
MASK = _signs()

def nearest(c, wc=2.2):
    """The closest of the 240 fixed colours of a terminal; its hue counts more
    than how light it is, or everything dark would turn grey."""
    def lab(x):
        l = x @ LUM; return np.stack([l, (x[:, 0]-l)*wc*.7, (x[:, 2]-l)*wc*.55], 1)
    a, b = lab(c.astype(np.float32)), lab(XT)
    return ((a[:, None]-b[None])**2).sum(2).argmin(1)+16

def cells(img, cols, rows, gamma=1.1, floor=.06):
    """Letters on black: how full a sign is stands for the light, its shape for
    the edge that runs through it, its colour for the colour there."""
    im = ImageEnhance.Color(img).enhance(1.3).resize((cols*CW, rows*CH), Image.LANCZOS).filter(ImageFilter.UnsharpMask(5, 130, 1))
    a = np.asarray(im, np.float32).reshape(rows, CH, cols, CW, 3).transpose(0, 2, 1, 3, 4).reshape(rows*cols, CH*CW, 3)
    L = np.clip((a @ LUM)/255-floor, 0, 1)/(1-floor); T = L**gamma*.92
    e = ((T[:, None]-MASK[None])**2).sum(2) + .6*CH*CW*(T.mean(1)[:, None]-MASK.mean(1)[None])**2
    g = e.argmin(1)
    w = (L+.02)[..., None]; col = (a*w).sum(1)/w.sum(1); mx = np.maximum(col.max(1, keepdims=True), 1)
    col = np.clip(col*np.minimum(255/mx, 1.15+1.1*(1-mx/255)), 0, 255)
    F = nearest(col)
    return [(''.join(SIGNS[x] for x in g[r*cols:(r+1)*cols]), F[r*cols:(r+1)*cols]) for r in range(rows)]

def show(cs, font='/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', size=20):
    """The letters as a terminal shows them, to look at."""
    f = ImageFont.truetype(font, size); w = f.getlength('M'); h = int(size*1.17)
    i = Image.new('RGB', (int(w*len(cs[0][0])), h*len(cs)), (12, 12, 12)); d = ImageDraw.Draw(i)
    for r, (t, F) in enumerate(cs):
        for c, ch in enumerate(t):
            if ch != ' ': d.text((w*c, h*r), ch, font=f, fill=tuple(int(v) for v in XT[F[c]-16]))
    return i

SMALL, LARGE = (40, 17), (64, 24)
FACE = (40, 23)            # a face needs more room than a place
def frame(img, size, look=(W/2, H/2, 1.0)):
    """The part of the picture that fits a screen of [size] signs."""
    x, y, z = look; ar = size[0]/(2*size[1]); h = H/z; w = min(W, h*ar); h = w/ar
    x = min(max(x, w/2), W-w/2); y = min(max(y, h/2), H-h/2)
    return img.crop((int(x-w/2), int(y-h/2), int(x+w/2), int(y+h/2)))
