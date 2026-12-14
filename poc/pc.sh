# Version de PC: compila, prepara los datos si faltan y ejecuta el piloto sin ventana, a paso fijo (todo Welcome01 en unos 11 s).
# Uso (Git Bash): bash poc/pc.sh [segundos de juego] [cada cuantos s una captura]
#   VENTANA=1 bash poc/pc.sh  -> con ventana y a velocidad real (para jugar: flechas, Z = X, X = CIRCULO, A = CUADRADO, S = TRIANGULO, Q/W = L/R)
# Registro: poc/build_pc/datos/resultado_escena.txt (se borra en cada ejecucion). Capturas: poc/build_pc/capturas/pNNN.bmp
P=$(cd "$(dirname "$0")" && pwd)
export PATH="/c/msys64/ucrt64/bin:$PATH"
mkdir -p $P/build_pc/capturas
cd $P/build_pc || exit 1
[ -f build.ninja ] || cmake -G Ninja ../pc >/dev/null || exit 1
ninja | grep -E "error|FAILED" && exit 1
[ -f datos/port2/Welcome01.bin ] || bash $P/datos_pc.sh
rm -f $P/build_pc/datos/resultado_escena.txt
if [ -n "$VENTANA" ]; then ./trjuego_pc.exe; exit; fi
SINVENTANA=1 SINSONIDO=1 RAPIDO=1 PILOTO=${PILOTO:-1} DURACION=${1:-420} CAPTURAS=${2:-0} ./trjuego_pc.exe
grep "piloto: \|^  ! " datos/resultado_escena.txt | grep -v "fase [0-9]*,\|40280: indice\|terminal: X" | cut -c1-200
