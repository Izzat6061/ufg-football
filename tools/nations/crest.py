# Builds UFG national-team crests: an original shield design around a public-domain flag.
import sys, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
src, dst, font_path = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(dst, exist_ok=True)
S = 1024  # supersampled canvas, saved at 256
def shield(scale=1.0, off=(0, 0)):
    # flat-ish top with rounded shoulders, sides that curve into a point
    import math
    pts = []
    w, h = 760 * scale, 860 * scale
    cx, top = S / 2 + off[0], 90 + (1 - scale) * 430 + off[1]
    left, right = cx - w / 2, cx + w / 2
    pts.append((left + 60 * scale, top))
    for i in range(0, 21):  # gentle crown curve on top
        t = i / 20
        x = left + 60 * scale + t * (w - 120 * scale)
        pts.append((x, top - 26 * scale * math.sin(math.pi * t)))
    pts.append((right - 60 * scale, top))
    for i in range(0, 11):  # right shoulder
        a = -math.pi / 2 + i / 10 * math.pi / 2
        pts.append((right - 60 * scale + 60 * scale * math.cos(a), top + 60 * scale + 60 * scale * math.sin(a)))
    for i in range(0, 31):  # right side down to the point
        t = i / 30
        x = right - (w / 2) * (t ** 1.9)
        y = top + 60 * scale + (h - 60 * scale) * t
        pts.append((x, y))
    for i in range(30, -1, -1):  # left side back up
        t = i / 30
        x = left + (w / 2) * (t ** 1.9)
        y = top + 60 * scale + (h - 60 * scale) * t
        pts.append((x, y))
    for i in range(0, 11):
        a = math.pi + i / 10 * math.pi / 2
        pts.append((left + 60 * scale + 60 * scale * math.cos(a), top + 60 * scale + 60 * scale * math.sin(a)))
    return pts
def mask_of(pts):
    m = Image.new('L', (S, S), 0)
    ImageDraw.Draw(m).polygon(pts, fill=255)
    return m
font = ImageFont.truetype(font_path, 150)
for f in sorted(os.listdir(src)):
    if not f.endswith('.png'):
        continue
    code = f[:-4]
    flag = Image.open(os.path.join(src, f)).convert('RGBA')
    bbox = flag.getchannel('A').point(lambda a: 255 if a > 8 else 0).getbbox()
    flag = flag.crop(bbox)
    out = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    # drop shadow
    sh = mask_of(shield(1.0, (0, 18))).filter(ImageFilter.GaussianBlur(22))
    out.paste((0, 0, 0, 150), (0, 0), sh)
    # gold rim
    rim = mask_of(shield(1.0))
    gold = Image.new('RGBA', (S, S))
    gd = ImageDraw.Draw(gold)
    for y in range(S):
        t = y / S
        c = (int(250 - 70 * t), int(214 - 80 * t), int(120 - 70 * t), 255)
        gd.line([(0, y), (S, y)], fill=c)
    out.paste(gold, (0, 0), rim)
    # dark inner line
    inner_line = mask_of(shield(0.94))
    out.paste((14, 24, 44, 255), (0, 0), inner_line)
    # flag, cover-fitted to the inner shield
    inner = mask_of(shield(0.905))
    ib = inner.getbbox()
    iw, ih = ib[2] - ib[0], ib[3] - ib[1]
    k = max(iw / flag.width, ih / flag.height)
    fl = flag.resize((int(flag.width * k) + 2, int(flag.height * k) + 2), Image.LANCZOS)
    layer = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    layer.paste(fl, (ib[0] + (iw - fl.width) // 2, ib[1] + (ih - fl.height) // 2))
    out.paste(layer, (0, 0), ImageChops.multiply(inner, layer.getchannel('A')))
    # soft vignette and glossy highlight inside the shield
    vig = Image.new('L', (S, S), 0)
    ImageDraw.Draw(vig).ellipse([ib[0] - 160, ib[1] - 80, ib[2] + 160, ib[3] + 260], fill=255)
    vig = ImageChops.subtract(inner, vig.filter(ImageFilter.GaussianBlur(90)))
    out.paste((0, 0, 0, 120), (0, 0), vig.point(lambda a: a * 120 // 255))
    gloss = Image.new('L', (S, S), 0)
    ImageDraw.Draw(gloss).polygon([(ib[0] - 40, ib[1] - 40), (ib[2] + 40, ib[1] - 40), (ib[2] + 40, ib[1] + ih * .18), (ib[0] - 40, ib[1] + ih * .50)], fill=70)
    gloss = ImageChops.multiply(gloss.filter(ImageFilter.GaussianBlur(6)), inner)
    out.paste((255, 255, 255, 255), (0, 0), gloss)
    # code ribbon across the lower part
    rib = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rib)
    ry = 640
    rd.polygon([(110, ry), (S - 110, ry), (S - 150, ry + 90), (S - 110, ry + 180), (110, ry + 180), (150, ry + 90)], fill=(10, 20, 40, 255))
    rd.polygon([(124, ry + 12), (S - 124, ry + 12), (S - 160, ry + 90), (S - 124, ry + 168), (124, ry + 168), (160, ry + 90)], outline=(236, 196, 104, 255), width=8)
    tw = rd.textlength(code, font=font)
    rd.text(((S - tw) / 2, ry + 18), code, font=font, fill=(255, 255, 255, 255))
    shadow = rib.getchannel('A').filter(ImageFilter.GaussianBlur(10))
    out.paste((0, 0, 0, 120), (0, 14), shadow)
    out.alpha_composite(rib)
    out.resize((256, 256), Image.LANCZOS).save(os.path.join(dst, code.lower() + '.png'), optimize=True)
