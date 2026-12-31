#!/bin/bash
# Compila el servidor online (sirve en ARM de Oracle y en PC normal).
set -e
cd "$(dirname "$0")"
S=../src
g++ -O2 -std=c++17 -I$S caos_server.cpp $S/game.cpp $S/game_modes.cpp $S/game_sports.cpp $S/game_traps.cpp \
    $S/playa.cpp $S/circuito.cpp -o caos_server.nuevo
mv -f caos_server.nuevo caos_server
echo "Servidor compilado: $(pwd)/caos_server"
