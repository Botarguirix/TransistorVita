# Hito 7 · Resto de Welcome01 (detalle)

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer · 🔶 en curso

El objetivo es jugar Welcome01 entero, de la intro a la salida. Las piezas de combate y Turn() de los hitos 4 y 5 ya funcionan; aquí se añade lo que viene después de la pelea de EnemyL.
Cuenta como hecho cuando el piloto llega a la salida (40560) en la .48 sin errores de guion, a 60 fps, y el usuario lo juega a mano.

## Lo que queda después de EnemyL

Datos del mapa (`Maps/Welcome01.thing_text`) y de `Scripts/Welcome01.scripts`, en el orden del recorrido (la x va creciendo):

| # | Sitio | Qué pide | Dónde en el guion |
|---|---|---|---|
| 1 | Puerta de EnemyL (50244, VirusGateUnlocked) | se abre al acabar la pelea | OnDestroy EnemyL (2092) |
| 1b | Cerradura 40161 otra vez y ascensor (40260) | al volver a usar la cerradura, `VirusLockCheckAdvanced` (StandardScripts) ve `enemyLDestroyed`, rompe la cerradura y lleva a Red al «imán» 40260 (`Use`), que hace `zzFloorChanger`: sube a la azotea (pasarela estrecha, 40264 → 40265) | StandardScripts 1057–1290; Welcome01 2600–2770 |
| 2 | Azotea: telescopio (50216, opcional) y botón 40272 | el botón hace otro `zzFloorChanger` y baja a la calle de las terminales (50207 → 50209); luego `CheckCameraSpecial(50162)`, cuya zona es «Combat»: `CombatModeOn` apaga las terminales hasta acabar EnemyO | 2780–2830 |
| 3 | Terminal del tiempo (40280) y de noticias (40281), **después de EnemyO** | `TerminalSequence` (TerminalScripts): una pantalla con titulares, «mostrar más» y una votación A/B (OpenMenu, SetMenuOptions, OnMenuButtonPressed). Usar la del tiempo enciende AllowAmbush | 3457–3480 |
| 4 | Emboscada EnemyG: 10 Speeder | al pasar cerca de 40309 tras la terminal; entran por dos puertas (SpeederDoorAmbush: Teleport, Move «Precise», SetOpacity, Attack) | 3483–3531 |
| 5 | EnemyO: 3 Speeder y un SuppressorProp (se pelea antes de la terminal: está junto a la bajada) | pelea; al acabar, la carta sube del cuerpo (Riser, 50775), se usa y se aprende **Spark()** (ClusterbombGP) | 2116–2175, 3374–3423 |
| 6 | EnemyM: el Popper (50146) | aparece al llegar (OnSpawn EnemyM); al morir abre la puerta 40168 (VirusGateUnlocked) | 2177–2205, 3626–3733 |
| 7 | Pasillo del Demolisher (40486) y artefacto del virus (VirusContraption, 50831 y 20088) | OnUsed y golpes con cada arma; tramo lateral (y ≈ 4300) con el cuerpo 50776 | 3735–3995 |
| 8 | EnemyN: Demolisher y Suppressor | pelea final del tramo; al acabar, NearBackDoor y cámara al huevo 40247 | 2215–2230, 4289–4353 |
| 9 | Huevo de mejora (40247, SpecialEgg_PowerUp) | sube de nivel el Transistor (TransistorUpgraded) y abre la pantalla de funciones (HandScreen, OnMenuOpened / OnMenuClosed) | 4397–4430, 4703–4760 |
| 10 | Cerradura 40496 y EnemyP: 3 Suppressor y Demolisher | la cerradura pide TransistorUpgraded; al acabar EnemyP, las cartas 50325 y 50333 | 4769–4865 |
| 11 | Salida (40560) | transición de vista lateral y moto; fin del mapa | 4496–4700, 5014–5088 |

Unidades nuevas (`Game/Units`):
- **Speeder:** 10 de vida, corre a 800, choca y explota al morir (SpeederAreaDebuff).
- **Popper:** 250 de vida, va a 400, ve a 950. Arma PopperBeam: carga 1 s y una ráfaga de 20 rayos teledirigidos (uno cada 0,1 s, 0,5 de daño cada uno, mecha de 0,58 s), retrocede al disparar (SelfVelocity −50) y recarga entre 3,75 y 5 s. Se retira si Red se acerca a menos de 200 (RANDOM, Retreat*).
- **Demolisher:** 2 en el mapa, 600 de vida, va a 205. Ataca saltando (DemolisherJump): sube a 3800, cae con gravedad 1024 ×5 (FallSpeedMultiplier) y, al tocar el suelo, suelta la onda DemolisherTouchdown (radio 220, ×0,75 en Y, 1,5 de daño y empuje de 600). Entre saltos espera 0,2 s, hasta ×4 si Red está a 100 o menos (DistanceCooldownModifier). Si toca a Red, la aparta (DemolisherHerd: 500). El último aliento (DemolisherLastStand) solo lo da la mejora DemolisherLevel2; el de Welcome01 no lo tiene (LastStandWeapon=null).
- **SuppressorProp:** el Suppressor de adorno de EnemyO.

`fx.py` ya saca sus gráficos (6 tipos de unidad); falta su comportamiento.

## Tareas

