#!/usr/bin/env python3
"""UFG Football 2027.28: one texture with every pitch-side LED advert, stacked vertically.

mobile.frag (adboard 2) cycles the boards through these pages with an LED wipe, so each 16 m
section shows a changing programme like a real stadium's perimeter screens. The adverts are the
game's own: the four meme boards of 2026.21.9 and four boards of the original GameplayFootball
set (same licence as the rest of the game's media).
Usage: led_atlas.py <assets/media/textures/adboards>   ->   led/ad_led_atlas.png (2048 x 1280)
2027.35: pages are 2048 x 128 (crisp sponsor text close to the corner camera) and the stadium
sponsor campaign Profi University (tools/graphics/profi_ads.py) is pages 8 and 9. Which page
each slot shows is the PLAYLIST in mobile.frag (adboard 2): keep PAGES, the page count there
and the playlist in step when adding or removing a campaign.
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-15; 2026-12-17.
"""
import sys
from pathlib import Path

from PIL import Image

PAGES = ['memes/ad_skill.png', 'ad_polygon01.png', 'memes/ad_grass.png', 'ad_stark01.png',
         'memes/ad_lag.png', 'ad_indietopia01.png', 'memes/ad_var.png', 'ad_polygon02.png',
         'profi/ad_profi_dark.png', 'profi/ad_profi_orange.png']
PAGE_W, PAGE_H = 2048, 128


def main():
    root = Path(sys.argv[1])
    atlas = Image.new('RGB', (PAGE_W, PAGE_H * len(PAGES)))
    for i, name in enumerate(PAGES):
        page = Image.open(root / name).convert('RGB').resize((PAGE_W, PAGE_H), Image.LANCZOS)
        atlas.paste(page, (0, PAGE_H * i))
    out = root / 'led' / 'ad_led_atlas.png'
    out.parent.mkdir(exist_ok=True)
    atlas.save(out, optimize=True)
    print(f'OK: {out} ({len(PAGES)} pages)')


if __name__ == '__main__':
    main()
