# Transistor en PS Vita — informe de viabilidad (8-12-2026)

Análisis solo en PC, leyendo los archivos de la copia de Steam sin modificar nada. Las pruebas 2 a 6, en la consola, y el balance actualizado están al final.

## Veredicto

**Viable en lo medido (pruebas 1 a 6), pero muy largo.** El rendimiento ya no es la duda principal; lo es reescribir el motor. Es bastante más grande que cualquiera de los ports anteriores. No hay una ruta barata: ni loader ni runtime existente que lo cargue (⚠️ búsqueda breve, no exhaustiva).

## Copia analizada
Steam App ID 237930, build 19223368, 3,1 GB.

## Motor
| Pieza | Dato |
|---|---|
| Lenguaje | C# (.NET), solo IL: se puede decompilar |
| `Engine.dll` | 987 tipos, 17 111 métodos, 892 KB de IL |
| Marco | MonoGame (Windows, SDL2 + OpenGL) |
| Guion | Lua 5.2 (NLua); unas 89 000 líneas en `Content/Scripts` |
| Funciones nativas llamadas | FMOD (358 + 48 de FMOD Studio), Bink (18), SDL2 (331, desde MonoGame), Steam (59) |
| Efectos | 40 `.xnb` con GLSL (a favor: no hay que partir de bytecode de Direct3D) |

## Prueba 1: qué usa el motor de .NET (hecha el 8-12-2026)
Leyendo los metadatos de `Engine.dll`, sin decompilador ni descargas. Mide las llamadas declaradas, no cuántas veces ni con qué coste se usan.

| Medida | Resultado | Lectura |
|---|---|---|
| Tipos externos | 427 | Manejable |
| Miembros externos (sin contar genéricos) | ~1 300: .NET 693, MonoGame 489 (160 de gráficos), LINQ 15, Newtonsoft 33, otros 74 | Es lo que habría que reimplementar |
| `Reflection.Emit`, `Linq.Expressions`, `async` | Ninguno visto | **Muy a favor:** no genera código en ejecución, se puede traducir por adelantado |
| Reflexión | Leer/escribir campos y propiedades por nombre, `Activator.CreateInstance` | Habrá que generar tablas de metadatos |
| Serialización | Newtonsoft JSON y XML | Hay que reimplementarlas o sustituirlas |
| Hilos | Threads, tareas, eventos, colas concurrentes | Cuidado en 3 núcleos |
| Marcas "generado por el compilador" | 10 835 | Muchos cierres, iteradores y propiedades automáticas: el traductor debe cubrirlos bien |
| Punteros a funciones y memoria nativa | Sí (FMOD, Bink) | Sale con la capa de audio y vídeo |

Además de lo propio (`GSGE.*`), el motor incluye envoltorios de FMOD (114 tipos) y Bink (6), y restos de código para PS4 (`GSGE.Code.Orbis`).

**Conclusión:** la traducción de C# a C++ es factible (no hay nada que la impida de raíz). El tamaño sigue siendo el problema, y CPU y VRAM siguen sin probar en consola.

## Gráficos
Texturas dentro de 96 paquetes `.pkg` (compresión LZF, leídos sin errores), en 1080p y 720p. Lado máximo 2048.

| Paquete (720p) | Texturas en memoria |
|---|---|
| Mapa más pesado (`Monster_world`) | 107 MB |
| Mapa típico | 36 a 65 MB |
| Jugadora (`_PlayerUnit`) | 58 MB |
| Interfaz (`GUI`) | 50 MB |

La Vita tiene unos 112 MB de VRAM utilizables. Mapa típico + jugadora + interfaz ya suman 145 a 175 MB sin contar enemigos ni superficies de efectos. Habría que reducir otra vez (de 720p a 544p deja ~56 %), comprimir las que van sin comprimir (418 MB del total en 720p) y cargar por partes.

## Vídeo y audio
- 126 vídeos Bink, **120 con canal alfa**: parte de las animaciones del juego (personajes y enemigos) son vídeo. No hay Bink para homebrew: habría que convertirlos en el PC a un formato propio y decodificarlo en la consola con alfa. Hay vídeos de 1920×1080.
- Audio en FMOD Studio (`.bank`, 280 MB solo la música) y voces en `.fsb`. Habría que sustituir FMOD, incluida la lógica de eventos (mezclas y capas de música).

