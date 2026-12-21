#!/usr/bin/env python3
# UFG_MODIFIED_NOTICE: UFG Football 2027 asset tooling, 2026-12-21.
# python3 emblem_cut.py <owner emblem.png> <out.png> <size> <circle cx> <cy> <r>  (2027.52: 384 513 515 421)
"""Cut the user's nations-cup emblem out of its grey textured background.
Background = low-saturation grey connected to the image border (flood fill), the emblem is the
rest; the edge is cleaned by restricting to the emblem's circle + ribbon region and feathered."""
import sys
from collections import deque
import numpy as np
from PIL import Image, ImageFilter
src, out, size = sys.argv[1], sys.argv[2], int(sys.argv[3])
im = Image.open(src).convert("RGB")
a = np.asarray(im).astype(np.float32) / 255.
h, w, _ = a.shape
mx, mn = a.max(2), a.min(2)
sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0)
bg_like = (sat < 0.20) & (mx > 0.38)
# flood fill from the border through bg_like pixels
seen = np.zeros((h, w), bool)
q = deque()
for x in range(w):
    for y in (0, h - 1):
        if bg_like[y, x] and not seen[y, x]:
            seen[y, x] = True; q.append((y, x))
for y in range(h):
    for x in (0, w - 1):
        if bg_like[y, x] and not seen[y, x]:
            seen[y, x] = True; q.append((y, x))
while q:
    y, x = q.popleft()
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        ny, nx = y + dy, x + dx
        if 0 <= ny < h and 0 <= nx < w and not seen[ny, nx] and bg_like[ny, nx]:
            seen[ny, nx] = True; q.append((ny, nx))
fg = ~seen
# keep only the emblem region: circle (with a little margin) or the ribbon box
yy, xx = np.mgrid[0:h, 0:w]
cx, cy, r = float(sys.argv[4]), float(sys.argv[5]), float(sys.argv[6])
circle = (xx - cx) ** 2 + (yy - cy) ** 2 <= (r + 6) ** 2
ribbon = (yy > 730) & (yy < 950) & (xx > 240) & (xx < 790)
fg &= circle | ribbon
# fill holes: anything not reachable from outside through ~fg is foreground
outside = np.zeros((h, w), bool)
q = deque([(0, 0)]); outside[0, 0] = True
while q:
    y, x = q.popleft()
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        ny, nx = y + dy, x + dx
        if 0 <= ny < h and 0 <= nx < w and not outside[ny, nx] and not fg[ny, nx]:
            outside[ny, nx] = True; q.append((ny, nx))
fg = ~outside
alpha = Image.fromarray((fg * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(1.2))
rgba = im.copy(); rgba.putalpha(alpha)
bbox = alpha.point(lambda v: 255 if v > 8 else 0).getbbox()
rgba = rgba.crop(bbox)
side = max(rgba.size)
canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
canvas.paste(rgba, ((side - rgba.size[0]) // 2, (side - rgba.size[1]) // 2))
canvas.resize((size, size), Image.LANCZOS).save(out, optimize=True)
print("bbox", bbox, "fg share", fg.mean())
