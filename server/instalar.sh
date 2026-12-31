#!/bin/bash
# Instala el servidor online de Caos Corporativo en Ubuntu (Oracle Cloud o cualquier VPS).
# Se puede pegar como "script de inicialización" al crear la máquina, o ejecutar con: sudo bash instalar.sh
set -e
export DEBIAN_FRONTEND=noninteractive
PUERTO=7777
apt-get update -y
apt-get install -y git g++ iptables-persistent netfilter-persistent
if [ ! -d /opt/caos/.git ]; then
  git clone --depth 50 https://github.com/Miller1313/caos-corporativo-ps4 /opt/caos
fi
bash /opt/caos/server/compilar.sh
id caos >/dev/null 2>&1 || useradd -r -s /usr/sbin/nologin caos

# Oracle trae un firewall interno que bloquea todo menos SSH: se abre el puerto del juego
iptables -C INPUT -p udp --dport $PUERTO -j ACCEPT 2>/dev/null || iptables -I INPUT 1 -p udp --dport $PUERTO -j ACCEPT
netfilter-persistent save || true

cat > /etc/systemd/system/caos.service <<UNIT
[Unit]
Description=Servidor online de Caos Corporativo
After=network-online.target
Wants=network-online.target

[Service]
User=caos
ExecStart=/opt/caos/server/caos_server $PUERTO
Restart=always
RestartSec=2

[Install]
WantedBy=multi-user.target
UNIT

cat > /etc/systemd/system/caos-update.service <<UNIT
[Unit]
Description=Actualiza el servidor de Caos Corporativo desde GitHub

[Service]
Type=oneshot
ExecStart=/bin/bash /opt/caos/server/actualizar.sh
UNIT

cat > /etc/systemd/system/caos-update.timer <<UNIT
[Unit]
Description=Busca actualizaciones del servidor cada 10 minutos

[Timer]
OnBootSec=5min
OnUnitActiveSec=10min

[Install]
WantedBy=timers.target
UNIT

systemctl daemon-reload
systemctl enable --now caos.service caos-update.timer
echo "LISTO: servidor de Caos Corporativo funcionando en el puerto UDP $PUERTO"
