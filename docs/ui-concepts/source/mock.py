import math, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

S = 2  # render scale (editor is 1000x660 design units)
BG = (15, 15, 18); PANEL = (24, 24, 30); BORDER = (39, 39, 49)
GOLD = (245, 183, 0)
MOD = {'PUN': (255, 107, 53), 'COM': (46, 196, 182), 'SAT': (230, 57, 70),
       'SUB': (155, 93, 229), 'AIR': (72, 202, 228), 'CLI': (245, 197, 24)}
FD = '/usr/share/fonts/opentype/inter/'
def font(w, px): return ImageFont.truetype(FD + f'Inter-{w}.otf', int(px * S))
def dfont(w, px): return ImageFont.truetype(FD + f'InterDisplay-{w}.otf', int(px * S))

def R(*v): return tuple(int(round(x * S)) for x in v)

def lerp(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))
def ramp(stops, t):
    t = min(max(t, 0.0), 1.0)
    for i in range(len(stops) - 1):
        p0, c0 = stops[i]; p1, c1 = stops[i + 1]
        if t <= p1: return lerp(c0, c1, (t - p0) / max(p1 - p0, 1e-9))
    return stops[-1][1]

def vgrad(w, h, stops):
    """RGBA image, vertical gradient, stops = [(pos, (r,g,b,a))] with pos 0 = top."""
    arr = np.zeros((h, w, 4), np.uint8)
    for y in range(h):
        arr[y, :, :] = ramp(stops, y / max(h - 1, 1))
    return Image.fromarray(arr, 'RGBA')

def hgrad(w, h, stops):
    arr = np.zeros((h, w, 4), np.uint8)
    for x in range(w):
        arr[:, x, :] = ramp(stops, x / max(w - 1, 1))
    return Image.fromarray(arr, 'RGBA')

def rrect(draw, box, r, fill=None, outline=None, width=1):
    draw.rounded_rectangle(R(*box), radius=int(r * S), fill=fill, outline=outline, width=int(width * S))

def glow(layer, radius, strength=1.0):
    g = layer.filter(ImageFilter.GaussianBlur(radius * S))
    if strength != 1.0:
        a = np.array(g).astype(float); a[..., 3] = np.clip(a[..., 3] * strength, 0, 255); g = Image.fromarray(a.astype(np.uint8))
    return g

# ---------- synthetic "drum loop" spectrum, the same for every concept ----------
random.seed(7); np.random.seed(7)
FREQS = np.logspace(math.log10(20), math.log10(20000), 400)
def spectrum(seed=0, shift=0.0):
    rng = np.random.default_rng(seed)
    lf = np.log2(FREQS)
    db = -14 - 4.6 * np.clip(lf - math.log2(80), 0, None)
    db += 14 * np.exp(-((lf - math.log2(55)) / 0.38) ** 2)      # kick / 808
    db += 6 * np.exp(-((lf - math.log2(200)) / 0.35) ** 2)      # snare body
    db -= 5 * np.exp(-((lf - math.log2(450)) / 0.4) ** 2)       # scooped low mids
    db += 9 * np.exp(-((lf - math.log2(2800)) / 0.55) ** 2)     # snare crack
    db += 11 * np.exp(-((lf - math.log2(9500)) / 0.5) ** 2)     # hats
    db -= 30 * np.clip(math.log2(36) - lf, 0, None)
    db -= 14 * np.clip(lf - math.log2(15000), 0, None)
    n = rng.normal(0, 2.6, len(FREQS)); n = np.convolve(n, np.ones(11) / 11, 'same') * 1.8
    return db + n + shift
SPEC = spectrum(1); PEAK = np.maximum(spectrum(2, 2), SPEC + 3); DRY = spectrum(3, -6) - 3 * np.exp(-((np.log2(FREQS) - math.log2(55)) / 0.4) ** 2)

def fx(f, x0, w): return x0 + w * (math.log10(f / 20) / 3.0)
def dy(db, y0, h, lo=-60, hi=0): return y0 + h * (1 - (min(max(db, lo), hi) - lo) / (hi - lo))

# ---------- base: real HITT screen, re-arranged with the visualizer on top ----------
def base(src='/tmp/ed_comp.png'):
    ed = Image.open(src).convert('RGBA')
    out = Image.new('RGBA', ed.size, BG + (255,))
    out.paste(ed.crop(R(0, 0, 1000, 84)), (0, 0))                       # header
    out.paste(ed.crop(R(0, 84, 1000, 158)), (0, 230 * S))              # chain strip
    out.paste(ed.crop(R(0, 166, 1000, 470)), (0, 308 * S))              # module panel
    out.paste(ed.crop(R(0, 618, 1000, 660)), (0, 618 * S))              # info bar
    d = ImageDraw.Draw(out)
    d.rectangle(R(4, 4, 128, 72), fill=BG + (255,))                     # clear old logo
    return out

VIS = (18, 88, 982, 224)   # visualizer panel, design units

def grid(d, x0, y0, w, h, col, label_col, fnt):
    for f, lab in [(30, '30'), (50, '50'), (100, '100'), (200, '200'), (500, '500'), (1000, '1k'),
                   (2000, '2k'), (5000, '5k'), (10000, '10k')]:
        x = fx(f, x0, w)
        d.line(R(x, y0, x, y0 + h), fill=col, width=1)
        d.text(R(x + 2, y0 + h - 11), lab, fill=label_col, font=fnt)
    for db in (-12, -24, -36, -48):
        y = dy(db, y0, h)
        d.line(R(x0, y, x0 + w, y), fill=col, width=1)

