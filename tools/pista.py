"""Circuito de la Carrera: línea central (metros, centro de la cancha = 0,0; z negativo = norte).
El juego y la imagen guía usan estos mismos puntos, así la textura coincide con la pista real."""
import math

CONTROL = [(0, -6.2), (7.5, -6.2), (11.8, -4.8), (12.2, -1.5), (9.6, 1.0), (12.0, 3.8), (10.0, 6.2),
           (6.0, 6.2), (3.2, 2.6), (-0.2, 2.6), (-3.0, 6.2), (-9.0, 6.2), (-12.2, 4.0), (-12.2, -0.5),
           (-9.0, -2.2), (-11.6, -5.0), (-7.0, -6.2)]
CONTROL = [(x * 0.96, z * 0.93) for x, z in CONTROL]   # deja sitio para los bordillos dentro de la cancha
WIDTH = 3.5


def spline(n_per=24):
    """closed Catmull-Rom through CONTROL, returns list of (x, z)"""
    P = CONTROL
    out = []
    for i in range(len(P)):
        p0, p1, p2, p3 = P[i - 1], P[i], P[(i + 1) % len(P)], P[(i + 2) % len(P)]
        for k in range(n_per):
            t = k / n_per
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3) for j in range(2)))
    return out


def guide(path):
    from PIL import Image, ImageDraw
    S = 100  # px per metre -> 2800 x 1600
    im = Image.new("RGB", (2800, 1600), (235, 235, 235))
    d = ImageDraw.Draw(im)
    pts = [((x + 14) * S, (z + 8) * S) for x, z in spline()]
    r = WIDTH * S / 2
    for (x, y) in pts:
        d.ellipse([x - r - 18, y - r - 18, x + r + 18, y + r + 18], fill=(200, 40, 40))
    for (x, y) in pts:
        d.ellipse([x - r, y - r, x + r, y + r], fill=(40, 40, 44))
    # start line (checkered) across the track at the first point, and arrows showing the direction
    sx, sy = pts[0]
    for i in range(-4, 4):
        for j in range(2):
            c = (255, 255, 255) if (i + j) % 2 else (0, 0, 0)
            d.rectangle([sx + j * 22 - 22, sy + i * 44, sx + j * 22, sy + i * 44 + 44], fill=c)
    for k in range(12, len(pts), len(pts) // 8):
        (x0, y0), (x1, y1) = pts[k], pts[(k + 4) % len(pts)]
        a = math.atan2(y1 - y0, x1 - x0)
        tip = (x0 + math.cos(a) * 60, y0 + math.sin(a) * 60)
        l = (x0 + math.cos(a + 2.5) * 50, y0 + math.sin(a + 2.5) * 50)
        rr = (x0 + math.cos(a - 2.5) * 50, y0 + math.sin(a - 2.5) * 50)
        d.polygon([tip, l, rr], fill=(255, 220, 0))
    im.save(path)


if __name__ == "__main__":
    import sys
    guide(sys.argv[1] if len(sys.argv) > 1 else "guia_pista.png")
