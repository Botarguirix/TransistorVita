# Prueba del port en la Vita reservada (.48): sube, instala, lanza, pulsa TRIANGULO (recorrido de prueba) y captura.
# Uso desde Windows: MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash /mnt/d/Proyectos/TransistorVita/poc/juego.sh N [datos]
A=~/wsl-agent-momodora48.sh
P=/mnt/d/Proyectos/TransistorVita/poc
O=$P/build/vita
D=ux0:data/transistor_poc
N=$1
mkdir -p $O

up() {
  out=$($A fs upload --yes $1 $2 </dev/null 2>&1)
  if echo "$out" | grep -q '"complete":true'; then echo "ok $2"; else echo "fallo $2"; echo "$out" | tail -c 400; exit 1; fi
}

if [ "$2" = datos ]; then
  $A fs mkdir --yes $D/port2 </dev/null >/dev/null 2>&1
  up $P/datos/escena/Welcome01.bin $D/port2/Welcome01.bin
  up $P/datos/port1/Welcome01.lub $D/port1/Welcome01.lub
fi
if [ "$2" = datos ] || [ "$2" = anims ]; then
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1
  up $P/datos/port1/AnimsRed.txt $D/port3/AnimsRed2.txt
  [ "$3" = videos ] && for v in MuseSwordPullIntro MuseSwordPull MuseSwordPullIdle MuseSwordTaking MuseGetUp MuseStartScreen; do up $P/datos/video/${v}_67.vta $D/port3/$v.vta; done
fi
if [ "$2" = mejora ]; then           # mejora del Transistor (mejora.cpp): iconos de las funciones y Cartas.txt (hud.py)
  $A fs mkdir --yes $D/port3/hud </dev/null >/dev/null 2>&1
  up $P/datos/hud/Hud.bin $D/port3/hud/Hud3.bin
  up $P/datos/hud/Cartas.txt $D/port3/hud/Cartas.txt
fi
if [ "$2" = iconos ]; then           # iconos de las ranuras 3 y 4 (hud.py: power_clusterbomb01, power_blink_01)
  $A fs mkdir --yes $D/port3/hud </dev/null >/dev/null 2>&1
  up $P/datos/hud/Hud.bin $D/port3/hud/Hud2.bin
fi
if [ "$2" = poderes ]; then          # Spark() y Blink (poderes.cpp): video MuseBlink (bik2vta al 67 %) y tiempos (anims.py: MuseQuickCast..., MuseBlinkFireFast, MuseBlinkReturnToIdle)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1
  up $P/datos/video/MuseBlink_67.vta $D/port3/MuseBlink.vta
  up $P/datos/port1/AnimsPoderes.txt $D/port3/AnimsPoderes.txt
fi
if [ "$2" = fx ] || [ "$2" = demolisher ] || [ "$2" = poderes ] || [ "$2" = bounce ]; then               # efectos y animaciones de objetos (fx.py; g: con los de Breach; h: con la onda del Demolisher)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1; $A fs mkdir --yes $D/port3/fx </dev/null >/dev/null 2>&1
  up $P/datos/port1/Fx_Welcome01l.bin $D/port3/fx/Fx_Welcome01l.bin
fi
if [ "$2" = ataque ]; then            # Crash(): video de ataque de Red (bik2vta al 67 %) y sus tiempos (anims.py MuseCharge MuseFire MuseReturnToIdle), y los efectos
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1; $A fs mkdir --yes $D/port3/fx </dev/null >/dev/null 2>&1
  up $P/datos/video/MuseAttack_67.vta $D/port3/MuseAttack.vta
  up $P/datos/port1/AnimsAtaque.txt $D/port3/AnimsAtaque.txt
  up $P/datos/port1/Fx_Welcome01d.bin $D/port3/fx/Fx_Welcome01d.bin
fi
if [ "$2" = combate ]; then           # hito 4: efectos con unidades, huevos y cubos (fx.py, Fx_Welcome01e) y choques con las paredes que empiezan inactivas (mapas.py)
  $A fs mkdir --yes $D/port3/fx </dev/null >/dev/null 2>&1
  up $P/datos/port1/Fx_Welcome01f.bin $D/port3/fx/Fx_Welcome01f.bin
  up $P/datos/mapas2/Welcome01_choques_ids.bin $D/port3/Welcome01_choques_ids2.bin
  up $P/datos/mapas2/Welcome01.bin $D/port3/Welcome01_choques2.bin
