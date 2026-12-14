# Hito 3 · La intro de Welcome01 (detalle)

Detalle técnico de lo hecho en el hito 3. El estado general y los hitos siguientes están en [ROADMAP.md](ROADMAP.md).

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer

| # | Tarea | Estado | Cifras |
|---|---|---|---|
| 3.1 | Cosas del mapa con Id, nombre y grupos (inactivas incluidas) en `escena.py` | ✅ | 7099 cosas, 192 inactivas |
| 3.2 | Guiones de Welcome01 cargados y ejecutándose (`guiones.cpp`) | ✅ | 1291 bloques, 0 no compilan; 380 disparados al arrancar, **0 errores**; 0,25 ms por fotograma; sigue a 60 fps |
| 3.3 | Disparadores como Script.cs: OnLoad, OnAnyLoad, OnWorldLoad, OnPreThingCreation, OnPlayerDistance/Any/All con flanco, OnFlagTrue, OnPlayerInput, OnUsed (X a 200 unidades, aproximado), banderas requeridas y RemoveTrigger | ✅ arrancan; ⚠️ OnUsed sin probar | |
| 3.4 | Funciones reales: SetFlagTrue/False, HasFlag, SetOpacity, Activate, Destroy, Delete, Teleport (también a pantalla), DrawScreenRelative, LockCamera, AdjustZoom, DisableInput/EnableInput, SetUnitProperty (Speed) y consultas de mapa, cámara y jugador | ✅ se llaman; la intro coloca a Red, fija la cámara y bloquea y libera el mando | |
| 3.5 | Contadores (SetCounter, GetCounterValue, OnCounter) y conjuntos de banderas del original; PersistVariable sin efecto hasta que haya guardado | 🖥️ compila; ⚠️ OnCounter sin ver disparar | |
| 3.6 | `RemoveTrigger({})` quita el disparador en curso (antes se repetían: hasta 2 ms por fotograma) | ✅ | guiones 0,21–0,27 ms |
| 3.7 | FireTrigger / OnTriggerFired, OnPlayerMoved, AngleTowardTarget | ✅ la intro los usa | |
| 3.8 | Animaciones de guion de Red: `anims.py` saca de MuseAnimations.xml la duración de cada imagen (SlideAnimation: n/60 s), el bucle, la siguiente (ChainTo) y si bloquea al personaje (DisableOwnerInput). Vídeos al 67 % en `port3/`: MuseSwordPull*, MuseSwordTaking, MuseGetUp, MuseStartScreen (unos 4 MB) | ✅ | 60 fps |
| 3.9 | Fundidos de pantalla (FadeOut/FadeIn, Camera.fadeOut: un velo de color en la composición final) y tintes de objetos (SetRed/Green/Blue/SetColor), con el escalonado por Interval y Angle de runActionOnThings | ✅ se llaman en la intro, sin coste medible; ⚠️ aspecto sin comparar con el original | |
| 3.10 | Sonido propio (`sonido.cpp`): hilo que descodifica Vorbis y otro que mezcla 12 voces a 48 kHz. `sonidos.py` saca de los bancos FMOD, sin recodificar, las voces del mapa y la música y el ambiente que piden sus guiones (con capas: MainTheme = MUSIC + DRUMS…). PlaySpeech, PlayMusic, PlayAmbience y sus fundidos | ✅ en la mezcla, a su hora: ambiente de la pantalla de título, voces y la música principal con sus 3 capas (empiezan juntas); **0 cortes**, pico 0,74–0,83, sigue a 60 fps. **El agente no graba el audio: falta oírlo** | Welcome01: 353 eventos, 76,6 MB en el PC |
| 3.11 | Efectos de sonido (PlaySound): `sonidos.py` casa los eventos FMOD con las muestras por nombre; las variantes numeradas se eligen al azar al sonar. 20 voces y limitador suave en la mezcla | ✅ suenan en la intro (LogoCredits…), 0 cortes; ⚠️ 17 de 102 eventos sin casar (nombres sin parecido: harían falta las tablas internas de FMOD) | 85 de 102 eventos |
| 3.12 | Move (Thing.moveTo: Duration o Speed; Red anda sola) y SpawnObstacle (cosa lógica sin dibujo; en la intro, marcadores invisibles) | ✅ se llaman sin errores; ⚠️ objetos movidos sin comparar con el original; SpawnObstacle de cosas visibles pendiente | |
| 3.13 | Bloom por guion (AdjustFullscreenBloom): `bloom.py` saca los 57 ajustes de BloomSettings.xml; la composición final hace como BloomComponent (intensidad y saturación de bloom y base) | ✅ cambia en la intro sin coste medible; ⚠️ aspecto sin comparar con el original | |
| 3.14 | Texto con la **fuente original**: `fuentes.py` convierte las SpriteFont XNB (atlas DXT3, que la Vita usa tal cual); `textos.py` saca los 2900 textos en español; `texto.cpp` dibuja una capa de interfaz. Ficha de AddCustomInfo/RemoveCustomInfo junto a la cosa más cercana | ✅ se lee «> Muertes hoy: 1» junto a Red en la intro, con acentos, a 60 fps; ⚠️ aspecto de la ficha aproximado; quitar la fila de nombre vacía, compilado sin ver | RalewaySemiBold22/32 |
| 3.15 | Efectos y animaciones de objetos: `fx.py` saca de Game/Animations las que piden los guiones del mapa (BOOK, SLIDE, CONSTANT; con cadena e hija) y sus imágenes de los paquetes; `fx.cpp` las reproduce con PlayOverheadAnimation, PlayAnimation y StopAnimation sobre cualquier cosa | ✅ 37 animaciones (3,4 MB de VRAM) a 60 fps, 0 errores; se llaman BokehSparkle, TerminalOffline y BoxerOnHit; ⚠️ se dibujan encima de todo en la capa de interfaz (sin profundidad ni bloom) y no sustituyen la imagen del objeto; los destellos del título parecen ser BokehSparkle, sin comparar con el original | 4 sin datos (de Red o sin imágenes) |
| 3.16 | Temporizadores (ScriptManager.Timer): SetTimer, StartTimer, StartTimerReverse, StopTimer, GetTimerValue y el disparador OnTimer (se dispara cada fotograma mientras se cumple, como Script.checkTimer) | ✅ se llaman (StartTimer IdleCheck, SetTimer IdleCheck = 0 al moverse) y SetTimer deja de salir entre las funciones vacías; ⚠️ OnTimer sin verlo disparar (pide 24 s quieta) | |
| 3.17 | Flyers (FlyerSettings.xml; RainComponent y Flyer): StartFlyers, StopFlyers, FadeOutFlyers. `fx.py` añade los ajustes y texturas de los 14 flyers de la intro; nacen al azar, vuelan, giran, se envuelven en la vista y se desvanecen; UseLightEffect se suma como luz | ✅ chispas del título (StartScreen04/05/06) que se apagan al pasar a la plaza; FadingWhatnots en el mapa (8 vivos); 60 fps; ⚠️ nacen dentro de la vista en vez de en los bordes; se dibujan encima de todo | 14 flyers |
| 3.18 | Funciones de la intro que faltaban: SetPlayerProperty (Speed), UseableOff/UseableOn (respetados por OnUsed), FadeUIComponent (solo la ficha, InfoPanel/InfoText), GetClosestToPlayer y Rumble (sin efecto: la portátil no vibra) | ✅ se llaman sin errores y salen de la lista de vacías | |
| 3.19 | Paredes que borran los guiones: `mapas.py` guarda de qué cosa es cada polígono de choque (`<mapa>_choques_ids.bin`); Delete/Destroy quitan su choque y Activate lo devuelve | ✅ el grupo VirusThresholdImpass desaparece al sacar la espada y Red pasa (antes se atascaba a 600 unidades de la pelea); 1287 polígonos con su cosa; ⚠️ las paredes inactivas al cargar no están en los choques (las que activa un guion no frenan) | |
| 3.20 | Piloto de pruebas en el juego (TRIÁNGULO, `PILOTO=1 juego.sh N`): pulsa X mientras la intro tiene a Red bloqueada o sin espada; con PlayerArmed y libre, la lleva a la primera pelea esquivando paredes | ✅ prueba 34: intro sola y llega en 4,2 s a 345 unidades del Suppressor_Tutorial; OnTimer IdleCheck visto disparar | |

