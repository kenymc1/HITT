from mock import *

HEAT = [(0, (90, 10, 40)), (0.3, (200, 30, 40)), (0.55, (250, 110, 20)), (0.78, (255, 190, 30)), (1, (255, 244, 200))]
FREQ_LABELS = [(30, '30'), (50, '50'), (100, '100'), (200, '200'), (500, '500'), (1000, '1k'), (2000, '2k'), (5000, '5k'), (10000, '10k')]

def heat(img, x0=32, y0=104, w=640, h=104):
    d = ImageDraw.Draw(img)
    nb, nseg = 56, 26
    bw = w / nb; gap = 1.4; sh = (h - gap * (nseg - 1)) / nseg
    lf = np.log10(FREQS / 20) / 3.0
    lit = Image.new('RGBA', img.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lit)
    for b in range(nb):
        sel = (lf >= b / nb) & (lf < (b + 1) / nb)
        v = SPEC[sel].max() if sel.any() else -60
        pv = PEAK[sel].max() if sel.any() else -60
        lv = (min(max(v, -60), 0) + 60) / 60; pl = (min(max(pv, -60), 0) + 60) / 60
        bx = x0 + b * bw
        for i in range(nseg):
            t = (i + 0.5) / nseg
            yy = y0 + h - (i + 1) * sh - i * gap
            if t <= lv: ld.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh), fill=ramp(HEAT, t) + (255,))
            else: d.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh), fill=(31, 29, 36))
        pi = min(int(pl * nseg), nseg - 1); yy = y0 + h - (pi + 1) * sh - pi * gap
        ld.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh * 0.6), fill=(255, 250, 235, 255))
    img.alpha_composite(glow(lit, 3, 0.9)); img.alpha_composite(lit)
    d = ImageDraw.Draw(img)
    for f, lab in FREQ_LABELS: label(d, (fx(f, x0, w), y0 + h + 3), lab, (110, 104, 112), 7.5, 'Medium', 'ma')

def prism(img, x0=32, y0=104, w=640, h=104):
    d = ImageDraw.Draw(img)
    for f, lab in FREQ_LABELS:
        x = fx(f, x0, w); d.line(R(x, y0, x, y0 + h), fill=(34, 32, 40), width=1)
        label(d, (x, y0 + h + 3), lab, (110, 104, 112), 7.5, 'Medium', 'ma')
    for db in (-12, -24, -36, -48):
        y = dy(db, y0, h); d.line(R(x0, y, x0 + w, y), fill=(34, 32, 40), width=1)
    gh = Image.new('RGBA', img.size, (0, 0, 0, 0))
    ImageDraw.Draw(gh).line(curve_pts(DRY, x0, y0, w, h), fill=(150, 150, 165, 120), width=int(1.1 * S))
    img.alpha_composite(gh)
    spectrum_fill_h(img, x0, y0, w, h,
        [(0, (235, 40, 80, 255)), (0.18, (255, 110, 40, 255)), (0.38, (245, 183, 0, 255)), (0.58, (120, 220, 90, 255)),
         (0.78, (40, 200, 230, 255)), (1, (150, 90, 255, 255))],
        [(0, 235), (0.55, 140), (1, 10)], (255, 250, 235, 255), glow_r=3.5, line_w=1.4)
    d = ImageDraw.Draw(img)
    label(d, (x0 + w - 4, 93), 'AFTER', (255, 240, 210), 7.5, 'Bold', 'ra')
    label(d, (x0 + w - 40, 93), 'BEFORE', (130, 130, 145), 7.5, 'Bold', 'ra')

