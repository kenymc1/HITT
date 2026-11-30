from mock import *
import sys
import analyzers
# Look 5 (HITT 0.3 proposal): look 4c plus eight modules (new PITCH and VERB), a gold INTENSITY macro,
# a preset and snapshot bar, and a FOCUS control (hit <-> tail) on every module.
# Usage: concept_e.py out.png [verb|pitch] [menu]
OUT = sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_e.png'
SEL = sys.argv[2] if len(sys.argv) > 2 else 'verb'
MENU = len(sys.argv) > 3 and sys.argv[3] == 'menu'

W, H = 1000, 692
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


def knob(img, cx, cy, r, val, col, name=None, value=None, bipolar=False, name_px=9, value_px=11.5, value_gap=14):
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
    if name: label(d, (cx, cy - r - 17), name, (176, 176, 188), name_px, 'Bold', 'ma')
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
label(d, (92, cy - 6.8), 'Trap Knock', TXT, 11.5, 'Bold')
label(d, (168, cy - 4.6), 'DRUM BUS', MUTED, 7.5, 'Bold')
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

# ---------------- analyzer (Heat) with eight module meters ----------------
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
ORDER = ['PIT', 'PUN', 'COM', 'SAT', 'SUB', 'AIR', 'CLI', 'VRB']
LV = {'PIT': .5, 'PUN': .55, 'COM': .7, 'SAT': .62, 'SUB': 0, 'AIR': .4, 'CLI': .3, 'VRB': .66}
for i, k in enumerate(ORDER):
    bx = mx + 105 + i * 22.4
    c = MOD2[k]; lv = LV[k]
    seg_meter(d, bx, 100 + DY, 15, 100, lv, 12, [(0, lerp(c, (0, 0, 0), .5)), (1, lerp(c, (255, 255, 255), .3))], off=(34, 30, 34), gap=2)
    d.ellipse(R(bx + 5.5, 203 + DY, bx + 9.5, 207 + DY), fill=c if lv > 0 else (50, 48, 56))
    label(d, (bx + 7.5, 209 + DY), k, (150, 144, 150), 6.3, 'Bold', 'ma')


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


# ---------------- chain: eight tiles ----------------
NAMES = {'PIT': 'PITCH', 'PUN': 'PUNCH', 'COM': 'COMP', 'SAT': 'SATURATE', 'SUB': 'SUB', 'AIR': 'AIR', 'CLI': 'CLIP', 'VRB': 'VERB'}
CHAR = {'PIT': 'Tape', 'PUN': 'Natural', 'COM': 'Clean', 'SAT': 'Clean', 'SUB': 'OFF', 'AIR': 'Silk', 'CLI': 'Hard', 'VRB': 'Plate'}
AMT = {'PIT': .35, 'PUN': .0, 'COM': .95, 'SAT': .95, 'SUB': 0, 'AIR': .25, 'CLI': .95, 'VRB': .4}
sel = 'VRB' if SEL == 'verb' else 'PIT'
ty0, ty1 = 232 + DY, 302 + DY
tw, gap = 108.6, 14.4
for i, k in enumerate(ORDER):
    x0 = 16 + i * (tw + gap); x1 = x0 + tw
    c = MOD2[k]; on = k != 'SUB'; is_sel = k == sel
    rrect(d, (x0, ty0, x1, ty1), 6, fill=((46, 46, 54) if is_sel else (34, 34, 42)) + (255,),
          outline=(c if is_sel else (46, 46, 56)) + (255,), width=1.6 if is_sel else 1)
    if on: ghost(img, k, (x0 + 2, ty0 + 6, x1 - 2, ty1 - 6), 26, 75, hang=(k == 'COM'), samples=140)
    d = ImageDraw.Draw(img)
    label(d, (x0 + 9, ty0 + 12), NAMES[k], c if on else (130, 130, 140), 12 if len(NAMES[k]) < 8 else 11, 'Bold')
    label(d, (x0 + 9, ty0 + 31), CHAR[k], (160, 160, 170), 8.5, 'Regular')
    power(d, x1 - 15, ty0 + 17, c, on)
    d.rounded_rectangle(R(x0 + 9, ty1 - 14, x1 - 9, ty1 - 11), radius=S, fill=(50, 50, 60))
    if AMT[k] > 0: d.rounded_rectangle(R(x0 + 9, ty1 - 14, x0 + 9 + (tw - 18) * AMT[k], ty1 - 11), radius=S, fill=c)
    if i < 7: tri(d, x1 + gap / 2, (ty0 + ty1) / 2, 4, (120, 120, 132))

