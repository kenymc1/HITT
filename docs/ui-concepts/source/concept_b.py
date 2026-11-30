from mock import *
# Concept B, "Heat": a bar analyzer made of lit blocks that heat up from deep red to white-gold,
# with falling peak caps, amber hardware-style block meters, and HITT on a brushed metal badge.
img = base()
d = ImageDraw.Draw(img)
panel(img, VIS, fill=(20, 19, 24))
x0, y0, w, h = 32, 104, 640, 104
HEAT = [(0, (90, 10, 40)), (0.3, (200, 30, 40)), (0.55, (250, 110, 20)), (0.78, (255, 190, 30)), (1, (255, 244, 200))]
nb, nseg = 56, 26
bw = w / nb; gap = 1.4; sh = (h - gap * (nseg - 1)) / nseg
lf = np.log10(FREQS / 20) / 3.0
lit_layer = Image.new('RGBA', img.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lit_layer)
for b in range(nb):
    sel = (lf >= b / nb) & (lf < (b + 1) / nb)
    v = SPEC[sel].max() if sel.any() else -60
    pv = PEAK[sel].max() if sel.any() else -60
    lv = (min(max(v, -60), 0) + 60) / 60; pl = (min(max(pv, -60), 0) + 60) / 60
    bx = x0 + b * bw
    for i in range(nseg):
        t = (i + 0.5) / nseg
        yy = y0 + h - (i + 1) * sh - i * gap
        if t <= lv:
            ld.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh), fill=ramp(HEAT, t) + (255,))
        else:
            d.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh), fill=(31, 29, 36))
    pi = min(int(pl * nseg), nseg - 1); yy = y0 + h - (pi + 1) * sh - pi * gap
    ld.rectangle(R(bx + 0.8, yy, bx + bw - 0.8, yy + sh * 0.6), fill=(255, 250, 235, 255))
img.alpha_composite(glow(lit_layer, 3, 0.9)); img.alpha_composite(lit_layer)
d = ImageDraw.Draw(img)
for f, lab in [(30, '30'), (50, '50'), (100, '100'), (200, '200'), (500, '500'), (1000, '1k'), (2000, '2k'), (5000, '5k'), (10000, '10k')]:
    label(d, (fx(f, x0, w), y0 + h + 3), lab, (110, 104, 112), 7.5, 'Medium', 'ma')
label(d, (x0, 93), 'ANALYZER', (160, 150, 150), 8, 'Bold')

AMB = [(0, (120, 60, 0)), (0.6, (255, 160, 20)), (0.85, (255, 200, 60)), (0.86, (255, 90, 30)), (1, (255, 40, 30))]
mx = 690
for i, (nm, lv) in enumerate([('IN', (0.64, 0.6)), ('OUT', (0.83, 0.8))]):
    bx = mx + i * 50
    for c in range(2):
        seg_meter(d, bx + c * 14, 100, 11, 100, lv[c], 20, AMB, off=(34, 30, 34), gap=1.6, peak=lv[c] + 0.07)
    label(d, (bx + 12.5, 206), nm, (170, 160, 150), 8, 'Bold', 'ma')
for k, db in enumerate(['0', '-6', '-12', '-24', '-48']):
    t = {'0': 1, '-6': 0.85, '-12': 0.7, '-24': 0.45, '-48': 0.05}[db]
    label(d, (mx + 39, 100 + 100 * (1 - t) - 4), db, (110, 104, 112), 6.5, 'Medium', 'ma')
d.line(R(mx + 98, 98, mx + 98, 214), fill=BORDER, width=S)
for i, (k, lv) in enumerate([('PUN', .55), ('COM', .7), ('SAT', .62), ('SUB', 0), ('AIR', .4), ('CLI', .3)]):
    bx = mx + 106 + i * 29
    c = MOD[k]
    seg_meter(d, bx, 100, 19, 100, lv, 12, [(0, lerp(c, (0, 0, 0), .5)), (1, lerp(c, (255, 255, 255), .3))], off=(34, 30, 34), gap=2)
    d.ellipse(R(bx + 7.5, 203, bx + 11.5, 207), fill=c if lv > 0 else (50, 48, 56))
    label(d, (bx + 9.5, 209), k, (150, 144, 150), 7, 'Bold', 'ma')

gr_meter(img, [(0, (255, 200, 60)), (0.6, (255, 120, 20)), (1, (230, 40, 30))], off=(34, 30, 34))

# logo: brushed metal badge with screws, HITT stamped in dark with a gold edge
W, H = img.size
bx0, by0, bx1, by1 = 14, 14, 122, 64
rng = np.random.default_rng(3)
bw_, bh_ = int((bx1 - bx0) * S), int((by1 - by0) * S)
brushed = np.clip(rng.normal(0, 9, (1, bw_)).repeat(bh_, 0) + np.linspace(200, 120, bh_)[:, None], 0, 255)
metal = np.stack([brushed * 0.98, brushed * 0.95, brushed * 0.9, np.full_like(brushed, 255)], -1).astype(np.uint8)
plate = Image.fromarray(metal, 'RGBA')
pm = Image.new('L', (bw_, bh_), 0); ImageDraw.Draw(pm).rounded_rectangle((0, 0, bw_ - 1, bh_ - 1), radius=7 * S, fill=255)
plate.putalpha(pm)
shadow = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(shadow).rounded_rectangle(R(bx0 + 1, by0 + 3, bx1 + 1, by1 + 4), radius=7 * S, fill=(0, 0, 0, 200))
img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(4 * S)))
img.alpha_composite(plate, R(bx0, by0))
d = ImageDraw.Draw(img)
d.rounded_rectangle(R(bx0, by0, bx1, by1), radius=7 * S, outline=(255, 255, 255, 120), width=S)
for sx, sy in [(bx0 + 6, by0 + 6), (bx1 - 6, by0 + 6), (bx0 + 6, by1 - 6), (bx1 - 6, by1 - 6)]:
    d.ellipse(R(sx - 2.4, sy - 2.4, sx + 2.4, sy + 2.4), fill=(90, 88, 84), outline=(230, 228, 220))
    d.line(R(sx - 1.6, sy, sx + 1.6, sy), fill=(40, 40, 40), width=S)
F = dfont('Black', 34)
cx, cy = (bx0 + bx1) / 2, (by0 + by1) / 2 + 1
d.text(R(cx, cy + 1), 'HITT', font=F, fill=(255, 255, 255, 140), anchor='mm')
d.text(R(cx, cy), 'HITT', font=F, fill=(28, 26, 30), anchor='mm')
d.line(R(bx0 + 10, by1 - 11, bx1 - 10, by1 - 11), fill=GOLD, width=int(1.2 * S))
img.convert('RGB').save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_b.png')
