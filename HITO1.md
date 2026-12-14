# Hito 1: Red se mueve por Welcome01 (8-12-2026)

**Estado: hecho y visto en la Vita (.48).** Red anda con el stick o la cruceta por Welcome01, el mapa donde empieza el juego. Choca y se desliza por las paredes, la cámara la sigue, se dibuja en su sitio entre el escenario y va a 60 fps.

## Verificado en la Vita
- **Rendimiento:** 60 fps fijos (16,68 ms de media). Sin capturas ni registro, de 0 a 2 fotogramas lentos por cada 600. Los lentos coinciden con escribir en la tarjeta o con las capturas del agente.
- **Movimiento:** el recorrido de prueba (TRIÁNGULO) da en la Vita la misma trayectoria que en el PC (`prueba_choque.cpp`), con un decimal de diferencia. Red se desliza por las paredes y se para contra ellas.
- **Direcciones:** al correr, mira bien a la derecha, arriba (de espaldas), izquierda, abajo (de frente) y en diagonal. Quieta, mira hacia donde iba. Corre, frena y queda en reposo.
- **Orden de dibujo:** Red queda tapada por las columnas que tiene delante y dibujada sobre lo que tiene detrás.
- **Vista:** empieza en la cercana (1440 unidades de ancho). SELECT pasa a la original (1920) y START cierra el juego.
- **Memoria:** el montón usa 29 MB de 112. Quedan 67 MB de VRAM libres. Mapa y animaciones cargan en unos 4 s.

## Archivos
- `poc/juego.cpp`: el programa del hito. Usa el dibujo de `escena.cpp`, que ahora coloca a Red en su orden; el `main` de la prueba 6 queda fuera con `JUEGO`.
- `poc/choque.h`: choques de Red. Reescrito en el hito 7 con código propio (ver «Reescritura sin el decompilado» en HITO7). También lo usa `poc/prueba_choque.cpp` en el PC.
- `escena.py` exporta la clave de orden (`max(Y)` entre el punto más a la izquierda y el más a la derecha del polígono, como `highestSideYValue`) y la capa.
- Datos en la consola (`ux0:data/transistor_poc/`): `escena/Welcome01.bin`, `port1/Welcome01.bin` (choques, de `mapas.py`) y `port1/Muse{Idle,Run,Stop}.vta` (al 67 %).
- `poc/juego.sh` + `poc/tri.json`: prueba en la .48. Sube, instala, lanza, pulsa TRIÁNGULO y captura con la hora exacta de la Vita.

## Aprendido
- `input submit` del agente **espera** a que termine la secuencia. Si se lanza en segundo plano hay dos clientes a la vez (prohibido) y la captura espera unos 30 s. Para ver a Red en movimiento, el juego trae su propio recorrido de prueba, que se lanza con TRIÁNGULO.
- `capture_start` de la captura y `sceKernelGetSystemTimeWide()` usan el mismo reloj. Así se sabe en qué momento del recorrido se tomó cada captura.
- En los vídeos de Muse, la imagen n mira a n·360/direcciones grados, empezando por la derecha y en sentido antihorario. No hay desplazamiento de ángulo.
- Escribir en la tarjeta desde el bucle principal corta fotogramas. El registro se guarda en memoria y se escribe al final.

## Pendiente (siguientes hitos)
- Sombra de Red, máscaras de brillo (`Muse*_mask.bik`), estela (`TransistorPath2`) y animación de espera (`MuseFidget`).
- Objetos que los guiones ocultan o mueven, y sus 49 errores (prueba 6).
- Leer las animaciones en otro núcleo si se añaden muchos personajes. Ahora se descomprime en el hilo principal y basta.
- Menú MODS/fuentes (obligatorio en ports nuevos), icono y LiveArea propios, y un Title ID definitivo (sigue el de pruebas, TRSPOC001).
