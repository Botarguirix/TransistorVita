# Hito 5 · Turn() (detalle)

El objetivo es la segunda pelea de Welcome01, contra EnemyL: tres Suppressors, 50241–50243. El tutorial guiado del original te hace planear con Turn() y después ejecutar. Cuenta como hecho cuando el piloto lo pasa en la Vita y el usuario lo juega a mano.

## Cómo funciona en el original

Fuentes: el código decompilado (en el scratchpad, `decomp/`: `Player.cs`, `PlayerUnit.cs`, `Unit.cs`, `RecordedPath.cs`, `UnitManager.cs`) y los datos de tu copia (`PlayerUnits.xml`, `PlayerWeapons.xml`).

- **Fases** (`Player.nextFocusPhase`): NONE → PLANNING → EXECUTING → RECOVERING → NONE. Cada cambio dispara en el guion los eventos OnFocusBegin, OnFocusExecute, OnRecoveryBegin y OnFocusRecovered.
- **Planear:** el mundo se para, y los enemigos reciben un tiempo de 0 (`UnitManager`). Lo que se mueve es un «fantasma» de Red, el PlanningPlayer, que se maneja como Red.
  - Graba sus posiciones (`RecordedPath`, hasta 10 000) y sus ataques, cada uno con su objetivo y su coste.
  - Andar gasta 0,05625 de barra por píxel (`StaminaMoveCost`). Crash cuesta 20 (`StaminaCost`). La barra tiene 100 (`MaxStamina`).
  - Cuando la barra se acaba, ya no se puede andar ni atacar. El guion recibe OnStaminaEmpty y la barra destella.
  - Deshacer (L) quita el último ataque y devuelve su coste, o el camino entero si no hay ataques (`partialUndo`), y dispara OnFocusUndo. Cada ataque dispara OnFocusAttack.
- **Ejecutar:** Red repite el camino punto a punto, a 40 veces su velocidad (`FocusSpeedBoost`), y lanza cada ataque al llegar a su punto. El resto del mundo va a cámara lenta (`FocusSimulationMoveSlow` 0,15).
  - Los enemigos cambian su objetivo por un «señuelo» que se queda donde estaba Red (`FocusExecuteDecoy`).
  - Acaba cuando se termina el camino (`onExecuteEnd`).
- **Recuperar:** la barra se rellena a 30 por segundo (`CompleteStaminaRegen`) tras 1,5 s (`ReloadStaminaRegenDelay`). Hasta que está llena, Red no puede atacar (ni volver a usar Turn()) y anda más despacio (`FocusSpeedDrain`).
- **Último aliento:** si Red fuera a quedarse a 0 de vida y puede usar Turn(), se queda con `LastStandHealth` y Turn() empieza solo.
- **Botones** (`Controls.cs`): Turn() = gatillo derecho (R en la Vita); Deshacer = gatillo izquierdo (L).

## Qué pide el guion de Welcome01

`Welcome01.scripts` + `WelcomeFocusTutorialScripts.txt` + `FocusScripts.txt`, que `guiones.py` ya junta.

- El guion enciende Turn() solo, a tiempo con la voz (ToggleFocus), y lleva el tutorial guiado (`FocusTutorialStepper`):
  1. andar hasta los puntos marcados (`FocusMovePoints`, OnPlayerDistanceAny < 55);
  2. atacar planeando (OnFocusAttack);
  3. avisa si te sales o si la barra no llega (GetStamina, GetClosest).
- Al ejecutar, manda a los tres Suppressors (`GoEnemy`).
- **Eventos que le faltan a nuestro motor:**
  - OnFocusBegin, OnFocusExecute, OnFocusAttack, OnFocusUndo;
  - OnRecoveryBegin, OnFocusRecovered;
  - OnWeaponFired, OnCardPlayed;
  - OnControlPressed, OnKeyPressed (solo PC), OnSpawn.
- **Funciones que faltan:**
  - de Turn(): EnableFocus, DisableFocus, ToggleFocus, GetStamina;
  - LockAttackTarget, SetReticleSlot, GetCurrentTargetId;
  - DisplayInfoPanelText, ToggleCustomInfo.
- **Cosas que solo ve el fantasma:** VisibleInPlanning (los cubos) y PauseForPlanning (Activate).

