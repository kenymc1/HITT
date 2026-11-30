from mock import *
import sys
# Look 4, "Heat + Prism logo" (with module activity ghosts): Heat's block analyzer and amber meters,
# Prism's gold HITT logo with the hit spike, and a styled McEastland Media Group maker line.
# Based on Heat: a bar analyzer made of lit blocks that heat up from deep red to white-gold,
# with falling peak caps, amber hardware-style block meters, and HITT on a brushed metal badge.
img = base()
d = ImageDraw.Draw(img)
panel(img, VIS, fill=(20, 19, 24))
import analyzers
MODE = sys.argv[2] if len(sys.argv) > 2 else 'heat'
MODES = ['heat', 'prism', 'waterfall']
getattr(analyzers, MODE)(img)
analyzers.switcher(img, 32, 89.5, ['HEAT', 'PRISM', 'WATERFALL'], MODES.index(MODE))
d = ImageDraw.Draw(img)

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


# ---- ghosts: each module's live activity drawn faintly behind its tile, and big behind the open panel ----
def env(times, decay, tt, attack=0.004):
    e = np.zeros_like(tt)
    for t0 in times:
        dt = tt - t0
        e = np.maximum(e, np.where(dt >= 0, np.minimum(dt / attack, 1) * np.exp(-dt / decay), 0))
    return e
KICKS = [0, 0.75, 1.5, 2.0, 2.75, 3.5, 3.75]; SNARES = [1.0, 3.0]; HATS = list(np.arange(0, 4.0, 0.25))
def ghost_signal(key, tt):
    rng = np.random.default_rng(5)
    if key == 'PUN': return np.clip(env(KICKS, 0.06, tt) * 0.95 + env(SNARES, 0.05, tt) * 0.8 + env(HATS, 0.015, tt) * 0.3, 0, 1)
    if key == 'COM': return np.clip(env(KICKS, 0.22, tt, 0.02) * 0.8 + env(SNARES, 0.18, tt, 0.02) * 0.6, 0, 1)
    if key == 'SAT': return np.clip(0.25 + env(KICKS, 0.3, tt, 0.01) * 0.55 + env(SNARES, 0.2, tt) * 0.4 + 0.04 * np.sin(tt * 37), 0, 1)
    if key == 'SUB': return np.zeros_like(tt)
    if key == 'AIR': return np.clip(env(HATS, 0.05, tt) * 0.55 + env(SNARES, 0.12, tt) * 0.5 + 0.1, 0, 1)
    if key == 'CLI': return np.clip((env(KICKS, 0.03, tt) * 0.9 + env(SNARES, 0.03, tt) * 0.7) ** 2, 0, 1)
KEYS = ['PUN', 'COM', 'SAT', 'SUB', 'AIR', 'CLI']
TILE_X = [17, 182, 347, 512, 677, 842]
bgmask_src = np.array(img.convert('RGB')).astype(int)
def bg_mask(cols):
    m = np.zeros(bgmask_src.shape[:2], bool)
    for c in cols: m |= (np.abs(bgmask_src - np.array(c)).max(-1) <= 2)
    return Image.fromarray((m * 255).astype(np.uint8), 'L')
mt = np.array(bg_mask([(34, 34, 42), (46, 46, 54)])); mp = np.array(bg_mask([(24, 24, 30)]))
reg = np.zeros_like(mt); reg[R(0, 232)[1]:R(0, 304)[1], :] = 1
regp = np.zeros_like(mp); regp[R(0, 309)[1]:R(0, 612)[1], :] = 1
mask = Image.fromarray(np.maximum(mt * reg, mp * regp).astype(np.uint8), 'L')
gl = Image.new('RGBA', img.size, (0, 0, 0, 0)); gd = ImageDraw.Draw(gl)
def draw_ghost(key, x, y, w, h, fill_a, line_a, hang=False, samples=240, dur=4.0):
    c = MOD[key]
    tt = np.linspace(0, dur, samples)
    v = ghost_signal(key, tt)
    xs = x + w * np.arange(samples) / (samples - 1)
    if hang:   # gain reduction hangs down from the top
        pts = [R(px, y + h * 0.85 * vv) for px, vv in zip(xs, v)]
        poly = [R(x, y)] + pts + [R(x + w, y)]
    else:
        pts = [R(px, y + h - h * 0.9 * vv) for px, vv in zip(xs, v)]
        poly = [R(x, y + h)] + pts + [R(x + w, y + h)]
    gd.polygon(poly, fill=c + (fill_a,))
    gd.line(pts, fill=lerp(c, (255, 255, 255), 0.2) + (line_a,), width=int(1.2 * S), joint='curve')