| # | Tarea | Estado |
|---|---|---|
| 7.1 | Piloto: seguir después de EnemyL hacia la terminal 40280, avisando de dónde se para y por qué | ✅ fases 7–10: cerradura, azotea, EnemyO y terminal |
| 7.2 | OnUsed con el alcance de cada objeto usable (Interact Distance) y su texto de uso | ✅ alcance y `Use`; 🖥️ el texto de uso («> Pulsa X», y «> En cola» si ya está en el plan de Turn()) |
| 7.3 | Terminales (TerminalSequence): pantalla propia (`terminal.cpp`) con OpenMenu/SetMenuOptions/ExitMenu, GetDisplayName con {0}, votación A/B con ARRIBA/ABAJO + X, CÍRCULO para salir | ✅ prueba 69 (votación, resultados 51/49, WeatherWarmWins, terminal apagada después); 🖥️ fondo con los vídeos originales, imágenes de cabecera y de noticia, marquesina, sonidos de menú y la terminal de noticias (40281) |
| 7.4 | Emboscada de Speeder (EnemyG) con su IA | ✅ prueba 70: IA por datos (`iadatos.cpp`, parámetros de `IA.txt`): ve a Red a 600 (1500 si la han dañado) con línea de visión, se para 1 s al verla, deambula atado a 250 de su sitio (cambia de rumbo cada 3–4 s), persigue hasta 100, carga 1,5 s, dispara un proyectil teledirigido (2500/s, 4 de daño), recarga 3,5 s; al morir ralentiza a Red ×0,65 durante 2 s en un radio de 300. Prueba 71: empuje del impacto (ImpactVelocity 1750, frenado por el Grip 5 de Red; ⚠️ la forma del frenado es una estimación, comparar con el original). La esquiva (`SpeederDodge`) y el área potenciada (`SpeederAreaBuff`) **están comentadas en los datos del juego**: el original no las usa |
| 7.5 | Spark() (ClusterbombGP): la carta que sube del cuerpo, aprenderla, ranura 3 (TRIÁNGULO), lanzar en tiempo real y en Turn() | ✅ en tiempo real (TRIÁNGULO) y Blink (CÍRCULO), `poderes.cpp`; ✅ los dos en Turn(); ✅ los iconos de las ranuras 3 y 4 |
| 7.6 | Popper | ✅ IA por datos y escena del póster (prueba 73) |
| 7.7 | Demolisher | ✅ IA por datos (prueba 74); desde la prueba 75 se llega jugando a la pelea final |
| 7.8 | Puertas del virus (VirusGateUnlocked), cerraduras y el artefacto del pasillo | ✅ candado 40162, pasillo (zSceneChanger), artefacto del virus (por la salida de emergencia de 26,85 s), cuerpo 50776 y puerta 974; 🖥️ resuelto con Turn(), como en el juego: X junto a algo usable al planear lo apunta en el plan, y al ejecutar se usan los dos candados casi a la vez |
| 7.9 | Mejora del Transistor y pantalla de funciones (HandScreen) mínima | ✅ subida de nivel con los guiones del juego y `CardBuyScreen` propia (`mejora.cpp`): se toman Bounce() y Mask(); ✅ HandScreen mínima (ranuras y funciones guardadas); ✅ HandScreen con la mano y la memoria; Bounce() y Mask() hechas y equipables (prueba 80); ⬜ las ranuras de mejora y las pasivas |
| 7.10 | Salida: transición final y fin del mapa | ✅ punto de acceso 40247, pelea EnemyP, botón 40559, sala de la moto y moto 40547 → `LoadMap Cycle01` (prueba 79); ⬜ el mapa siguiente (Cycle01) |

## Orden de trabajo

Se avanza tramo a tramo con el piloto, como en los hitos 4 y 5: primero que llegue a la terminal (7.1, 7.2, 7.3), luego la emboscada y EnemyO (7.4, 7.5), y así hasta la salida. En cada tramo se mira en la .48 dónde se para y se arregla eso primero.

## Pruebas 57 a 66

- **Herramienta nueva, `plano.cpp` (PC):** con los mismos choques que el juego (`choque.h`) dibuja por dónde puede andar Red y busca caminos. Con `PUNTOS=archivo` dice a qué sitios con guion se llega andando. Así vi que desde la pelea de EnemyL no hay camino a pie: se sube con el ascensor.
- **`usables.py`:** saca el `<Interact>` de cada obstáculo (Distance, AutoUseDistance, UseableInPlanning) a `datos/hud/Usables.txt` (juego.sh lo sube en el modo `hud`). X usa el usable más cercano dentro de su Distance (+24, el borde de Red). AutoUseDistance solo vale para el ratón en el original.
- **`Use`** (usar aunque esté UseableOff), para el imán de las cerraduras.
- **Arreglos:**
  - `Teleport` sobre Red acaba el `Move` que llevaba. Antes la sacaba de la pasarela de la azotea.
  - `Move` con Delay toma el centro de lo que se mueve al ejecutarse, no al llamarse. Antes mandaba a Red a (26436, 7711).
  - `utf8` de TerminalScripts: len, sub, byte, match, gmatch.
- **Prueba 66, con éxito:**
  - EnemyL, prueba del último aliento y cerradura;
  - sube a la azotea y baja por el botón 40272;
  - EnemyO acabado en 18 s;
  - la terminal 40280 se usa (`AllowAmbush` = 1);
  - 0 errores de guion, 60 fps.
- **Bloqueo siguiente:** TerminalSequence llama a OpenMenu y SetMenuOptions (42 veces, sin pantalla) y espera un botón con el mando de Red bloqueado. Falta la pantalla de terminal (7.3).
- **Nota:** Speeder todavía no anda ni ataca (7.4): en EnemyO se quedan quietos.

## Pruebas 67 a 69

- **`terminal.cpp`:**
  - es el menú «TerminalScreen», con posiciones, colores y tamaños de TerminalScreen.xml;
  - el fondo es un panel liso provisional;
  - X avanza o vota, ARRIBA/ABAJO cambia la opción y CÍRCULO sale;
  - mientras está abierta se queda con el mando.
