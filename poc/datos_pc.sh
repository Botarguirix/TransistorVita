# Prepara build_pc/datos con la misma estructura que ux0:data/transistor_poc en la consola (lo que sube juego.sh),
# a partir de poc/datos (salida de los convertidores). Usa enlaces duros: no copia nada. Se puede repetir.
# Uso (Git Bash o MSYS2): bash poc/datos_pc.sh
P=$(cd "$(dirname "$0")" && pwd)
S=$P/datos
D=$P/build_pc/datos
mkdir -p $D/port1 $D/port2 $D/port3/fx $D/port3/fuentes $D/port3/hud $D/port3/son
l() { [ -f "$1" ] || { echo "falta $1"; return; }; rm -f "$2"; ln "$1" "$2" 2>/dev/null || cp "$1" "$2"; }
l $S/escena/Welcome01.bin $D/port2/Welcome01.bin
l $S/port1/Welcome01.lub $D/port1/Welcome01_2.lub
l $S/port1/AnimsRed.txt $D/port3/AnimsRed2.txt
l $S/port1/AnimsAtaque.txt $D/port3/AnimsAtaque.txt
l $S/port1/AnimsPoderes.txt $D/port3/AnimsPoderes.txt
l $S/video/MuseBlink_67.vta $D/port3/MuseBlink.vta
l $S/port1/Bloom.txt $D/port3/Bloom.txt
l $S/port1/Fx_Welcome01j.bin $D/port3/fx/Fx_Welcome01j.bin
l $S/mapas2/Welcome01_choques_ids.bin $D/port3/Welcome01_choques_ids2.bin
l $S/mapas2/Welcome01.bin $D/port3/Welcome01_choques2.bin
for s in RalewaySemiBold22.fnt RalewaySemiBold32.fnt Textos.es.txt; do l $S/fuentes/$s $D/port3/fuentes/$s; done
l $S/hud/Hud.bin $D/port3/hud/Hud3.bin
l $S/hud/Cartas.txt $D/port3/hud/Cartas.txt
l $S/hud/Subtitulos.es.txt $D/port3/fuentes/Subtitulos.es.txt
l $S/hud/Usables.txt $D/port3/hud/Usables.txt
l $S/hud/IA.txt $D/port3/hud/IA4.txt
l $S/son/Sonidos.txt $D/port3/son/Sonidos10.txt
for f in $S/son/*.ogg; do l $f $D/port3/son/$(basename $f); done
# videos de Red al 67 %: los de andar en port1, el resto (guion y ataque) en port3
for f in $S/video/*_67.vta; do n=$(basename $f _67.vta); case $n in MuseIdle|MuseRun|MuseStop|MuseFidget) l $f $D/port1/$n.vta;; *) l $f $D/port3/$n.vta;; esac; done
echo "datos del PC en $D"
