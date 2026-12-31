#!/bin/bash
# PEGA ESTE TEXTO en Oracle Cloud al crear la máquina:
# "Mostrar opciones avanzadas" -> "Gestión" -> "Script de inicialización" -> "Pegar script de cloud-init"
# La máquina instala y arranca el servidor sola en unos 5 minutos.
curl -fsSL https://raw.githubusercontent.com/Miller1313/caos-corporativo-ps4/main/server/instalar.sh -o /root/instalar.sh
bash /root/instalar.sh > /var/log/caos-instalar.log 2>&1
