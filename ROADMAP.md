# Transistor → PS Vita · ROADMAP

Port propio en C++ (vitaGL + Lua 5.1) que lee los datos de **la copia del usuario**, convertidos en el PC (ver «Pruebas»).
Método de `D:\Proyectos\_VitaComun\conocimiento\` (01, 06, 13, 16): roadmap vivo, «funciona» solo si se vio en la Vita, estabilidad y juego 1:1 antes que extras, y convertidor en el PC para publicar sin repartir nada del juego.

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer · 🔶 en curso

## Meta alcanzable: **v0.1-alpha = Welcome01 de principio a fin**
Welcome01 es la primera zona entera del juego: intro, primeras peleas (26 unidades: 13 Speeder, 7 Suppressor, 2 Demolisher, 1 Popper…), terminales y salida.
Es la meta realista porque **todo lo que pide ya existe en un solo mapa**, y sus piezas (combate, Turn(), interfaz, guardado) son las que reutilizan los otros 31 mapas.
El juego completo (32 mapas, Sandbox incluido) queda como meta lejana, sin fecha: se decide al cerrar la v0.1.

Cada hito se cierra solo con su **criterio comprobado en la .48** (capturas y registro), a 60 fps, con pico < 381 MiB de RAM y < 112 MiB de VRAM.

| Hito | Qué | Criterio de cierre | Estado |
|---|---|---|---|
| 0–2 | Viabilidad; Red camina por Welcome01 con choques, cámara y animaciones | Visto a 60 fps | ✅ [VIABILIDAD](VIABILIDAD.md) · [HITO1](HITO1.md) · [HITO2](HITO2.md) |
| 3 | **Intro jugable**: título → plaza → sacar la espada → correr hasta la primera pelea, con guiones, sonido, bloom, texto y efectos | La intro llega sola hasta la primera pelea sin errores de guion; ningún temporizador ni función vacía que la frene | ✅ prueba 34: la intro llega sola a la primera pelea · [HITO3](HITO3.md) |
| 4 | **Primera pelea en tiempo real** (grupo EnemyI: el Suppressor del tutorial, el que nace de su huevo y su huevo): Red ataca con Crash(), los enemigos se acercan y disparan, vida y muerte de ambos, huevos, la pelea termina y abre el paso (cubos que se rompen) | Se gana la primera pelea con el stick y los botones; registro de golpes y vida | ✅ pruebas 37–38 con el piloto; ⚠️ falta jugarla a mano · [HITO4](HITO4.md) |
| 5 | **Turn()**: congelar, planificar movimientos y ataques con la barra, ejecutar y recargar | Una pelea ganada usando solo Turn() | ✅ pruebas 44–51 con el piloto; ⚠️ falta jugarlo a mano · [HITO5](HITO5.md) |
| 6 | **Interfaz de combate** mínima: vida, barra de Turn(), ranuras de funciones, con las imágenes y la fuente originales; subtítulos de las voces | Se ve y se lee en la pelea, en español | ✅ pruebas 55–56 con el piloto; ⚠️ falta que el usuario lo vea en la consola · [HITO6](HITO6.md) |
| 7 | **Resto de Welcome01**: todas sus peleas y enemigos (Suppressor, Demolisher, Popper), terminales (OnUsed), puertas y el final del mapa | Se juega Welcome01 entero de la intro a la salida | 🔶 [HITO7](HITO7.md) |
| 8 | **v0.1-alpha**: menú MODS con fuentes, guardado al salir del mapa, convertidor de doble clic, icono y LiveArea, Title ID propio | El usuario instala desde cero con su copia y juega Welcome01 entero | 🔶 [HITO8](HITO8.md) |

## Qué falta (resumen)
- **Puede hacerlo la IA:** hitos 3 a 8 (código, convertidores y pruebas en la .48 con capturas y registro).
- **Solo el usuario:** oír el sonido (el agente no graba audio), jugar y reportar por lista numerada, decidir qué se publica.
- **Abierto:** cuánto se parece el combate al original sin poder compararlo lado a lado (el usuario lo juzga en el hito 4); si después de la v0.1 se va a por el juego completo.

## Riesgos que deciden el plan
- **Combate (hitos 4–5):** el hito 4 ya tiene Crash, IA sencilla, vida, huevos y cubos (ver [HITO4](HITO4.md)); queda Turn(). El original es C# decompilado (en `decomp/` del proyecto: solo local, no se publica): al principio se siguió de cerca su lógica; antes de publicar el código, esas partes se rehicieron con código propio (ver HITO7, «Reescritura sin el decompilado»). Se avanza de una función a la vez. Se empieza con una sola (Crash) y un solo enemigo.
- **Rendimiento con enemigos y efectos a la vez:** la intro va a 60 con margen (≈16 ms de CPU por fotograma de dibujo); en pelea habrá que medir. Si no llega, se aplican los recortes aceptados en las guías (efectos y partículas, nunca controles, daño, choques ni velocidad).
- **Efectos sin profundidad (3.15):** se dibujan encima de todo; puede notarse en pelea. Arreglo previsto: meterlos en el orden de dibujo de la escena.

## Próximos pasos
1. ⬜ Que el usuario juegue a mano las dos primeras peleas con el paquete de `entrega/` (X = Crash, R = Turn(), L = Deshacer, CUADRADO = Breach) y diga si se parecen al original; con eso se cierran los hitos 4 y 5.
2. ✅ Hito 6 ([HITO6](HITO6.md)): vida, ranuras y barra de Turn() con las imágenes originales, encendidas por los guiones, y subtítulos en español. Pruebas 55 y 56: 60 fps, 0 errores de guion. Falta que el usuario lo vea en la consola.
3. 🔶 Hito 7 ([HITO7](HITO7.md)): el resto de Welcome01, tramo a tramo con el piloto. Ya llega (prueba 69) a la cerradura, la azotea, EnemyO, la terminal del tiempo (pantalla propia, votación) y la emboscada de EnemyG. La IA del Speeder ya está completa, por datos (pruebas 70 y 71); el Popper y la escena del póster, también (prueba 73); PATHFIND usa una búsqueda de camino propia. El Demolisher también tiene ya IA por datos (prueba 74). Spark() y Blink funcionan en tiempo real (`poderes.cpp`, prueba 75), y el piloto recorre ya todo Welcome01 hasta la pelea final: candado, pasillo, artefacto del virus, Blink y puerta 974. Spark() y Blink también se planean en Turn() (prueba 76) y tienen sus iconos en las ranuras 3 y 4 (prueba 77). La mejora del Transistor (subida de nivel y `CardBuyScreen`, `mejora.cpp`) ya funciona (prueba 78); equipar Bounce() y Mask() espera a que estén hechas. La salida también (prueba 79): el piloto recorre Welcome01 de principio a fin, hasta `LoadMap Cycle01`. Bounce() y Mask() ya están hechas y se equipan en la HandScreen (prueba 80). En el PC ya están también las voces encadenadas, el resumen de cada pelea, las paredes de la arena, las curas, la terminal con sus vídeos y la de noticias, y el artefacto del virus resuelto con Turn() (HITO7, «Piezas finales»). En la .48 también (prueba 82): el piloto recorre Welcome01 entero, con 0 errores de guion y a 60 fps. Para cerrar el hito falta que el usuario lo juegue a mano.

4. 🔶 Hito 8 ([HITO8](HITO8.md)), en el PC: menú MODS con START (fuente original o una de las 15 libres del VPK, subtítulos, tamaño, vista y salir), guardado al salir del mapa con pantalla de fin, icono y LiveArea propios y convertidor de doble clic (`CONVERTIR.bat`), que da desde cero los mismos datos que los de prueba. En la .48, el VPK nuevo ya instala (las pruebas 83 y 84 fallaron por el zip y por PNG de 2 bits). Prueba 85: Welcome01 entero, 0 errores de guion y partida guardada. Pruebas 86 y 87: menú MODS entero y la alpha instalada con su Title ID, `TRSV00001`. Falta: la pantalla de fin, sin ver en la Vita, y que el usuario instale desde cero y lo juegue.

## Pruebas
- `poc/juego.sh N [datos|anims [videos]|sonidos|fuentes|fx|choques|ataque|combate|turn|sonturn|hud]` (hud sube `Hud.bin` y `Subtitulos.es.txt`; sonturn sube solo `Sonidos6.txt` y sus muestras; turn sube `Welcome01_2.lub`, los guiones con las claves repetidas como lista, y los sonidos de Turn(); fx sube `Fx_Welcome01d.bin`; ataque, MuseAttack y sus tiempos; combate, `Fx_Welcome01e.bin` y los choques con las paredes inactivas; choques, `Welcome01_choques_ids.bin`); con `PILOTO=1` pulsa TRIÁNGULO varias veces y captura cada 3 s mientras el piloto juega solo (.48). La primera ejecución tras editar `juego.sh` a veces no devuelve nada: repetirla: sube, instala y lanza. Pulsa X para empezar y captura la intro cada 2 s; X otra vez para sacar la espada; luego TRIÁNGULO (recorrido de prueba). Baja `resultado_escena.txt`. La consola no deja sobrescribir archivos: cada versión de datos va con nombre o carpeta nueva. La primera X espera 6 s: la intro no admite mando hasta ALLOW_FIRST_INPUT.
- `poc/espera.sh`: animación de espera. `poc/prueba_choque.cpp`: choques en el PC.
- Ayudas en el juego: TRIÁNGULO piloto (pasa la intro, gana la primera pelea con Crash, recoge el huevo y rompe un cubo), SELECT vista, L+R se salta el DisableInput de los guiones, START sale.
- Registro: cada 600 fotogramas, rendimiento, funciones de guion pendientes más pedidas y sonido (voces que suenan, pico de la mezcla y cortes).
- Datos en la consola: `ux0:data/transistor_poc/` → `port1/` (choques, .lub, vídeos de Red), `port2/` (escena con cosas), `port3/` (animaciones de guion de Red, `AnimsRed2.txt`, `Bloom.txt`, `fuentes/` con las fuentes y los textos, y `son/` con los sonidos y `Sonidos3.txt`).
- Convertidores en el PC (leen la copia del usuario; nada del juego sale del equipo): `escena.py`, `mapas.py`, `guiones.py`, `anims.py`, `sonidos.py`, `bloom.py`, `fuentes.py`, `textos.py`, `fx.py` (con `paquetes.py`), `hud.py`, `subtitulos.py`, `usables.py`, `bik2vta`, `fsb2ogg`.
- **Versión de PC (13-12-2026):** `vitapc.h` imita con SDL2 + OpenGL las ~30 funciones de la Vita que usa el port, así que la lógica es el mismo código (`pc/CMakeLists.txt`). `bash poc/pc.sh` compila, prepara `build_pc/datos` con la estructura de la consola (`datos_pc.sh`, con enlaces) y pasa el piloto sin ventana a paso fijo de 1/60. Recorre todo Welcome01 en unos 11 s, con los mismos resultados que la .48 (prueba 69: EnemyO 18,3 s frente a 18,2, Red 52; EnemyG 10,1 s frente a 10,2, Red 92). Con `VENTANA=1` se juega con teclado o mando. «Funciona» sigue queriendo decir visto en la Vita.
  - Aviso: con fotogramas de 0,25 ms y el reloj real, la primera pelea no avanzaba. Hay lógica que depende del tamaño del paso; revisarla al rehacer el combate.
- **IA de enemigos, por datos** (`iadatos.cpp`, en marcha con el Speeder desde la prueba 70): `ia.py` saca de los XML de la copia (con herencia) los TargetAI, MoveAI, AttackAI y armas de las 62 unidades a `datos/hud/IA.txt`. Todo el juego usa solo PATHFIND (35), RANDOM (21) y CIRCLE (1) para moverse, y ON_SIGHT (43) e INTERVAL (2) para atacar.
  - Se implementan con código propio a partir de esos parámetros y de cómo se ve el juego. **No se traduce el código decompilado:** `decomp/` queda solo como consulta local y no se publica.
- Herramienta en el PC: `plano.cpp` (con los mismos choques que el juego, dibuja por dónde se anda y busca caminos entre puntos; la usa el piloto para sus rutas).
