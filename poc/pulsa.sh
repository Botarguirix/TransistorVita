# Pulsa un json de entradas en la .48 y captura. Uso: pulsa.sh <json> <nombre captura>
A=~/wsl-agent-momodora48.sh
$A input submit /mnt/d/Proyectos/TransistorVita/poc/$1 </dev/null 2>&1 | tail -c 150; echo
sleep 2
$A screen capture --output /mnt/d/Proyectos/TransistorVita/poc/build/vita/$2.jpg </dev/null >/dev/null 2>&1
$A app running </dev/null 2>&1 | tail -c 300
