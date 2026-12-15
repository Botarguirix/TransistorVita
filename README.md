# TransistorVita

Port no oficial de **Transistor** (Supergiant Games, 2014) para **PlayStation Vita**, hecho por aficionados.

El port es un motor propio en C++ (vitaGL + Lua 5.1) que, al arrancar, **lee los datos de tu propia copia** del juego. Antes hay que convertirlos en tu PC con los convertidores de este repositorio. También hay una versión de PC (SDL2 + OpenGL) con la misma lógica, para depurar.

## Aviso legal

- **Este repositorio no contiene nada sacado del juego:** ni imágenes, sonido, vídeo, textos, mapas, guiones ni código del original. Necesitas una copia legal de Transistor (por ejemplo, la de Steam).
- Los convertidores (`poc/*.py`, `bik2vta.c`, `fsb2ogg.c`) leen **tu** copia y dejan el resultado en `poc/datos/`, solo en tu equipo. Ese resultado no se debe compartir.
- El código del port es propio. Los comportamientos se escriben a partir de los datos del juego (sus XML) y de cómo se ve al jugar. Cuando se ha consultado un dato suelto del original, se dice en la documentación. Los valores no sacados de los datos están marcados en el código como `APROXIMADO`.
- El arte de la burbuja y la LiveArea (`poc/recursos/sce_sys_arte/`) lo aportó el autor del port como arte libre. Es una ilustración de aficionado inspirada en el juego, no sale de sus archivos.
- Transistor es una marca de Supergiant Games. Este proyecto no tiene relación con ellos.

## Estado

Mapa de prueba: **Welcome01** (el comienzo del juego), de principio a fin.

| Hito | Contenido | Estado |
|---|---|---|
| 1–2 | Viabilidad y pruebas de rendimiento en la Vita (texturas, vídeo con alfa, audio sin FMOD, guiones Lua) | ✅ |
| 3 | Escena real: mapa, luces, bloom, Red con sus animaciones, sonido, guiones y cámara | ✅ |
| 4 | Combate en tiempo real: Crash(), IA, vida, huevos y cubos | ✅ |
| 5 | Turn(): planear, ejecutar y recuperar | ✅ |
| 6 | Interfaz: vida, ranuras, barra de Turn(), subtítulos | ✅ |
| 7 | Resto de Welcome01: enemigos, terminal, Spark(), Blink, mejora del Transistor, Bounce(), Mask() y salida del mapa | 🔶 completo con el piloto; falta jugarlo a mano |
| 8 | v0.1-prealpha: menú MODS, guardado al salir del mapa, convertidor de doble clic, icono y LiveArea | 🔶 en pruebas |

Detalle de cada hito en `HITO1.md`…`HITO8.md`; plan general en [ROADMAP.md](ROADMAP.md); estudio inicial en [VIABILIDAD.md](VIABILIDAD.md).

## Descarga

El VPK está en [Releases](https://github.com/Botarguirix/TransistorVita/releases). No trae datos del juego: hay que convertirlos de tu copia.

## Cómo se usa

Ver **[INSTRUCCIONES.md](INSTRUCCIONES.md)**: requisitos, conversión de los datos, compilación para la Vita y el PC, instalación y controles.

## Estructura

```
poc/
  juego.cpp        bucle del juego (Vita y PC); incluye las demás partes:
  escena.cpp       dibujo del mapa, luces, bloom, vídeo de Red
  guiones.cpp      los guiones Lua del juego conectados al motor
  combate.cpp      Crash(), Breach, golpes, unidades, huevos
  iadatos.cpp      IA de enemigos guiada por datos
  turn.cpp         Turn()
  poderes.cpp      Spark(), Blink, Bounce(), Mask()
  hud.cpp          interfaz y subtítulos
  terminal.cpp     terminales
  mejora.cpp       subida de nivel, CardBuyScreen y HandScreen
  mundo.cpp        voces encadenadas, zonas de pelea, curas, resumen de la pelea
  mods.cpp         menú MODS (START)
  partida.cpp      guardado al salir del mapa
  fx.cpp, sonido.cpp, texto.cpp
  mapa.h           plataforma y obstáculos del mapa
  choque.h         choques de Red
  vitapc.h         capa que imita en el PC (SDL2) las funciones de la Vita
  pc/              CMake de la versión de PC
  recursos/        icono, LiveArea y fuentes libres (SIL OFL 1.1)
  lua51/           Lua 5.1.5 (licencia MIT)
  *.py, *.c        convertidores (se ejecutan en el PC sobre tu copia)
  *.sh             pruebas en la Vita y en el PC
```
