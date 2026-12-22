# Caos Corporativo — PS4 (GoldHEN)

Fútbol 3 vs 3 en sillas de oficina, hecho desde cero para PS4 con homebrew habilitado (GoldHEN).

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
| Joystick derecho | Girar la cámara / subirla o bajarla |
| X (mantener y soltar) | Cargar y patear |
| Triángulo | Globo |
| R1 / R2 | Turbo |
| Círculo / L1 | Cambiar al compañero más cerca del balón |
| Options | Nuevo partido (al terminar) |

## Cómo está hecho

- C++ con el toolchain libre **OpenOrbis** (sin SDK de Sony).
- Gráficos con **PS4GL_GNM** (licencia MIT, en `third_party/ps4gl`): un driver tipo OpenGL ES sobre la GPU de la PS4,
  con su propio compilador de shaders que corre en la PC. Por eso el juego no necesita los archivos de shaders de Sony.
- Shaders propios en `shaders/`: luz con brillo especular, sombras suaves, niebla y tone mapping.
- GitHub Actions compila el `.pkg` en cada cambio y lo publica en Releases.

Si algo falla en la consola, el registro queda en `/data/ps4gl/log.txt` (se puede ver con el FTP de GoldHEN).

## Modelos

La carpeta `modelos/` es para los modelos 3D (personajes, sillas, balón, escenarios) en formato `.glb`.
El cargador de modelos llega en la siguiente versión.

## Créditos

- PS4GL_GNM — MIT, ver `third_party/ps4gl/LICENSE`.
- OpenOrbis PS4 Toolchain — GPL-3.0 (herramienta de compilación).
