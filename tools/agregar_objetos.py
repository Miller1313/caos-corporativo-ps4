"""Agrega los objetos nuevos a los escenarios buscando huecos libres (lejos de la cancha y de lo que ya hay).
Ejecutar: python3 tools/agregar_objetos.py   (se puede repetir: reemplaza su propia sección)"""
import os, random, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARK = "# ---- objetos nuevos (tools/agregar_objetos.py)"
random.seed(21)

def load(fn):
    t = open(fn).read()
    i = t.find("\n" + MARK)
    if i >= 0: t = t[:i] + "\n"
    pts = []
    for ln in t.splitlines():
        if not ln.strip() or ln.lstrip().startswith("#"): continue
        p = ln.split()
        try: pts.append((float(p[1]), float(p[2])))
        except: pass
    return t, pts

def place(fn, region, court, items, gap=2.6):
    path = os.path.join(ROOT, "assets", "escenarios", fn)
    t, pts = load(path)
    x0, x1, z0, z1 = region
    out = ["", MARK]
    for m, size, kind, n, fixed in items:
        for k in range(n):
            if fixed:
                x, z, rot = fixed[k]
            else:
                for _ in range(4000):
                    x, z = random.uniform(x0, x1), random.uniform(z0, z1)
                    if abs(x) < court[0] and abs(z) < court[1]: continue
                    if all((x - a) ** 2 + (z - b) ** 2 > gap * gap for a, b in pts): break
                else:
                    continue
                rot = random.choice((0, 90, 180, -90)) + random.uniform(-15, 15)
            pts.append((x, z))
            out.append("%-18s %7.1f %7.1f %5.0f %5.2f %s" % (m, x, z, rot, size, kind))
    open(path, "w").write(t.rstrip("\n") + "\n" + "\n".join(out) + "\n")
    print(fn, len(out) - 2, "objetos")

# Parque: juegos para niños, picnic, bote en el lago y un puente en la orilla
place("parque.txt", (-36, 38, -24, 24), (17, 11), [
    ("tobogan", 2.4, "alto", 1, [(-14, 19, 90)]), ("columpio", 2.4, "alto", 2, [(-20, 19, 0), (-24, 19, 0)]),
    ("mesa_jardin", 1.6, "ancho", 3, None), ("bote_remos", 3.2, "ancho", 1, [(27, -11, 30)]),
    ("puente_madera", 7.0, "ancho", 1, [(17.5, -12.5, 0)]), ("bicicleta", 1.7, "ancho", 2, None)])
# Mérida: carreta de helados, carro clásico, bicicletas
place("merida.txt", (-40, 40, -25, 25), (18, 12), [
    ("carreta_helados", 2.0, "ancho", 2, None), ("carro_clasico", 4.4, "ancho", 2, None), ("bicicleta", 1.7, "ancho", 3, None)], gap=3.2)
# Azotea: parrilla, mesas de jardín, escalera metálica
place("azotea.txt", (-24, 24, -17.5, 17.5), (16, 10), [
    ("parrilla", 1.1, "alto", 2, None), ("mesa_jardin", 1.6, "ancho", 3, None), ("escalera_metal", 2.6, "alto", 1, None)], gap=2.4)
# Cafetería: neveras de bebidas, servilleteros y platos en el mesón
place("cafeteria.txt", (-26, 26, -18, 18), (16, 10.5), [
    ("nevera_bebidas", 2.0, "alto", 3, [(-12.5, -17.6, 180), (-18.0, -17.7, 180), (24.0, -17.7, 180)]),
    ], gap=1.2)
# servilleteros y platos encima de algunas mesas
path = os.path.join(ROOT, "assets", "escenarios", "cafeteria.txt")
lines = open(path).read().rstrip("\n").split("\n")
mesas = [l.split() for l in lines if l.startswith("mesa_cafe")]
random.shuffle(mesas)
extra = []
for k, m in enumerate(mesas[:16]):
    x, z = float(m[1]), float(m[2])
    if k % 2 == 0: extra.append("%-18s %7.2f %7.2f %5.0f %5.2f alto 0 0.88" % ("servilletero", x - 0.15, z + 0.1, random.uniform(0, 360), 0.15))
    extra.append("%-18s %7.2f %7.2f %5.0f %5.2f ancho 0 0.88" % ("plato_comida_1", x + 0.15, z - 0.1, random.uniform(0, 360), 0.3))
open(path, "w").write("\n".join(lines + extra) + "\n")
print("cafeteria: platos y servilleteros", len(extra))
# Estacionamiento: camioneta, carritos de compras, bicicletas
place("estacionamiento.txt", (-27, 27, -19, 19), (16, 10.5), [
    ("camioneta", 5.0, "ancho", 2, None), ("carrito_compras", 1.0, "alto", 3, None), ("bicicleta", 1.7, "ancho", 3, None)], gap=3.0)
