from mock import *
import sys
import analyzers
# Look 5b (HITT 0.3 proposal): look 5 plus BITE (noise and sample layer), a MASTER strip with a big global MIX,
# DENSITY (stackable 1x, 2x, 4x) and a vintage EQ, more COMP styles, SUB Growl, and preset locks and style filters.
# Usage: concept_f.py out.png [comp|bite] [menu]
OUT = sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_e.png'
SEL = sys.argv[2] if len(sys.argv) > 2 else 'verb'
MENU = len(sys.argv) > 3 and sys.argv[3] == 'menu'

W, H = 1000, 716
img = Image.new('RGBA', R(W, H), BG + (255,))
d = ImageDraw.Draw(img)
MOD2 = dict(MOD)
MOD2['PIT'] = (255, 95, 170)
MOD2['VRB'] = (132, 214, 92)
TXT = (236, 236, 240); DIM = (150, 150, 162); MUTED = (110, 104, 112)
DY = 28   # everything below the header moves down by the new preset bar


def button(d, box, text, fill=(34, 34, 42), outline=(52, 52, 62), col=(170, 170, 182), px=11, w='Bold', r=4):
    rrect(d, box, r, fill=fill + (255,), outline=outline + (255,), width=1)
    x0, y0, x1, y1 = box
    d.text(R((x0 + x1) / 2, (y0 + y1) / 2 + 0.3), text, font=font(w, px), fill=col, anchor='mm')


def knob(img, cx, cy, r, val, col, name=None, value=None, bipolar=False, name_px=9, value_px=11.5, value_gap=14, mod=None):
    if mod:   # (depth, colour): a thin outer ring shows how far the knob moves on its own
        mdepth, mcol = mod
        dd = ImageDraw.Draw(img); rr = r + 5.5
        a_lo, a_hi = 135 + 270 * max(0, val - mdepth), 135 + 270 * min(1, val + mdepth)
        dd.arc(R(cx - rr, cy - rr, cx + rr, cy + rr), a_lo, a_hi, fill=mcol, width=int(2.2 * S))
        dd.ellipse(R(cx + r * 0.78 - 3.6, cy - r * 0.78 - 3.6, cx + r * 0.78 + 3.6, cy - r * 0.78 + 3.6), fill=mcol, outline=(20, 20, 24), width=S)
    d = ImageDraw.Draw(img)
    tw = 0.17 * r
    box = R(cx - r, cy - r, cx + r, cy + r)
    d.arc(box, 135, 405, fill=(40, 40, 50), width=int(tw * S))
    a0 = 270 if bipolar else 135
    a1 = 135 + 270 * val
    if abs(a1 - a0) > 0.5:
        lay = Image.new('RGBA', img.size, (0, 0, 0, 0))
        ImageDraw.Draw(lay).arc(box, min(a0, a1), max(a0, a1), fill=col + (255,), width=int(tw * S))
        img.alpha_composite(glow(lay, 2.2, 0.7)); img.alpha_composite(lay)
        d = ImageDraw.Draw(img)
    ri = r * 0.74
    g = vgrad(int(2 * ri * S), int(2 * ri * S), [(0, (66, 66, 74, 255)), (1, (22, 22, 26, 255))])
    m = Image.new('L', g.size, 0); ImageDraw.Draw(m).ellipse((0, 0, g.size[0] - 1, g.size[1] - 1), fill=255)
    img.paste(g, R(cx - ri, cy - ri), m)
    d = ImageDraw.Draw(img)
    d.ellipse(R(cx - ri, cy - ri, cx + ri, cy + ri), outline=(10, 10, 12), width=S)
    ang = math.radians(a1)
    p0 = (cx + math.cos(ang) * ri * 0.38, cy + math.sin(ang) * ri * 0.38)
    p1 = (cx + math.cos(ang) * ri * 0.8, cy + math.sin(ang) * ri * 0.8)
    d.line([R(*p0), R(*p1)], fill=(240, 240, 244), width=int(max(2.2, r * 0.09) * S))
    if bipolar:
        d.ellipse(R(cx - 2.4, cy - r - 2.4, cx + 2.4, cy - r + 2.4), fill=col)
    if name: label(d, (cx, cy - r - (21 if mod else 17)), name, (176, 176, 188), name_px, 'Bold', 'ma')
    if value: label(d, (cx, cy + r + value_gap - 4), value, TXT, value_px, 'Medium', 'ma')


def power(d, cx, cy, col, on=True):
    c = col if on else (120, 120, 130)
    d.ellipse(R(cx - 9, cy - 9, cx + 9, cy + 9), fill=lerp(c, (0, 0, 0), 0.7) + (255,))
    d.arc(R(cx - 5.2, cy - 5.2, cx + 5.2, cy + 5.2), 300, 600, fill=c, width=int(1.6 * S))
    d.line(R(cx, cy - 6.5, cx, cy - 1), fill=c, width=int(1.6 * S))


def tri(d, cx, cy, s, col, left=False):
    if left: d.polygon([R(cx + s * 0.5, cy - s), R(cx + s * 0.5, cy + s), R(cx - s * 0.6, cy)], fill=col)
    else: d.polygon([R(cx - s * 0.5, cy - s), R(cx - s * 0.5, cy + s), R(cx + s * 0.6, cy)], fill=col)