- **Funciones nuevas:**
  - `GetDisplayName` (con Params), `RandomFloat` y `GetConfigOptionValue("UseMouse")` = "False";
  - `GetDebugChoice` = −1 y `HaveGlobalStats` = falso. Así la votación usa los votos del guion (51/49) y no un empate forzado.
- **`DebugMessage`:** ahora apunta y cuenta los errores de los hilos de Main.lua; antes se perdían. `DebugPrint` apunta sus primeros 30 textos.
- **Compilación:** con cierto tamaño de código, `vita-elf-create` (vitasdk de agosto de 2026) se caía con 0xC0000374, aunque el código fuera solo relleno. Se arregló compilando `trjuego` con `-ffunction-sections -fdata-sections` y `--gc-sections`, que además adelgaza el ejecutable. Si vuelve a pasar, conviene actualizar vitasdk.
- **Piloto, fase 10:** usa la terminal, vota la A y sale con CÍRCULO; el mando vuelve 0,55 s después de cerrar.
- **Piloto, fase 11:** se acerca a 40309 y salta la emboscada (`CombatModeOn` y los Speeder salen por las puertas). EnemyG acaba en 10 s, con Red a 92.
- **Prueba 69, con éxito:** 0 errores de guion y 60 fps.
- **Pendiente para 7.4:**
  - los Speeder no persiguen ni embisten;
  - después de la pelea quedan bolas rojas junto a Red (¿cuerpos sin animación de muerte?);
  - de los 10 Speeder de EnemyG (escondidos en y ≈ 15200–15500) el guion trae 3 por las puertas; hay que ver cómo llegan los otros.

## Pruebas 70 (y en el PC)

- **Versión de PC:** con `vitapc.h` y `pc.sh`, la misma lógica corre en el PC; todo el recorrido del piloto tarda unos 11 s.
- **IA por datos (`iadatos.cpp`):**
  - los parámetros salen de `ia.py` → `IA.txt` (unidades, TargetAI/MoveAI/AttackAI, armas, proyectiles y sus efectos, con herencia);
  - los comportamientos son código propio, no una traducción del motor;
  - de momento solo la usa el Speeder; el Suppressor sigue con `ia()` de combate.cpp.
- **Efectos de muerte en bucle:** el `DeathGraphic` del Speeder (`SpeederAttack` y su hijo `SpeederEyeAttack`) es un bucle. Puesto fijo en el sitio de la muerte, no se apagaba: eran las «bolas rojas» de la prueba 69. Ahora dura lo que tarda la unidad en desvanecerse.
- **Piloto:** apunta con el stick al pulsar X; el Speeder se le acerca y sin apuntar fallaba.
- **Prueba 70 (.48):** todo el recorrido, 0 errores de guion, 60 fps.
  - EnemyO acaba en 18,0 s, con Red a 83;
  - EnemyG acaba en 12,6 s, con Red a 47 (antes, 92: los Speeder no atacaban);
  - en el PC: 18,1 s / 87 y 12,7 s / 51.

## Prueba 71 (y en el PC)

- **Empuje:** el proyectil del Speeder empuja a Red en la dirección del disparo, con su ImpactVelocity, y el Grip de `_PlayerUnit` lo frena. No actúa durante Turn(). `ia.py` ahora también exporta los atributos de `<Thing>` (Grip, OffsetZ…).
- **Sitio de cada Speeder:** se renueva cuando un guion lo mueve o lo teletransporta. Antes, la atadura de RANDOM devolvía hacia su escondite a los Speeder que el guion trae por las puertas.
- **IA2.txt:** la consola no deja sobrescribir archivos, así que si `IA.txt` cambia se sube con otro número.
- **En el PC:** EnemyO acaba en 20,4 s (Red 80) y EnemyG en 54,1 s (Red 56). EnemyG tarda más porque los Speeder se mueven y el piloto, que da Crash cada 0,9 s, falla más; no es un atasco.
- **Prueba 71 (.48):** todo el recorrido, 0 errores de guion, 60 fps, ningún fotograma lento. EnemyO acaba en 20,3 s (Red 80) y EnemyG en 77,4 s (Red 64). La diferencia con el PC en EnemyG viene del azar (rumbos y recargas) y de lo torpe que es el piloto con blancos que se mueven.

## Prueba 72 (y en el PC): el Popper

- **La IA por datos ahora cubre también al Popper.** Se ha añadido lo que el Speeder no necesitaba: cargador con tiempo entre disparos (`ClipSize`, `Cooldown`), retroceso al disparar (`SelfVelocity`), mecha y retraso del proyectil (`Fuse`, `StartDelay`), daño fijo (`Damage`), retirada de RANDOM (`RetreatFromDistance`, `RetreatToDistance`, `RetreatDuration`), y atacar mientras se mueve o se retira (`CanAttackWhileMoving`, `CanAttackWhileRetreating`). Todo con código propio, a partir de los XML.
- **Sonido de objetivo a la vista** (`TargetAcquiredSound`) para el Speeder y el Popper.
- **Sonidos de enemigo:** `sonidos.py` saca ahora los sonidos de las unidades con IA por datos, junto con los de sus armas y proyectiles (lee `IA.txt`). Los eventos cuyo nombre no casa con ninguna muestra van en la tabla de equivalencias, que es aproximada: disparo y carga del Speeder, explosión al morir, disparo del Popper y su aviso al verte. Antes, estos sonidos no sonaban.
  - Como mucho suena un disparo cada 0,2 s por unidad (también aproximado: FMOD limita las instancias de cada evento).
