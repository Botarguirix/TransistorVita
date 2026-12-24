# Mide en la .79 el tiempo por fotograma de unos mapas, cada uno desde su partida guardada y sin capturas (frenan el juego). WSL: bash mide79.sh <segundos> <mapa>...
A="timeout 45 bash $HOME/wsl-agent-transistor79.sh"; P=/mnt/d/Proyectos/TransistorVita/poc; O=$P/build/vita; D=ux0:data/transistor_poc; T=TRSPOC001; S=$1; shift
$A session connect </dev/null >/dev/null 2>&1
$A fs download $D/resultado_escena.txt $O/r94_fin.txt </dev/null >/dev/null 2>&1
for m in "$@"; do
  $A app close $T </dev/null >/dev/null 2>&1; sleep 4
  $A fs upload --yes --overwrite --transfer-state /tmp/tr_${m}_$$.json $P/build_pc/m/partida_$m.txt $D/save/partida.txt </dev/null 2>&1 | grep -q '"complete":true' || { echo "$m: no sube la partida"; continue; }
  $A app launch $T </dev/null >/dev/null 2>&1; ok=0
  for i in $(seq 1 12); do sleep 2; $A app running </dev/null 2>&1 | grep -q $T && { ok=1; break; }; if [ $i = 3 ] || [ $i = 7 ]; then $A input submit $P/derecha_cruz.json </dev/null >/dev/null 2>&1; sleep 2; $A app launch $T </dev/null >/dev/null 2>&1; fi; done
  [ $ok = 0 ] && { echo "$m: no arranca"; continue; }
  sleep $S; $A session connect </dev/null >/dev/null 2>&1; rm -f $O/med_$m.txt; $A fs download $D/resultado_escena.txt $O/med_$m.txt </dev/null >/dev/null 2>&1
  echo "== $m: $(grep -a '^mapa: ' $O/med_$m.txt | head -1) $(date +%T)"; grep -a 'f 600' $O/med_$m.txt | grep -oE '[0-9.]+ ms de media, peor [0-9.]+, [0-9]+ lentos' | tr '\n' ';'; echo; grep -a '^reparto' $O/med_$m.txt | tail -2
done
$A app close $T </dev/null >/dev/null 2>&1; $A system snapshot </dev/null 2>&1 | grep -oE '"battery_[a-z]*":\{"value":[a-z0-9]*'
