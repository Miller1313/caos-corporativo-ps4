#!/bin/bash
# Lo ejecuta el sistema cada 10 minutos: si subiste cambios a GitHub, baja el código nuevo,
# compila y reinicia el servidor. Nunca corta partidas: espera a que no haya nadie jugando.
cd /opt/caos || exit 0
git fetch -q origin main || exit 0
if [ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ]; then exit 0; fi
if [ -f /tmp/caos_status ]; then
  read partidas cola conectados < /tmp/caos_status
  if [ "${partidas:-0}" != "0" ] || [ "${cola:-0}" != "0" ]; then
    echo "Hay versión nueva, pero hay gente jugando ($partidas partidas). Se intenta en 10 minutos."
    exit 0
  fi
fi
git reset -q --hard origin/main
bash server/compilar.sh && systemctl restart caos
echo "Servidor actualizado a $(git rev-parse --short HEAD)"
