# Draws the HITT app icon (Resources/icon/hitt-icon.png and installer/windows/hitt.ico).
# Usage: python3 tools/make_icon.py Resources/fonts/InterDisplay-Black.otf Resources/icon/hitt-icon.png
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
S = 1024
font_path = sys.argv[1]; out = sys.argv[2]
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

# rounded-square tile (macOS icon grid: 824 px tile, centred)
tile = 824; off = (S - tile) // 2; rad = 185
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle([off, off, off + tile, off + tile], rad, fill=255)
bg = Image.new("RGBA", (S, S))
d = ImageDraw.Draw(bg)
for y in range(S):
    t = y / S
    c = (int(34 - 18 * t), int(30 - 14 * t), int(28 - 10 * t), 255)
    d.line([(0, y), (S, y)], fill=c)
# drop shadow for the tile
sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(sh).rounded_rectangle([off, off + 14, off + tile, off + tile + 14], rad, fill=(0, 0, 0, 150))
sh = sh.filter(ImageFilter.GaussianBlur(18))
img.alpha_composite(sh)
img.paste(bg, (0, 0), mask)
# thin gold rim
rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(rim).rounded_rectangle([off + 3, off + 3, off + tile - 3, off + tile - 3], rad - 3, outline=(245, 183, 0, 110), width=5)
img.alpha_composite(rim)

# HITT wordmark
font = ImageFont.truetype(font_path, 330)
txt = "HITT"
tmp = Image.new("L", (S * 2, S), 0)
td = ImageDraw.Draw(tmp)
bbox = td.textbbox((0, 0), txt, font=font)
tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
td.text((S - tw // 2 - bbox[0], S // 2 - th // 2 - bbox[1]), txt, font=font, fill=255)
# lean forward (shear) like the in-app logo
shear = 0.14
tmp = tmp.transform(tmp.size, Image.AFFINE, (1, shear, -shear * S / 2, 0, 1, 0), resample=Image.BICUBIC)
word = tmp.crop((S // 2, 0, S // 2 + S, S))
# scale to fit the tile
bb = word.getbbox(); w = bb[2] - bb[0]
target = 640
if w > target:
    k = target / w
    word = word.resize((int(S * k), int(S * k)), Image.LANCZOS)
    canvas = Image.new("L", (S, S), 0); canvas.paste(word, ((S - word.width) // 2, (S - word.height) // 2)); word = canvas
bb = word.getbbox(); top, bot = bb[1], bb[3]; mid = (top + bot) / 2
# gold gradient fill
grad = Image.new("RGBA", (S, S))
gd = ImageDraw.Draw(grad)
for y in range(S):
    t = min(1, max(0, (y - top) / max(1, bot - top)))
    gd.line([(0, y), (S, y)], fill=(int(255 - 41 * t), int(222 - 102 * t), int(110 - 110 * t), 255))
glow = Image.new("RGBA", (S, S), (245, 150, 0, 0)); glow.putalpha(word.point(lambda v: int(v * 0.55)).filter(ImageFilter.GaussianBlur(26)))
img.alpha_composite(glow)
layer = grad.copy(); layer.putalpha(ImageChops.multiply(word, mask))
img.alpha_composite(layer)

# a drum hit cut through the letters
x0, x1 = bb[0] - 20, bb[2] + 20; W = x1 - x0; amp = (bot - top) * 0.42
pts_n = [(0, 0), (0.22, 0), (0.27, 0), (0.33, -1.0), (0.40, 0.88), (0.46, -0.47), (0.51, 0.29), (0.56, -0.06), (0.60, 0), (1.0, 0)]
pts = [(x0 + W * a, mid + amp * b) for a, b in pts_n]
cut = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(cut).line(pts, fill=(15, 15, 18, 255), width=30, joint="curve")
cut.putalpha(ImageChops.multiply(cut.getchannel("A"), mask))
img.alpha_composite(cut)
lit = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(lit).line(pts, fill=(255, 228, 160, 255), width=12, joint="curve")
litglow = lit.filter(ImageFilter.GaussianBlur(10))
img.alpha_composite(litglow); img.alpha_composite(litglow)
core = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(core).line(pts, fill=(255, 248, 220, 255), width=10, joint="curve")
img.alpha_composite(core)
img.save(out)
print("saved", out)
