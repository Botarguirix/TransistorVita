# Prueba de la animacion de espera en la .48: sube MuseFidget, instala, deja a Red quieta 30 s y captura.
A=~/wsl-agent-momodora48.sh; P=/mnt/d/Proyectos/TransistorVita/poc; O=$P/build/vita; D=ux0:data/transistor_poc; N=$1
up(){ out=$($A fs upload --yes $1 $2 </dev/null 2>&1); echo "$out" | grep -q '"complete":true' && echo "ok $2" || { echo "fallo $2"; echo "$out"|tail -c 400; exit 1; }; }
[ "$2" = datos ] && up $P/datos/video/MuseFidget_67.vta $D/port1/MuseFidget.vta
up $P/build/trjuego.vpk ux0:downloads/trjuego$N.vpk
$A app close TRSPOC001 </dev/null >/dev/null 2>&1; sleep 3
inst=$($A app install --yes --timeout 120 ux0:downloads/trjuego$N.vpk </dev/null 2>&1); echo "$inst" | grep -q '"state":"installed"' || { echo "no instala"; echo "$inst" | tail -c 800; exit 1; }
$A app launch TRSPOC001 </dev/null >/dev/null 2>&1
sleep 14
for k in $(seq 1 20); do $A screen capture --output $O/e${N}_$k.jpg </dev/null 2>&1 | grep -o 'capture_start":[0-9]*' | sed "s/^/$k /"; done
$A fs download $D/resultado_escena.txt $O/rj.txt </dev/null >/dev/null 2>&1; tac $O/rj.txt | sed '/--- prueba nueva/q' | tac | grep -v enlaza
