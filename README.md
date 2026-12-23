# Caos Corporativo — PS4 (GoldHEN)

Deportes 3 vs 3 en sillas de oficina, hecho desde cero para PS4 con homebrew habilitado (GoldHEN).

## Instalar

1. Descarga el `.pkg` más reciente en **Releases**.
2. Cópialo a un pendrive en formato exFAT (en la raíz o en una carpeta `PS4`).
3. En la PS4: menú de GoldHEN → **Package Installer** → elige el `.pkg`.
4. Abre **Caos Corporativo** desde la pantalla de inicio.

No hace falta copiar ningún archivo extra a la consola.

## Controles

| Botón | Acción |
| --- | --- |
| Joystick izquierdo | Mover tu silla |
| Joystick derecho | Cámara |
| □ (mantener y soltar) | Tirar / lanzar / rematar; con la barra llena sale el tiro especial |
| ✕ | Pasar / colocar |
| △ | Globo / pase alto |
| R2 | Impulso |
| L2 | Turbo |
| R1 | Imán |
| L1 | Caos |
| ○ | Cambiar al compañero más cerca del balón |
| OPTIONS | Pausa y ajustes |

En los menús: cruceta o joystick para moverse, ✕ aceptar, ○ volver, L1/R1 cambiar de pestaña.

## Cómo está hecho

- C++ con el toolchain libre **OpenOrbis** (sin SDK de Sony).
- Gráficos con **PS4GL_GNM** (licencia MIT, en `third_party/ps4gl`): un driver tipo OpenGL ES sobre la GPU de la PS4,
  con su propio compilador de shaders que corre en la PC. Por eso el juego no necesita los archivos de shaders de Sony.
- Shaders propios en `shaders/`: luz con brillo especular, sombras suaves, niebla y tone mapping.
- GitHub Actions compila el `.pkg` en cada cambio y lo publica en Releases.

Si algo falla en la consola, el registro queda en `/data/ps4gl/log.txt` (se puede ver con el FTP de GoldHEN).

## Modelos

Los modelos van en `modelos/` y GitHub los convierte solos al compilar:

| Carpeta | Qué va | Formato |
| --- | --- | --- |
| `modelos/personajes/` | Personajes con esqueleto (Mixamo, Biped de 3ds Max o Rigify de Blender) | `.fbx` o `.glb` |
| `modelos/animaciones/` | Animaciones (sentado, aplaudir, etc.) | `.fbx` o `.glb` |

- Las animaciones se adaptan solas a cada personaje, aunque tengan esqueletos distintos.
- Los personajes se escalan solos a 1,75 m.
- Nombres que usa el juego: `sitting_idle`, `sitting_clap`, `sitting_laughing`, `sitting_thumbs_up`, `sitting_disapproval`.
- Para cambiar quién se sienta en cada silla: `CHAR_FILES` y `TEAM_CHARS` en `src/main.cpp`.

Para revisar en tu PC: `python tools/modelconv.py` (necesita assimp, numpy y Pillow).

## Lo que trae

Menús completos, partido rápido, torneo de 3 partidos, modo historia (12 departamentos), retos diarios y semanales,
recompensa diaria, tienda (personajes, sillas, efectos de gol, estelas), perfil con liga y logros, ajustes,
pausa con OPTIONS, reglas Clásico / A puntos / Caos, desempate 2 vs 2 y muerte súbita, eventos de oficina.
Deportes (10): Fútbol, Hockey, Baloncesto, Voleibol, Balonmano, Quemado, Carrera, Bandera, Bolos y Silla Royale. Escenarios (6): Oficina Central, Azotea al Atardecer, Sala de Servidores, Cafetería, Estacionamiento y Plaza de Mérida. La tienda muestra una vista previa 3D de personajes, sillas, efectos de gol y estelas. Carrito desbocado en voleibol y en Caos. El progreso se guarda en `/data/caos/perfil.txt`.

## Créditos

- PS4GL_GNM — MIT, ver `third_party/ps4gl/LICENSE`.
- OpenOrbis PS4 Toolchain — GPL-3.0 (herramienta de compilación).
- Fuentes Montserrat Bold y Anton — SIL Open Font License 1.1.
- Símbolos de DejaVu Sans Bold — licencia libre de Bitstream Vera / DejaVu.