## Tareas

| # | Tarea | Estado |
|---|---|---|
| 5.1 | Máquina de fases, barra (stamina) y botones R/L; el atajo de pruebas L+R pasa a L+R+SELECT (`turn.cpp`) | ✅ prueba 44 (47 turnos seguidos sin fallo) |
| 5.2 | Planear: mundo parado, fantasma con los mandos de Red (la Red de verdad se queda con su imagen en una textura propia), camino grabado, coste por píxel, barra vacía | ✅ prueba 44 |
| 5.3 | Ataques planeados: Crash (X, 20) y Breach (CUADRADO, 42), con apuntado; Deshacer con L | ✅ el tutorial planea un Crash y un Breach; Deshacer probado en la 48 (quita el ataque y devuelve la barra) |
| 5.4 | Ejecutar a 40 veces la velocidad, con cada ataque en su punto; mundo a 0,15 | ✅ (aproximado: el ataque sale al instante, sin animarse a 6 veces la velocidad). Falta el señuelo |
| 5.5 | Recuperar: relleno a 30/s tras 1,5 s, sin atacar hasta que esté llena | ✅ prueba 44 |
| 5.6 | Eventos y funciones de guion. Eventos: OnFocusBegin, OnFocusAttack (con el nombre del arma: Slam o Snipe), OnFocusUndo, OnFocusExecute, OnRecoveryBegin, OnFocusRecovered, OnStaminaEmpty, OnWeaponFired (con `triggerArgs.name`), OnCardPlayed, OnControlPressed y OnSpawn (al activarse una unidad o nacer de un huevo). Funciones: EnableFocus, DisableFocus, ToggleFocus, GetStamina, ToggleControl, GetClosest, AddToGroup/RemoveFromGroup, GetHealthFraction, LockAttackTarget, SetThingProperty (VisibleInPlanning), DisplayInfoPanelText (panel de ayuda abajo), ToggleCustomInfo y SetReticleSlot (vacía: el apuntado de la Vita es automático) | ✅ prueba 50: 2009 disparos de guion, 0 errores; el panel «R para ejecutar el plan» se ve en las capturas |
| 5.7 | Aspecto de Turn(): mundo algo más oscuro, cuadrícula de puntos cian (DotGridComponent, 41,253,207) alrededor de donde empezó el turno, camino grabado en puntos, vista previa de cada ataque (Crash, su barrido; Breach, su línea de 800). La Red que se queda va al 40 % (FocusOpacity) y la que se mueve, entera. VisibleInPlanning (SetThingProperty) esconde esas cosas mientras se planea. Sonidos FocusBegin, FocusAction, FocusUndo, FocusExecute, FocusRecovering, CannotFocus y FocusReady | ✅ se ve en las capturas de la 48 (aproximado: la cuadrícula del original sigue el contorno de la zona y aquí es cuadrada) |
| 5.8 | Último aliento (LifeComponent.ShouldLastStand + PlayerUnit.onLastStand): si un golpe deja a Red a 1 o menos y se puede usar Turn(), se queda en 1 y Turn() empieza solo. Con `Limiter_NoAutoFocus` se queda en 1 sin Turn() | ✅ prueba 48: golpe de 64 con 59 de vida → 1 de vida y fase PLANNING |
| 5.9 | Piloto: hacer el tutorial de EnemyL (andar, atacar, ejecutar) y acabar la pelea. Fuera del tutorial: va a por lo vivo más cercano (los huevos del suelo primero), rodea paredes como la fase 1, Turn() cuando hay un enemigo a menos de 450 (acercarse, Crash, Breach si llega la barra, ejecutar) y Crash en tiempo real | ✅ pruebas 45 y 46: EnemyL acabado en 40,8 s, con 6 turnos y 12 ataques planeados; Red acaba con 63/100 |
| 5.10 | Breach (Snipe, CUADRADO): carga 1,1 s, 100 de daño, 800 de alcance, lo atraviesa todo, sin aturdir. El tutorial lo pide en el paso 4 | ✅ atraviesa al Suppressor y a 6 columnas. Se dibuja con el rayo del Suppressor (falta SnipeProjectileA) |

## Prueba 44 (.48, con el piloto)

