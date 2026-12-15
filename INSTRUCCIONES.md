# Instrucciones

Cómo convertir los datos de tu copia, compilar el port y probarlo en la Vita y en el PC.

Todo se hace en Windows. Las órdenes son de **Git Bash** o de **MSYS2 UCRT64** y se ejecutan desde `poc/`, salvo que se diga otra cosa. En los ejemplos, la copia de Steam está en:

```
C="/c/Program Files (x86)/Steam/steamapps/common/Transistor/Content"
```

## 0. Forma rápida: doble clic

1. Instala Python 3 con Pillow y MSYS2 (UCRT64) con gcc, libvorbis y ogg (ver «Requisitos»).
2. Haz doble clic en `CONVERTIR.bat` (raíz del repositorio). Busca tu copia en Steam; si está en otra carpeta: `CONVERTIR.bat "D:\...\Transistor\Content"`.
3. Al acabar, copia `work/para_la_vita/transistor_poc` a `ux0:data/` de la consola e instala el VPK. Instrucciones en `work/para_la_vita/LEEME.txt`.

No descarga ni instala nada, y se puede repetir: lo ya convertido se salta. Si algo falla, el registro está en `work/convertir.log`.

## 1. Requisitos

- **Transistor** instalado (copia legal; probado con la de Steam).
- **Python 3** con Pillow (`pip install pillow`).
- **MSYS2** (entorno UCRT64), con:
  ```
  pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
            mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-libvorbis
  ```
- **VitaSDK** con vitaGL y vitashark (en `C:/vitasdk`), para la versión de la Vita.
- Una **PS Vita** con HENkaku/Ensō y VitaShell.

## 2. Herramientas del PC

```
mkdir -p build
gcc -O2 fsb2ogg.c -o build/fsb2ogg.exe -static -lvorbisfile -lvorbisenc -lvorbis -logg
gcc -O2 bik2vta.c -o build/bik2vta.exe
```

- `fsb2ogg` saca el audio de los bancos FMOD sin recodificarlo.
- `bik2vta` convierte los vídeos Bink de Red a imágenes DXT5 usando el `binkw.dll` del propio juego (32 bits: si el `.dll` es de 32 bits, compila con el gcc de 32 bits de MSYS2).

## 3. Convertir los datos de tu copia

Cada convertidor dice en su cabecera cómo se usa. Todos escriben en `poc/datos/`, que **no se comparte**. Para Welcome01:

| Qué | Orden | Salida |
|---|---|---|
| Escena (disposición, luces, texturas) | `python escena.py "$C" Welcome01 datos/escena/Welcome01.bin 0.75` | `datos/escena/Welcome01.bin` |
| Choques del mapa | `python mapas.py "$C" datos/mapas2` | `datos/mapas2/Welcome01*.bin` |
| Guiones | `python guiones.py "$C/Scripts" Welcome01 datos/port1/Welcome01.lub` | `datos/port1/Welcome01.lub` |
| Efectos y objetos | `python fx.py "$C" Welcome01 datos/port1/Fx_Welcome01l.bin` | `datos/port1/Fx_Welcome01l.bin` |
| Sonidos | `python sonidos.py "$C" "$(cygpath -w $PWD/build/fsb2ogg.exe)" datos/son Welcome01` | `datos/son/` |
| Fuentes | `python fuentes.py "$C" datos/fuentes RalewaySemiBold22 RalewaySemiBold32` | `datos/fuentes/*.fnt` |
| Textos | `python textos.py "$C" es datos/fuentes/Textos.es.txt` | |
| Subtítulos | `python subtitulos.py "$C" es datos/hud/Subtitulos.es.txt` | |
| Interfaz e iconos | `python hud.py "$C" datos/hud/Hud.bin` | `datos/hud/Hud.bin`, `Cartas.txt` |
| Alcance de uso | `python usables.py "$C" datos/hud/Usables.txt` | |
| Paquete de sonidos (los que aún no están sueltos en la consola) | `python paquete_son.py datos/son datos/son/Paquete11.pak datos/son_subidos.txt` | `datos/son/Paquete11.pak` |
| Zonas de pelea (paredes de la arena) | `python arenas.py "$C" Welcome01 datos/hud/Arenas.txt` | |
| Vídeos de la terminal y del fin de pelea | `build/bik2vta.exe <binkw.dll> <vídeo>.bik datos/term/<vídeo>.vta 50` para TerminalScreenStartUp, Content, ContentNewsA, ContentNewsB, Results, ShutDown, CombatOverIn y CombatOverOut; luego `python videoui.py datos/term datos/term/VidUI.bin <esos nombres>` | `datos/term/VidUI.bin` |
| Datos de IA y armas | `python ia.py [salida]` | `datos/hud/IA.txt` |
| Icono y LiveArea (arte propio, no sale del juego) | `python livearea.py` | `recursos/sce_sys/` |
| Arte de la burbuja y la LiveArea (opcional; si existe `recursos/sce_sys_arte/`, el VPK usa este) | `python livearea_arte.py <fondo> <arranque> <icono> <iniciar>` | `recursos/sce_sys_arte/` |
| Bloom | `python bloom.py "$C" datos/port1/Bloom.txt` | |
| Tiempos de animación de Red | `python anims.py "$C" datos/port1/AnimsRed.txt <animaciones…>` (y `AnimsAtaque.txt`, `AnimsPoderes.txt`) | |
| Vídeos de Red (al 67 %) | `build/bik2vta.exe <binkw.dll> <Muse….bik> datos/video/<Muse…>_67.vta 67` | `datos/video/*_67.vta` |

