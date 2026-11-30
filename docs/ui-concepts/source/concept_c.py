from mock import *
# Concept C, "Waterfall": a scrolling spectrogram (time left to right, low end at the bottom) in
# ice-blue to gold, cool LED meters, and a "HiTT" logo whose i-dot is a glowing gold hit.
img = base()
d = ImageDraw.Draw(img)
panel(img, VIS, fill=(17, 18, 24))
x0, y0, w, h = 52, 102, 620, 104
ICE = [(0, (12, 12, 20)), (0.25, (30, 20, 80)), (0.45, (20, 90, 150)), (0.62, (30, 190, 210)), (0.8, (245, 190, 40)), (1, (255, 250, 230))]
cols, rows = int(w * S), int(h * S)
t = np.linspace(0, 4.0, cols)[None, :]                 # seconds across the view
fr = np.logspace(math.log10(20), math.log10(20000), rows)[::-1][:, None]
lf = np.log2(fr)
def hits(times, decay):
    e = np.zeros_like(t)
    for tt in times: e = np.maximum(e, np.where(t >= tt, np.exp(-(t - tt) / decay), 0))
    return e
beat = 0.5
kick = hits([0, 1.5, 2.0, 3.5, 3.75], 0.32)
snare = hits([1.0, 3.0], 0.16)
hats = hits(np.arange(0, 4.0, beat / 2), 0.05)
E = (kick * np.exp(-((lf - math.log2(50)) / 0.7) ** 2) * 1.0
     + hits([0, 1.5, 2.0, 3.5, 3.75, 1.0, 3.0], 0.012) * np.exp(-((lf - math.log2(1500)) / 3.0) ** 2) * 0.5
     + snare * (np.exp(-((lf - math.log2(200)) / 0.6) ** 2) * 0.8 + np.exp(-((lf - math.log2(3500)) / 1.3) ** 2) * 0.75)
     + hats * np.exp(-((lf - math.log2(10000)) / 0.8) ** 2) * 0.7)
E = E + np.abs(np.random.default_rng(4).normal(0, 0.012, E.shape)) * np.exp(-((lf - math.log2(400)) / 4) ** 2)
E = np.clip(E, 0, 1.2) / 1.2
E = np.convolve(E.ravel(), np.ones(3) / 3, 'same').reshape(E.shape)
rgb = np.zeros((rows, cols, 4), np.uint8)
lut = np.array([ramp(ICE, i / 255) for i in range(256)], np.uint8)
idx = np.clip((np.clip(E, 0, 1) ** 0.7 * 255).astype(int), 0, 255)
rgb[..., :3] = lut[idx]; rgb[..., 3] = 255
spec = Image.fromarray(rgb, 'RGBA')
m = Image.new('L', spec.size, 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, cols - 1, rows - 1), radius=3 * S, fill=255)
img.paste(spec, R(x0, y0), m)
d = ImageDraw.Draw(img)
fade = hgrad(int(30 * S), rows, [(0, (17, 18, 24, 255)), (1, (17, 18, 24, 0))]); img.alpha_composite(fade, R(x0, y0))
d.line(R(x0 + w - 1, y0, x0 + w - 1, y0 + h), fill=(255, 255, 255, 160), width=S)   # "now" playhead
for f, lab in [(50, '50'), (100, '100'), (200, '200'), (500, '500'), (1000, '1k'), (2000, '2k'), (5000, '5k'), (10000, '10k')]:
    yy = y0 + h * (1 - math.log10(f / 20) / 3.0)
    label(d, (x0 - 5, yy - 4), lab, (110, 120, 140), 7, 'Medium', 'ra')
    d.line(R(x0 - 3, yy, x0, yy), fill=(70, 76, 96), width=S)
label(d, (x0, 90), 'SPECTRUM', (140, 160, 185), 8, 'Bold')
label(d, (x0 + w - 2, 90), 'NOW', (200, 210, 230), 7.5, 'Bold', 'ra')

ICELED = [(0, (20, 120, 170)), (0.55, (40, 200, 220)), (0.8, (190, 250, 255)), (0.88, (255, 200, 60)), (1, (255, 70, 60))]
mx = 690
for i, (nm, lv) in enumerate([('IN', (0.62, 0.6)), ('OUT', (0.83, 0.8))]):
    bx = mx + i * 44
    for c in range(2):
        seg_meter(d, bx + c * 13, 100, 10, 102, lv[c], 24, ICELED, off=(30, 33, 44), gap=1.1, peak=lv[c] + 0.06)
    label(d, (bx + 11, 207), nm, (150, 164, 185), 8, 'Bold', 'ma')
d.line(R(mx + 90, 98, mx + 90, 214), fill=(40, 44, 58), width=S)
for i, (k, lv) in enumerate([('PUN', .55), ('COM', .7), ('SAT', .62), ('SUB', 0), ('AIR', .4), ('CLI', .3)]):
    bx = mx + 100 + i * 31
    c = MOD[k]
    seg_meter(d, bx, 100, 20, 102, lv, 20, [(0, lerp(c, (10, 10, 30), .6)), (0.7, c), (1, lerp(c, (255, 255, 255), .5))], off=(30, 33, 44), gap=1.1)
    label(d, (bx + 10, 207), k, (150, 164, 185), 7.5, 'Bold', 'ma')

gr_meter(img, [(0, (190, 250, 255)), (0.4, (40, 200, 220)), (1, (40, 90, 200))], off=(30, 33, 44))

# logo: "HiTT", white to ice gradient, the i's dot is a glowing gold hit
W, H = img.size
F = dfont('Black', 40)
tx, ty = 18, 12
ice = vgrad(W, H, [(0, (255, 255, 255, 255)), (0.04, (255, 255, 255, 255)), (0.09, (150, 200, 230, 255)), (1, (150, 200, 230, 255))])
lay, m = logo_text_layer(img.size, 'HıTT', F, R(tx, ty), ice)
halo = m.filter(ImageFilter.GaussianBlur(6 * S)).point(lambda v: int(v * 0.35))
hl = Image.new('RGBA', img.size, (60, 170, 230, 255)); hl.putalpha(halo); img.alpha_composite(hl)
img.alpha_composite(lay)
dd = ImageDraw.Draw(img)
hw = dd.textlength('H', font=F) / S; iw = dd.textlength('ı', font=F) / S
bb = dd.textbbox(R(tx, ty), 'H', font=F); cap_top = bb[1] / S
cx, cy, r = tx + hw + iw / 2, cap_top - 1, 4.6
dot = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(dot).ellipse(R(cx - r, cy - r, cx + r, cy + r), fill=(255, 200, 40, 255))
img.alpha_composite(glow(dot, 5, 2.2)); img.alpha_composite(dot)
ImageDraw.Draw(img).ellipse(R(cx - r * 0.45, cy - r * 0.55, cx + r * 0.1, cy - r * 0.05), fill=(255, 250, 220, 255))
img.convert('RGB').save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_c.png')