- **`ia.py`:** los espacios de los valores pasan a `|`, porque partían rutas como `SFX/Enemy Sounds/...`.
- **Escena del póster:** el piloto va al botón 1252, pulsa X y espera a que termine la escena interactiva «linger». Al acabar, el guion pone `PosterGazed` y suelta al Popper entre los cubos del virus.
- **Archivos nuevos para la consola:** `IA3.txt` y `Sonidos7.txt`, porque la consola no deja sobrescribir. `juego.sh` tiene un modo `ia` que sube los dos y los sonidos que falten.
- **En el PC:** la escena del póster dura 37,9 s y el Popper cae en 15,2 s (Red pasa de 72 a 62). 0 errores de guion.- **Prueba 72 (.48):** todo bien hasta EnemyG, donde dos Speeder se quedaron atascados con una pared entre ellos y Red. El PATHFIND antiguo solo se desviaba ±0,6 o ±1,2 rad, y el piloto iba en línea recta.
- **Camino propio (`iaCamino`):** búsqueda en anchura por una rejilla de celdas de 32 (ventana de 73×73) alrededor de la unidad. Una celda está libre si `empuje()` no empuja su centro, y en diagonal no se cortan esquinas. Solo se usa cuando no hay línea libre, rehecha cada 0,5 s, y la unidad va al punto más lejano del camino que ve. El piloto usa la misma búsqueda. Es código propio: no reutiliza el A* de `motor.cpp`, que está muy pegado al decompilado.
- **Prueba 73 (.48):** todo el recorrido hasta matar al Popper, con 0 errores de guion, 60 fps y ningún fotograma lento. EnemyO acaba en 20,3 s, EnemyG en 11,4 s (Red 64), la escena del póster dura 37,1 s y el Popper cae en 15,1 s (Red 54). Los sonidos del Speeder y del Popper suenan. Faltaba subir la música TheSpine (4 pistas), que ya está subida.

## Prueba 74 (y en el PC): el Demolisher

- **IA por datos para unidades que saltan** (arma SELF con `SelfUpwardVelocity`): el salto, la caída con la gravedad de sus datos, la onda al tocar el suelo (`OnTouchdownWeapon`), la espera entre saltos según la distancia (`DistanceCooldownModifier`) y el empuje al tocar a Red (`CollisionWeapon`). En el aire se dibuja con el gráfico del arma (`DemolisherDown`). Todo con código propio, a partir de los XML. Del decompilado solo se han consultado tres datos sueltos: la gravedad por defecto (1024), que el salto es solo vertical y cómo afecta la distancia a la espera.
- **Línea libre y vista, separadas:** el Demolisher no exige línea de visión para fijar objetivo, pero sí necesita rodear paredes. La línea libre se calcula siempre y decide el camino; la vista solo cuenta para fijar objetivo si la unidad tiene `RequiresLoS`.
- **Arranque de prueba de la pelea final:** el camino hasta ella (pasillo, artefacto del virus, poder Blink y puerta 974) todavía no está. Con CUADRADO en lugar de TRIÁNGULO, el piloto pasa la intro, llama a `EndFightRevealPan()` del guion original y coloca a Red en 40608 con Teleport (el guion la lleva con Move, invisible y sin chocar, y eso aún no está para el jugador). En el PC se lanza con `PILOTO=demolisher bash pc.sh`; en la consola, con `PRUEBA=demolisher` en `juego.sh`.
- **Datos nuevos:** `fx.py` añade el gráfico del arma de caída y su detonación (`DemolisherUp`, `DemolisherAoE`) y `sonidos.py` añade los sonidos de las armas de caída y de choque (`DemolisherShockwave`). Para la consola son `Fx_Welcome01h.bin` y `Sonidos8.txt` (modo `demolisher` de `juego.sh`).
- **En el PC:** EnemyN (Demolisher y Suppressor) acaba en 34,8 s con Red a 76, y 0 errores de guion. El recorrido normal sigue igual hasta el Popper.
- **Prueba 74 (.48):** con el arranque de prueba, EnemyN acaba en 34,6 s con Red a 76, 0 errores de guion, 60 fps y ningún fotograma lento. El Demolisher salta y la onda y su sonido están en la consola. El primer intento falló antes de empezar porque `juego.sh` se había quedado con saltos de línea de Windows (CRLF) tras editarlo con Python; ya está corregido.

## Prueba 75 (y en el PC): Spark() y Blink

- **`poderes.cpp` (código propio, a partir de PlayerWeapons y de los proyectiles en `IA.txt`):**
  - Spark() (ClusterbombGP) va en TRIÁNGULO cuando la carta está jugada. Apunta con el fijado de Crash (AutoLockRange 350, arco 62) y lanza un proyectil recto (3000/s, alcance 300) que estalla en el objetivo (DetonateAtTarget).
  - La explosión hace 20 de daño en una elipse de 200 (Y ×0,75) y suelta 7 bombitas en círculo, de 40 de daño en 125, sin repetir víctima (NoDamageOverlap).
  - Red queda quieta 0,45 s y Spark() se recarga en 0,73 s. Suenan el disparo y la explosión, y se dispara `OnWeaponFired ClusterbombGP`.
  - Blink va en CÍRCULO: un salto de 350 en la dirección del mando que para en las paredes, con `BlinkTrail` al salir y `BlinkSpawner` al llegar. Aparta a las unidades a menos de 150 (ImpactVelocity 400) y se recarga en 0,75 s.
  - Animaciones de Red: `MuseQuickCast` del vídeo de ataque y `MuseBlinkFireFast` → `MuseBlinkReturnToIdle` del vídeo nuevo `MuseBlink` (32 ángulos × 130, 21 MB; cabe en la memoria de la Vita).
  - APROXIMADO: el vuelo de las bombitas (0,5 s con subida 400), lo que dura el salto de Blink (0,1 s) y el apartado al llegar (0,15 s).