`ia.py` busca la copia en la ruta de Steam por defecto. Las animaciones y vídeos que hacen falta se ven en `datos_pc.sh` y en `juego.cpp` (`anims`).

## 4. Versión de PC

```
bash pc.sh                     # compila, prepara build_pc/datos (datos_pc.sh) y recorre el mapa con el piloto automático
VENTANA=1 bash pc.sh           # con ventana, para jugar
bash pc.sh 900 3               # 900 s de juego, una captura cada 3 s
```

- `datos_pc.sh` crea `build_pc/datos/` con la misma estructura que tendrá la consola (con enlaces duros, sin copiar).
- Registro en `build_pc/datos/resultado_escena.txt`; capturas en `build_pc/capturas/`.
- Teclado: flechas = stick; Z = X, X = CÍRCULO, A = CUADRADO, S = TRIÁNGULO, Q = L, W = R, Intro = START.

## 5. Versión de la Vita

```
mkdir -p build && cd build
export VITASDK=C:/vitasdk PATH="/c/msys64/ucrt64/bin:/c/vitasdk/bin:$PATH"
cmake -G Ninja .. && ninja TransistorVita-v0.1-prealpha.vpk
```

Instalación:

1. Instala `build/TransistorVita-v0.1-prealpha.vpk` con VitaShell.
2. Ejecuta `bash datos_pc.sh` y copia **el contenido** de `build_pc/datos/` a `ux0:data/transistor_poc/` de la consola (por FTP o USB desde VitaShell). Son los mismos archivos y nombres que usa la versión de PC.

Los nombres con número (`IA4.txt`, `Sonidos11.txt`, `Fx_Welcome01l.bin`, `Paquete11.pak`, `Hud3.bin`…) existen porque la herramienta de pruebas no puede sobrescribir archivos en la consola: cuando cambia un dato se sube con otro nombre. El código pide siempre el nombre actual.

`juego.sh` y los demás `.sh` de pruebas automatizan subir, instalar, lanzar y capturar en una Vita conectada con una herramienta de depuración propia del autor; no hacen falta para jugar.

## 6. Controles

| Botón | Acción |
|---|---|
| Stick izquierdo | Andar |
| X | Usar / función de la ranura 1 (Crash()) |
| CUADRADO, TRIÁNGULO, CÍRCULO | Funciones de las ranuras 2–4 (Breach, Spark(), Blink; se cambian en los puntos de acceso) |
| R | Turn(): planear; otra vez, ejecutar |
| L | Deshacer al planear |
| START | Menú MODS: fuente, subtítulos, tamaño de los subtítulos, vista y salir del juego |

Al empezar, antes de tener Spark(), pulsar TRIÁNGULO o CUADRADO arranca el **piloto automático** de pruebas, que recorre el mapa solo.
