"""The letters' widths of the game's fonts, in the em, for the stand-in's measuring: widths.py <Content/Fonts> <out>"""
import sys
from pathlib import Path

from PIL import ImageFont

with open(sys.argv[2], "w", encoding="utf-8") as out:
    for file in sorted(Path(sys.argv[1]).glob("*.ttf")):
        font = ImageFont.truetype(str(file), 1000, layout_engine=ImageFont.Layout.BASIC)
        for code in [*range(32, 256), 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2212, 0x2022, 0x2026]:
            out.write(f"{file.name} {code} {font.getlength(chr(code)) / 1000:.4f}\n")
