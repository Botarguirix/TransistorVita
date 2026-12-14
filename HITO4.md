# Hito 4 · La primera pelea (detalle)

Detalle técnico de lo hecho en el hito 4. El estado general y los hitos siguientes están en [ROADMAP.md](ROADMAP.md).

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⚠️ sin confirmar · ⬜ por hacer

**Qué es la primera pelea (según el guion de Welcome01):** el grupo EnemyI, el Suppressor del tutorial.
1. Primer golpe: la pista de Crash desaparece y GoEnemies lo despierta.
2. Muere: suelta su huevo, que nace en 1,25 s mientras el guion bloquea a Red 3 s. Así el juego enseña que las células renacen.
3. Del huevo sale un Suppressor normal, con 200 de vida.
4. Al morir, este deja otro huevo, con 10 s para recogerlo.
5. Red lo recoge, el grupo EnemyI se cierra y el guion activa los cubos VirusExpandB, que se rompen a golpes.

Los Speeders del roadmap original no son esta pelea: son una emboscada que va más adelante, después de usar la terminal del tiempo (hito 7).

| # | Tarea | Estado | Cifras |
|---|---|---|---|
| 4.1 | Unidades: `fx.py` saca de Game/Units los tipos de enemigo del mapa y los que nacen de sus huevos, con herencia. Datos: gráficos (ojo, patas, ataque, golpe, muerte, nacimiento), escala, altura, vida, velocidad, arma (carga, cargador, recarga, alcance, daño por proyectil), distancia a la que se paran, giro y huevo (tabla UNI2). `fx.cpp` las dibuja en su sitio si están activas, con el ojo en su dirección (64), y las patas se animan al andar | ✅ prueba 35 y siguientes | 6 tipos, 25 unidades |
| 4.2 | Crash() («Slam»), en `combate.cpp`:<br>• Botón X con la espada, las armas encendidas y la carta jugada; si hay algo usable cerca, X sirve para usar.<br>• Animaciones MuseCharge → MuseFire → MuseReturnToIdle, del vídeo MuseAttack de 32 direcciones; AutoLock hacia el enemigo cercano.<br>• Golpe a los 0,175 s, 180 de alcance, atraviesa; 50 de daño y aturdido 2,1 s (DebuffBack/Front); destello y desvanecido | ✅ pruebas 36–38 | MuseAttack 11,8 MB |
| 4.3 | Eventos OnHit, OnDestroy (de grupo: cuando no queda ninguno vivo, huevos incluidos) y OnDestroyAny, como Script.onHit/onDeath | ✅ los guiones reaccionan: pista, GoEnemies, zoom y bloqueo de OnDestroyAny, VirusExpandB | |
| 4.4 | IA (EnableTargetAI/MoveAI/AttackAI, Attack a Red, StopEnemies), en lugar de los árboles del original:<br>• gira a su RotationSpeed;<br>• se acerca hasta SuccessDistance;<br>• dentro del alcance carga y dispara el cargador, un proyectil por fotograma;<br>• recarga;<br>• aturdida, ni se mueve ni dispara | ✅ el Suppressor nacido se acerca, dispara y hace daño a Red; ⚠️ el rayo no sale en ninguna captura | Suppressor: carga 0,75 s, 60 × 0,1 de daño, recarga 2,5 s |
| 4.5 | Vida de Red: 100 (PlayerUnits.xml), destello rojo al recibir daño y barra provisional arriba a la izquierda. A 0 hay «sobrecarga»: vuelve con toda la vida | ✅ Red baja a 95; ⚠️ la sobrecarga no se ha visto (no llegó a 0) y el original además apaga una función | |
| 4.6 | Huevos (OnDeathWeapon → SpawnOnDetonate):<br>• salen hacia arriba y caen;<br>• se recogen al pasar por encima (Interact AutoActivate);<br>• si no, nace su unidad con los grupos del huevo (HatchSystem) | ✅ nace el Suppressor del huevo del tutorial; Red recoge el segundo huevo | |
| 4.7 | Obstáculos que se rompen (VirusColumn03): vida 150, se regeneran un 6 % por segundo y reaparecen a los 10–12 s (no encima de Red). Crash los golpea | ✅ se rompen y vuelven | 200 en el mapa |
| 4.8 | Choques de las cosas que empiezan inactivas: `mapas.py` las incluye apagadas y se encienden al activarlas (los cubos cierran el paso de verdad) | ✅ | 1456 polígonos, 169 apagados al empezar |
| 4.9 | Cartas y armas: CreateCard, DrawCard, PlayCard (Decker), GetNumActivePowers, AllowWeapon/DisallowWeapon(«None») = armas apagadas o encendidas | ✅ «armas encendidas», PlayCard Slam y Snipe | |
| 4.10 | NumAlive, GetHealth | 🖥️ compila | |
| 4.11 | Sonidos de combate. `sonidos.py` añade los eventos que piden los XML de armas, unidades y obstáculos. Los que no se llaman como sus muestras van por equivalencia a mano (aproximada, sin las tablas de FMOD). Suenan: carga y golpe de Crash (con la voz de Red a veces), impacto, rayo sobre Red, carga y disparo del Suppressor, muertes, huevos (salen, avisan, nacen, se recogen) y cubos (se rompen, reaparecen). Bajan con la distancia a Red, y un mismo sonido no se repite en menos de 60 ms | ✅ suenan en la Vita (prueba 42), sin oírlos nadie | 15 eventos nuevos, `Sonidos4.txt` |
| 4.12 | Fotogramas lentos: venían del registro de pruebas. Abría el archivo en cada nota, y con 1,9 MB y el agente descargándolo a la vez tardaba decenas de ms. Ahora queda abierto, se vuelca solo en cada informe y empieza de nuevo al pasar de 1 MB | ✅ | pelea: de 3–5 lentos por 10 s a 0 |
| 4.13 | Cortes de sonido en la pelea. El único hilo de descodificación se paraba abriendo un archivo y dejaba sin datos los sonidos recién empezados. Ahora una voz espera 8192 muestras antes de sonar, y el hilo llena las que van cortas antes de abrir otra | ✅ | de 39 cortes a 0; pico de 3,3 a 1,4 |
| 4.14 | La IA con la que empieza cada unidad (UseTargetAI/UseMoveAI/UseAttackAI del mapa): tabla `IAU1` en `Fx_Welcome01f.bin` | 🖥️ se lee; en esta pelea no cambia nada (el Suppressor del tutorial la tiene apagada) | |