def curve_pts(vals, x0, y0, w, h):
    return [R(fx(f, x0, w), dy(v, y0, h)) for f, v in zip(FREQS, vals)]

def spectrum_fill(img, x0, y0, w, h, stops, line_col, glow_r=3, line_w=1.6, alpha_scale=1.0):
    W, H = img.size
    mask = Image.new('L', (W, H), 0); md = ImageDraw.Draw(mask)
    pts = curve_pts(SPEC, x0, y0, w, h)
    md.polygon([R(x0, y0 + h)] + pts + [R(x0 + w, y0 + h)], fill=int(255 * alpha_scale))
    g = vgrad(int(w * S), int(h * S), stops)
    layer = Image.new('RGBA', (W, H), (0, 0, 0, 0)); layer.paste(g, R(x0, y0))
    layer.putalpha(ImageChops.multiply(mask, layer.getchannel('A')))
    img.alpha_composite(layer)
    ln = Image.new('RGBA', (W, H), (0, 0, 0, 0)); ImageDraw.Draw(ln).line(pts, fill=line_col, width=int(line_w * S), joint='curve')
    if glow_r: img.alpha_composite(glow(ln, glow_r, 1.6))
    img.alpha_composite(ln)

def seg_meter(d, x, y, w, h, level, n, stops, off=(36, 36, 44), gap=1.2, peak=None, horizontal=False):
    """Classic segmented LED meter; level and peak are 0..1."""
    seg = (h - gap * (n - 1)) / n if not horizontal else (w - gap * (n - 1)) / n
    for i in range(n):
        t = (i + 0.5) / n
        lit = t <= level or (peak is not None and abs(t - peak) < 0.5 / n)
        c = ramp(stops, t) if lit else off
        if not horizontal:
            yy = y + h - (i + 1) * seg - i * gap
            d.rounded_rectangle(R(x, yy, x + w, yy + seg), radius=int(0.8 * S), fill=c)
        else:
            xx = x + i * (seg + gap)
            d.rounded_rectangle(R(xx, y, xx + seg, y + h), radius=int(0.8 * S), fill=c)

def gr_meter(img, stops, off=(36, 36, 44), n=24, level=0.32):
    """Replaces the COMP gain-reduction bar in the panel (top-down blocks)."""
    d = ImageDraw.Draw(img)
    x, y, w, h = 921, 352, 28, 212
    d.rectangle(R(910, 336, 960, 568), fill=PANEL + (255,))
    seg = (h - 1.2 * (n - 1)) / n
    for i in range(n):
        t = (i + 0.5) / n
        c = ramp(stops, t) if t <= level else off
        yy = y + i * (seg + 1.2)
        d.rounded_rectangle(R(x, yy, x + w, yy + seg), radius=int(0.8 * S), fill=c)
    d.text(R(x + w / 2, y - 9), '-3.1', fill=(220, 220, 228), font=font('Bold', 9), anchor='mm')

def panel(img, box, fill=PANEL, outline=BORDER):
    d = ImageDraw.Draw(img); rrect(d, box, 6, fill=fill + (255,), outline=outline + (255,), width=1)

def label(d, xy, text, col=(140, 140, 152), px=9, w='SemiBold', anchor='la'):
    d.text(R(*xy), text, fill=col, font=font(w, px), anchor=anchor)

# ---------- logos ----------
def logo_text_layer(size, text, fnt, xy, fill_img, italic_shear=0.0):
    W, H = size
    m = Image.new('L', (W, H), 0); ImageDraw.Draw(m).text(xy, text, font=fnt, fill=255)
    if italic_shear:
        m = m.transform(m.size, Image.AFFINE, (1, italic_shear, -italic_shear * xy[1] * 1.0, 0, 1, 0), Image.BICUBIC)
    lay = Image.new('RGBA', (W, H), (0, 0, 0, 0)); lay.paste(fill_img, (0, 0)); lay.putalpha(m)
    return lay, m

def spectrum_fill_h(img, x0, y0, w, h, hstops, vfade, line_col, glow_r=3, line_w=1.6):
    W, H = img.size
    mask = Image.new('L', (W, H), 0); md = ImageDraw.Draw(mask)
    pts = curve_pts(SPEC, x0, y0, w, h)
    md.polygon([R(x0, y0 + h)] + pts + [R(x0 + w, y0 + h)], fill=255)
    col = hgrad(int(w * S), int(h * S), hstops)
    a = vgrad(int(w * S), int(h * S), [(p, (0, 0, 0, v)) for p, v in vfade]).getchannel('A')
    col.putalpha(a)
    layer = Image.new('RGBA', (W, H), (0, 0, 0, 0)); layer.paste(col, R(x0, y0))
    layer.putalpha(ImageChops.multiply(mask, layer.getchannel('A')))
    img.alpha_composite(layer)
    ln = Image.new('RGBA', (W, H), (0, 0, 0, 0)); ImageDraw.Draw(ln).line(pts, fill=line_col, width=int(line_w * S), joint='curve')
    if glow_r: img.alpha_composite(glow(ln, glow_r, 1.6))
    img.alpha_composite(ln)
