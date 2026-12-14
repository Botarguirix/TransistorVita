# Captura la pantalla de la .48. Uso: MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash /mnt/d/Proyectos/TransistorVita/poc/captura.sh <nombre>
A=~/wsl-agent-momodora48.sh
$A screen capture --output /mnt/d/Proyectos/TransistorVita/poc/build/vita/$1.jpg </dev/null 2>&1 | tail -c 150
$A app running </dev/null 2>&1 | tail -c 400
