# Hito 2: Red completa y plan para los guiones (8-12-2026)

## Hecho y comprobado en la Vita (.48)
- **Animación de espera (`MuseFidget`):** 16 direcciones, 60 imágenes a 30 por segundo, sin bucle. Sigue la regla de `PlayerUnit`: en reposo, pasados 7–9 s y con la dirección de reposo par, juega la espera y vuelve al reposo; moverse la corta. Verificado en el registro: saltó una vez en los primeros 10 s quieta. En las capturas pequeñas apenas se distingue del reposo.
- Memoria con las cuatro animaciones: montón 34 MB de 112. Sigue a 60 fps, sin fotogramas lentos.
- Datos nuevos en la consola: `ux0:data/transistor_poc/port1/MuseFidget.vta`. Prueba: `poc/espera.sh N [datos]`.

## Descartado
- **Sombra de Red:** el original no le pone calcomanía (`Life Decal="null"` en `_PlayerUnit`). La sombra ya viene en sus vídeos.

## Siguiente hito: conectar los guiones (grande)
Welcome01 tiene unas 10 500 líneas de guion en 4 archivos, con 715 disparadores. Los más usados en el mapa: OnLoad 81, OnUsed 59, OnDestroy 37, OnFlagTrue 25 y OnPlayerDistance 24. La intro (`WelcomeIntroductionScripts.txt`) es la escena en la que Red recoge el Transistor.

Funciones del motor más usadas, por orden: RemoveTrigger, PlaySpeech, SetOpacity, SetFlagTrue, AddCustomInfo, PlaySound, LockCamera, Activate, AdjustFullscreenBloom, RemoveCustomInfo, UseableOff, PlayAnimation, Move, Rumble, SetPlayerProperty, Teleport, DisplayInfoPanelText, DisableInput/EnableInput, PlayOverheadAnimation, StopAnimation, SetUnitProperty, Delete, AdjustZoom…

Orden propuesto:
1. Ids de objetos y unidades en `escena.py`/`mapas.py` (los guiones se refieren a ellos por Id y nombre) y estado por objeto: visible, opacidad, color, activo.
2. Enlazar `guion.c` con el juego: OnLoad/OnAnyLoad al cargar, `update` por fotograma, banderas, temporizadores y OnPlayerDistance/OnPlayerMoved con la posición real de Red.
3. Primeras funciones de verdad: SetOpacity, Activate/Delete/Destroy, SetFlag*, Teleport, LockCamera/AdjustZoom, DisableInput/EnableInput, PlayAnimation/StopAnimation para Red.
4. Después, el sonido (PlaySpeech/PlaySound/PlayMusic con el `audio.c` de la prueba 4), el texto en pantalla y el uso de objetos (OnUsed con un botón).
