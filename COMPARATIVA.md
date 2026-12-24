# Comparativa: Transistor original y port

24 de diciembre de 2026. Se comparó la plaza y la primera pelea de `Welcome01`: una grabación del original en PC contra capturas del port en PC.

## Arreglado y visto en PC

| Diferencia | Arreglo |
|---|---|
| La cámara estaba más cerca | La vista original (1920 de ancho) es ahora la de serie; la cercana sigue en el menú MODS |
| No aparecía el cuerpo sentado junto a Red | `Teleport` movía la cosa pero no su dibujo |
| No se veía la vida de los enemigos | Nombre, barra y cifra sobre cada uno |
| La célula que queda no decía nada | Nombre, «Acércate» y cuenta de regeneración |
| Crash() sin onda | Onda y estelas |
| Breach() muy fino | Destello en la espada al cargar, rayo más ancho y partículas |
| Objetos movidos tapados por el suelo | Se reordenan al moverlos |

Las figuras amarillas de la derecha de la plaza no faltaban: quedaban fuera de plano con la cámara cercana.

## Sigue distinto

- **Muertes:** ahora el enemigo se rompe en piezas, deja escombros y la cabeza salta más alto. Falta el agujero oscuro del suelo y ver las piezas juntarse al renacer.
- **Golpes:** hay destello al disparar y al acertar (valores aproximados), y la etiqueta «Saboteado con Crash()». La onda de Crash() sigue más verde que en el original.
- **Imagen:** el port se ve algo más borroso y oscuro.

## Cambiado sin comprobar

- Rayo del enemigo ensanchado (valor aproximado): no lo comparé en una captura.
- Breach() en tiempo real: solo lo comprobé dentro de Turn().
- Que Red quede tapada tras los cubos translúcidos: visto antes, sin revisar.
- **Vista original en la Vita:** dibuja más escena; no está medido el rendimiento.

## No comparado

- Turn() del original: no está en la grabación.
- El resto de mapas.

## Estado

- PC: compila; los 31 mapas arrancaron con salida 0 y 0 errores de guion (8 s cada uno, sin jugarlos enteros; antes de los cambios de golpes y muertes).
- Vita .79: instalado. Con la primera tanda de cambios, el piloto pasó Welcome01 y Cycle01 y entró en Goldwalk01. Con los golpes y muertes nuevos, prueba de 4 minutos en Welcome01: 0 errores, 16,7 ms de media, hasta 99,3 de 112 MB.
- Nadie lo ha jugado a mano.
- Los `fx.bin` de los 31 mapas y `FxGolpes.bin` se regeneran con `todos.sh` y `fx.py`; hace falta volver a convertir los datos.
- También se corrigió el piloto de prueba, que disparaba sin girarse.