## Rutas
| Ruta | Valoración |
|---|---|
| A. Traducir el IL a C++ y reescribir la capa nativa | La más realista. Exige un runtime .NET mínimo (colecciones, textos, reflexión, JSON), recolector de memoria, MonoGame sobre vitaGL, audio y vídeo |
| B. Reescribir el motor a mano en C++ usando la decompilación de guía | Demasiado grande |
| C. Llevar Mono a la Vita | Alto riesgo. Supergiant lo intentó con Bastion y lo descartó |

Precedente a favor: Bastion, del mismo estudio, salió oficialmente en Vita reimplementando un subconjunto de .NET en C++ ([postmortem](https://gamedeveloper.com/programming/postmortem-porting-bastion-to-psvita)). Lo hicieron con el código fuente original.

## Riesgos principales
1. CPU: motor 3D isométrico con mucha lógica en C# y Lua, en un Cortex-A9. Medido solo un trozo (prueba 5b).
2. VRAM (arriba).
3. Vídeo con alfa en tiempo real.
4. Audio sin FMOD.
5. Tamaño del trabajo: meses, no días.

## Si se quiere seguir: pruebas que deciden, en orden
1. Decompilar `Engine.dll` y medir qué partes de .NET y reflexión usa (requiere descargar un decompilador, con permiso).
2. En la Vita: dibujar un mapa real reducido y medir VRAM y fps.
3. En la Vita: reproducir un vídeo con alfa convertido.
4. Extraer un banco de audio y ver qué hacen sus eventos.

Si 2 o 3 fallan, abandonar antes de traducir código.

## Sin comprobar
Formato de los mapas, uso de reflexión, coste de CPU, funcionamiento de los shaders en vitaGL y licencias.

## Prueba 2: texturas reales de un mapa en la Vita (8-12-2026, consola .48, PCH-1001)

Texturas 720p de `Fairview_world`, `_PlayerUnit` y `GUI` (618 en total). Programa de medida en `poc/`.

| | Reducidas (75 %, todo DXT5) | Originales 720p |
|---|---|---|
| Texturas cargadas | 618 de 618 | 615 de 618 (sin memoria) |
| Tamaño cargado | 74,7 MB | 150,4 MB |
| Memoria libre después | VRAM 0, RAM 107 MB, phycont 26 MB | VRAM 0, RAM 2 MB, phycont 10 MB |
| Tiempo de carga (444 MHz) | 21,0 s | 42,9 s |

Dibujo a 444/222 MHz, sin vsync (ms por imagen):

| Carga | Reducidas | Originales |
|---|---|---|
| 1 capa a pantalla completa + 100 sprites | 4,9 | 5,5 |
| 4 capas + 200 sprites | 11,0 | 10,9 |
| 8 capas + 400 sprites | 21,7 (46 fps) | 21,9 (46 fps) |

A 333/111 MHz (relojes de arranque): 8,0 / 18,4 / 35,5 ms con las reducidas.

**Lectura**
- Originales: no caben. Reducidas: caben, pero llenan la VRAM y parte queda en RAM (unos 133 MB libres para motor, Lua, audio y vídeo). Es justo: habrá que cargar por partes o reducir más.
- 60 fps (16,7 ms) alcanza con 4 capas + 200 sprites, no con 8 + 400.
- 21 s de carga leyendo texturas ya preparadas es demasiado; habría que cargar bajo demanda o por hilo.
- Las texturas se ven correctas en pantalla.

**Límites de la prueba:** no dibuja la disposición real del mapa ni usa sus shaders; no hay lógica, audio ni vídeo; no se sabe cuántas capas y sprites dibuja el juego de verdad; no se miró qué calidad visual pierde la reducción.

Quedan en la .48: la app `TRSPOC001`, `ux0:data/transistor_poc/` (unos 245 MB) y dos VPK de prueba en `ux0:downloads/`.

## Prueba 3: vídeo con transparencia en la Vita (8-12-2026, consola .48)

**Superada, con condición:** las animaciones de combate deben estar en memoria; leerlas de la tarjeta sobre la marcha da tirones.

Los `.bik` se decodifican en el PC con el `binkw.dll` del propio juego y se guardan como imágenes DXT5+LZ4 sueltas (`poc/bik2vta.c`). En la consola (`poc/video.c`), un hilo lee y descomprime en otro núcleo. Colores y transparencia, vistos bien en pantalla a tamaño original. Cero errores. Medidas completas: `poc/resultado_video.txt`.

ms por fotograma a 444/222 MHz, sin vsync, cambiando de dirección cada 20 imágenes (media / peor). Incluye dibujar los personajes sin escenario:

| Personajes | 50 %, 60 img/s, memoria | 75 %, 60 img/s, memoria | 50 %, 60 img/s, tarjeta | 75 %, 60 img/s, tarjeta |
|---|---|---|---|---|
| 4 | 0,9 / 1,5 | 1,8 / 2,4 | 4,2 / 27,9 | 7,8 / 62,3 |
| 8 | 2,0 / 2,5 | 4,6 / 7,0 | 10,4 / 38,2 | 19,9 / 67,6 |
| 16 | 4,0 / 6,1 | 9,1 / 15,3 | 21,5 / 44,4 | 41,3 / 77,8 |

- **Hilo principal** (subir texturas), 8 personajes: 1,0 ms al 50 %; 2,8 ms al 75 %. El resto va en otro núcleo.
- **Memoria:** las 4 animaciones probadas ocupan 33 MB al 50 % y 68 MB al 75 %. Con unos 133 MB libres (prueba 2, sin motor), caben pocas a la vez.
- **Tarjeta:** unos 10 MB/s en esta consola; una lectura llega a 50 ms (75 %). Solo sirve con precarga.
- **Pantalla completa** (960×540, 30 img/s, caso pesado): 12,3 ms de media y 70 de peor, casi todo esperando al hilo. La subida es 1,1 ms. Necesita precarga.
- **Espacio:** los 126 vídeos a tamaño original, 1,2 GB (664 MB en Bink).

**Sin comprobar:** qué tamaño (50 o 75 %) y ritmo necesita el juego, cómo queda la calidad al reducir, cuántas animaciones distintas coinciden en un combate, la precarga, y los vídeos `_mask` (¿duplican el coste de la protagonista?). Los relojes de CPU son altos y no hay lógica del juego compitiendo.

En la .48, `TRSPOC001` es ahora esta prueba; se añadieron unos 220 MB de `.vta` a `ux0:data/transistor_poc/` y `trvideo1.vpk` y `trvideo2.vpk` a `ux0:downloads/`.

## Prueba 4: audio sin FMOD (8-12-2026, consola .48)

**Superada en lo técnico:** el audio original se descodifica y mezcla sin cortes. Queda por escribir la lógica de eventos. No se ha escuchado: se midieron cortes y tiempos.

### Los archivos (PC)
- 4255 sonidos, todos Vorbis: 85 de música (4,2 h sumando pistas), 14 ambientes, 1473 efectos y 2683 voces.
- FMOD les quita las cabeceras, pero son las de libvorbisenc a calidad 0,55 (mismo CRC32). Se pueden **envolver en Ogg sin recodificar**: los 4255 se descodifican en el PC sin paquetes malos y con la duración esperada (`poc/fsb2ogg.c`, `poc/sacar_audio.py`).
- La música va en pistas estéreo separadas (batería, instrumentos, voz). Los guiones suben y bajan cada una (133 llamadas a `SetSoundCueValue`, sobre todo `Drums`).

### La lógica de eventos (estructura de los bancos)
| | Música | Efectos | Ambiente | Maestro |
|---|---|---|---|---|
| Eventos | 62 | 658 | 15 | 1 |
| Reproducciones de sonido | 176 | 1601 | 15 | 0 |
| Parámetros | 13 | 50 | 0 | 16 |
| Curvas de automatización | 29 | 90 | 2 | 40 |

175 bloques son probablemente "elegir un sonido entre varios". Efectos de mezcla, según la numeración de FMOD (⚠️ deducida): sobre todo ecualizador de 3 bandas (~120) y posición; unos 30 compresores, 30 trémolos y pocos más (reverberación, flanger, cambio de tono). Se pueden simplificar. Todo esto es reescribible, pero hay que descifrar el formato `FEV` del todo.

### En la Vita (444 MHz, libvorbis sin optimizar; % de un núcleo)
| Caso | Descodificar | Mezclar | Cortes |
|---|---|---|---|
| 3 pistas, en memoria | 13 % | 1 % | 0 |
| 3 pistas + 16 efectos, desde la tarjeta | 13 % | 10 % | 0 |
| 7 pistas + 32 efectos, desde la tarjeta | 28 % | 21 % | 0 |
| Igual, con otra lectura a 12,9 MB/s | 32 % | 22 % | 0 |

Una pista estéreo cuesta un 4 a 5 %; una voz mono, 2,4 %. El mezclador es simple y sin NEON a mano.

**A vigilar**
- Abrir un Ogg ya en memoria cuesta 2 a 3 ms: no se puede hacer en el hilo principal por cada efecto. La cabecera es común (una por número de canales), así que se podría compartir.
- Los efectos ocupan 47 MB en Vorbis o 543 MB sin comprimir: habrá que cargar por mapa y tener descomprimidos solo los frecuentes.

**Sin comprobar:** cómo suena, los efectos con sonidos reales del juego (se usó un tono PCM), compresor y reverberación, y la mezcla junto con vídeo, dibujo y lógica.

En la .48, `TRSPOC001` es ahora esta prueba; se añadieron 23 MB de `.ogg` a `ux0:data/transistor_poc/` y `traudio1.vpk` a `ux0:downloads/`.

## Prueba 5a: guiones Lua en la Vita (8-12-2026, consola .48)

**Superada: los guiones no son un problema de CPU.** Solo se mide Lua: el motor está simulado (sus funciones leen los argumentos y devuelven 0 o una lista vacía). Lua 5.1.5 a 444 MHz; el juego usa 5.2. Código en `poc/guion.c` y `poc/guiones.py`; medidas en `poc/resultado_guion.txt`.

Los guiones reaccionan a eventos y esperan; no calculan cada fotograma.

| ms por fotograma (media) | Fairview01 | Welcome01 | Sandbox01 |
|---|---|---|---|
| En reposo | 0,01 | 0,03 | 0,02 |
| Un evento nuevo en cada fotograma | 0,57 | 0,70 | 0,34 |
| Con 100 hilos más consultando al motor cada 0,05 s | 2,6 | 2,5 | 2,6 |

- **Carga:** compilar los guiones de un mapa, 0,26 a 0,34 s (evitable guardándolos compilados); arrancar el mapa, 0,04 a 0,06 s.
- **Memoria:** 2 a 4,4 MB.
- **Tirones posibles:** una recolección completa de memoria, 22 a 42 ms (hay que hacerla por pasos o en las cargas); en la prueba de 100 hilos hubo picos de 33 ms, porque despertaban todos a la vez. Los picos de 14 a 70 ms con eventos no son fiables: incluyen escribir los errores en la tarjeta.
- **El gancho de depuración del juego** (`debug.sethook` en `Main.lua`) multiplica el coste por 3 a 6: hay que quitarlo.
- El motor ofrece unas 220 a 234 funciones a los guiones de cada mapa: hay que reimplementarlas todas.

**Sin comprobar:** el juego de verdad (qué eventos coinciden). De cientos de eventos por mapa fallaron 19 a 30, sobre todo porque el motor simulado no da las respuestas reales; un bloque de Fairview01 no compila con Lua 5.1.

## Prueba 5b: un trozo del motor en C++ (8-12-2026, consola .48)
Superada en CPU para lo traducido. En GPU, **a 960×544 no llega a 60 fps en los sitios más cargados; a 720×408 sí, sin contar todavía luces ni efectos**.

El motor se decompila entero: 695 archivos, unas 155 000 líneas de C#, sin errores vistos. El resultado queda fuera del proyecto.

Traducido, simplificado, en `poc/motor.cpp`: recogida de objetos visibles, orden, preparación de la malla, colisiones por celdas y búsqueda de caminos. `poc/mapas.py` convierte cuatro mapas reales. Cámara de 1920×1080 del diseño, en sitios con personajes y en las 12 zonas con más objetos de cada mapa. CPU a 444 MHz, GPU a 222 MHz, un solo hilo. ms por fotograma; media de las zonas cargadas y, entre paréntesis, la más lenta de todas las medidas:

| Mapa | Objetos | CPU | Fotograma a 960×544 | Fotograma a 720×408 |
|---|---|---|---|---|
| Fairview01 | 290 | 2,6 (3,7) | 13,0 (19,6) | 7,9 (11,8) |
| Welcome01 | 334 | 3,0 (3,9) | 12,3 (14,9) | 7,5 (9,0) |
| Monster01 | 450 | 4,5 (6,0) | 13,6 (15,8) | 8,3 (9,7) |
| Canals01 | 528 | 5,6 (7,3) | 18,7 (22,9) | 11,4 (13,9) |

- 60 fps son 16,7 ms. El límite es la GPU: los objetos se solapan hasta 25 veces la pantalla. Bajar a 720×408 quita un 39 %, casi todo lo que baja el número de píxeles.
- Más de la mitad de la CPU es recoger objetos visibles, copiado tal cual del original (conjuntos hash); se puede mejorar.
- Caminos de enemigos: 0,1–0,4 ms de media con el alcance de 512, el más repetido en los datos (peor 2,6); con alcance 2048, peor 10 ms. Los largos habría que repartirlos entre fotogramas.

**Límites de la prueba:**
- Texturas de relleno pequeñas y sombreado simple: faltan luces, bloom, ampliar 720×408 a la pantalla y los efectos.
- No se miró la imagen ni se comparó el resultado con el juego. Puede contar objetos que los guiones ocultan.
- Las colisiones entre personajes no están; las posiciones de los polígonos girados estaban mal (ángulos en grados leídos como radianes y paralaje invertido). Corregido en la prueba 6; estas cifras no se han repetido.
- Sin medir: IA, armas, proyectiles, animaciones, partículas e interfaz, que son la mayor parte del código.
- El original evita parte del solape con un pase previo de profundidad, aquí no probado.

## Prueba 6: una escena real con todo a la vez (8-12-2026, consola .48)
Superada, con límites: **960×544 nativo, 12,7 ms de media por fotograma (60 fps = 16,7) y 4 de 1200 fotogramas por encima** (peor 19,9; ninguno llega a 33). Capturas vistas a 60 fps: se reconoce como Transistor.

A la vez: escenario de Canals01 (el más pesado de los cuatro medidos en 5b) con texturas reales al 75 % y sus 20 luces, bloom, 8 personajes animados por vídeo, 7 pistas de música y 32 efectos, guiones Lua con un evento cada 6 fotogramas, y 2 caminos por fotograma. 444/222 MHz. `poc/escena.cpp` y `poc/escena.py`.

| Todo junto, con bloom | Media (ms) | Peor (ms) | Pasan de 16,7 (de 1200) |
|---|---|---|---|
| 960×544, vista original (1920×1088) | 12,70 | 19,9 | 4 |
| 960×544, vista cercana (1440×816) | 12,45 | 19,0 | 3 |
| 720×408, vista original | 8,79 | 19,8 | 4 |
| 720×408, vista cercana | 8,56 | 20,3 | 7 |

- **Resolución nativa:** la reducción a 720×408 de la 5b ya no hace falta en Canals01. En Fairview01 un sitio llegó a 17,6 ms solo de dibujo, sin bloom (960×544): ahí queda como reserva.
- **Tapado (z):** dibujar antes lo opaco baja Canals01 de 20,3 a 10,7 ms.
- **Luz por píxel como el original: inviable** (67–273 ms de media). La luz se calcula al cargar, por vértice. Las luces que se muevan o cambien piden otra solución, sin probar.
- **Bloom:** 2 ms a un cuarto de resolución y 8 muestras; menos fino que el original.
- **CPU:** unos 5,5 ms del hilo principal. Los picos de guiones (hasta 14 ms) pueden explicar los fotogramas lentos, que no bajan con la resolución.
- **Memoria libre al final:** 65 MB de VRAM, 163 MB de RAM gráfica y 63 de 112 MB del montón. El escenario ocupa solo 9–11 MB.
- **Audio:** 0 cortes.

**Límites:** faltan IA, armas, proyectiles, partículas e interfaz. Los personajes no reciben luz ni se ordenan con el escenario. Los guiones son de otro mapa (Fairview01) y dieron 49 errores por las funciones del motor que aún no existen o sus datos. No se comparó la imagen lado a lado con el PC. Se ven objetos que el juego quizá oculte (bloques blancos).

### Aprovechable de otros proyectos (`_VitaComun`)
Ya usado: más escenas por fotograma en vitaGL y no borrar framebuffers (Momodora; efecto no medido aparte aquí). Para el port: dibujo en otro núcleo y paquete LZ4 (Rivals), carga en segundo plano y menú MODS con fuentes y tamaño de HUD (Valdis), tope de partículas (Aquatic), táctil y panel trasero (NEO Scavenger), convertidor en PC (Momodora). Nuevo: vitaGL se cae al enlazar Cg pasado por `glShaderSource`; usar GLSL.

## Balance
**Viable en lo medido, sin nada que obligue a abandonar**, y a resolución nativa salvo algún sitio. Condición: luz precalculada en vez de por píxel. El riesgo ya no es la GPU ni la memoria, sino el trabajo: reescribir un motor de unas 155 000 líneas (algo menos sin FMOD ni editor). Muchos meses, estimación sin base medida.

## Pendiente
Decidir si se empieza el port. Primer hito propuesto: Red moviéndose con los sticks por un mapa, con colisiones, cámara y orden correcto. También elegir la vista (original o cercana).
