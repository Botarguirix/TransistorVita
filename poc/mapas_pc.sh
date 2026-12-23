# Arranca cada mapa por separado en la version de PC (sin ventana ni sonido, a paso fijo) y resume que falla. Uso: bash poc/mapas_pc.sh [mapa...]
# Cada uno en su carpeta (build_pc/m/<mapa>), con los datos enlazados: se pueden lanzar varios a la vez. SEG = segundos de juego (30)
P=$(cd "$(dirname "$0")" && pwd); export P SEG=${SEG:-30} PATH="/c/msys64/ucrt64/bin:$PATH"; M="$*"; [ -n "$M" ] || M=$(ls "$P/../work/mapas" | grep -v '\.log$')
uno() { m=$1; D=$P/build_pc/m/$m; mkdir -p "$D/datos" "$D/capturas"; rm -f "$D"/capturas/*.bmp "$D/datos/resultado_escena.txt" "$D/datos/save/partida.txt"
  for k in app0 port1 port2 port3 mapas recorridos; do [ -e "$D/datos/$k" ] || cmd //c mklink //J "$(cygpath -w "$D/datos/$k")" "$(cygpath -w "$P/build_pc/datos/$k")" >/dev/null; done
  [ -d "$P/../work/son/$m" ] && cp -nl "$P/../work/son/$m/"*.ogg "$P/build_pc/datos/port3/son/" 2>/dev/null
  cd "$D"; UNMAPA=${UNMAPA-1} MAPA=$m SINVENTANA=1 SINSONIDO=1 RAPIDO=1 DURACION=$SEG CAPTURAS=${CADA:-10} timeout 50 "$P/build_pc/trjuego_pc.exe" >/dev/null 2>&1; s=$?
  R=datos/resultado_escena.txt; echo "$m: salida $s, $(tail -1 $R 2>/dev/null | cut -c1-40 | tr -d '\r'); errores $(grep -c '^  ! ' $R 2>/dev/null); $(grep '^unidades' $R 2>/dev/null | head -1 | cut -c1-60 | tr -d '\r')"; }
export -f uno; printf '%s\n' $M | xargs -P ${PROCESOS:-4} -I{} bash -c 'uno {}'
