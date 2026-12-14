# Hito 6 · Interfaz de combate y subtítulos (detalle)

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer · 🔶 en curso

El objetivo es que la pelea se vea y se lea como en el original, en español: vida de Red, barra de Turn(), ranuras de funciones y subtítulos de las voces.
Cuenta como hecho cuando se ve en las capturas de la .48 durante las peleas de EnemyI y EnemyL, a 60 fps.

## Cómo es en el original

Fuentes: `Content/Game/GUI/InGameUI.xml` (posiciones e imágenes, en coordenadas de 1920×1080), `HealthUI.cs`, `WeaponUI.cs`, `Subtitles.cs`, `InGameUI.cs`, `AudioManager.addSubtitle` y `Scripts/UIScripts.txt`.
En la Vita (960×544) todo va a la mitad.

- **Barra de Turn()** (`HealthUI`): arriba, centrada en (960, 90), de x 130 a 1790.
  - Fondo: la animación FocusBarBGLoop (aquí, su primer fotograma).
  - Por cada ataque planeado, un tramo «power» (`focus_bar_power_*`) del ancho de su coste, con el nombre del arma encima en mayúsculas (UbuntuMonoBold22; aquí la fuente pequeña).
  - Entre ataques, los tramos de andar (`focus_bar_walk_*`, con su icono si caben).
  - Lo que queda libre, `focus_bar_unused_*`. La barra se llena de derecha a izquierda (`FillBackwards`).
  - Al ejecutar, los tramos ya hechos desaparecen.
  - Al llenarse la barra, destello blanco.
- **Vida** (`WeaponUI.UpdateHealthBar`): abajo, centrada en (955, 875).
  - `HP_Bar_Fill_Hit` marca la vida que se acaba de perder (baja despacio).
  - `HP_Bar_Fill` es la vida real.
  - `HP_Bar_Front` es el marco; `HP_Bar_End_Glow` es el brillo en el extremo, de x 750 a 1140.
- **Ranuras** (`WeaponUI`): el panel `HUD_Back` en (960, 940) con cuatro ranuras en x −149, −48, +50, +149.
  - Cada una con su icono de botón (`HUD_Slot_Icon_Front_*`) y el icono de la función (`Icon` de `PlayerWeapons.xml`, a 0,39).
  - En la Vita, con la misma traducción de botones que los textos: ranura 1 = X (Crash), 2 = CUADRADO (Breach), 3 = TRIÁNGULO, 4 = CÍRCULO.
  - La función sin barra suficiente o sin poder atacar se ve gris (`canFire`).
- **Quién las enciende:** los guiones, con FadeUIComponent sobre tres grupos (`UIScripts.txt`):
  - `HpBarFill` (showHealthBar / hideHealthBar);
  - `WeaponPanel` y compañía (showWeaponBar / hideWeaponBar; WeaponsOn y WeaponsOff de CombatScripts);
  - `StaminaBar` (showFocusBar al empezar Turn(), hideFocusBar al recuperarse).
- **Subtítulos:** `Content/Subtitles/es/*.csv` (ID de la voz → línea). Al sonar una voz de `/VO/` se muestra su línea y se quita 0,5 s después de acabar.
  - Fila A: (960, 155), verde claro (0,9; 1; 0,8). La usa la voz del Transistor.
  - Fila B: (960, 235), naranja claro (1; 0,8; 0,7). La usan Royce, Red, Sybil y las voces de procedimiento.
  - RalewaySemiBold32 sobre la sombra `Subtitle_shadow`.

## Tareas

| # | Tarea | Estado |
|---|---|---|
| 6.1 | `hud.py`: saca de los paquetes de tu copia las imágenes de la interfaz (barra de Turn(), vida, panel, iconos de botones y de funciones, sombra de subtítulos) a `Hud.bin` ('HUD1': una página DXT5 y cada imagen con su tamaño en coordenadas de 1080) | ✅ 24 imágenes, 1 MB de VRAM |
| 6.2 | `subtitulos.py`: junta los CSV en español en `Subtitulos.es.txt` (ID, línea) | ✅ 2615 líneas (229 de Welcome01) |
| 6.3 | `hud.cpp`: carga `Hud.bin` y dibuja la vida, el panel con las ranuras y la barra de Turn() con sus tramos; sustituye las barras provisionales de `combate.cpp` y `turn.cpp`; el panel de ayuda sube a la altura del original (InfoPanel, y 710). Orden de WeaponUI: panel, vida y ranuras | ✅ pruebas 55 y 56 |
| 6.4 | FadeUIComponent con los grupos HpBarFill, WeaponPanel y StaminaBar (con su velocidad y retraso) | ✅ la vida y las ranuras salen con WeaponsOn; la barra, solo durante Turn() |
| 6.5 | Subtítulos: al empezar una voz de `/VO/`, su línea en la fila A o B; se quitan 0,5 s después de acabar, con fundido de 0,25 s | ✅ 9 subtítulos en la prueba 56 («Más cacharros de esos.», «¡Listo!», «Despejado.») |
| 6.6 | Prueba en la .48 con el piloto: capturas de la interfaz en EnemyI y EnemyL (planear, ejecutar, recuperar) y de los subtítulos de la intro; 60 fps | ✅ pruebas 55 y 56: 60 fps (16,68 ms de media), 0 errores de guion |

## Pruebas 52 a 56 (.48, con el piloto)

- **52 a 54, sin arrancar:** la instalación deja VitaShell abierto y, al lanzar el juego, la consola pregunta si cerrarlo. `juego.sh` daba la prueba por buena porque leía el registro viejo.
  - Ahora `juego.sh` comprueba que el juego está abierto.
  - Si no lo está, pulsa X, DERECHA y X (la primera X solo marca el botón) y lo vuelve a lanzar.
  - Además, baja el registro con un nombre nuevo cada vez.
- **55:** se ven la barra de Turn() por tramos (andar con su icono, «CRASH()», lo libre a la derecha), las ranuras con Crash y Breach y los subtítulos. La vida no salía porque el panel se dibujaba encima.
- **56:** con el orden de WeaponUI, la vida se ve: baja con los golpes, la vida perdida baja despacio y el brillo sigue al extremo.
- **Resultado:** EnemyL acabado en 37,8 s, 60 fps, 0 errores de guion.
- **Último aliento, bien:** Red se queda en 1 y Turn() empieza el fotograma siguiente (NONE → PLANNING), como en la 48. La línea del piloto dice «fase NONE, pide Turn 1» porque se escribe antes de que el bucle atienda la petición.
- **Sin comprobar:**
  - la fila B de subtítulos (Red, Royce y Sybil no hablan en esta parte);
  - el gris de las funciones que no se pueden usar, que en las capturas pequeñas apenas se distingue;
  - que se lea bien en la pantalla de la consola: lo juzga el usuario.

## Fuera de este hito
- Botones de ratón y pantalla táctil (PlanningButton, ExecuteButton, UndoButton): el original los muestra solo con ratón o pantalla táctil.
- Pasivas, mejoras, enfriamientos y ranuras quemadas («Overload»): llegan con las funciones que las usan.
- Velo rojo de las esquinas con poca vida (HealthShroud): se deja para después.
- Líneas que unen el tramo de cada ataque con su objetivo (ElbowLine).
