# Prueba sin manos en la Vita3K propia (E:/Vita3k). Uso: bash poc/vita3k.sh <mapa|partida> [segundos] [piloto 0|1] [captura cada s]
# Copia el ejecutable y los datos del mapa, arranca, espera a que acabe y deja el registro y las capturas en poc/build/v3k/. Solo cierra la Vita3K que abre ella.
P=$(cd "$(dirname "$0")" && pwd); E=${VITA3K:-/e/Vita3k}; D=$E/ux0/data/transistor_poc; M=$1; S=${2:-40}; O=$P/build/v3k; mkdir -p "$O" "$D/mapas" "$D/capturas" "$D/save"
[ -f "$P/build/juego.bin" ] || { echo "falta poc/build/juego.bin"; exit 1; }
V=$(find "$P" -maxdepth 1 \( -name "*.cpp" -o -name "*.h" \) -newer "$P/build/juego.bin"); [ -z "$V" ] || { echo "juego.bin es mas viejo que:" $V "(compilar antes; mirar build/ninja.log)"; exit 1; }
cp "${BIN:-$P/build/juego.bin}" "$E/ux0/app/TRSV00001/eboot.bin"
for m in ${MAPAS:-$M}; do [ -d "$P/../work/mapas/$m" ] && mkdir -p "$D/mapas/$m" && cp -u "$P/../work/mapas/$m/"*.{bin,lub,txt} "$D/mapas/$m/"; [ -d "$P/../work/son/$m" ] && cp -un "$P/../work/son/$m/"*.ogg "$D/port3/son/" 2>/dev/null; done
cp -u "$P/build_pc/datos/port3/"{Anims*.txt,VideosRed.txt,*.vta} "$D/port3/"      # animaciones de Red que se han ido anadiendo
cp -u "$P/build_pc/datos/port3/fx/FxGolpes.bin" "$D/port3/fx/"; cp -u "$P/build_pc/datos/port3/hud/IA4.txt" "$D/port3/hud/"
cp -u "$P/build_pc/datos/port3/hud/VidFin.bin" "$D/port3/hud/"      # fondo de la pantalla de fin
cp -u "$P/build_pc/datos/port3/hud/"{Hud3.bin,Cartas.txt} "$D/port3/hud/"      # iconos de funciones y limitadores
rm -f "$D/resultado_escena.txt" "$D/mapa.txt" "$D"/capturas/*.raw; [ "$M" = partida ] || { echo "$M" > "$D/mapa.txt"; }
echo "$S ${3:-0} ${4:-10}" > "$D/prueba.txt"
rm -rf "$D/recorridos"; [ -n "$RECORRIDO" ] && cp -r "$P/recorridos" "$D/recorridos"      # RECORRIDO=1: el piloto juega el mapa solo (recorrido.cpp)
rm -rf "$E/cache/shaders/TRSV00001"      # con la cache de un arranque anterior, esta Vita3K se queda parada en el primer fotograma (medido: 0 de 3; sin ella, 3 de 3)
sed -e "s/^backend-renderer:.*/backend-renderer: ${MOTOR:-Vulkan}/" -e "s/^validation-layer:.*/validation-layer: false/" -e "s/^memory-mapping:.*/memory-mapping: disabled/" -e "s/^disable-surface-sync:.*/disable-surface-sync: false/" ${AJUSTE:+-e "$AJUSTE"} "$E/config.yml" > "$O/config.yml"
"$E/Vita3K.exe" -c "$(cygpath -w "$O/config.yml")" --frontend sdl -r TRSV00001 > "$O/consola.txt" 2>&1 & N=$!; t=0
trap 'kill $N 2>/dev/null' EXIT TERM INT
while kill -0 $N 2>/dev/null && [ $t -lt $((S + ${EXTRA:-40})) ]; do sleep 2; t=$((t + 2)); grep -q "prueba: fin\|^faltan datos" "$D/resultado_escena.txt" 2>/dev/null && { sleep 2; break; }; done
kill $N 2>/dev/null; rm -f "$D/prueba.txt" "$D/mapa.txt"; cp "$D/resultado_escena.txt" "$O/" 2>/dev/null
python - "$D/capturas" "$O/hoja.png" <<'PY'
import glob, sys
from PIL import Image
f = sorted(glob.glob(sys.argv[1] + '/*.raw'))[:9]; W = Image.new('RGB', (1440, 816))
for i, p in enumerate(f): W.paste(Image.frombytes('RGBA', (960, 544), open(p, 'rb').read()).convert('RGB').transpose(Image.FLIP_TOP_BOTTOM).resize((480, 272)), (i % 3 * 480, i // 3 * 272))
W.save(sys.argv[2]); print(len(f), 'capturas')
PY
grep "^mapa\|^prueba\|LoadMap\|^  ! \|relanza\|LoadExec" "$O/resultado_escena.txt" | cut -c1-160; grep "ms de media" "$O/resultado_escena.txt" | tail -3 | cut -c1-200
