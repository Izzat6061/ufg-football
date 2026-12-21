#!/usr/bin/env python3
"""UFG Football 2027.35: Profi University LED advertising campaign (pitch-side boards).

Builds the stadium-sponsor pages for the LED atlas from the ORIGINAL logo supplied by the owner
(the orange mark is cut out of its white background by colour, not redrawn: shape and
proportions are the original's) and the wordmark "Profi University" set in Ubuntu Bold (Ubuntu
Font Licence, already shipped with the game).

Usage: profi_ads.py <original logo image> <assets/media/textures/adboards> <Ubuntu-B.ttf>
  -> profi/profi_logo.png      (cut-out mark, RGBA, kept as the campaign source)
     profi/ad_profi_dark.png   (2048 x 128, LED page: orange mark + white name on black)
     profi/ad_profi_orange.png (2048 x 128, LED page: white mark + name on brand orange)
Then run led_atlas.py. Pages tile seamlessly (the boards scroll them).
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-17.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ORANGE = (255, 80, 37)      # measured on the supplied logo (median of the mark)
NAME = 'Profi University'
W, H, SS = 2048, 128, 3     # page size and supersampling for clean text edges


def cut_logo(path):
    rgb = np.asarray(Image.open(path).convert('RGB')).astype(np.float32)
    # White background -> 0, the mark (G ~80) -> 1; anti-aliased edges keep their coverage.
    alpha = np.clip((255.0 - rgb[..., 1]) / (255.0 - ORANGE[1]), 0.0, 1.0)
    ys, xs = np.where(alpha > .02)
    alpha = alpha[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    out = np.zeros(alpha.shape + (4,), np.uint8)
    out[..., :3] = ORANGE
    out[..., 3] = np.round(alpha * 255).astype(np.uint8)
    return Image.fromarray(out, 'RGBA')


def tinted(logo, colour):
    a = np.asarray(logo).copy()
    a[..., :3] = colour
    return Image.fromarray(a, 'RGBA')


def page(background, logo, text_colour, units, logo_h, font_px, font_path, accent=None):
    w, h = W * SS, H * SS
    img = Image.new('RGBA', (w, h))
    img.paste(background(w, h), (0, 0))
    draw = ImageDraw.Draw(img)
    font = ImageFont.truetype(str(font_path), font_px * SS)
    mark = logo.resize((round(logo.width * logo_h * SS / logo.height), logo_h * SS), Image.LANCZOS)
    gap = round(.42 * font_px * SS)
    box = draw.textbbox((0, 0), NAME, font=font, features=['-liga'])
    text_w, text_h = box[2] - box[0], box[3] - box[1]
    unit_w = w // units
    for u in range(units):
        x0 = u * unit_w + (unit_w - (mark.width + gap + text_w)) // 2
        img.alpha_composite(mark, (x0, (h - mark.height) // 2))
        draw.text((x0 + mark.width + gap - box[0], (h - text_h) // 2 - box[1]), NAME,
                  font=font, fill=text_colour, features=['-liga'])  # f and i apart

    if accent:  # thin separators on the unit borders, both page edges too (seamless wrap)
        for u in range(units + 1):
            cx = u * unit_w
            draw.rectangle([cx - 2 * SS, h * .28, cx + 2 * SS, h * .72], fill=accent)
    return img.resize((W, H), Image.LANCZOS)


def dark_bg(w, h):
    y = np.linspace(0, 1, h)[:, None]
    top, bottom = np.array([20, 26, 40]), np.array([6, 8, 14])
    rows = (top * (1 - y) + bottom * y)
    rows[: max(1, h // 40)] = [46, 56, 78]  # a lit top edge like a real LED module frame
    arr = np.repeat(rows[:, None, :], w, axis=1).astype(np.uint8)
    return Image.fromarray(np.dstack([arr, np.full((h, w), 255, np.uint8)]), 'RGBA')


def orange_bg(w, h):
    y = np.linspace(0, 1, h)[:, None, None]
    x = np.arange(w)[None, :, None]
    base = np.array(ORANGE, np.float32) * (1.04 - .10 * y)
    # soft diagonal light bands, period 1/4 page -> seamless when the page wraps
    band = .5 + .5 * np.cos((x / w * 4 + y * .6) * 2 * np.pi)
    arr = np.clip(base * (0.95 + .05 * band), 0, 255).astype(np.uint8)
    arr = np.broadcast_to(arr, (h, w, 3))
    return Image.fromarray(np.dstack([arr, np.full((h, w), 255, np.uint8)]), 'RGBA')


def main():
    src, root, font = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    out = root / 'profi'
    out.mkdir(exist_ok=True)
    logo = cut_logo(src)
    logo.save(out / 'profi_logo.png', optimize=True)
    page(dark_bg, logo, (255, 255, 255, 255), 3, 96, 66, font, accent=(255, 80, 37, 170)) \
        .convert('RGB').save(out / 'ad_profi_dark.png', optimize=True)
    page(orange_bg, tinted(logo, (255, 255, 255)), (255, 255, 255, 255), 2, 104, 78, font) \
        .convert('RGB').save(out / 'ad_profi_orange.png', optimize=True)
    print('OK:', out)


if __name__ == '__main__':
    main()
