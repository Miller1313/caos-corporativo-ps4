"""mkfont.py — bake the menu font into assets/ui/font.cfnt (glyph atlas + metrics).

    python tools/mkfont.py [path/to/font.ttf]

Default font: DejaVu Sans Bold (free licence, see README). Needs Pillow.
"""
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "ui", "font.cfnt")
SIZE = 64
ATLAS = 1024
CHARS = (
    "".join(chr(c) for c in range(32, 127))
    + "ÁÉÍÓÚÑÜáéíóúñü¿¡°·×←→↑↓★☆✓✗✕○△□●♥♦…–—€$¢‹›«»"
)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
    font = ImageFont.truetype(path, SIZE)
    asc, desc = font.getmetrics()
    atlas = Image.new("L", (ATLAS, ATLAS), 0)
    d = ImageDraw.Draw(atlas)
    d.rectangle([0, 0, 7, 7], fill=255)            # solid block for panels
    x, y, rowh = 12, 2, 0
    glyphs = []
    pad = 3
    for ch in CHARS:
        bbox = font.getbbox(ch)
        w, h = max(1, bbox[2] - bbox[0]), max(1, bbox[3] - bbox[1])
        adv = int(round(font.getlength(ch)))
        if x + w + pad > ATLAS:
            x, y, rowh = 2, y + rowh + pad, 0
        if y + h + pad > ATLAS:
            raise SystemExit("atlas full")
        d.text((x - bbox[0], y - bbox[1]), ch, font=font, fill=255)
        glyphs.append((ord(ch), x, y, w, h, bbox[0], bbox[1], adv))
        x += w + pad
        rowh = max(rowh, h)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "wb") as f:
        f.write(b"CFNT")
        f.write(struct.pack("<HHHHHH", SIZE, asc + desc, asc, ATLAS, ATLAS, len(glyphs)))
        for g in glyphs:
            f.write(struct.pack("<IHHHHhhh", *g))
        f.write(atlas.tobytes())
    print("font: %d glyphs, atlas used up to y=%d, %s" % (len(glyphs), y + rowh, OUT))


if __name__ == "__main__":
    main()
