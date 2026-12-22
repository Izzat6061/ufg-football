#!/usr/bin/env python3
"""2027.55: the faces of the menus, made from Sofia Sans (SIL OFL 1.1, github.com/google/fonts).

menu_fonts.py <SofiaSansExtraCondensed-Italic[wght].ttf> <SofiaSansSemiCondensed[wght].ttf> <out dir>

One weight per file, Latin and Cyrillic only. Sofia Sans draws Cyrillic the Bulgarian way unless a
program asks for the Russian forms; Android's Canvas does not, so they become the default here.
"""
import os
import sys
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

CHARS = (set(range(0x20, 0x7F)) | set(range(0xA0, 0x180)) | set(range(0x400, 0x4C0)) |
         {0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026, 0x2039,
          0x203A, 0x20AC, 0x2116, 0x2212, 0x2190, 0x2191, 0x2192, 0x2193, 0x2BB, 0x2BC})


def make(source, weight, target):
    font = instancer.instantiateVariableFont(TTFont(source), {"wght": weight})
    order = set(font.getGlyphOrder())
    for table in font["cmap"].tables:
        for code, glyph in list(table.cmap.items()):
            if glyph + ".loclRUS" in order:
                table.cmap[code] = glyph + ".loclRUS"
    options = subset.Options()
    options.layout_features = ["kern", "mark", "mkmk", "ccmp"]
    options.name_IDs = ["*"]
    options.hinting = False
    cut = subset.Subsetter(options)
    cut.populate(unicodes=CHARS)
    cut.subset(font)
    font.save(target)
    print(target, os.path.getsize(target))


if __name__ == "__main__":
    italic, text, out = sys.argv[1:4]
    make(italic, 900, os.path.join(out, "UFGDisplay-Italic.ttf"))
    make(text, 500, os.path.join(out, "UFGText-Medium.ttf"))
    make(text, 800, os.path.join(out, "UFGText-Bold.ttf"))