# ---------------- header: logo, maker line, buttons, INTENSITY, IN / OUT ----------------
F = dfont('Black', 40)
bb = d.textbbox(R(18, 12), 'HITT', font=F)
top, bot = bb[1] / S, bb[3] / S
gold = vgrad(*img.size, [(0, (255, 236, 160, 255)), (top / H, (255, 222, 110, 255)), (bot / H, (214, 120, 0, 255)), (1, (214, 120, 0, 255))])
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
d = ImageDraw.Draw(img)


def spaced(draw, xy, text, fnt, fill, track):
    x, y = xy
    for ch in text:
        draw.text(R(x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) / S + track
    return x


spaced(d, (136, 17), 'DRUM PROCESSOR', font('Bold', 10.5), TXT, 1.6)
d.line(R(136, 36, 316, 36), fill=(70, 60, 40), width=S)
d.line(R(136, 36, 196, 36), fill=GOLD, width=S)
d.polygon([R(199, 33), R(202, 36), R(199, 39), R(196, 36)], fill=GOLD)
gl = vgrad(*img.size, [(0, (255, 232, 150, 255)), (44 / H, (255, 228, 140, 255)), (56 / H, (225, 140, 10, 255)), (1, (225, 140, 10, 255))])
mm = Image.new('L', img.size, 0); md = ImageDraw.Draw(mm)
fm = font('ExtraBold', 10.5); x = 136
for ch in 'McEASTLAND':
    md.text(R(x, 43), ch, font=fm, fill=255); x += md.textlength(ch, font=fm) / S + 1.3
lay = Image.new('RGBA', img.size, (0, 0, 0, 0)); lay.paste(gl, (0, 0)); lay.putalpha(mm); img.alpha_composite(lay)
d = ImageDraw.Draw(img)
spaced(d, (x + 5, 43), 'MEDIA GROUP', font('Medium', 10.5), (170, 170, 182), 1.3)

button(d, (331, 22, 441, 52), 'ZERO LATENCY', fill=GOLD, outline=(255, 205, 60), col=(26, 20, 6))
button(d, (447, 22, 557, 52), 'LINEAR PHASE')
button(d, (580, 22, 692, 52), 'AUTO CAL')
button(d, (700, 22, 790, 52), 'MAGIC', fill=(58, 46, 14), outline=(84, 68, 24), col=GOLD)

# INTENSITY: one gold knob that scales every module at once
knob(img, 836, 38, 21, 0.72, GOLD, bipolar=False)
d = ImageDraw.Draw(img)
label(d, (836, 3), 'INTENSITY', (255, 214, 110), 8, 'ExtraBold', 'ma')
label(d, (836, 61), '120%', TXT, 10.5, 'Medium', 'ma')
for cx, nm, v in [(900, 'INPUT', '0.0 dB'), (963, 'OUTPUT', '0.0 dB')]:
    knob(img, cx, 38, 13, 0.5, (130, 130, 140), bipolar=True)
    d = ImageDraw.Draw(img)
    label(d, (cx, 5), nm, (176, 176, 188), 8, 'Bold', 'ma')
    label(d, (cx, 61), v, TXT, 10.5, 'Medium', 'ma')
d.line(R(16, 76, 984, 76), fill=BORDER, width=S)

# ---------------- preset and snapshot bar (new) ----------------
y0, y1 = 82, 106
cy = (y0 + y1) / 2
button(d, (16, y0, 38, y1), '', r=4); tri(d, 27, cy, 3.6, (190, 190, 200), left=True)
rrect(d, (42, y0, 318, y1), 4, fill=(22, 22, 28, 255), outline=(60, 54, 40, 255), width=1)
label(d, (52, cy - 5), 'PRESET', (130, 118, 90), 7, 'Bold')
PNAME, PCAT = ('Lo-Fi Tape', 'LO-FI') if MENU else ('Trap Knock', 'DRUM BUS')
label(d, (92, cy - 6.8), PNAME, TXT, 11.5, 'Bold')
label(d, (92 + d.textlength(PNAME, font=font('Bold', 11.5)) / S + 10, cy - 4.6), PCAT, MUTED, 7.5, 'Bold')
d.polygon([R(300, cy - 2), R(308, cy - 2), R(304, cy + 3)], fill=(190, 190, 200))
button(d, (322, y0, 344, y1), '', r=4); tri(d, 333, cy, 3.6, (190, 190, 200))
button(d, (350, y0, 398, y1), 'SAVE', px=9.5)
# ROLL: random settings, with a dice icon
rrect(d, (404, y0, 470, y1), 4, fill=(34, 34, 42, 255), outline=(52, 52, 62, 255), width=1)
rrect(d, (412, cy - 7, 426, cy + 7), 3, fill=(236, 236, 240, 255))
for px, py in [(-3.4, -3.4), (0, 0), (3.4, 3.4)]:
    d.ellipse(R(419 + px - 1.3, cy + py - 1.3, 419 + px + 1.3, cy + py + 1.3), fill=(30, 30, 36))
label(d, (450, cy - 5.4), 'ROLL', (170, 170, 182), 9.5, 'Bold', 'ma')
# snapshots A-D
label(d, (600, cy - 4.6), 'SNAPSHOTS', MUTED, 7.5, 'Bold', 'ra')
for i, s in enumerate('ABCD'):
    bx = 608 + i * 32
    if i == 0:
        g = vgrad(int(28 * S), int(24 * S), [(0, (255, 214, 90, 255)), (1, (240, 150, 10, 255))])
        mk = Image.new('L', g.size, 0); ImageDraw.Draw(mk).rounded_rectangle((0, 0, g.size[0] - 1, g.size[1] - 1), radius=4 * S, fill=255)
        img.paste(g, R(bx, y0), mk); d = ImageDraw.Draw(img)
        d.text(R(bx + 14, cy + 0.3), s, font=font('ExtraBold', 11), fill=(30, 20, 10), anchor='mm')
    else:
        button(d, (bx, y0, bx + 28, y1), s, px=11, col=(190, 190, 200) if i < 3 else (110, 110, 122))
        if i < 3: d.ellipse(R(bx + 22, y0 + 4, bx + 25, y0 + 7), fill=GOLD)
button(d, (738, y0, 784, y1), 'COPY', px=9)
# undo / redo with arrow icons
for i, (bx, t) in enumerate([(880, 'UNDO'), (934, 'REDO')]):
    rrect(d, (bx, y0, bx + 50, y1), 4, fill=(34, 34, 42, 255), outline=(52, 52, 62, 255), width=1)
    ax = bx + 11
    d.arc(R(ax - 5, cy - 4, ax + 5, cy + 6), 180, 360, fill=(190, 190, 200), width=int(1.5 * S))
    ex = ax - 5 if i == 0 else ax + 5
    d.polygon([R(ex - 3.2, cy + 0.2), R(ex + 3.2, cy + 0.2), R(ex, cy + 4.2)], fill=(190, 190, 200))
    label(d, (bx + 32, cy - 4.9), t, (170, 170, 182), 8.5, 'Bold', 'ma')

# ---------------- ghosts (activity traces) ----------------
def env(times, decay, tt, attack=0.004):
    e = np.zeros_like(tt)
    for t0 in times:
        dt = tt - t0
        e = np.maximum(e, np.where(dt >= 0, np.minimum(dt / attack, 1) * np.exp(-dt / decay), 0))
    return e
KICKS = [0, 0.75, 1.5, 2.0, 2.75, 3.5, 3.75]; SNARES = [1.0, 3.0]; HATS = list(np.arange(0, 4.0, 0.25))
def ghost_signal(key, tt):
    if key == 'PUN': return np.clip(env(KICKS, 0.06, tt) * 0.95 + env(SNARES, 0.05, tt) * 0.8 + env(HATS, 0.015, tt) * 0.3, 0, 1)
    if key == 'COM': return np.clip(env(KICKS, 0.22, tt, 0.02) * 0.8 + env(SNARES, 0.18, tt, 0.02) * 0.6, 0, 1)
    if key == 'SAT': return np.clip(0.25 + env(KICKS, 0.3, tt, 0.01) * 0.55 + env(SNARES, 0.2, tt) * 0.4 + 0.04 * np.sin(tt * 37), 0, 1)
    if key == 'SUB': return np.zeros_like(tt)
    if key == 'AIR': return np.clip(env(HATS, 0.05, tt) * 0.55 + env(SNARES, 0.12, tt) * 0.5 + 0.1, 0, 1)
    if key == 'CLI': return np.clip((env(KICKS, 0.03, tt) * 0.9 + env(SNARES, 0.03, tt) * 0.7) ** 2, 0, 1)
    if key == 'PIT': return np.clip(0.42 + 0.3 * env(KICKS, 0.12, tt) - 0.12 * env(SNARES, 0.1, tt) + 0.05 * np.sin(tt * 5), 0, 1)
    if key == 'VRB': return np.clip(env(SNARES, 0.55, tt, 0.03) * 0.85 + env(KICKS, 0.35, tt, 0.03) * 0.45, 0, 1)


def ghost(img, key, box, fill_a, line_a, hang=False, samples=200, dur=4.0, clip_r=6):
    x, y, x1, y1 = box; w, h = x1 - x, y1 - y
    c = MOD2[key]
    tt = np.linspace(0, dur, samples); v = ghost_signal(key, tt)
    xs = x + w * np.arange(samples) / (samples - 1)
    g = Image.new('RGBA', img.size, (0, 0, 0, 0)); gd = ImageDraw.Draw(g)
    if hang:
        pts = [R(px, y + h * 0.85 * vv) for px, vv in zip(xs, v)]; poly = [R(x, y)] + pts + [R(x + w, y)]
    else:
        pts = [R(px, y + h - h * 0.9 * vv) for px, vv in zip(xs, v)]; poly = [R(x, y + h)] + pts + [R(x + w, y + h)]
    gd.polygon(poly, fill=c + (fill_a,))
    gd.line(pts, fill=lerp(c, (255, 255, 255), 0.2) + (line_a,), width=int(1.2 * S), joint='curve')
    m = Image.new('L', img.size, 0); ImageDraw.Draw(m).rounded_rectangle(R(*box), radius=clip_r * S, fill=255)
    img.alpha_composite(Image.composite(g, Image.new('RGBA', img.size, (0, 0, 0, 0)), m))



MOD2['BIT'] = (214, 214, 232)
SEL = 'comp' if SEL not in ('comp', 'bite') else SEL

# ---------------- analyzer (Heat) with nine module meters ----------------
panel(img, (18, 88 + DY, 982, 224 + DY), fill=(20, 19, 24))
analyzers.heat(img, 32, 104 + DY, 640, 104)
analyzers.switcher(img, 32, 89.5 + DY, ['HEAT', 'PRISM', 'WATERFALL'], 0)
d = ImageDraw.Draw(img)
AMB = [(0, (120, 60, 0)), (0.6, (255, 160, 20)), (0.85, (255, 200, 60)), (0.86, (255, 90, 30)), (1, (255, 40, 30))]
mx = 690
for i, (nm, lv) in enumerate([('IN', (0.64, 0.6)), ('OUT', (0.83, 0.8))]):
    bx = mx + i * 50
    for c in range(2):
        seg_meter(d, bx + c * 14, 100 + DY, 11, 100, lv[c], 20, AMB, off=(34, 30, 34), gap=1.6, peak=lv[c] + 0.07)
    label(d, (bx + 12.5, 206 + DY), nm, (170, 160, 150), 8, 'Bold', 'ma')
for db in ['0', '-6', '-12', '-24', '-48']:
    t = {'0': 1, '-6': 0.85, '-12': 0.7, '-24': 0.45, '-48': 0.05}[db]
    label(d, (mx + 39, 100 + DY + 100 * (1 - t) - 4), db, MUTED, 6.5, 'Medium', 'ma')
d.line(R(mx + 98, 98 + DY, mx + 98, 214 + DY), fill=BORDER, width=S)
ORDER = ['PIT', 'PUN', 'COM', 'SAT', 'SUB', 'BIT', 'AIR', 'CLI', 'VRB']
LV = {'PIT': .5, 'PUN': .55, 'COM': .7, 'SAT': .62, 'SUB': .58, 'BIT': .45, 'AIR': .4, 'CLI': .3, 'VRB': .66}
for i, k in enumerate(ORDER):
    bx = mx + 104 + i * 20.2
    c = MOD2[k]; lv = LV[k]
    seg_meter(d, bx, 100 + DY, 13.5, 100, lv, 12, [(0, lerp(c, (0, 0, 0), .5)), (1, lerp(c, (255, 255, 255), .3))], off=(34, 30, 34), gap=2)
    d.ellipse(R(bx + 4.8, 203 + DY, bx + 8.8, 207 + DY), fill=c if lv > 0 else (50, 48, 56))
    label(d, (bx + 6.8, 209 + DY), k, (150, 144, 150), 6, 'Bold', 'ma')

_old_ghost_signal = ghost_signal
def ghost_signal(key, tt):
    if key == 'BIT': return np.clip(env(SNARES, 0.09, tt) * 0.9 + env(HATS, 0.03, tt) * 0.45 + 0.05 * np.abs(np.sin(tt * 211)), 0, 1)
    if key == 'SUB': return np.clip(env(KICKS, 0.4, tt, 0.01) * 0.75 * (0.85 + 0.15 * np.sin(tt * 90)), 0, 1)
    return _old_ghost_signal(key, tt)


def padlock(d, cx, cy, col, locked=True):
    d.rounded_rectangle(R(cx - 4, cy - 1, cx + 4, cy + 5), radius=int(1.2 * S), fill=col)
    if locked: d.arc(R(cx - 2.8, cy - 5.5, cx + 2.8, cy + 1), 180, 360, fill=col, width=int(1.3 * S))
    else: d.arc(R(cx - 2.8 + 3.5, cy - 6.5, cx + 2.8 + 3.5, cy + 0), 180, 360, fill=col, width=int(1.3 * S))


# ---------------- chain: nine tiles ----------------
NAMES = {'PIT': 'PITCH', 'PUN': 'PUNCH', 'COM': 'COMP', 'SAT': 'SATURATE', 'SUB': 'SUB', 'BIT': 'BITE',
         'AIR': 'AIR', 'CLI': 'CLIP', 'VRB': 'VERB'}
CHAR = {'PIT': 'Tape', 'PUN': 'Natural', 'COM': 'Up + Down', 'SAT': 'Clean', 'SUB': 'Growl', 'BIT': 'Tape Hiss',
        'AIR': 'Silk', 'CLI': 'Hard', 'VRB': 'Plate'}
AMT = {'PIT': .35, 'PUN': .0, 'COM': .95, 'SAT': .95, 'SUB': .55, 'BIT': .3, 'AIR': .25, 'CLI': .95, 'VRB': .4}
sel = 'COM' if SEL == 'comp' else 'BIT'
LOCKED = {'COM'} if MENU else set()
ty0, ty1 = 232 + DY, 302 + DY
gap = 11.6
tw = (968 - 8 * gap) / 9
for i, k in enumerate(ORDER):
    x0 = 16 + i * (tw + gap); x1 = x0 + tw
    c = MOD2[k]; is_sel = k == sel
    rrect(d, (x0, ty0, x1, ty1), 6, fill=((46, 46, 54) if is_sel else (34, 34, 42)) + (255,),
          outline=(c if is_sel else (46, 46, 56)) + (255,), width=1.6 if is_sel else 1)
    ghost(img, k, (x0 + 2, ty0 + 6, x1 - 2, ty1 - 6), 26, 75, hang=(k == 'COM'), samples=120)
    d = ImageDraw.Draw(img)
    nm = NAMES[k]
    label(d, (x0 + 8, ty0 + 12), nm, c, 11 if len(nm) < 7 else 9.6, 'Bold')
    label(d, (x0 + 8, ty0 + 31), CHAR[k], (160, 160, 170), 8, 'Regular')
    power(d, x1 - 14, ty0 + 16, c, True)
    padlock(d, x1 - 14, ty0 + 36, GOLD if k in LOCKED else (70, 70, 82), k in LOCKED)
    d.rounded_rectangle(R(x0 + 8, ty1 - 14, x1 - 8, ty1 - 11), radius=S, fill=(50, 50, 60))
    if AMT[k] > 0: d.rounded_rectangle(R(x0 + 8, ty1 - 14, x0 + 8 + (tw - 16) * AMT[k], ty1 - 11), radius=S, fill=c)
    if i < 8: tri(d, x1 + gap / 2, (ty0 + ty1) / 2, 3.4, (120, 120, 132))

# ---------------- module panel (left) ----------------
px0, py0, px1, py1 = 16, 310 + DY, 788, 610 + DY
c = MOD2[sel]
rrect(d, (px0, py0, px1, py1), 6, fill=PANEL + (255,), outline=BORDER + (255,), width=1)
ghost(img, sel, (px0 + 4, py0 + 2, px1 - 4, py1 - 4), 9, 34, hang=(sel == 'COM'), samples=500, dur=2.2)
d = ImageDraw.Draw(img)
if sel == 'COM':
    title, desc = 'COMP', ['Three-band compressor with level matching,', 'so it thickens without jumping in volume.']
    group, styles, pick = 'CHARACTER', ['Clean', 'Opto', 'FET', 'Glue', 'Upward', 'Up + Down'], 5
    knobs = [('SQUEEZE', .3, '30%', False), ('SPEED', .5, '50%', False), ('BREATHE', .4, '40%', False),
             ('TILT', .5, '0%', True), ('LIFT', .62, '62%', False)]
    mix, focus, focus_txt = ('MIX', 1.0, '100%'), 0.3, 'Leans on the hit: squeezes the attack more than the tail.'
    meter_lbl, meter_val, meter_lv, top_down = 'GR dB', '-3.1', 0.3, True
    note = 'LIFT raises quiet detail, like upward compression. Up + Down blends it with the squeeze.'
else:
    title, desc = 'BITE', ['Layers a short burst of noise or a sample', 'on each snare and hat hit, for extra snap.']
    group, styles, pick = 'SOURCE', ['White', 'Pink', 'Tape Hiss', 'Vinyl', 'Clap', 'Shaker', 'Crunch', 'Your Sample'], 2
    knobs = [('AMOUNT', .3, '30%', False), ('LENGTH', .35, '60 ms', False), ('TONE', .64, '+3.0', True),
             ('TRIGGER', .55, '-18 dB', False), ('WIDTH', .7, '110%', False)]
    mix, focus, focus_txt = ('LEVEL', .62, '-6 dB'), 0.2, 'Leans on the hit: the burst lands with each attack.'
    meter_lbl, meter_val, meter_lv, top_down = 'BITE dB', '-11.8', 0.5, False
    note = 'TRIGGER sets how hard a hit must be to fire the burst, so kicks can stay clean.'
label(d, (32, py0 + 16), title, c, 20, 'Bold')
for i, ln_ in enumerate(desc): label(d, (32, py0 + 45 + i * 13), ln_, (150, 150, 160), 9.5, 'Regular')
label(d, (32, py0 + 86), group, (150, 150, 162), 8.5, 'Bold')
for i, s in enumerate(styles):
    col_, row = i % 2, i // 2
    bx, by = 32 + col_ * 100, py0 + 101 + row * 29
    if i == pick:
        rrect(d, (bx, by, bx + 96, by + 23), 4, fill=c + (255,))
        d.text(R(bx + 48, by + 11.8), s, font=font('Bold', 9.5), fill=(16, 18, 22), anchor='mm')
    else:
        button(d, (bx, by, bx + 96, by + 23), s, fill=(32, 32, 40), outline=(46, 46, 56), col=(160, 160, 172), px=9.5, w='SemiBold')
d.line(R(244, py0 + 18, 244, py1 - 18), fill=BORDER, width=S)
GROOVE_C, LFO_C = (255, 196, 70), (150, 168, 255)
MODS = {'SQUEEZE': (0.22, GROOVE_C), 'TILT': (0.2, LFO_C)} if sel == 'COM' else {'TONE': (0.18, LFO_C), 'AMOUNT': (0.2, GROOVE_C)}
n = len(knobs); kx0, kx1 = 300, 590
for i, (nm, v, txt, bi) in enumerate(knobs):
    cx = kx0 + (kx1 - kx0) * (i / (n - 1))
    knob(img, cx, py0 + 100, 27, v, c, nm, txt, bipolar=bi, name_px=8.5, value_px=11, mod=MODS.get(nm))
d = ImageDraw.Draw(img)
label(d, ((kx0 + kx1) / 2, py0 + 160), note, (130, 130, 142), 8.3, 'Regular', 'ma')
d.line(R(640, py0 + 18, 640, py1 - 18), fill=BORDER, width=S)
knob(img, 682, py0 + 110, 22, mix[1], lerp(c, (255, 255, 255), 0.35), mix[0], mix[2], name_px=8.5, value_px=11)
d = ImageDraw.Draw(img)
mxr, myr = 738, py0 + 44
label(d, (mxr + 12, myr - 15), meter_val, TXT, 8.5, 'Bold', 'ma')
if top_down:
    n_ = 24; seg = (212 - 1.2 * (n_ - 1)) / n_
    for i in range(n_):
        t = (i + 0.5) / n_
        col_ = ramp([(0, (255, 200, 60)), (0.6, (255, 120, 20)), (1, (230, 40, 30))], t) if t <= meter_lv else (34, 30, 34)
        yy = myr + i * (seg + 1.2)
        d.rounded_rectangle(R(mxr, yy, mxr + 24, yy + seg), radius=int(0.8 * S), fill=col_)
else:
    seg_meter(d, mxr, myr, 24, 212, meter_lv, 24, [(0, lerp(c, (0, 0, 0), .45)), (1, lerp(c, (255, 255, 255), .35))], off=(34, 30, 34), gap=1.2)
label(d, (mxr + 12, myr + 218), meter_lbl, (150, 150, 162), 7.5, 'Bold', 'ma')

# FOCUS (hit <-> tail)
fy = py0 + 196
fx0, fx1 = 312, 600
label(d, (fx0 - 26, fy - 4.6), 'FOCUS', (255, 214, 110), 8.5, 'ExtraBold', 'ra')
label(d, (fx0 - 6, fy - 4.6), 'HIT', (176, 176, 188), 7.5, 'Bold', 'ra')
label(d, (fx1 + 6, fy - 4.6), 'TAIL', (176, 176, 188), 7.5, 'Bold', 'la')
ic = Image.new('RGBA', img.size, (0, 0, 0, 0)); icd = ImageDraw.Draw(ic)
xs = np.linspace(fx0, fx1, 300); e = np.exp(-(xs - fx0) / ((fx1 - fx0) * 0.28))
icd.polygon([R(fx0, fy + 4)] + [R(xx, fy + 4 - 22 * ee) for xx, ee in zip(xs, e)] + [R(fx1, fy + 4)], fill=(255, 255, 255, 10))
img.alpha_composite(ic); d = ImageDraw.Draw(img)
d.rounded_rectangle(R(fx0, fy - 2.5, fx1, fy + 2.5), radius=int(2.5 * S), fill=(44, 44, 54))
cxm = (fx0 + fx1) / 2; tx = fx0 + (fx1 - fx0) * focus
if abs(tx - cxm) > 1:
    d.rounded_rectangle(R(min(cxm, tx), fy - 2.5, max(cxm, tx), fy + 2.5), radius=int(2.5 * S), fill=c)
d.line(R(cxm, fy - 6, cxm, fy + 6), fill=(90, 90, 100), width=S)
th = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(th).ellipse(R(tx - 8, fy - 8, tx + 8, fy + 8), fill=c + (255,))
img.alpha_composite(glow(th, 3, 0.8)); d = ImageDraw.Draw(img)
d.ellipse(R(tx - 7, fy - 7, tx + 7, fy + 7), fill=(236, 236, 240), outline=c, width=int(2 * S))
label(d, (cxm, fy + 13), focus_txt, (140, 140, 152), 8.3, 'Regular', 'ma')


# MOVE: two modulation sources; drag one onto any knob and that knob moves on its own
my_ = py0 + 238
label(d, (286, my_ + 6), 'MOVE', (255, 214, 110), 8.5, 'ExtraBold', 'ra')
def chip(x, w, col, title, sub, icon):
    rrect(d, (x, my_, x + w, my_ + 26), 13, fill=lerp(col, (24, 24, 30), 0.82) + (255,), outline=lerp(col, (24, 24, 30), 0.45) + (255,), width=1)
    ix = x + 16
    if icon == 'groove':
        pts_ = [R(ix - 9 + k * 0.6, my_ + 19 - 12 * math.exp(-((k % 9) / 2.2))) for k in range(30)]
        d.line(pts_, fill=col, width=int(1.4 * S))
    else:
        pts_ = [R(ix - 9 + k * 0.6, my_ + 13 - 5.5 * math.sin(k * 0.6 / 18 * 2 * math.pi)) for k in range(31)]
        d.line(pts_, fill=col, width=int(1.4 * S))
    label(d, (x + 32, my_ + 3.6), title, col, 8.5, 'ExtraBold')
    label(d, (x + 32, my_ + 14.2), sub, (160, 160, 172), 7.2, 'Medium')
chip(296, 138, GROOVE_C, 'GROOVE', 'follows your kick and snare', 'groove')
chip(442, 120, LFO_C, 'LFO  1/8', 'synced to tempo', 'lfo')
label(d, (570, my_ + 4), 'Drag onto', (120, 120, 132), 7.2, 'Medium')
label(d, (570, my_ + 13.5), 'any knob', (120, 120, 132), 7.2, 'Medium')

if sel == 'COM':
    # BANDS: what each of the three bands is doing right now
    by_ = py0 + 196
    label(d, (32, by_), 'BANDS', (150, 150, 162), 8.5, 'Bold')
    label(d, (228, by_ + 0.5), 'gain reduction', (110, 110, 122), 7, 'Medium', 'ra')
    for i, (bn, lv, val) in enumerate([('LOW', 0.55, '-4.2'), ('MID', 0.28, '-2.1'), ('HIGH', 0.12, '-0.8')]):
        yy = by_ + 16 + i * 22
        label(d, (32, yy + 2.5), bn, (176, 176, 188), 7.5, 'Bold')
        seg_meter(d, 62, yy, 136, 12, lv, 18, [(0, (255, 200, 60)), (0.6, (255, 120, 20)), (1, (230, 40, 30))], off=(38, 34, 38), gap=1.4, horizontal=True)
        label(d, (228, yy + 2), val, TXT, 8, 'SemiBold', 'ra')

# ---------------- MASTER strip (right, always visible) ----------------
mx0, my0, mx1, my1 = 796, py0, 984, py1
rrect(d, (mx0, my0, mx1, my1), 6, fill=(23, 21, 25, 255), outline=(74, 62, 34, 255), width=1)
gtop = vgrad(int((mx1 - mx0) * S), int(60 * S), [(0, (245, 183, 0, 26)), (1, (245, 183, 0, 0))])
mk = Image.new('L', gtop.size, 0); ImageDraw.Draw(mk).rounded_rectangle((0, 0, gtop.size[0] - 1, gtop.size[1] + 20), radius=6 * S, fill=255)
img.alpha_composite(gtop, R(mx0 + 1, my0 + 1)); d = ImageDraw.Draw(img)
spaced(d, (810, my0 + 12), 'MASTER', font('ExtraBold', 9.5), (255, 214, 110), 1.6)
label(d, (970, my0 + 13), 'after the chain', (120, 110, 96), 7.5, 'Medium', 'ra')
mcx = (mx0 + mx1) / 2
knob(img, mcx, my0 + 82, 40, 0.86, GOLD, None, None)
d = ImageDraw.Draw(img)
label(d, (mcx, my0 + 30), 'MIX', (255, 226, 150), 10.5, 'ExtraBold', 'ma')
label(d, (mcx, my0 + 127), '86%', TXT, 15, 'SemiBold', 'ma')
label(d, (mcx, my0 + 146), 'whole plugin, wet and dry', (120, 120, 132), 7.5, 'Medium', 'ma')
d.line(R(mx0 + 12, my0 + 162, mx1 - 12, my0 + 162), fill=(50, 44, 34), width=S)
# DENSITY: shaper into limiter, stack 1x / 2x / 4x
label(d, (810, my0 + 170), 'DENSITY', (190, 186, 176), 8, 'Bold')
knob(img, 826, my0 + 199, 14, 0.4, GOLD, None, None)
d = ImageDraw.Draw(img)
label(d, (826, my0 + 216), '40%', TXT, 8.5, 'Medium', 'ma')
sx = 852
for i, t in enumerate(['1×', '2×', '4×']):
    bx = sx + i * 40
    if i == 1:
        g = vgrad(int(36 * S), int(20 * S), [(0, (255, 214, 90, 255)), (1, (240, 150, 10, 255))])
        mk = Image.new('L', g.size, 0); ImageDraw.Draw(mk).rounded_rectangle((0, 0, g.size[0] - 1, g.size[1] - 1), radius=4 * S, fill=255)
        img.paste(g, R(bx, my0 + 190), mk); d = ImageDraw.Draw(img)
        d.text(R(bx + 18, my0 + 200.3), t, font=font('ExtraBold', 9.5), fill=(30, 20, 10), anchor='mm')
    else:
        button(d, (bx, my0 + 190, bx + 36, my0 + 210), t, px=9.5)
label(d, (sx + 58, my0 + 214), 'stacks', (120, 120, 132), 7, 'Medium', 'ma')
d.line(R(mx0 + 12, my0 + 228, mx1 - 12, my0 + 228), fill=(50, 44, 34), width=S)
# EQ: vintage-style low and high shelf, plus low and high cut
label(d, (810, my0 + 233), 'EQ', (190, 186, 176), 8, 'Bold')
label(d, (828, my0 + 233.5), 'VINTAGE', (120, 110, 96), 7, 'Bold')
for i, (nm, v, val, bi) in enumerate([('LO CUT', .12, '30 Hz', False), ('LOW', .6, '+1.5', True),
                                       ('HIGH', .64, '+2.0', True), ('HI CUT', 1.0, 'Off', False)]):
    cx = 818 + i * 44
    knob(img, cx, my0 + 273, 11.5, v, (230, 190, 120), None, None, bipolar=bi)
    d = ImageDraw.Draw(img)
    label(d, (cx, my0 + 249), nm, (150, 146, 140), 6.5, 'Bold', 'ma')
    label(d, (cx, my0 + 287), val, TXT, 8, 'Medium', 'ma')

# footer: McEastland Media Group badge, bottom centre
fy_ = 696
fm2, fg2 = font('ExtraBold', 9.5), font('Medium', 9.5)
tr = 1.4
w1 = sum(d.textlength(ch, font=fm2) / S + tr for ch in 'McEASTLAND')
w2 = sum(d.textlength(ch, font=fg2) / S + tr for ch in 'MEDIA GROUP')
tot = w1 + 6 + w2
x0_ = 500 - tot / 2
gl2 = vgrad(*img.size, [(0, (255, 232, 150, 255)), ((fy_ + 1) / H, (255, 228, 140, 255)), ((fy_ + 11) / H, (225, 140, 10, 255)), (1, (225, 140, 10, 255))])
mm2 = Image.new('L', img.size, 0); md2 = ImageDraw.Draw(mm2); x = x0_
for ch in 'McEASTLAND':
    md2.text(R(x, fy_), ch, font=fm2, fill=255); x += md2.textlength(ch, font=fm2) / S + tr
lay2 = Image.new('RGBA', img.size, (0, 0, 0, 0)); lay2.paste(gl2, (0, 0)); lay2.putalpha(mm2); img.alpha_composite(lay2)
d = ImageDraw.Draw(img)
spaced(d, (x + 6, fy_), 'MEDIA GROUP', fg2, (170, 170, 182), tr)
ly = fy_ + 6.5
for sgn in (-1, 1):
    xa = 500 + sgn * (tot / 2 + 14)
    xb = xa + sgn * 90
    d.line(R(min(xa, xb), ly, max(xa, xb), ly), fill=(70, 60, 40), width=S)
    d.line(R(min(xa, xa + sgn * 36), ly, max(xa, xa + sgn * 36), ly), fill=GOLD, width=S)
    d.polygon([R(xa, ly - 3), R(xa + 3, ly), R(xa, ly + 3), R(xa - 3, ly)], fill=GOLD)

# info bar
rrect(d, (16, 624 + DY, 984, 652 + DY), 4, fill=(24, 24, 30, 255))
label(d, (28, 632 + DY), 'Hover over any control to see what it does. Click a module to edit it, drag it to change the order. The lock keeps a module as it is while you browse presets.', (190, 190, 200), 9.5, 'Regular')

# ---------------- preset browser, open: style filters and module locks ----------------
if MENU:
    bx0, by0, bx1, by1 = 42, 110, 490, 438
    sh = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(sh).rounded_rectangle(R(bx0 + 2, by0 + 6, bx1 + 2, by1 + 8), radius=8 * S, fill=(0, 0, 0, 190))
    img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(9 * S)))
    d = ImageDraw.Draw(img)
    rrect(d, (bx0, by0, bx1, by1), 7, fill=(26, 25, 31, 255), outline=(70, 62, 44, 255), width=1)
    rrect(d, (bx0 + 10, by0 + 10, bx1 - 10, by0 + 32), 4, fill=(18, 18, 22, 255), outline=(52, 52, 62, 255), width=1)
    d.ellipse(R(bx0 + 19, by0 + 16, bx0 + 28, by0 + 25), outline=(140, 140, 152), width=int(1.4 * S))
    d.line(R(bx0 + 27, by0 + 24, bx0 + 31, by0 + 28), fill=(140, 140, 152), width=int(1.4 * S))
    label(d, (bx0 + 38, by0 + 15), 'Search presets', (110, 110, 122), 10, 'Regular')
    # style filter chips
    cx_ = bx0 + 10
    label(d, (cx_, by0 + 44), 'STYLE', MUTED, 7.5, 'Bold'); cx_ += 36
    for i, t in enumerate(['Punchy', 'Clean', 'Dirty', 'Roomy', 'Lo-Fi', 'Huge']):
        wdt = d.textlength(t, font=font('SemiBold', 9)) / S + 18
        if i in (2, 4):
            rrect(d, (cx_, by0 + 39, cx_ + wdt, by0 + 57), 9, fill=(58, 46, 14, 255), outline=(120, 94, 30, 255), width=1)
            d.text(R(cx_ + wdt / 2, by0 + 48.3), t, font=font('Bold', 9), fill=GOLD, anchor='mm')
        else:
            rrect(d, (cx_, by0 + 39, cx_ + wdt, by0 + 57), 9, fill=(34, 34, 42, 255), outline=(52, 52, 62, 255), width=1)
            d.text(R(cx_ + wdt / 2, by0 + 48.3), t, font=font('SemiBold', 9), fill=(170, 170, 182), anchor='mm')
        cx_ += wdt + 6
    top = by0 + 68
    cats = ['All', 'Favourites', 'Kick', 'Snare', 'Drum Bus', '808', 'Lo-Fi', 'Big Rooms', 'Yours']
    for i, cat in enumerate(cats):
        cy_ = top + i * 26
        if cat == 'Lo-Fi':
            rrect(d, (bx0 + 10, cy_, bx0 + 120, cy_ + 22), 4, fill=(58, 46, 14, 255))
            label(d, (bx0 + 20, cy_ + 5), cat, GOLD, 10, 'Bold')
        else:
            label(d, (bx0 + 20, cy_ + 5), cat, (170, 170, 182), 10, 'SemiBold')
    d.line(R(bx0 + 128, top - 2, bx0 + 128, by1 - 40), fill=BORDER, width=S)
    presets = [('Lo-Fi Tape', True, 'Lo-Fi'), ('Basement Tape', False, 'Lo-Fi'), ('Dusty Breaks', True, 'Dirty'),
               ('Cassette Kit', False, 'Lo-Fi'), ('Vinyl Crackle Snare', False, 'Lo-Fi'), ('Boom Bap Dust', False, 'Dirty'),
               ('Bedroom Beats', False, 'Lo-Fi'), ('Warped Loop', False, 'Dirty'), ('Old Sampler', False, 'Lo-Fi')]
    for i, (p, fav, tag) in enumerate(presets):
        cy_ = top + i * 25.6
        if i == 0:
            rrect(d, (bx0 + 136, cy_, bx1 - 10, cy_ + 21), 4, fill=(44, 40, 30, 255), outline=(90, 74, 30, 255), width=1)
        label(d, (bx0 + 146, cy_ + 4.5), p, TXT if i == 0 else (200, 200, 210), 10, 'Bold' if i == 0 else 'Medium')
        label(d, (bx1 - 40, cy_ + 6), tag.upper(), (120, 112, 100), 6.8, 'Bold', 'ra')
        sx_, sy_ = bx1 - 24, cy_ + 10.5
        star = [R(sx_ + 5.2 * math.cos(math.radians(-90 + k * 36)) * (1 if k % 2 == 0 else 0.45),
                  sy_ + 5.2 * math.sin(math.radians(-90 + k * 36)) * (1 if k % 2 == 0 else 0.45)) for k in range(10)]
        if fav: d.polygon(star, fill=GOLD)
        else: d.polygon(star, outline=(80, 80, 92))
    # lock line
    d.line(R(bx0 + 10, by1 - 34, bx1 - 10, by1 - 34), fill=BORDER, width=S)
    padlock(d, bx0 + 22, by1 - 18, GOLD, True)
    label(d, (bx0 + 34, by1 - 23), 'COMP is locked, so presets change everything else.', (200, 190, 170), 9, 'Medium')

img.convert('RGB').save(OUT)
print('saved', OUT)
