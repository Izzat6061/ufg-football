# Original "Кубок Наций UFG" competition mark: gold cup over a globe ring.
import sys, math
from PIL import Image, ImageDraw, ImageFilter, ImageFont
out, font_path = sys.argv[1], sys.argv[2]
S = 1024
im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
# globe ring
d.ellipse([112, 112, 912, 912], fill=(18, 10, 30, 255), outline=(255, 181, 71, 255), width=26)
for k in range(1, 4):  # meridians
    w = 400 * math.cos(k * math.pi / 8)
    d.ellipse([512 - w, 150, 512 + w, 874], outline=(255, 181, 71, 70), width=6)
for y in (330, 512, 694):  # parallels
    r = math.sqrt(max(0, 380 ** 2 - (y - 512) ** 2))
    d.line([512 - r, y, 512 + r, y], fill=(255, 181, 71, 70), width=6)
gold = (255, 196, 84, 255)
dark = (178, 110, 20, 255)
# cup body
d.polygon([(330, 250), (694, 250), (660, 470), (580, 560), (444, 560), (364, 470)], fill=gold)
d.polygon([(512, 250), (694, 250), (660, 470), (580, 560), (512, 560)], fill=(236, 168, 52, 255))
# handles
d.arc([228, 270, 400, 470], 90, 270, fill=gold, width=30)
d.arc([624, 270, 796, 470], -90, 90, fill=(236, 168, 52, 255), width=30)
# stem and base
d.rectangle([484, 556, 540, 660], fill=dark)
d.polygon([(400, 660), (624, 660), (650, 730), (374, 730)], fill=gold)
d.rectangle([350, 730, 674, 770], fill=dark)
# star
cx, cy, R, r = 512, 370, 70, 28
pts = []
for i in range(10):
    a = -math.pi / 2 + i * math.pi / 5
    rr = R if i % 2 == 0 else r
    pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
d.polygon(pts, fill=(255, 250, 230, 255))
f = ImageFont.truetype(font_path, 92)
t = 'UFG'
tw = d.textlength(t, font=f)
d.text(((S - tw) / 2, 782), t, font=f, fill=(255, 255, 255, 255))
im.resize((256, 256), Image.LANCZOS).save(out, optimize=True)
