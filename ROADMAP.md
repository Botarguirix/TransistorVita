# Transistor → PS Vita · ROADMAP

Port propio en C++ (vitaGL + Lua 5.1) que lee los datos de **la copia del usuario**, convertidos en el PC (ver «Pruebas»).
Método de `D:\Proyectos\_VitaComun\conocimiento\` (01, 06, 13, 16): roadmap vivo, «funciona» solo si se vio en la Vita, estabilidad y juego 1:1 antes que extras, y convertidor en el PC para publicar sin repartir nada del juego.

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer · 🔶 en curso

## Dónde está (23-12-2026)
La **v0.1-prealpha** (Welcome01) está publicada. El **juego entero** se ha recorrido con el piloto en el PC y, el 23-12-2026, en la Vita .79: de Welcome01 a los créditos y el paso a la Recursión, sin errores de guion.
En la consola se hizo por tramos, con varias versiones y arrancando alguno desde una partida guardada en el PC, y sin perder funciones por sobrecarga. Jugarlo a mano está por hacer.

Criterio para cerrar un hito: visto en la Vita (capturas y registro), a 60 fps, con pico < 381 MiB de RAM y < 112 MiB de VRAM.

| Hito | Qué | Estado |
|---|---|---|
| 0–2 | Red camina por Welcome01 con choques, cámara y animaciones | ✅ [VIABILIDAD](VIABILIDAD.md) · [HITO1](HITO1.md) · [HITO2](HITO2.md) |
| 3 | Intro jugable | ✅ [HITO3](HITO3.md) |
| 4 | Primera pelea en tiempo real | ✅ con el piloto; ⚠️ falta jugarla a mano · [HITO4](HITO4.md) |
| 5 | `Turn()` | ✅ con el piloto; ⚠️ falta jugarlo a mano · [HITO5](HITO5.md) |
| 6 | Interfaz de combate y subtítulos | ✅ con el piloto; ⚠️ falta que el usuario lo vea en la consola · [HITO6](HITO6.md) |
| 7 | Welcome01 entero | 🔶 con el piloto en la Vita; falta jugarlo a mano · [HITO7](HITO7.md) |
| 8 | Menú MODS, guardado, convertidor, icono y LiveArea | 🔶 instalado en la Vita; falta que el usuario instale desde cero · [HITO8](HITO8.md) |
| 9 | **Historia completa**: todos los mapas, jefes, duelo final, créditos y paso a Recursión | ✅ con el piloto en la .79; ⚠️ falta jugarla a mano. Sin recorrer: ramas opcionales y la Recursión entera |
| 10 | **Combate completo**: las 16 funciones, mejoras, pasivas, memoria, sobrecarga (se pierden funciones), limitadores | 🖥️ 25-12: cada mejora y pasiva comprobada en PC (autoprueba `PRUEBAMEJ`); falta usarlas jugando en la consola |
| 11 | **Recursión y Sandbox**: enemigos sorteados y los seis retos | 🖥️ 25-12: la Recursión entera pasa en PC en diez tramos, sin errores; los seis retos llegan a su final (derribando a los enemigos con `GANA`; el piloto no los gana todos jugando) |
| 12 | **Acabado visual y sonido** | 🖥️ enemigos tapados por las fachadas, desenfoque radial, luces y capas que cambian los guiones; 25-12: partículas flotantes que faltaban en cinco mapas. Quedan los «Límites conocidos»; el sonido no lo ha oído nadie |
| 13 | Todo en Vita3K | ✅ 25-12: los 31 mapas, unos dos minutos cada uno con el piloto, sin errores de guion ni cierres; como mucho 100,7 de 112 MB; 16,7-18,8 ms de media |
| 14 | **Todo en la Vita** a 60 fps | 🔶 historia recorrida; ver «Rendimiento en la Vita» |

## Rendimiento en la Vita (.79, 23-12-2026)
Media del fotograma según el registro, sin capturas, salvo donde se dice.

| Mapa | Antes | Ahora |
|---|---|---|
| Elevators01 | 35 fps | 59 fps |
| Canals01 | 40 fps | 57 fps |
| Monster01 | 43 fps | 56 fps |
| Showdown01 | 45 fps | 60 fps (escena a 720×408, interfaz a 960×544) |

- Welcome01, Cycle01, Flashback01 y Boat01 iban a 60; Stage01, Stage02, Doors01 y Sandbox01, a 56–59, y Goldwalk01 a 46 (todos con la versión anterior, sin volver a medir).
- **24-12-2026, con la versión de ese día** (100-200 s por mapa, el piloto jugando desde la entrada): Canals01 58 fps, Stage01 57, Goldwalk01, Doors01 y Monster01 56, Stage02 54. Sin errores de guion. Quedan tirones sueltos de 0,3 a 0,6 s, causa sin mirar.
- **25-12-2026** (100 s por mapa): Canals01 58 fps, Goldwalk01 57, Stage01, Doors01 y Monster01 56, Stage02 54. Sin errores de guion; como mucho 99,2 de 112 MB. Los tirones de Stage02 (hasta 0,2 s) son lecturas de la tarjeta: los vídeos del jefe se leen imagen a imagen (haría falta leer por adelantado).
- Memoria: 100,1 de 112 MB como mucho en los cuatro mapas de la tabla.
- Arreglado: los enemigos de apoyo y el piloto repasaban en cada fotograma las miles de cosas del mapa; los choques calculan sus ejes una sola vez.

## Cambios respecto al original
| Cambio | Por qué | Cómo se quita |
|---|---|---|
| El duelo final (Showdown01) dibuja el escenario a 720×408; la interfaz sigue a 960×544 | A 960×544 iba a 45 fps; así, a 60 | MODS → «Resolución del duelo final» → 960×544 |

## MODS (25-12-2026)
- 🖥️ Fila «Resolución del duelo final»: cambia en el momento en PC. Sin ver en la consola ni medir a 960×544 con la versión de hoy.
- ⚠️ Las cuatro letras de la Vita (`scePvf`: negrita, normal, estrecha y con remates): escritas, **sin ver**. En PC no existen y Vita3K no tiene las fuentes del sistema (avisa «No se pudo leer» y sigue con la original).
- 🖥️ Corregido: con las letras `.ttf` salían puntos entre palabras.
- ⬜ Convertir los datos en la propia Vita (regla común 24): hoy hace falta un PC con Python y gcc.

## Límites conocidos
- Los efectos sueltos (proyectiles, explosiones, marcas en el suelo) y los jefes grandes se siguen dibujando encima de la escena; las unidades normales ya no. Probado el 25-12 meter los efectos en la escena: salen rectángulos grises, deshecho.
- Las partes semitransparentes de una fachada no tapan a los enemigos: solo las opacas.
- Sin el desenfoque de fondo (bokeh) del original.
- Lo que no sale de los datos del juego va marcado `APROXIMADO` en el código.
- Hay funciones de guion sin efecto propio (por ejemplo `SetAudioFocusEffect` o `AddAutoLockTarget`): el registro las cuenta en «vacias mas pedidas».
- Algunos sonidos no se encuentran en los bancos: el registro los lista como «sonido: sin datos».

## Próximos pasos
1. ⬜ Que el usuario lo juegue a mano y diga si el combate se siente como el original: con eso se cierran los hitos 4 a 9.
2. ⬜ Stage02 (54 fps): leer por adelantado los vídeos del jefe. Los demás medidos el 25-12 van a 56-58 fps.
3. ⬜ Ramas opcionales, la Recursión entera y los retos del Sandbox en la consola.
4. ⬜ Ver en la consola las letras de la Vita y el duelo final a 960×544.
5. ⬜ Conversión de los datos dentro del VPK.
6. ⬜ Decidir con el usuario qué se publica y con qué versión.

## Qué hace cada uno
- **La IA:** código, convertidores y pruebas en PC, Vita3K y Vita con capturas y registro.
- **Solo el usuario:** oír el sonido, jugar a mano, y decidir qué se publica.

## Reglas del código
- El original es C#; su decompilado (`decomp/`) es solo consulta local, no se traduce ni se publica. El comportamiento es código propio, a partir de los XML, los guiones y de cómo se ve el juego.
- Nada del juego sale del PC: el usuario convierte su propia copia.

## Pruebas
- **Historia entera en el PC:** `build_pc/m/cadena4.sh`, en diez tramos que no dependen entre sí. **Retos:** `build_pc/m/retos.sh`. **Arranque de los mapas:** `poc/mapas_pc.sh`. Las rutas del piloto están en `poc/recorridos/`.
- **Vita .79:** `poc/ftp_todo.py` (datos) y `poc/prueba79.sh N minutos [instala]`; `poc/sigue79.sh N minutos` para seguir una prueba ya arrancada; `poc/mide79.sh segundos mapa...` para medir fotogramas sin capturas.
- Lo que sigue es de la época de Welcome01; `juego.sh`, `captura.sh` y `pulsa.sh` apuntan a la .48, que ya no se usa.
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
