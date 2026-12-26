"""Mapa de Bandera en la playa: zona jugable de 60 x 40 m (x de -30 a 30, z de -20 a 20, z negativo = norte, el mar).
Los obstáculos de esta lista son los que el juego usará como paredes; la imagen guía sale de aquí mismo."""
import math

HALF_X, HALF_Z = 30.0, 20.0
BASES = [(-26.0, 0.0), (26.0, 0.0)]   # roja (oeste), azul (este)

# (tipo, x, z, ancho, largo, giro en grados)   tipo: muro, cerca, choza, bote, cajas, roca, palmeras, laguna(agua, frena)
_HALF = [
    ("muro",     -21.0, -4.2, 0.9, 4.4, 0),     # sacos de arena delante de la base, con hueco en el centro
    ("muro",     -21.0,  4.2, 0.9, 4.4, 0),
    ("muro",     -24.5, -7.5, 4.0, 0.9, 0),
    ("muro",     -24.5,  7.5, 4.0, 0.9, 0),
    ("cerca",    -16.0, -4.5, 0.4, 6.0, 0),     # cercas de madera
    ("cerca",    -16.0,  9.5, 0.4, 5.0, 0),
    ("cerca",     -6.5, -8.5, 7.0, 0.4, 0),
    ("cerca",     -6.5,  8.5, 7.0, 0.4, 0),
    ("roca",     -14.0,-11.5, 2.6, 2.6, 0),
    ("roca",     -14.0, 12.0, 2.4, 2.4, 0),
    ("roca",      -8.5,  0.0, 2.2, 2.2, 0),
    ("cajas",    -11.0, -3.8, 1.6, 1.6, 15),
    ("cajas",    -11.0,  4.6, 1.6, 1.6, -10),
    ("bote",     -21.0,-14.5, 4.2, 1.7, 30),
    ("bote",     -21.0, 14.5, 4.2, 1.7, -30),
    ("palmeras", -27.0,-15.0, 2.4, 2.4, 0),
    ("palmeras", -27.0, 15.5, 2.4, 2.4, 0),
]
OBSTACLES = list(_HALF) + [(t, -x, z, w, l, -r) for (t, x, z, w, l, r) in _HALF]   # simétrico: justo para los dos equipos
OBSTACLES += [
    ("choza",     0.0,  0.0, 5.0, 5.0, 45),     # cabaña en el centro: obliga a rodearla
    ("laguna",    0.0,-15.0, 12.0, 6.5, 0),     # charco de agua al norte: frena, no bloquea
    ("palmeras",  0.0, 14.5, 3.0, 3.0, 0),
]

COLORS = {"muro": (150, 120, 70), "cerca": (110, 70, 35), "choza": (170, 110, 50), "bote": (230, 230, 235),
          "cajas": (140, 95, 45), "roca": (120, 120, 125), "palmeras": (40, 150, 60), "laguna": (60, 160, 220)}
NUMS = {"muro": 1, "cerca": 2, "choza": 3, "bote": 4, "cajas": 5, "roca": 6, "palmeras": 7, "laguna": 8}


def guide(path):
    from PIL import Image, ImageDraw, ImageFont
    S = 50  # px por metro -> 3000 x 2000
    W, H = int(HALF_X * 2 * S), int(HALF_Z * 2 * S)
    im = Image.new("RGB", (W, H), (236, 214, 168))
    d = ImageDraw.Draw(im)
    P = lambda x, z: ((x + HALF_X) * S, (z + HALF_Z) * S)
    # grid every 2 m
    for x in range(0, W, 2 * S): d.line([(x, 0), (x, H)], fill=(222, 198, 150), width=1)
    for y in range(0, H, 2 * S): d.line([(0, y), (W, y)], fill=(222, 198, 150), width=1)
    # sea edge (north border)
    d.rectangle([0, 0, W, 18], fill=(60, 160, 220))
    for i, (bx, bz) in enumerate(BASES):
        cx, cy = P(bx, bz)
        d.ellipse([cx - 1.8 * S, cy - 1.8 * S, cx + 1.8 * S, cy + 1.8 * S], outline=(210, 40, 40) if i == 0 else (40, 80, 220), width=14)
    try:
        f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 46)
    except Exception:
        f = None
    for (t, x, z, w, l, r) in OBSTACLES:
        cx, cy = P(x, z)
        col = COLORS[t]
        if t in ("roca", "palmeras", "laguna"):
            d.ellipse([cx - w / 2 * S, cy - l / 2 * S, cx + w / 2 * S, cy + l / 2 * S], fill=col)
        else:
            a = math.radians(r)
            pts = []
            for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                px, pz = sx * w / 2, sz * l / 2
                pts.append((cx + (px * math.cos(a) - pz * math.sin(a)) * S, cy + (px * math.sin(a) + pz * math.cos(a)) * S))
            d.polygon(pts, fill=col)
        if f:
            d.text((cx, cy), str(NUMS[t]), font=f, fill=(255, 255, 255), anchor="mm", stroke_width=3, stroke_fill=(0, 0, 0))
    im.save(path)


if __name__ == "__main__":
    import sys
    guide(sys.argv[1] if len(sys.argv) > 1 else "guia_bandera.png")
