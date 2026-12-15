# Hito 8 · v0.1-alpha

Criterio de cierre ([ROADMAP](ROADMAP.md)): el usuario instala desde cero con su copia y juega Welcome01 entero.

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer

| # | Pieza | Estado |
|---|---|---|
| 8.1 | Menú MODS (START) con fuentes, subtítulos, tamaño de subtítulos, vista y salir; se guarda en `save/mods.ini` | ✅ pruebas 86 y 87: abre con START, cambia de fuente, de tamaño y de vista, guarda y sale del juego, a 60 fps |
| 8.2 | Guardado al salir del mapa (`save/partida.txt`) y pantalla de fin de la v0.1 | ✅ guardado (prueba 85: 48 banderas, 121 contadores); ⚠️ la pantalla de fin no se ha capturado en la Vita |
| 8.3 | Icono y LiveArea propios (`livearea.py`) | ✅ icono y LiveArea propia con `TRSV00001` (prueba 87). Al reinstalar, el menú de la consola sigue enseñando la LiveArea anterior (prueba 88) hasta que se reinicia: en el disco ya está la nueva (prueba 90). ⚠️ El dibujo corregido (el botón «Iniciar» tapaba el texto) solo está visto en el PC |
| 8.4 | Convertidor de doble clic (`CONVERTIR.bat` → `poc/convertir.sh`) | 🖥️ en marcha |
| 8.5 | Title ID propio | ✅ `TRSV00001`, decidido con el usuario; instala y arranca (prueba 87) |
| 8.6 | Instalación desde cero en la Vita y partida a mano | ⬜ |

## 8.1 Menú MODS (`mods.cpp`)

- **START** lo abre y lo cierra (antes START salía del juego; ahora se sale con «Salir del juego»). Mientras está abierto, el juego se para: no llega el mando y el tiempo no avanza.
- **Fuente**, como pide la guía común ([14_FUENTES_EN_MODS](../_VitaComun/conocimiento/14_FUENTES_EN_MODS.md)):
  - La original del juego y las 15 libres (SIL OFL 1.1) que van dentro del VPK (`app0:fuentes/`, con sus licencias en `fuentes/licencias/`).
  - Después, las `.ttf` que el jugador ponga en `ux0:data/transistor_poc/fuentes/` (por orden de nombre, hasta 2 MB).
  - Como en FTLVita: la original da todas las medidas (alto de línea y avance de cada letra), así que ningún texto cambia de sitio. Solo cambia el dibujo de cada letra. La `.ttf` se escala para que su H mida como la de la original, o menos si su n es más ancha. Las letras que no trae salen de la original.
  - Cambiar de fuente tarda unos 7 ms en el PC, así que se ve al momento, con una frase de muestra con acentos, ñ, ¿ y ¡.
  - Sin las cuatro del sistema (scePvf) que pide la guía: FTLVita tampoco las tiene. ⬜ Añadirlas si el usuario las quiere.
- **Subtítulos** sí/no y **tamaño** 100, 125 o 150 %.
- **Vista**: cercana (la del port hasta ahora, 1440 de ancho) u original (1920). Antes iba en SELECT.
- `save/mods.ini`: `font=N`, `subs`, `subsize`, `view`. Si el número de fuente ya no existe, se usa la original.
- Apagado (fuente original, subtítulos al 100 %, vista cercana), el juego es el mismo que antes.
- 🖥️ En el PC: el menú se ve y se lee; Welcome01 entero con la fuente Workbench, con 0 errores de guion. La fuente sale en los subtítulos, la terminal, el resumen de pelea y la pantalla de fin.
- En el PC, `MODS_ABRE=1` deja el menú abierto al empezar (para capturas). Las pruebas sin mano acaban ya sin pulsar START (`DURACION`).

## 8.2 Guardado al salir del mapa (`partida.cpp`)

- Cuando los guiones piden el mapa siguiente (`LoadMap Cycle01`), se escribe `save/partida.txt`: el mapa al que se va, las banderas encendidas, los contadores, la mano, las funciones guardadas y las conocidas. Se escribe primero a `partida.tmp` y luego se cambia el nombre, para que un corte no deje media partida.
- 🖥️ En el PC: 47 banderas y 121 contadores al acabar Welcome01.
- Luego sale una pantalla de fin: «Fin de Welcome01 · Partida guardada».
- La partida todavía no se puede continuar: el resto del juego no está en el port.

## 8.3 Icono y LiveArea (`livearea.py`)

- Arte propio, sin nada del juego: el símbolo electrónico de un transistor sobre una rejilla oscura, en los colores del menú.
- `icon0.png` (128×128), `bg.png` (840×500), `startup.png` (280×158) y `template.xml`, en PNG de paleta. Van en `poc/recursos/sce_sys/`.
- **Arte del usuario (15-12-2026), el que lleva ahora el VPK:** `livearea_arte.py` adapta sus imágenes a `recursos/sce_sys_arte/`: Red de fondo, la chibi en la burbuja, la espada en «Iniciar» y la ciudad en `pic0.png` (arranque). El dibujo propio queda de reserva. Prueba 89: instala, arranca y la burbuja se ve; la LiveArea nueva salió al reiniciar la consola (prueba 90). Los botones de arriba tapaban la R final del título: se achicó al 78 % y ya se lee entero (prueba 91).
- El VPK (unos 2 MB) lleva el ejecutable, el icono, la LiveArea y las fuentes libres con sus licencias. Ningún archivo del juego.

## 8.4 Convertidor de doble clic

- `CONVERTIR.bat` (raíz) busca el bash de MSYS2 o de Git y lanza `poc/convertir.sh`.
- Pasos:
  1. Herramientas: Python con Pillow y gcc; compila `fsb2ogg` y `bik2vta`.
  2. La copia del juego: la busca en Steam o la recibe como argumento. Comprueba dos huellas SHA-256 de la versión probada; si no coinciden, avisa y sigue.
  3. Datos del mapa.
  4. Sonido.
  5. Vídeos.
  6. La carpeta `work/para_la_vita/transistor_poc/`, con los mismos nombres que pide el port (`datos_pc.sh` con `ORIGEN`, `DESTINO` y `COPIA=1`), y un `LEEME.txt`.
- No descarga ni instala nada. Se puede repetir: lo ya hecho se salta. Registro en `work/convertir.log`. `work/` está en `.gitignore`.
- En una instalación desde cero todos los sonidos van sueltos, así que `Paquete11.pak` sale vacío.
- `ia.py` acepta ya la salida como argumento.

## 8.5 Title ID

La v0.1-alpha lleva `TRSV00001` (decidido por el usuario el 15-12-2026), versión 00.10. `TRSPOC001` queda para las pruebas. CMake hace los dos VPK con el mismo ejecutable: `TransistorVita-v0.1-prealpha.vpk` y `trjuego.vpk`. Los dos usan `ux0:data/transistor_poc/`, así que comparten datos, ajustes y partida.