# ---------------- module panel ----------------
px0, py0, px1, py1 = 16, 310 + DY, 984, 610 + DY
c = MOD2[sel]
rrect(d, (px0, py0, px1, py1), 6, fill=PANEL + (255,), outline=BORDER + (255,), width=1)
ghost(img, sel, (px0 + 4, py0 + 2, px1 - 4, py1 - 4), 9, 34, samples=600, dur=2.2)
d = ImageDraw.Draw(img)
if sel == 'VRB':
    title, desc = 'VERB', ['A drum room you can tuck behind the hits.', 'It ducks out of the way of each hit, then', 'blooms in the gaps.']
    group, styles, pick = 'STYLE', ['Booth', 'Studio', 'Big Room', 'Hall', 'Plate', 'Spring', 'Gated', 'Reverse'], 4
    knobs = [('SIZE', .55, '55%', False), ('DECAY', .42, '1.2 s', False), ('PRE-DELAY', .25, '18 ms', False),
             ('TONE', .62, '+2.4', True), ('DUCK', .7, '70%', False), ('WIDTH', .8, '120%', False)]
    mix, focus, focus_txt = ('MIX', .28, '28%'), 0.74, 'Leans on the tails: the hits stay dry and up front.'
    meter_lbl, meter_val, meter_lv = 'VERB dB', '-14.2', 0.46
else:
    title, desc = 'PITCH', ['Retunes the drums and reshapes their body.', 'Drop a snare a few steps, or make a kick', 'sound bigger without changing its note.']
    group, styles, pick = 'MODE', ['Clean', 'Tape', 'Varispeed', 'Octave Down', 'Octave Up', 'Glide'], 1
    knobs = [('PITCH', .42, '-2 st', True), ('FINE', .5, '0 ct', True), ('BODY', .64, '+18%', True),
             ('DRIFT', .2, '20%', False), ('GLIDE', .3, '40 ms', False)]
    mix, focus, focus_txt = ('MIX', 1.0, '100%'), 0.5, 'Even: the whole hit is retuned.'
    meter_lbl, meter_val, meter_lv = 'OUT dB', '-6.0', 0.62
label(d, (34, py0 + 18), title, c, 20, 'Bold')
for i, ln_ in enumerate(desc): label(d, (34, py0 + 47 + i * 13), ln_, (150, 150, 160), 10, 'Regular')
label(d, (34, py0 + 100), group, (150, 150, 162), 8.5, 'Bold')
for i, s in enumerate(styles):
    col_, row = i % 2, i // 2
    bx, by = 34 + col_ * 102, py0 + 116 + row * 30
    if i == pick:
        rrect(d, (bx, by, bx + 98, by + 24), 4, fill=c + (255,))
        d.text(R(bx + 49, by + 12.3), s, font=font('Bold', 10), fill=(16, 22, 12), anchor='mm')
    else:
        button(d, (bx, by, bx + 98, by + 24), s, fill=(32, 32, 40), outline=(46, 46, 56), col=(160, 160, 172), px=10, w='SemiBold')
d.line(R(252, py0 + 20, 252, py1 - 20), fill=BORDER, width=S)
n = len(knobs); kx0, kx1 = 300, 770
for i, (nm, v, txt, bi) in enumerate(knobs):
    cx = kx0 + (kx1 - kx0) * (i / (n - 1))
    knob(img, cx, py0 + 120, 32, v, c, nm, txt, bipolar=bi)
d = ImageDraw.Draw(img)
d.line(R(808, py0 + 20, 808, py1 - 20), fill=BORDER, width=S)
knob(img, 858, py0 + 120, 26, mix[1], lerp(c, (255, 255, 255), 0.35), mix[0], mix[2])
d = ImageDraw.Draw(img)
# right meter (block style, like COMP's gain reduction)
mxr, myr = 921, py0 + 44
label(d, (mxr + 14, myr - 15), meter_val, TXT, 9, 'Bold', 'ma')
seg_meter(d, mxr, myr, 28, 212, meter_lv, 24, [(0, lerp(c, (0, 0, 0), .45)), (1, lerp(c, (255, 255, 255), .35))], off=(34, 30, 34), gap=1.2)
label(d, (mxr + 14, myr + 218), meter_lbl, (150, 150, 162), 8, 'Bold', 'ma')

# FOCUS: aims the module at the hit or the tail
fy = py0 + 236
fx0, fx1 = 300, 770
label(d, (fx0 - 34, fy - 4.6), 'FOCUS', (255, 214, 110), 8.5, 'ExtraBold', 'ra')
label(d, (fx0 - 6, fy - 4.6), 'HIT', (176, 176, 188), 8, 'Bold', 'ra')
label(d, (fx1 + 6, fy - 4.6), 'TAIL', (176, 176, 188), 8, 'Bold', 'la')
# small envelope icon behind the track: sharp hit on the left, long tail on the right
ic = Image.new('RGBA', img.size, (0, 0, 0, 0)); icd = ImageDraw.Draw(ic)
xs = np.linspace(fx0, fx1, 300); e = np.exp(-(xs - fx0) / ((fx1 - fx0) * 0.28))
icd.polygon([R(fx0, fy + 4)] + [R(xx, fy + 4 - 22 * ee) for xx, ee in zip(xs, e)] + [R(fx1, fy + 4)], fill=(255, 255, 255, 10))
img.alpha_composite(ic); d = ImageDraw.Draw(img)
d.rounded_rectangle(R(fx0, fy - 2.5, fx1, fy + 2.5), radius=int(2.5 * S), fill=(44, 44, 54))
cxm = (fx0 + fx1) / 2
tx = fx0 + (fx1 - fx0) * focus
if abs(tx - cxm) > 1:
    d.rounded_rectangle(R(min(cxm, tx), fy - 2.5, max(cxm, tx), fy + 2.5), radius=int(2.5 * S), fill=c)
