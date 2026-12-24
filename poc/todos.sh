# Convierte los datos propios de cada mapa (escena, choques, guiones, efectos y zonas de pelea) a work/mapas/<mapa>/. Se puede repetir: lo hecho se salta.
# REHACER="escena.bin fx.bin" vuelve a hacer esos archivos aunque esten.
# Uso (Git Bash): bash poc/todos.sh [mapa...]     Registro: work/mapas/<mapa>/conv.log
P=$(cd "$(dirname "$0")" && pwd); W=$(dirname "$P")/work/mapas; mkdir -p "$W"
export PY="${PY:-python}"
export C="${CONTENT:-C:/Program Files (x86)/Steam/steamapps/common/Transistor/Content}" P W
M="$*"; [ -n "$M" ] || M=$(ls "$C/Maps" | grep '\.thing_text$' | grep -v PlayerAnims | sed 's/\.thing_text//')
uno() { m=$1; D=$W/$m; mkdir -p "$D"; cd "$P" || exit 1; for f in $REHACER; do rm -f "$D/$f"; done
  { [ -s "$D/escena.bin" ] || $PY escena.py "$C" $m "$D/escena.bin" 0.75 || echo "FALLO escena"
    [ -s "$D/choques.bin" ] || { $PY mapas.py "$C" "$D" $m && mv "$D/$m.bin" "$D/choques.bin" && mv "$D/${m}_choques_ids.bin" "$D/choques_ids.bin"; } || echo "FALLO choques"
    [ -s "$D/guiones.lub" ] || $PY guiones.py "$C/Scripts" $m "$D/guiones.lub" || echo "FALLO guiones"
    [ -s "$D/fx.bin" ] || $PY fx.py "$C" $m "$D/fx.bin" || echo "FALLO fx"
    [ -s "$D/arenas.txt" ] || $PY arenas.py "$C" $m "$D/arenas.txt" || echo "FALLO arenas"
    [ -s "$D/sonidos.txt" ] || { $PY sonidos.py "$C" "$W/../bin/fsb2ogg.exe" "$W/../son/$m" $m && cp "$W/../son/$m/Sonidos.txt" "$D/sonidos.txt"; } || echo "FALLO sonidos"; } > "$D/conv.log" 2>&1
  echo "$m: $(grep -cE 'FALLO' "$D/conv.log") fallos, $(du -sm "$D" | cut -f1) MB"; }
export REHACER; export -f uno; printf '%s\n' $M | xargs -P ${PROCESOS:-5} -I{} bash -c 'uno {}'
