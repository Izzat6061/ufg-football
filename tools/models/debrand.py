#!/usr/bin/env python3
"""Removes third-party marks from donor model textures (2027.21): kit prints become neutral
fabric that keeps only the fold shading (the game dresses it in the club kit), and boot logos and
lettering are painted out with the surrounding colour and knit.
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-10.
"""
import numpy as np
from PIL import Image, ImageFilter


def neutral_fabric(img):
    """Kit print -> neutral light fabric keeping only the fold shading (as kit_mapping reads it)."""
    grey = img.convert('L')
    size = img.size[0]
    lum = np.asarray(grey, float) + 1
    local = np.asarray(grey.filter(ImageFilter.GaussianBlur(size / 85)), float) + 1
    shade = np.clip(lum / local, .80, 1.15)
    edges = np.asarray(grey.filter(ImageFilter.FIND_EDGES), float)
    printed = np.asarray(Image.fromarray(((np.abs(shade - 1) > .08) | (edges > 30)).astype(np.uint8) * 255)
                         .filter(ImageFilter.MaxFilter(7)), float) > 0
    shade = np.where(printed, 1., shade)
    shade = np.asarray(Image.fromarray((shade * 100).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)),
                       float) / 100
    value = np.clip(214 * shade, 0, 255).astype(np.uint8)
    return Image.fromarray(np.repeat(value[..., None], 3, 2))


def inpaint(rgb, mask, iterations=400):
    """Fills the masked pixels from their surroundings (diffusion), then lays the texture's own
    knit (high frequencies from a pattern-matched offset) back over the filled area."""
    out = rgb.copy()
    out[mask] = rgb[~mask].mean(0)
    for _ in range(iterations):
        avg = (np.roll(out, 1, 0) + np.roll(out, -1, 0) + np.roll(out, 1, 1) + np.roll(out, -1, 1)) / 4
        out[mask] = avg[mask]
    img = Image.fromarray(rgb.clip(0, 255).astype(np.uint8))
    high = rgb - np.asarray(img.filter(ImageFilter.GaussianBlur(3)), float)
    donor = np.roll(high, (37, 53), (0, 1))
    donor_mask = np.roll(mask, (37, 53), (0, 1))
    out[mask & ~donor_mask] += donor[mask & ~donor_mask]
    return out


def boot_marks_cr7(rgb):
    """cr7: swoosh, "MDS" and the pale logo patches (yellow-green, brighter than the navy knit),
    and the "MERCURIAL" lettering in the bottom-left strip."""
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    lum = .2126 * r + .7152 * g + .0722 * b
    h, w = lum.shape
    yy, xx = np.mgrid[0:h, 0:w]
    return ((lum > 95) & (g > b + 25) & (r > b - 10)) | ((lum > 110) & (xx < .2 * w) & (yy > .85 * h))


def boot_marks_neymar(rgb):
    """neymar: the dark swooshes and "TIEMPO" / "FLYKNIT ACC" on the white and orange upper (the
    dark stud squares on the left of the atlas stay)."""
    lum = .2126 * rgb[..., 0] + .7152 * rgb[..., 1] + .0722 * rgb[..., 2]
    w = lum.shape[1]
    xx = np.arange(w)[None, :]
    return (lum < 110) & (xx > .42 * w) & (xx < .92 * w)


def debrand_boots(img, marks_of=boot_marks_cr7):
    rgb = np.asarray(img.convert('RGB'), float)
    marks = marks_of(rgb)
    mask = np.asarray(Image.fromarray(marks.astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(5)), float) > 0
    return Image.fromarray(inpaint(rgb, mask).clip(0, 255).astype(np.uint8)), int(mask.sum())


