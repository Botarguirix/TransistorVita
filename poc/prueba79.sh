# Prueba sin manos en la Vita .79. WSL: bash prueba79.sh <N> <minutos> [instala]. Antes: datos, partida, recorridos/ y prueba.txt ya copiados (ftp_todo.py).
A="timeout 90 bash $HOME/wsl-agent-transistor79.sh"; P=/mnt/d/Proyectos/TransistorVita/poc; O=$P/build/vita; D=ux0:data/transistor_poc; N=$1; T=TRSPOC001
if [ "$3" = instala ]; then
  $A app close VITASHELL </dev/null >/dev/null 2>&1; sleep 2
  $A fs mkdir --yes ux0:downloads </dev/null >/dev/null 2>&1
  $A fs upload --yes $P/build/trjuego.vpk ux0:downloads/trjuego$N.vpk </dev/null 2>&1 | grep -q '"complete":true' && echo "vpk subido" || { echo "fallo al subir el vpk"; exit 1; }
  i=$(timeout 200 bash $HOME/wsl-agent-transistor79.sh app install --yes --timeout 150 ux0:downloads/trjuego$N.vpk </dev/null 2>&1); echo "$i" | grep -q '"state":"installed"' && echo instalado || { echo "no instala"; echo "$i" | tail -c 700; exit 1; }
fi
$A app launch $T </dev/null 2>&1 | tail -c 300; echo; ok=0
for i in $(seq 1 12); do sleep 2; $A app running </dev/null 2>&1 | grep -q $T && { ok=1; break; }; if [ $i = 3 ] || [ $i = 7 ]; then $A input submit $P/derecha_cruz.json </dev/null >/dev/null 2>&1; sleep 2; $A app launch $T </dev/null >/dev/null 2>&1; fi; done
$A screen capture --output $O/p${N}_000.jpg </dev/null >/dev/null 2>&1; [ $ok = 0 ] && { echo "no arranca: p${N}_000.jpg"; exit 1; }
echo "arrancado $(date +%T)"; t0=$(date +%s); k=0; a=0; q=0
while [ $(($(date +%s) - t0)) -lt $(($2 * 60)) ]; do sleep 15; k=$((k + 1)); n=$(printf %03d $k)
  $A screen capture --output $O/p${N}_$n.jpg </dev/null >/dev/null 2>&1
  if [ $((k % 3)) = 0 ]; then r=$($A app running </dev/null 2>&1); $A fs download $D/resultado_escena.txt $O/r${N}_t.txt </dev/null >/dev/null 2>&1
    s=$(stat -c %s $O/r${N}_t.txt 2>/dev/null || echo 0); [ $s -lt $a ] && cp $O/r${N}.txt $O/r${N}_$n.txt; [ $s -gt 0 ] && cp $O/r${N}_t.txt $O/r${N}.txt; a=$s
    if echo "$r" | grep -q '"entry_count":0'; then q=$((q + 1)); [ $q -ge 2 ] && { echo "el juego ya no esta abierto ($(date +%T))"; break; }; else q=0; fi; fi
done; echo "fin $(date +%T)"