- **Cosas del motor que faltaban (salieron al llevar al piloto por el tramo):**
  - `GetGroupName`: CombatScripts lo usa al morir una unidad para saber qué pelea acaba. Sin él, `combatModeOffEnemyO` nunca llegaba y el cubo de la carta no subía.
  - `Destroy` ya dispara los `OnDestroy`; `Delete` no. El artefacto del virus depende de ello: `ContraptionComplete` → `OnDestroy 50831` → el cuerpo 50776 se hace usable.
  - `RunLua`: ejecuta texto Lua tras su retraso. zSceneChanger lo usa para avisar de que la cámara de la pelea final está lista (`EndFightRevealPan`).
  - En zSceneChanger, `if not nextCameraTransition == "scripted"` siempre es falso en Lua, y nadie devolvía el mando tras el pasillo. Al cargar se lee como `~=`, que es lo que pretende (APROXIMADO: cómo lo hace el original no está en los guiones).
  - Alcance de uso: el borde de Red pasa de +24 a +40 (APROXIMADO). El candado 40162 está metido en la pared y quedaba a 148 de un alcance de 144. Del decompilado solo se ha consultado un dato suelto: el uso se mide hasta el punto de uso de la cosa.
- **Datos nuevos:**
  - `fx.py` añade los gráficos de las dos funciones (las de su arma y sus proyectiles, también los que sueltan al estallar) y el `CardCube` que el guion pasa a `Riser(...)`.
  - `sonidos.py` añade sus sonidos, con alias aproximados (`ClusterbombPrimary`, `ClusterbombSecondary`, `BlinkFire`).
  - Para la consola: `Fx_Welcome01i.bin`, `Sonidos9.txt`, `MuseBlink.vta` y `AnimsPoderes.txt` (modo `poderes` de `juego.sh`).
- **Piloto:**
  - Tras EnemyO va al cuerpo 50775 y lo usa (fase 15).
  - En las peleas lanza un Spark() cada 3 s.
  - Tras el Popper (fase 16) recorre el candado 40162, el pasillo y el artefacto (pulsa el candado 50827 hasta la salida de emergencia). Luego usa el cuerpo 50776, hace dos Blink de prueba, cruza la puerta 974 y pasa a la pelea final (fase 14).
  - Con paredes en medio anda por el camino de la rejilla (`pilotoHacia`).
- **En el PC, todo Welcome01 de una vez y con 0 errores de guion:**
  - Spark() se consigue a los 19,7 s de acabar EnemyO (`PlayCard ClusterbombGP`) y golpea 44 veces (Speeder, Popper y Demolisher).
  - El pasillo llega a los 11,5 s, el artefacto se resuelve a los 36,4 s y Blink se consigue a los 14,4 s. Los dos Blink saltan 350 cada uno.
  - La puerta 974 lleva a la pelea final, y EnemyN acaba en 38,5 s con Red a 40.
- **Prueba 75 (.48, modo `poderes`):**
  - El piloto recorre todo Welcome01 igual que en el PC, con 0 errores de guion: Spark() a los 19,8 s de EnemyO, el pasillo a los 11,5 s, el artefacto a los 36,3 s, Blink a los 14,4 s, los dos saltos de 350 y la puerta 974. EnemyN acaba en 38,2 s con Red a 36.
  - Los fotogramas van a 16,7 ms de media y hay muy pocos lentos: 0 en 69 de los 80 informes, y 1 o 2 en el resto.
  - Con `MuseBlink` cargado (20,8 MB), el montón queda en 71,8 de 112 MB.
  - Faltan en la consola dos ambientes (`WindyRooftopAmbience`, `InteriorAmbience1`) y las pistas de TheSpine; hay que subirlos.

## Prueba 76 (y en el PC): Spark() y Blink en Turn()

- **Al planear:** TRIÁNGULO graba un Spark() en el punto del camino, apuntado con el fijado (cuesta su `StaminaCost`, 20). CÍRCULO graba un Blink (10) y el fantasma salta ya hasta donde llegaría, parando en las paredes (`CanFireWhilePlanning`). El salto queda como un punto más del camino y no gasta barra por distancia.
- Deshacer (L) quita el último, Blink incluido, y devuelve al fantasma a donde estaba. Se dispara `OnFocusAttack` con el nombre del arma (`ClusterbombGP`, `Blink`), y los controles `Attack3` y `Attack4` se respetan (ToggleControl).
- **Al ejecutar:** cada uno sale en su punto. Spark() lanza su proyectil con el mundo a la velocidad de Turn(); Blink lleva a Red con su salto y el camino sigue desde donde llega. El siguiente paso espera a que acabe la animación o el salto.
- **Piloto:** en las peleas del Popper y del Demolisher abre Turn() cada 6 s si tiene Spark(). Planea un Blink si el enemigo está a más de 300 (el primero de la pelea final aunque esté más cerca, para probarlo), luego un Crash y un Spark().
- **En el PC:** 8 turnos y 16 ataques planeados. Un Spark() planeado golpea al Popper al ejecutar. En la pelea final, el Blink planeado salta 350, de (36220, 12765) a (36499, 12553), y le sigue el Spark() del mismo turno. EnemyN acaba en 47,2 s con Red a 42, con 0 errores de guion.
- **Prueba 76 (.48):**
  - 7 turnos y 14 ataques planeados. El Spark() planeado sale en las peleas del Popper y del Demolisher.
  - El Blink planeado de la pelea final salta 350, de (35658, 12604) a (35976, 12751).
  - EnemyN acaba en 43,5 s con Red a 27, con 0 errores de guion. En 81 de los 87 informes no hay ningún fotograma lento, y en el resto, 4 como mucho.
  - El final del script se cortó porque `juego.sh` se editó mientras la prueba corría (bash lee el script sobre la marcha) y el registro hubo que bajarlo a mano. No hay que tocar `juego.sh` con una prueba en marcha.

