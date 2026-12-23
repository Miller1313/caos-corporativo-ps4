"""mkfont.py — bake the menu fonts and UI shapes into assets/ui/font.cfnt.

    python tools/mkfont.py

Faces: 0 = Montserrat Bold (text), 1 = Anton (titles, scores). Symbols (arrows, PlayStation buttons)
come from DejaVu Sans Bold. Shapes: a smooth circle (rounded corners, buttons) and a soft blob (shadows).
All fonts are under free licences (SIL OFL / Bitstream Vera), see README.
"""
import os
import struct

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "ui", "font.cfnt")
GF = "/usr/share/fonts/truetype/google-fonts/ofl"
BODY = (os.path.join(GF, "montserrat", "Montserrat[wght].ttf"), 54, b"Bold")
DISPLAY = (os.path.join(GF, "anton", "Anton-Regular.ttf"), 76, None)
SYMBOLS = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
ATLAS = 1024
TEXT = "".join(chr(c) for c in range(32, 127)) + "ÁÉÍÓÚÑÜáéíóúñü¿¡°·×…–—€$¢"
SYMS = "←→↑↓★☆✓✗✕○△□●♥♦‹›«»"


def load(spec):
    path, size, var = spec
    f = ImageFont.truetype(path, size)
    if var:
        f.set_variation_by_name(var)
    return f


class Packer:
    def __init__(self, img):
        self.img, self.d = img, ImageDraw.Draw(img)
        self.x, self.y, self.row = 2, 2, 0

    def place(self, w, h, pad=3):
        if self.x + w + pad > ATLAS:
            self.x, self.y, self.row = 2, self.y + self.row + pad, 0
        if self.y + h + pad > ATLAS:
            raise SystemExit("atlas full")
        at = (self.x, self.y)
        self.x += w + pad
        self.row = max(self.row, h)
        return at


def main():
    atlas = Image.new("L", (ATLAS, ATLAS), 0)
    pk = Packer(atlas)
    sx, sy = pk.place(8, 8)
    atlas.paste(255, (sx, sy, sx + 8, sy + 8))
    big = Image.new("L", (512, 512), 0)
    ImageDraw.Draw(big).ellipse([4, 4, 508, 508], fill=255)
    circle = big.resize((128, 128), Image.LANCZOS)
    cx, cy = pk.place(128, 128)
    atlas.paste(circle, (cx, cy))
    blob = Image.new("L", (128, 128), 0)
    ImageDraw.Draw(blob).rounded_rectangle([34, 34, 94, 94], 14, fill=255)
    blob = blob.filter(ImageFilter.GaussianBlur(14))
    bx, by = pk.place(128, 128)
    atlas.paste(blob, (bx, by))

    faces = []
    for spec in (BODY, DISPLAY):
        font = load(spec)
        size = spec[1]
        asc, desc = font.getmetrics()
        ssym = ImageFont.truetype(SYMBOLS, int(size * 0.92))
        cap = font.getbbox("H")
        glyphs = []
        for ch in TEXT + SYMS:
            f = ssym if ch in SYMS else font
            bbox = f.getbbox(ch)
            w, h = max(1, bbox[2] - bbox[0]), max(1, bbox[3] - bbox[1])
            adv = int(round(f.getlength(ch)))
            x, y = pk.place(w, h)
            off_y = bbox[1]
            if ch in SYMS:   # centre symbols on the cap height of the main font
                off_y = int(cap[1] + ((cap[3] - cap[1]) - h) / 2)
            pk.d.text((x - bbox[0], y - bbox[1]), ch, font=f, fill=255)
            glyphs.append((ord(ch), x, y, w, h, bbox[0], off_y, adv))
        faces.append((size, asc + desc, asc, cap[3] - cap[1], glyphs))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "wb") as f:
        f.write(b"CFN2")
        f.write(struct.pack("<HHH", ATLAS, ATLAS, len(faces)))
        f.write(struct.pack("<12H", sx, sy, 8, 8, cx, cy, 128, 128, bx, by, 128, 128))
        for size, line, asc, capH, glyphs in faces:
            f.write(struct.pack("<HHHHH", size, line, asc, capH, len(glyphs)))
            for g in glyphs:
                f.write(struct.pack("<IHHHHhhh", *g))
        f.write(atlas.tobytes())
    print("font: %d faces, atlas filled to y=%d" % (len(faces), pk.y + pk.row))


if __name__ == "__main__":
    main()