for k, x in zip(KEYS, TILE_X):
    draw_ghost(k, x + 2, 238, 137, 60, 26, 75, hang=(k == 'COM'), samples=160)
# the open panel (COMP): a large gain-reduction trace across the whole panel
draw_ghost('COM', 20, 312, 960, 280, 14, 46, hang=True, samples=600, dur=2.2)
gl_masked = Image.new('RGBA', img.size, (0, 0, 0, 0))
gl_masked = Image.composite(gl, gl_masked, mask)
img.alpha_composite(gl_masked)
# logo: gold gradient HITT with a transient spike cut through it
W, H = img.size
F = dfont('Black', 40)
bb = ImageDraw.Draw(img).textbbox(R(18, 12), 'HITT', font=F)
top, bot = bb[1] / S, bb[3] / S
gold = vgrad(W, H, [(0, (255, 236, 160, 255)), (top / 660, (255, 222, 110, 255)), (bot / 660, (214, 120, 0, 255)), (1, (214, 120, 0, 255))])
lay, m = logo_text_layer(img.size, 'HITT', F, R(18, 12), gold, italic_shear=0.14)
halo = m.filter(ImageFilter.GaussianBlur(7 * S)).point(lambda v: int(v * 0.45))
hl = Image.new('RGBA', img.size, (245, 150, 0, 255)); hl.putalpha(halo); img.alpha_composite(hl)
img.alpha_composite(lay)
mid = (top + bot) / 2
pts = [(12, mid), (38, mid), (44, mid), (50, mid - 17), (57, mid + 15), (63, mid - 8), (68, mid + 5), (73, mid - 1), (78, mid), (122, mid)]
cut = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(cut).line([R(*p) for p in pts], fill=BG + (255,), width=int(3.4 * S), joint='curve')
img.alpha_composite(cut)
ln = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(ln).line([R(*p) for p in pts], fill=(255, 248, 220, 255), width=int(1.2 * S), joint='curve')
img.alpha_composite(glow(ln, 2.5, 1.8)); img.alpha_composite(ln)

# maker line: clear the old text, then "DRUM PROCESSOR" plus a styled McEastland Media Group
d = ImageDraw.Draw(img)
d.rectangle(R(126, 8, 322, 72), fill=BG + (255,))
def spaced(draw, xy, text, fnt, fill, track):
    x, y = xy
    for ch in text:
        draw.text(R(x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) / S + track
    return x
spaced(d, (136, 17), 'DRUM PROCESSOR', font('Bold', 10.5), (236, 236, 240), 1.6)
# gold rule with a small diamond
d.line(R(136, 36, 316, 36), fill=(70, 60, 40), width=S)
d.line(R(136, 36, 196, 36), fill=GOLD, width=S)
d.polygon([R(199, 33), R(202, 36), R(199, 39), R(196, 36)], fill=GOLD)
# McEASTLAND in a gold gradient, MEDIA GROUP in light grey, both letter-spaced
W2, H2 = img.size
gl = vgrad(W2, H2, [(0, (255, 232, 150, 255)), (44 / 660, (255, 228, 140, 255)), (56 / 660, (225, 140, 10, 255)), (1, (225, 140, 10, 255))])
m = Image.new('L', img.size, 0); md = ImageDraw.Draw(m)
fm = font('ExtraBold', 10.5)
x = 136
for ch in 'McEASTLAND':
    md.text(R(x, 43), ch, font=fm, fill=255); x += md.textlength(ch, font=fm) / S + 1.3
lay = Image.new('RGBA', img.size, (0, 0, 0, 0)); lay.paste(gl, (0, 0)); lay.putalpha(m)
img.alpha_composite(lay)
d = ImageDraw.Draw(img)
spaced(d, (x + 5, 43), 'MEDIA GROUP', font('Medium', 10.5), (170, 170, 182), 1.3)
img.convert('RGB').save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_d.png')