## Prueba 77 (y en el PC): iconos de las ranuras 3 y 4

- `hud.py` saca dos iconos más de la copia del jugador: `power_clusterbomb01`, el icono del arma `Clusterbomb` de la que sale ClusterbombGP, y `power_blink_01`, el de Blink. El paquete pasa a `Hud2.bin` (la consola no deja sobrescribir; modo `iconos` de `juego.sh`).
- La ranura 3 (TRIÁNGULO) muestra Spark() y la 4 (CÍRCULO) muestra Blink en cuanto se tiene la carta, con el mismo marco que Crash y Breach.
- El icono sale gris si no se puede usar: armas apagadas, control desactivado (`Attack3`, `Attack4`), recargándose en tiempo real o, al planear, sin barra para su coste. Los enfriamientos están ahora en `poderes.cpp` para que la interfaz los vea.
- **En el PC:** con las capturas cada 3 s, tras conseguir Blink se ven los cuatro iconos.
- **Prueba 77 (.48):** se ven los cuatro iconos. Todo Welcome01 sigue igual: EnemyN acaba en 42,6 s con Red a 27, con 0 errores de guion.

## Prueba 78 (y en el PC): la mejora del Transistor

- **Cómo es en los guiones del juego:**
  - Al acabar la pelea final, la XP pasa de 100 (`xpPerLevel`): sube el nivel y `CheckLevelUp` → `GrantLevelCards` manda a la tienda las cartas del nivel 2 (`Hide` y `Jumper`, es decir, Mask() y Bounce()) y deja `STORE_CHOICES` en 2.
  - Luego `LevelUpPresentation` abre `CardBuyScreen` sin esperar y sigue con su fundido. En el original los menús paran el juego.
  - `HandScreen` se abre al usar un punto de acceso (`Sockets`, `CheckSocket`); el 40247 está junto a la pelea final.
- **`mejora.cpp` (código propio):**
  - `SendCardToStore` llena la tienda.
  - `OpenMenu`, `ExitMenu` y `SetMenuOptions` de `CardBuyScreen` y `HandScreen` llegan aquí desde la terminal.
  - Mientras uno está abierto, el reloj de los guiones, el mundo y Turn() se paran.
  - `CardBuyScreen`: título y subtítulo del guion (con el paso, 1/2 o 2/2) y la lista de cartas con su icono y su nombre, sacados de la copia del jugador. ARRIBA/ABAJO elige y X toma. Al tomar las que tocan se cierra y se dispara `OnMenuClosed`.
  - Las cartas tomadas quedan guardadas: equiparlas espera a que Bounce() y Mask() estén hechas.
  - `HandScreen` mínima: las cuatro ranuras y las funciones guardadas. CÍRCULO la cierra.
- **Datos:** `hud.py` saca también el icono de cada función de Red (17, de `GUI\Icons\Powers`) y escribe `Cartas.txt` (carta → icono). Para la consola: `Hud3.bin` y `Cartas.txt` (modo `mejora` de `juego.sh`).
- **Piloto (fase 17):** después de EnemyN espera la mejora, pulsa X en `CardBuyScreen` (y CÍRCULO si se abre `HandScreen`) y lo apunta todo.
- **En el PC:** 6 s después de la pelea llegan `Hide` y `Jumper` a la tienda y se abre `CardBuyScreen`, con «se eligen 2». El piloto toma las dos y el menú se cierra. Red recupera el mando y quedan guardadas Mask() y Bounce(). 0 errores de guion. Detalle pendiente: un subtítulo del guion se ve por detrás del menú.
- **Prueba 78 (.48, modo `mejora`):** igual que en el PC: la tienda recibe `Hide` y `Jumper`, `CardBuyScreen` se abre una vez, el piloto toma las dos y quedan guardadas. 0 errores de guion. En 79 de los 86 informes no hay ningún fotograma lento, y en el resto, 2 como mucho.

## Prueba 79 (y en el PC): la salida del mapa

- **Cómo es en los guiones del juego:**
  1. Tras la mejora, el punto de acceso 40247 pone `TransistorUpgraded` y abre `HandScreen`.
  2. Con esa bandera, el candado 40496 lanza la pelea EnemyP (3 Suppressor y un Demolisher).
  3. Al acabarla se hace usable el botón 40559, que lleva con un cambio de escena a la sala de la moto (40615).
  4. Usar la moto 40547 llama a `MapLoader("Cycle01")`: fundido, música fuera y `LoadMap`.
- **Lo que faltaba del motor:**
  - `LoadMap` lo define `Main.lua` en Lua y por dentro llama a `LoadMapInternal`, que es lo que se ha hecho aquí. Como el mapa siguiente (Cycle01) aún no está, solo apunta el fin de Welcome01 y la pantalla se queda en el fundido negro.
  - `HandScreen` (`mejora.cpp`) se abre y se cierra con el punto de acceso sin más cambios.
- **Piloto:**
  - Fase 17: tras la mejora usa 40247 (CÍRCULO cierra `HandScreen`) y 40496.
  - Fase 18: la pelea EnemyP, con la misma lógica que las demás (Turn() con Spark() y Blink incluidos).
  - Fase 19: el botón 40559, la sala de la moto y la moto.
- **En el PC, Welcome01 de principio a fin con 0 errores de guion:**
  - EnemyP acaba en 43,4 s con Red a 38.
  - La sala de la moto llega a los 9,6 s.
  - A los 13,8 s de acabar EnemyP llega `LoadMap Cycle01`, el fin del mapa.