- La intro, la primera pelea y el cubo, igual que antes. El piloto usa 40161 y el guion enciende Turn() solo, a los 8,3 s.
- Tutorial guiado completo:
  1. el fantasma llega a los puntos;
  2. Crash planeado sobre 50241;
  3. el guion mueve al fantasma al segundo punto;
  4. Breach planeado (la barra queda en 16);
  5. R ejecuta, Red recupera y la barra vuelve a 100.
- Después, 47 turnos: mueren 50241 y 50243. La pelea no acaba por culpa del piloto (ver 5.9).
- 60 fps (el peor fotograma, 16,9 ms) y 0 errores de guion.
- **Sin comprobar:** jugarlo a mano; Deshacer; que se vea bien el fantasma (en las capturas no se distingue la fase); el último aliento (5.8, sin hacer).

## Pruebas 45 y 46 (.48, con el piloto)

- **La pelea de EnemyL se acaba**, en 40,8 s y con el mismo resultado en las dos pruebas: 6 turnos, 12 ataques planeados, 4 huevos recogidos; Red acaba con 63/100.
- **0 errores de guion en la 46.** En la 45 había uno, en CombatAudioScripts (OnFocusRecovered): el original pone `triggerArgs.PlayerIndex = 1` en los eventos de Turn(). Ahora cada disparo tiene su propio `triggerArgs` con PlayerIndex 1.
- **Sonidos que faltaban:** FocusReady (lo pide el guion), y la carga y el disparo de Breach (SnipeCharge, SnipeFire). Van en `Sonidos6.txt`.
- **60 fps:** el peor fotograma, 21,9 ms (uno suelto).

## Pruebas 47 y 48 (.48, con el piloto)

- **Último aliento:** al acabar EnemyL, el piloto da a Red un golpe de 64 con 59 de vida. Red se queda en 1 y Turn() empieza solo.
- **Deshacer:** el piloto planea un Crash y lo deshace; la barra vuelve y la pelea sigue.
- **El resto, igual que antes:** EnemyL acabado en 41,5 s (13 ataques planeados, 1 deshecho), 0 errores de guion, peor fotograma 21,2 ms.
- **El aspecto de planear se ve en las capturas:** cuadrícula cian, mundo más oscuro, la Red que se queda translúcida.

## Pruebas 49 y 50 (.48, con el piloto)

- **Señuelo** (FocusExecuteDecoy + stealTargeters): mientras Red ejecuta Turn() y medio segundo después, los enemigos apuntan a donde empezó el turno. Sus rayos solo dañan a Red si ella se cruza en su camino.
- **Animación a 6×:** Red anima a 6 veces la velocidad al ejecutar (40 × 0,15), como se mueve.
- **Botones en los textos:** las etiquetas del original se traducen a los de la Vita: {A1} → X, {A2} → Cuadrado, {A3} → Triángulo, {A4} → Círculo, {F} → R, {U} → L, {ST} → START, {I} → X. Las que no tienen botón en la Vita ({RB}, {LB}…) se quedan como están.
- **Errores de la prueba 49, arreglados en la 50:**
  - FocusScripts leía `triggerArgs.name` en OnWeaponFired y nosotros no lo pasábamos: 10 errores.
  - Un guion de depuración (DebugScripts) saltaba con cualquier ataque planeado porque OnFocusAttack no miraba el arma.
- **Prueba 50:** EnemyL acabado en 37,0 s; Deshacer y último aliento siguen bien; 0 errores de guion; peor fotograma 21,8 ms.

## Prueba 51 (.48, con el piloto)

- **Ataques al ejecutar:** cada ataque planeado hace su carga y su fuego a 6×, y Red espera en el camino hasta que acaba.
- **Breach con su imagen:** se dibuja con SnipeProjectileA (particle_spiky_01, girada con el disparo) y su rastro estirado; SnipeImpact en la boca. Tabla de efectos nueva: `Fx_Welcome01g.bin` (modo `fx`).
- **Resultado:** EnemyL acabado en 37,8 s; Deshacer y último aliento siguen bien; 0 errores de guion; peor fotograma 16,9 ms.
- **Sin comprobar en capturas:** el aspecto del proyectil de Breach y la espera de Red en el camino.