## Prueba de cierre (37 y 38, .48, con el piloto; repetida en la 42 con sonidos)
Las dos pruebas dan lo mismo:
- El piloto pasa la intro y llega a la pelea en 4,2 s.
- Vence al Suppressor del tutorial y al que nace de su huevo, y recoge el segundo huevo: el grupo EnemyI se cierra en 16,4 s.
- Después rompe un cubo de VirusExpandB en 8,9 s.
- Red acaba con 95/100 de vida. Los guiones dan 0 errores (857 disparados).
- 60 fps de media. En la 42, ningún fotograma lento en la pelea (el peor, 16,9 ms) y 0 cortes de sonido.
- Memoria de vídeo de los efectos: 16,2 MB.

## Pendiente o sin confirmar
- **Falta jugarla a mano** con el stick y los botones: criterio del hito que solo puede comprobar el usuario.
- El rayo del Suppressor está hecho (la imagen SuppressorBeam estirada), pero no sale en ninguna captura.
- Los sonidos de combate suenan según el registro, pero nadie los ha oído: algunos son una muestra parecida, no la del evento exacto.
- Faltan el gráfico del proyectil de Crash y la caída del huevo con su forma original.
- Las unidades y los efectos se dibujan encima de todo y sin la luz de la escena.
- Cuando Red llega a 0 de vida, la sobrecarga no apaga ninguna función.
- (Hecho en 4.14) La IA de cada unidad viene en el mapa (UseTargetAI/UseMoveAI/UseAttackAI), pero aún no se lee: las del mapa empiezan sin IA hasta que un guion la enciende, y las nacidas de un huevo, con ella.
- Breach() (Snipe) ya está en la mano de Red según el guion, pero no hay botón que lo use (hito 5 o 7).