- **Prueba 79 (.48):**
  - El piloto recorre Welcome01 de principio a fin igual que en el PC: EnemyN acaba en 38,8 s con Red a 28, EnemyP en 39,8 s con Red a 32, y la sala de la moto llega a los 9,8 s.
  - `LoadMap Cycle01` llega a los 13,9 s, con 0 errores de guion.
  - En 93 de los 106 informes no hay ningún fotograma lento, y en el resto, 2 como mucho.

## Prueba 80 (y en el PC): Bounce() y Mask()

- **Con datos de la copia del jugador** (`PlayerWeapons.xml`, en `IA.txt`; ahora `ia.py` exporta también los efectos de cada arma como líneas `F`, y se sube como `IA4.txt`):
  - **Bounce() (arma Jumper):** proyectil a 800/s con alcance 500 y daño 100. Salta hasta 5 veces al enemigo más cercano a menos de 450 (cada salto con ×0,5 de daño, ×0,9 de velocidad y ×0,8 de tamaño). Red se queda quieta 1,45 s, recarga en 1,52 s y en Turn() cuesta 35.
  - **Mask() (arma Hide):** el efecto `HideStealth`. Red queda oculta 6,25 s, dibujada con un 80 % menos de opacidad, y los enemigos dejan de verla (también la IA por datos). Se acaba al atacar, y el golpe siguiente es crítico. La recarga, de 10 s, empieza al acabar. En Turn() cuesta 20 y solo una vez por turno.
- **La mano:** cada ranura (X, CUADRADO, TRIÁNGULO, CÍRCULO) lleva una función cualquiera. Los botones, los controles `Attack1`–`Attack4` de los guiones, el HUD y Turn() siguen a la ranura, no al arma.
  - En la HandScreen, IZQUIERDA/DERECHA eligen la ranura, ARRIBA/ABAJO la función guardada y X la pone; la que estaba pasa a guardadas y se dispara `OnCardPlayed`.
  - El límite es la memoria: el contador `SUPPLY` de los guiones (16 en Welcome01) frente al `Cost` de cada arma.
- **Datos nuevos:**
  - Gráficos del arma y del proyectil en `Fx_Welcome01j.bin`.
  - Sonidos en `Sonidos10.txt`, con los alias JumperFire, HideFire y HideStealth_LP.
- **APROXIMADO:**
  - Bounce() usa la animación de Spark(); la suya (`MusePostAttackDisable`) es otro vídeo y gastaría memoria.
  - El proyectil persigue a su objetivo.
  - El rebote y el crítico suenan con JumperRicco y HideBackStab, que no tienen evento en los datos.
  - El crítico multiplica ×2.
  - El ambiente de Mask() suena una vez, no en bucle.
  - Falta la nube `StealthCloudSpawner`, que no está en los datos convertidos.
- **Piloto:**
  - En la HandScreen pone Bounce() en TRIÁNGULO (en lugar de Spark()) y Mask() en CUADRADO (en lugar de Breach).
  - En la pelea EnemyP lanza Mask() al acercarse y Bounce() cada 3 s.
  - En Turn() planea un Mask() y un Bounce().
- **En el PC:**
  - Mano final Crash / Mask / Bounce / Blink, con 7 de 16 de memoria.
  - 4 Bounce() con 11 rebotes, 3 Mask() y 3 críticos.
  - EnemyP acaba en 24,0 s (antes, 43,4 s).
  - `LoadMap Cycle01` y 0 errores de guion.

## Piezas finales (pruebas 81 y 82 en la .48)

La prueba 80 en la .48 no llegó a lanzarse: falló la subida de `Fx_Welcome01k.bin` (la red de la consola perdía paquetes). Lo de esta sección se hizo en el PC y luego se vio en la .48 (pruebas 81 y 82, al final).

- **`mundo.cpp`, nuevo:**
  - **Voces en cola.** Cada frase respeta su `Queue`: sin nada se pierde si Red ya habla, `Always` espera su turno e `Interrupt` corta la que suena. Al acabar una frase se lanzan sus `OnSoundComplete` y se despierta a los hilos que la esperan. Así se encadenan los diálogos (71 frases completas en el recorrido; solo se pierden las 5 que el guion manda sin cola mientras Red habla). También `PlaySpeechNow`, `StopSpeech`, `PauseSpeech`/`ResumeSpeech` y `StopSound`.
  - **Música por capas:** `SetSoundCueValue` sube y baja batería, voces, tarareo, guitarra y teclados. `Pause` baja la música con la terminal abierta. Al planear un Turn() la música y el ambiente pasan por un filtro de graves.
  - **Curas de guion** (`FireWeapon` InvisibleHeal, InvisibleHealSmooth, InvisibleStaminaRecover) y `SetInvulnerable`/`SetVulnerable` sobre Red.
  - **`OnDamaged` y `OnHealed` por fracción de vida**, `OnHit` con `RequiredWeapon` y `AddTriggerThings`/`RemoveTriggerThings`.
  - **Resumen al acabar cada pelea** (`DisplayWorldText`, `RemoveWorldText`): título, zona, retratos de los enemigos con su marca, barra de experiencia y el porcentaje que sube solo. El fondo es el vídeo original (CombatOverIn/Out).
  - **Paredes de la arena** (`GetEnclosingMapArea`, `CreateAreaWalls`, `DestroyAreaWalls`) con las zonas del mapa (`arenas.py`, `Arenas.txt`). Red no las cruza. Se dibujan como una línea verde con dos trazos que la recorren (APROXIMADO). `AddToGroup` también mueve zonas (la emboscada pasa 40301 a CombatArenas).
  - `ShakeScreen` (temblor de cámara) y `AdjustFrame` (marco de color), ambos APROXIMADO; `GetHealthFraction`, `GetIds`, `GetCurrentTargetId`, `GetWeaponDataValue`, `IsHatchedFromEgg`.