ICE = [(0, (20, 19, 24)), (0.22, (40, 14, 30)), (0.42, (150, 20, 40)), (0.62, (250, 110, 20)), (0.8, (255, 200, 50)), (1, (255, 250, 230))]
def waterfall(img, x0=58, y0=104, w=614, h=104):
    d = ImageDraw.Draw(img)
    cols, rows = int(w * S), int(h * S)
    t = np.linspace(0, 4.0, cols)[None, :]
    fr = np.logspace(math.log10(20), math.log10(20000), rows)[::-1][:, None]
    lf = np.log2(fr)
    def hits(times, decay):
        e = np.zeros_like(t)
        for tt in times: e = np.maximum(e, np.where(t >= tt, np.exp(-(t - tt) / decay), 0))
        return e
    kick = hits([0, 0.75, 1.5, 2.0, 2.75, 3.5, 3.75], 0.32); snare = hits([1.0, 3.0], 0.16); hats = hits(np.arange(0, 4.0, 0.25), 0.05)
    E = (kick * np.exp(-((lf - math.log2(50)) / 0.7) ** 2)
         + hits([0, 0.75, 1.5, 2.0, 2.75, 3.5, 3.75, 1.0, 3.0], 0.012) * np.exp(-((lf - math.log2(1500)) / 3.0) ** 2) * 0.5
         + snare * (np.exp(-((lf - math.log2(200)) / 0.6) ** 2) * 0.8 + np.exp(-((lf - math.log2(3500)) / 1.3) ** 2) * 0.75)
         + hats * np.exp(-((lf - math.log2(10000)) / 0.8) ** 2) * 0.7)
    E = np.clip(E, 0, 1.2) / 1.2
    lut = np.array([ramp(ICE, i / 255) for i in range(256)], np.uint8)
    idx = np.clip((np.clip(E, 0, 1) ** 0.7 * 255).astype(int), 0, 255)
    rgb = np.zeros((rows, cols, 4), np.uint8); rgb[..., :3] = lut[idx]; rgb[..., 3] = 255
    spec = Image.fromarray(rgb, 'RGBA')
    m = Image.new('L', spec.size, 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, cols - 1, rows - 1), radius=3 * S, fill=255)
    img.paste(spec, R(x0, y0), m)
    fade = hgrad(int(30 * S), rows, [(0, (20, 19, 24, 255)), (1, (20, 19, 24, 0))]); img.alpha_composite(fade, R(x0, y0))
    d = ImageDraw.Draw(img)
    d.line(R(x0 + w - 1, y0, x0 + w - 1, y0 + h), fill=(255, 240, 210, 170), width=S)
    for f, lab in [(50, '50'), (100, '100'), (200, '200'), (500, '500'), (1000, '1k'), (2000, '2k'), (5000, '5k'), (10000, '10k')]:
        yy = y0 + h * (1 - math.log10(f / 20) / 3.0)
        label(d, (x0 - 5, yy - 4), lab, (110, 104, 112), 7, 'Medium', 'ra')
    label(d, (x0 + w - 2, 93), 'NOW', (220, 205, 180), 7.5, 'Bold', 'ra')
    label(d, (x0, y0 + h + 3), 'last 4 seconds', (110, 104, 112), 7.5, 'Medium')

def switcher(img, x, y, items, sel):
    d = ImageDraw.Draw(img)
    f = font('Bold', 7.5)
    pads = [d.textlength(t, font=f) / S + 14 for t in items]
    W = sum(pads)
    rrect(d, (x, y, x + W, y + 12), 6, fill=(30, 28, 34, 255), outline=(52, 48, 58, 255), width=1)
    cx = x
    for i, (t, p) in enumerate(zip(items, pads)):
        if i == sel:
            g = hgrad(int(p * S), int(12 * S), [(0, (255, 214, 90, 255)), (1, (240, 150, 10, 255))])
            mm = Image.new('L', g.size, 0); ImageDraw.Draw(mm).rounded_rectangle((0, 0, g.size[0] - 1, g.size[1] - 1), radius=6 * S, fill=255)
            img.paste(g, R(cx, y), mm); d = ImageDraw.Draw(img)
            d.text(R(cx + p / 2, y + 6.3), t, font=f, fill=(30, 20, 10), anchor='mm')
        else:
            d.text(R(cx + p / 2, y + 6.3), t, font=f, fill=(150, 142, 150), anchor='mm')
        cx += p
