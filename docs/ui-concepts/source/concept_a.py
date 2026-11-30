from mock import *
# Concept A, "Prism": a frequency-coloured spectrum (lows warm, highs cool) with glow,
# LED ladders green to red, and a gold HITT logo with a transient spike cut through it.
img = base()
d = ImageDraw.Draw(img)
panel(img, VIS)
x0, y0, w, h = 32, 98, 640, 116
grid(d, x0, y0, w, h, (34, 34, 42), (90, 90, 104), font('Medium', 8))
# dry (before HITT) ghost line
ghost = Image.new('RGBA', img.size, (0, 0, 0, 0))
ImageDraw.Draw(ghost).line(curve_pts(DRY, x0, y0, w, h), fill=(150, 150, 165, 110), width=int(1.1 * S))
img.alpha_composite(ghost)
spectrum_fill_h(img, x0, y0, w, h,
              [(0, (235, 40, 80, 255)), (0.18, (255, 110, 40, 255)), (0.38, (245, 183, 0, 255)), (0.58, (120, 220, 90, 255)),
               (0.78, (40, 200, 230, 255)), (1, (150, 90, 255, 255))],
              [(0, 235), (0.55, 140), (1, 10)], (255, 250, 235, 255), glow_r=3.5, line_w=1.4)
pk = Image.new('RGBA', img.size, (0, 0, 0, 0))
ImageDraw.Draw(pk).line(curve_pts(PEAK, x0, y0, w, h), fill=(255, 255, 255, 70), width=int(0.8 * S))
img.alpha_composite(pk)
d = ImageDraw.Draw(img)
label(d, (x0, y0 - 2), 'SPECTRUM', (150, 150, 164), 8.5, 'Bold')
label(d, (x0 + w - 4, y0 - 2), 'AFTER', (255, 240, 210), 8, 'Bold', 'ra'); label(d, (x0 + w - 44, y0 - 2), 'BEFORE', (130, 130, 145), 8, 'Bold', 'ra')

LED = [(0, (40, 210, 90)), (0.62, (150, 230, 60)), (0.8, (255, 205, 40)), (0.9, (255, 120, 30)), (1, (240, 40, 40))]
mx = 690
d.line(R(mx - 8, 98, mx - 8, 214), fill=BORDER, width=S)
for i, (nm, lv, pk_) in enumerate([('IN', (0.66, 0.62), (0.74, 0.7)), ('OUT', (0.84, 0.81), (0.9, 0.88))]):
    bx = mx + i * 44
    for c in range(2):
        seg_meter(d, bx + c * 13, 104, 10, 98, lv[c], 22, LED, peak=pk_[c])
    label(d, (bx + 11, 206), nm, (150, 150, 164), 8, 'Bold', 'ma')
d.line(R(mx + 88, 98, mx + 88, 214), fill=BORDER, width=S)
for i, (k, lv) in enumerate([('PUN', .55), ('COM', .7), ('SAT', .62), ('SUB', 0), ('AIR', .4), ('CLI', .3)]):
    bx = mx + 98 + i * 31
    c = MOD[k]
    seg_meter(d, bx, 104, 20, 98, lv, 16, [(0, lerp(c, (0, 0, 0), .55)), (1, lerp(c, (255, 255, 255), .25))])
    label(d, (bx + 10, 206), k, (150, 150, 164), 7.5, 'Bold', 'ma')

gr_meter(img, [(0, (255, 205, 40)), (0.5, (255, 120, 30)), (1, (240, 40, 40))])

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
img.convert('RGB').save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/concept_a.png')