d.line(R(cxm, fy - 6, cxm, fy + 6), fill=(90, 90, 100), width=S)
th = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(th).ellipse(R(tx - 8, fy - 8, tx + 8, fy + 8), fill=c + (255,))
img.alpha_composite(glow(th, 3, 0.8)); d = ImageDraw.Draw(img)
d.ellipse(R(tx - 7, fy - 7, tx + 7, fy + 7), fill=(236, 236, 240), outline=c, width=int(2 * S))
label(d, ((fx0 + fx1) / 2, fy + 13), focus_txt, (140, 140, 152), 8.5, 'Regular', 'ma')

# info bar
rrect(d, (16, 624 + DY, 984, 652 + DY), 4, fill=(24, 24, 30, 255))
label(d, (28, 632 + DY), 'Hover over any control to see what it does. Click a module to edit it, drag it to change the order.', (190, 190, 200), 10, 'Regular')

# ---------------- preset browser, open ----------------
if MENU:
    bx0, by0, bx1, by1 = 42, 110, 470, 402
    sh = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(sh).rounded_rectangle(R(bx0 + 2, by0 + 6, bx1 + 2, by1 + 8), radius=8 * S, fill=(0, 0, 0, 190))
    img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(9 * S)))
    d = ImageDraw.Draw(img)
    rrect(d, (bx0, by0, bx1, by1), 7, fill=(26, 25, 31, 255), outline=(70, 62, 44, 255), width=1)
    rrect(d, (bx0 + 10, by0 + 10, bx1 - 10, by0 + 32), 4, fill=(18, 18, 22, 255), outline=(52, 52, 62, 255), width=1)
    d.ellipse(R(bx0 + 19, by0 + 16, bx0 + 28, by0 + 25), outline=(140, 140, 152), width=int(1.4 * S))
    d.line(R(bx0 + 27, by0 + 24, bx0 + 31, by0 + 28), fill=(140, 140, 152), width=int(1.4 * S))
    label(d, (bx0 + 38, by0 + 15), 'Search presets', (110, 110, 122), 10, 'Regular')
    cats = ['All', 'Favourites', 'Kick', 'Snare', 'Drum Bus', '808', 'Lo-Fi', 'Big Rooms', 'Yours']
    for i, cat in enumerate(cats):
        cy_ = by0 + 44 + i * 26
        if cat == 'Drum Bus':
            rrect(d, (bx0 + 10, cy_, bx0 + 120, cy_ + 22), 4, fill=(58, 46, 14, 255))
            label(d, (bx0 + 20, cy_ + 5), cat, GOLD, 10, 'Bold')
        else:
            label(d, (bx0 + 20, cy_ + 5), cat, (170, 170, 182), 10, 'SemiBold')
    d.line(R(bx0 + 128, by0 + 42, bx0 + 128, by1 - 10), fill=BORDER, width=S)
    presets = [('Trap Knock', True), ('Boom Bap Dust', False), ('Glue and Smack', True), ('Neo Soul Pocket', False),
               ('Drill Slide', False), ('Parallel Crush', False), ('Garage Gated', False), ('Basement Tape', False),
               ('Wide Plate Snare', False), ('Stadium Toms', False)]
    for i, (p, fav) in enumerate(presets):
        cy_ = by0 + 44 + i * 24.4
        if i == 0:
            rrect(d, (bx0 + 136, cy_, bx1 - 10, cy_ + 21), 4, fill=(44, 40, 30, 255), outline=(90, 74, 30, 255), width=1)
        label(d, (bx0 + 146, cy_ + 4.5), p, TXT if i == 0 else (200, 200, 210), 10, 'Bold' if i == 0 else 'Medium')
        sx, sy = bx1 - 24, cy_ + 10.5
        star = [R(sx + 5.2 * math.cos(math.radians(-90 + k * 36)) * (1 if k % 2 == 0 else 0.45),
                  sy + 5.2 * math.sin(math.radians(-90 + k * 36)) * (1 if k % 2 == 0 else 0.45)) for k in range(10)]
        if fav: d.polygon(star, fill=GOLD)
        else: d.polygon(star, outline=(80, 80, 92))

img.convert('RGB').save(OUT)
print('saved', OUT)