fi
if [ "$2" = choques ]; then           # que poligono de choque es de que cosa (mapas.py)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1
  up $P/datos/mapas2/Welcome01_choques_ids.bin $D/port3/Welcome01_choques_ids2.bin
  up $P/datos/mapas2/Welcome01.bin $D/port3/Welcome01_choques2.bin
fi
if [ "$2" = fuentes ]; then          # fuentes originales (fuentes.py) y textos (textos.py)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1; $A fs mkdir --yes $D/port3/fuentes </dev/null >/dev/null 2>&1
  for s in RalewaySemiBold22.fnt RalewaySemiBold32.fnt Textos.es.txt; do up $P/datos/fuentes/$s $D/port3/fuentes/$s; done
fi
if [ "$2" = bounce ]; then          # Bounce() y Mask() (poderes.cpp): IA4 con los efectos de las armas (Hide: HideStealth)
  up $P/datos/hud/IA.txt $D/port3/hud/IA4.txt
fi
if [ "$2" = hud ] || [ "$2" = ia ]; then                 # hito 6: imagenes de la interfaz (hud.py) y subtitulos (subtitulos.py); hito 7: alcance de uso (usables.py)
  $A fs mkdir --yes $D/port3/hud </dev/null >/dev/null 2>&1
  up $P/datos/hud/Hud.bin $D/port3/hud/Hud2.bin          # Hud2: con los iconos de Spark() y Blink
  up $P/datos/hud/Subtitulos.es.txt $D/port3/fuentes/Subtitulos.es.txt
  up $P/datos/hud/Usables.txt $D/port3/hud/Usables.txt
  up $P/datos/hud/IA.txt $D/port3/hud/IA4.txt          # la consola no deja sobrescribir: si IA.txt cambia, subir con otro numero (y cambiarlo en iadatos.cpp)
fi
if [ "$2" = turn ]; then               # hito 5: guiones con las claves repetidas como lista (guiones.py)
  up $P/datos/port1/Welcome01.lub $D/port1/Welcome01_2.lub
fi
if [ "$2" = sonidos ] || [ "$2" = ia ] || [ "$2" = bounce ] || [ "$2" = demolisher ] || [ "$2" = poderes ] || [ "$2" = combate ] || [ "$2" = turn ] || [ "$2" = sonturn ]; then          # los de la intro (todos: sonidos.py los saca en datos/son)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1; $A fs mkdir --yes $D/port3/son </dev/null >/dev/null 2>&1
  # SONIDOS=SonidosN.txt (la consola no deja sobrescribir); sube los de datos/son_efectos.txt que no esten en datos/son_subidos.txt
  up $P/datos/son/Sonidos.txt $D/port3/son/${SONIDOS:-Sonidos11.txt}
  [ -n "$BLOOM" ] && up $P/datos/port1/Bloom.txt $D/port3/Bloom.txt
  for s in $(grep -vxF -f $P/datos/son_subidos.txt $P/datos/son_efectos.txt); do up $P/datos/son/$s $D/port3/son/$s >/dev/null && echo $s >> $P/datos/son_subidos.txt; done; echo "sonidos subidos"
fi
if [ "$2" = ia4 ]; then              # solo IA4 (datos de armas y unidades: ia.py); en la prueba 81 la .48 no la tenia
  $A fs mkdir --yes $D/port3/hud </dev/null >/dev/null 2>&1
  up $P/datos/hud/IA.txt $D/port3/hud/IA4.txt
fi
if [ "$2" = hito7 ]; then            # hito 7: sonidos (Sonidos11 y Paquete11 con los efectos que no estaban subidos: paquete_son.py), efectos l (fx.py),
  # zonas de pelea (arenas.py) y videos de la terminal y del fin de pelea (videoui.py)
  $A fs mkdir --yes $D/port3 </dev/null >/dev/null 2>&1; for d in son fx hud; do $A fs mkdir --yes $D/port3/$d </dev/null >/dev/null 2>&1; done
  up $P/datos/son/Sonidos.txt $D/port3/son/Sonidos11.txt
  up $P/datos/hud/Arenas.txt $D/port3/hud/Arenas.txt
  up $P/datos/port1/Fx_Welcome01l.bin $D/port3/fx/Fx_Welcome01l.bin
  up $P/datos/term/VidUI.bin $D/port3/hud/VidUI.bin
  up $P/datos/son/Paquete11.pak $D/port3/son/Paquete11.pak
