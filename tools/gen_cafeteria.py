"""Genera assets/escenarios/cafeteria.txt: una cafetería llena (mesas de 2 y 4, banquitos en la barra,
sala con sofás, plantas, pantallas). Ejecutar: python3 tools/gen_cafeteria.py"""
import random, os
random.seed(5)
L = []
def add(m, x, z, rot, size, kind="alto", sh=1, lift=0.0):
    L.append("%-16s %7.2f %7.2f %5.0f %5.2f %-5s %d %.2f" % (m, x, z, rot, size, kind, sh, lift))

HEAD = """# Cafetería — dónde va cada objeto (generado por tools/gen_cafeteria.py; también lo puedes editar a mano).
# Una línea por objeto:   modelo   x   z   giro   medida   alto|ancho   [sombra 1|0]   [subir]
# La cafetería va de x -27,2 a 27,2 y de z -18,7 a 18,7. La cancha ocupa x -15..15 y z -9..9.
# Giro: 180 = mira al sur, 0 = mira al norte, -90 = mira al este, 90 = mira al oeste.
"""
# barra de servicio (norte) con banquitos, mesón con cafeteras y máquinas
for x in (-7.5, -3.75, 0, 3.75, 7.5): add("barra", x, -12.2, 180, 1.1)
add("barra", -10.6, -14.6, 90, 1.1); add("barra", 10.6, -14.6, -90, 1.1)
for k in range(11): add("banquito", -9.0 + k * 1.8, -10.9, 180, 0.78)
add("meson", -5, -17.4, 180, 0.9); add("meson", 3, -17.4, 180, 0.9)
for x in (-7.0, -5.4, -3.8): add("cafetera", x, -17.4, 180, 0.6, "alto", 1, 0.9)
add("maquina_cafe", 1.6, -17.4, 180, 0.55, "alto", 1, 0.9); add("maquina_cafe", 3.2, -17.4, 180, 0.55, "alto", 1, 0.9)
add("microondas", 4.8, -17.4, 180, 0.32, "alto", 1, 0.9)
for x in (-6.0, -2.0, 2.0, 6.0): add("taza", x, -12.0, random.uniform(0, 360), 0.1, "alto", 0, 1.1)
add("refrigerador", 15.8, -17.6, 180, 2); add("refrigerador", 17.8, -17.6, 180, 2)
add("vitrina", 13.4, -16.8, 180, 1.0); add("expendedora", 20.2, -17.5, 180, 1.9); add("expendedora", 21.6, -17.5, 180, 1.9)
add("meson", 26.2, -11.6, 90, 0.9)
add("microondas", 26.2, -13, -90, 0.32, "alto", 1, 0.9); add("microondas", 26.2, -10.4, -90, 0.32, "alto", 1, 0.9)
add("dispensador_agua", -14.5, -17.6, 180, 1.4)
# vitrina de postres y caja (sur, junto a la entrada)
add("vitrina", 7.7, 12.6, 0, 1); add("meson", 11.4, 12.8, 0, 0.9); add("caja_registradora", 11.4, 12.8, 0, 0.35, "alto", 1, 0.9)

def table(x, z, seats, rot):
    import math
    add("mesa_cafe", x, z, rot, 1.05, "ancho")
    r = math.radians(rot)
    spots = [(0.8, 0), (-0.8, 0), (0, 0.8), (0, -0.8)] if seats == 4 else [(0.8, 0), (-0.8, 0)]
    for dx, dz in spots:
        wx, wz = x + dx * math.cos(r) - dz * math.sin(r), z + dx * math.sin(r) + dz * math.cos(r)
        face = math.degrees(math.atan2(x - wx, -(z - wz)))   # 0 = north: chair looks at the table
        add("silla_cafe", wx, wz, -face + random.uniform(-12, 12), 0.8)
    for _ in range(random.choice((0, 1, 1, 2))):
        add("taza", x + random.uniform(-0.2, 0.2), z + random.uniform(-0.2, 0.2), random.uniform(0, 360), 0.1, "alto", 0, 0.88)

lamps = 0
for side in (-1, 1):
    for xi, x in enumerate((25.0, 21.5, 18.0)):
        for z in (-14.5, -11.0, -7.0, -3.5, 0.0, 3.5, 7.0, 10.5, 14.5):
            if side > 0 and z < -12: continue          # neveras y máquinas al noreste
            if side > 0 and z > 11 and x < 19: continue  # caja junto a la entrada
            seats = 4 if random.random() < 0.65 else 2
            table(side * x + random.uniform(-0.25, 0.25), z + random.uniform(-0.3, 0.3), seats, random.choice((0, 45, 90, 0)))
            if xi == 1 and lamps < 20: add("lampara_colgante", side * x, z, 0, 0.9, "alto", 0, 3.4); lamps += 1
# sala de espera con sofás (suroeste)
add("sofa", -11.5, 16.3, 0, 1.0); add("sofa", -6.5, 16.3, 0, 1.0); add("mesa_centro", -9.0, 14.6, 0, 1.1, "ancho")
add("sofa", -14.2, 13.4, -90, 1.0)
# más mesas al sur, a los lados de la puerta
for x in (-4.0, 4.0):
    for z in (13.0, 16.3):
        if x > 0 and z < 14: continue
        table(x, z, 2, 90)
# plantas, papeleras, reciclaje, pantallas
for x, z in ((-25.8, -17.4), (-25.8, 17.4), (25.8, 17.4), (-16.5, 17.6), (16.5, 17.6), (-16.5, -17.6), (11.5, -17.6), (-1.8, 17.8), (1.8, 17.8)):
    add("planta_oficina", x, z, random.uniform(0, 360), 1.7)
for x, z in ((-27.0, -9.5), (-27.0, 9.5), (27.0, 9.5), (27.0, -5.0)):
    add("maceta", x + (0.4 if x < 0 else -0.4), z, random.uniform(0, 360), 1.0)
add("reciclaje", -11, 17.6 - 3.5, 0, 1.2); add("bote_basura", 14.5, 17.8, 0, 0.9); add("bote_basura", -20.0, -17.9, 180, 0.9)
for z in (-6.0, 6.0):
    add("pantalla_pared", -27.0, z, 0, 1.3, "alto", 0, 2.0)
    add("pantalla_pared", 27.0, z, 180, 1.3, "alto", 0, 2.0)
out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "escenarios", "cafeteria.txt")
open(out, "w").write(HEAD + "\n".join(L) + "\n")
print(len(L), "objetos")