## Hito 3 cerrado (prueba 34, 09-12-2026)
La intro llega sola hasta la primera pelea, a 60 fps y con 0 errores de guion. Al llegar, los guiones piden ya funciones de combate (cartas, poderes, armas: PlayCard, DrawCard, CreateCard, AllowWeapon…) y las unidades aún no se dibujan: eso es el hito 4.

## Estado al 09-12-2026
✅ **Visto en la .48:**
1. Pantalla de título.
2. Al pulsar X, la cámara pasa a la plaza y Red aparece agachada con la espada clavada.
3. Al pulsar X otra vez, la saca.
4. Después corre libre con el stick.

Todo a 60 fps, sin errores de guion y con los guiones a unos 0,25 ms por fotograma.

Falta para que se vea y se oiga como el original:
- **No se ve aún:** flyers (Start/StopFlyers); los efectos se dibujan encima de todo, sin profundidad.
- **Sonido:** voces, música, ambiente y efectos se mezclan sin cortes (falta oírlo); 17 eventos de efectos sin casar.
- **Interfaz:** ya hay texto con la fuente original y la ficha de información; falta la interfaz de combate, menús y subtítulos.
- **Animaciones de otros personajes:** PlayAnimation sobre otras cosas (BoxerOnHit…) aún no hace nada.
- **Sin probar:** OnUsed (X junto a un objeto) con el alcance real; OnCounter.
- **Vibración:** Rumble se pide unas 400 veces en la intro; no hace nada (se podría pasar a la vibración de la Vita TV o ignorarla en la portátil).

Siguiente, en orden:
1. ⬜ SetTimer (900 llamadas en la prueba 24, la función vacía más pedida ahora que Red llega más lejos) y Start/StopFlyers.
2. ⬜ Menú MODS con fuentes (obligatorio en las guías): Original, las 4 del sistema y las `.ttf` de `ux0:data/<juego>/fuentes/`.
3. ⬜ OnUsed con el alcance real de los objetos usables, y su texto de uso.
4. ⬜ Subtítulos de las voces (Content/Subtitles).