fi
up $P/build/trjuego.vpk ux0:downloads/trjuego$N.vpk
$A app close TRSPOC001 </dev/null >/dev/null 2>&1
sleep 3
inst=$($A app install --yes --timeout 120 ux0:downloads/trjuego$N.vpk </dev/null 2>&1)
if ! echo "$inst" | grep -q '"state":"installed"'; then echo "no instala"; echo "$inst" | tail -c 800; exit 1; fi
$A app launch TRSPOC001 </dev/null >/dev/null 2>&1
# que de verdad arranque (si hay otra app abierta, la consola pide cerrarla y el juego no llega a abrirse)
# la instalacion deja VitaShell abierto y la consola pregunta si cerrarlo: DERECHA + X = OK
ok=0; for i in $(seq 1 12); do sleep 2; $A app running </dev/null 2>&1 | grep -q TRSPOC001 && { ok=1; break; }; if [ $i = 3 ] || [ $i = 7 ]; then $A input submit $P/derecha_cruz.json </dev/null >/dev/null 2>&1; sleep 2; $A app launch TRSPOC001 </dev/null >/dev/null 2>&1; fi; done
if [ $ok = 0 ]; then echo "el juego no arranca (mira j${N}_noarranca.jpg)"; $A screen capture --output $O/j${N}_noarranca.jpg </dev/null >/dev/null 2>&1; exit 1; fi

for i in $(seq 1 30); do
  sleep 4
  $A fs download $D/resultado_escena.txt $O/rj${N}_$i.txt </dev/null >/dev/null 2>&1
  tac $O/rj${N}_$i.txt | sed '/--- prueba nueva/q' | tac > $O/rju.txt
  if grep -q -e 'guiones listos' -e 'SIN guiones' -e 'faltan' -e 'no esta' $O/rju.txt; then break; fi
  r=$($A app running </dev/null 2>&1 | grep -o '"entry_count":[0-9]*')
  if [ "$r" = '"entry_count":0' ]; then echo "se cerro"; break; fi
done
cat $O/rju.txt
grep -q 'guiones listos' $O/rju.txt || exit 1

sleep 2
$A screen capture --output $O/j${N}_0.jpg </dev/null >/dev/null 2>&1
if [ -n "$PILOTO" ]; then      # piloto del juego (TRIANGULO): pasa la intro solo y lleva a Red a la primera pelea
  # PRUEBA=demolisher: CUADRADO en vez de TRIANGULO (el piloto pasa la intro y lanza la pelea final, EnemyN, con EndFightRevealPan del guion)
  BOTON=$P/tri.json; [ "$PRUEBA" = demolisher ] && BOTON=$P/cuadrado.json
  for k in 1 2 3 4 5; do sleep 3; $A input submit $BOTON </dev/null >/dev/null 2>&1; done      # la carga tarda distinto cada vez; el juego ignora las de mas
  for k in $(seq 1 ${CAPS:-20}); do sleep 3; $A screen capture --output $O/j${N}_p$k.jpg </dev/null >/dev/null 2>&1; done
  if [ -n "$MENU" ]; then        # hito 8: al acabar, START abre el menu MODS; DERECHA cambia de fuente (capturas m1..m4)
    $A input submit $P/start.json </dev/null >/dev/null 2>&1; sleep 2; $A screen capture --output $O/j${N}_m1.jpg </dev/null >/dev/null 2>&1
    for k in 2 3 4; do $A input submit $P/derecha.json </dev/null >/dev/null 2>&1; sleep 2; $A screen capture --output $O/j${N}_m$k.jpg </dev/null >/dev/null 2>&1; done
    $A input submit $P/start.json </dev/null >/dev/null 2>&1; sleep 2
  fi
else
sleep 4      # la intro no admite mando hasta ALLOW_FIRST_INPUT (unos 4 s tras cargar)
# intro: X empieza; capturas a lo largo de la escena; X otra vez saca la espada; TRIANGULO, recorrido
$A input submit $P/cruz.json </dev/null >/dev/null 2>&1
for k in 1 2 3 4 5 6 7 8; do sleep 2; $A screen capture --output $O/j${N}_i$k.jpg </dev/null >/dev/null 2>&1; done
$A input submit $P/cruz.json </dev/null >/dev/null 2>&1
for k in 1 2 3 4; do sleep 1; $A screen capture --output $O/j${N}_s$k.jpg </dev/null >/dev/null 2>&1; done
sleep 3
$A input submit $P/tri.json </dev/null >/dev/null 2>&1
for k in 1 2 3 4; do sleep 2; $A screen capture --output $O/j${N}_$k.jpg </dev/null >/dev/null 2>&1; done
fi
sleep 8
$A fs download $D/resultado_escena.txt $O/rj${N}_fin.txt </dev/null >/dev/null 2>&1
tac $O/rj${N}_fin.txt | sed '/--- prueba nueva/q' | tac