- **`videoui.h` y `videoui.py`:** vídeos de la interfaz en DXT5 con LZ4, a la mitad de imágenes (recorte del port), 11,4 MB en memoria. Fondos de la terminal (arranque, contenido, noticias A y B, resultados, apagado) y del resumen de pelea.
- **Terminal:** fondo de vídeo, imagen de cabecera y de noticia (Terminal_FashionWeek, Terminal_MascotLogo), marquesina de titulares y sonidos de menú. El piloto lee las noticias (40281) antes que el tiempo (40280). Si va al revés, al pasar junto a 40309 empieza la emboscada y las terminales se apagan hasta acabarla, como en el juego.
- **Mask():** su ambiente suena en bucle hasta que se acaba, y deja la nube `StealthCloud` cada 0,2 s.
- **Sonido:** `paquete_son.py` junta en `Paquete11.pak` los 487 sonidos que aún no estaban sueltos en la consola (49,7 MB, un solo archivo que subir). `Sonidos11.txt`: 951 eventos, con los de la terminal y las voces comunes.
- **Datos nuevos para la .48** (`juego.sh N hito7`): `Sonidos11.txt`, `Paquete11.pak`, `Fx_Welcome01l.bin` (121 animaciones, 21,5 MB), `Arenas.txt` y `VidUI.bin`.
- **En el PC:**
  - Welcome01 de principio a fin con el piloto, hasta `LoadMap Cycle01`, con 0 errores de guion.
  - Las dos terminales, la emboscada, el artefacto del virus resuelto con Turn() en 7,3 s, Blink, la mejora y la salida.
  - 7 zonas cerradas, 20 vídeos y 63 textos de resumen.
- **Prueba 81 en la .48:** la subida de 82 MB llegó entera. El piloto llegó hasta la mejora del Transistor y se quedó en el candado 40496. Causa: la consola no tenía `port3/hud/IA4.txt` (el modo `hito7` no la subía), y sin ella Hide, Jumper y Blink salían sin datos y la memoria marcaba 0. `juego.sh` tiene ahora el modo `ia4`, que sube solo ese archivo.
- **Prueba 82 en la .48 (`juego.sh 82 ia4`): Welcome01 de principio a fin, hasta `LoadMap Cycle01`.**
  - 0 errores de guion (9802 disparados).
  - 60 fps: la media es de 16,68 ms en 108 de los 112 informes y nunca pasa de 16,8 ms. Hay 207 fotogramas lentos sueltos en todo el recorrido; el peor, de 41 ms, al pasar por las terminales y la emboscada. Tras usar Turn() hay algunos de 20 a 27 ms en los que el tiempo se va antes de mover a Red (quizá la búsqueda de camino del piloto; sin mirar).
  - Memoria: el montón usa 70 de 112 MB; quedan 66,5 MB de VRAM y 158,6 MB de RAM para GL.
  - Se ven las dos terminales con su vídeo, cabecera e imagen de noticia, seis resúmenes de pelea con su vídeo y las paredes de la arena. Turn() resuelve el artefacto del virus y llegan Blink, la mejora (memoria 7 de 16), la pelea de EnemyP y la salida.
  - Voces: 75 frases completas y 2 perdidas (de las que el guion manda sin cola).
- **Sin comprobar:**
  - Que se juegue bien a mano (solo lo ha recorrido el piloto).
  - El alfa de los vídeos de la interfaz: en las capturas de la consola se ve bien, pero no se ha visto en movimiento.
  - Que la animación `MuseCombatOverIntro` tenga datos.
- **Pendiente:** el desenfoque radial (`AdjustRadialBlur*`, recorte), `SetScale` solo en parte, y las ranuras de mejora y las pasivas (no hay pasivas hasta el nivel 5).

## Reescritura sin el decompilado (antes de publicar el código)

Antes de subir el código al repositorio público se rehicieron con código propio las partes antiguas que seguían de cerca el motor decompilado:

- **`motor.cpp` (prueba 5b, «trozo del motor traducido») desaparece.** Lo que el juego usaba de él (la carga de los obstáculos del mapa) pasa a `mapa.h`:
  - lee el archivo de `mapas.py` saltándose los registros de dibujo;
  - reparte los polígonos en una rejilla de cubos propia (`Mapa::cerca`).
  - El A* y la prueba de dibujo del original ya no están: el juego usa `iaCamino` (propio) y el dibujo de `escena.cpp`.
- **`choque.h`, nuevo:**
  - la salida mínima de un polígono convexo por ejes separadores;
  - `mueve()` avanza en pasos de 8 y, tras cada paso, saca a Red de lo que pise (hasta 3 vueltas, cada una de 12 como mucho). Antes eran pasos de 16 con el empuje recortado al paso, como el original.
- **`turn.cpp`, núcleo nuevo:**
  - lo planeado es una sola lista de pasos (puntos y acciones);
  - L quita la última acción y lo andado después;
  - la ejecución recorre la lista;
  - la interfaz lee el gasto de cada paso (`turnoGastoEj`). Ahora cada acción enseña su coste y nombre reales (antes, todo lo que no era Crash salía como Breach).
- **Comentarios:** se quitan las citas de clases y métodos del original. Quedan solo los nombres de los datos (XML) y de los eventos de guion, que son del juego del usuario y no código.
- **En el PC:**
  - Welcome01 de principio a fin con el piloto: EnemyN en 47,5 s, EnemyP en 35,5 s y `LoadMap Cycle01`.
  - 0 errores de guion; 11 Turn(), 25 acciones planeadas y un deshacer.
