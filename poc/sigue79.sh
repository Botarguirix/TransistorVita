# Vigila en la .79 una prueba ya arrancada (no instala ni arranca nada). WSL: bash sigue79.sh <N> <minutos>. Captura cada 30 s y registro cada 90 s.
# El agente se queda a veces sin contestar: si una orden falla, `session connect` y sigue. Capturar frena el juego: no hacerlo mas seguido.
A="timeout 45 bash $HOME/wsl-agent-transistor79.sh"; O=/mnt/d/Proyectos/TransistorVita/poc/build/vita; D=ux0:data/transistor_poc; N=$1; T=TRSPOC001
t0=$(date +%s); a=0; q=0; k=0; m=0
while [ $(($(date +%s) - t0)) -lt $(($2 * 60)) ]; do sleep 25; k=$((k + 1)); f=$O/p${N}_$(date +%H%M%S).jpg
  $A screen capture --output $f </dev/null >/dev/null 2>&1
  if [ ! -s $f ]; then m=$((m + 1)); echo "sin respuesta $m ($(date +%T))"; timeout 60 bash $HOME/wsl-agent-transistor79.sh session connect </dev/null >/dev/null 2>&1; [ $m -ge 12 ] && { echo "fin: la consola no contesta"; exit 1; }; continue; fi; m=0
  if [ $((k % 3)) = 1 ]; then $A fs download $D/resultado_escena.txt $O/r${N}_t.txt </dev/null >/dev/null 2>&1; s=$(stat -c %s $O/r${N}_t.txt 2>/dev/null || echo 0)
    [ $s -lt $a ] && cp $O/r${N}.txt $O/r${N}_$k.txt; [ $s -gt 0 ] && cp $O/r${N}_t.txt $O/r${N}.txt; a=$s
    if $A app running </dev/null 2>&1 | grep -q '"entry_count":0'; then q=$((q + 1)); [ $q -ge 2 ] && { echo "fin: el juego ya no esta abierto ($(date +%T))"; exit; }; else q=0; fi; fi
done; echo "fin $(date +%T)"
