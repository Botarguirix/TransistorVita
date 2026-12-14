# Cierra el juego en la .48 y baja el registro con otro nombre (fs download puede dar una copia vieja si se reutiliza el nombre)
# Uso: MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash /mnt/d/Proyectos/TransistorVita/poc/baja_log.sh <sufijo>
A=~/wsl-agent-momodora48.sh
O=/mnt/d/Proyectos/TransistorVita/poc/build/vita
$A app close TRSPOC001 </dev/null >/dev/null 2>&1
sleep 2
$A fs list ux0:data/transistor_poc </dev/null 2>&1 | grep -o '"name":"resultado_escena.txt"[^}]*'
$A fs download ux0:data/transistor_poc/resultado_escena.txt $O/rj$1.txt </dev/null 2>&1 | tail -c 200
tac $O/rj$1.txt | sed '/--- prueba nueva/q' | tac > $O/rju$1.txt
