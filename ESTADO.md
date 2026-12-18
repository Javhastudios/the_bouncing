# Estado de The Bouncing

> Para retomar en una conversación nueva: "lee el ESTADO.md de the_bouncing".
> Actualizado: 18/12/2026. La historia de la idea está en el proyecto de Claude "Javhastudios Plugins" (`claude/delay-balanza.md`).

## Qué hay (versión 0.2)
**0.2.2 (18/12/2026):** sección de presets **Tadeo** con los del usuario (Bowl, Panning Reflex, Super Spread). Son sus .json tal cual, en
`Presets/Tadeo/`: para añadir más basta con dejar ahí el archivo.
**0.2.1 (18/12/2026):** silenciar izquierda y derecha (pedido por el usuario). Calla los ecos de ese lado de salida, en Normal y Wide, con o sin
Link; el original se sigue oyendo y los ecos siguen corriendo por dentro. En MONO no actúa. Se guarda con el proyecto, no en los presets.

Primer plugin a partir del prototipo hecho en la conversación del 17–18/12/2026. Todos los mandos del prototipo están.

**0.1.1 (18/12/2026):** arreglado lo que el usuario encontró en Live (VST3): botones Sync e Invertir que no respondían (los tapaba la
zona del deslizador), deslizadores que no respondían a la primera y tiradores dibujados a medias. "Quitar retoques" pasa a llamarse
"Restaurar barras" y se atenúa si no hay barras tocadas: no se consiguió reproducir que fallara. El usuario confirma que "parece que funciona todo bien".
La prueba `smoke` maneja ahora la ventana con clics de ratón reales: cualquier mando nuevo tiene que entrar ahí.

**0.2.0 (18/12/2026):** Congelar y presets (pedidos por el usuario). Pendiente de que los pruebe en Live.
- **Congelar:** repite sin fin la última vuelta de ecos (la duración de la caja; sin Link, cada lado la suya). Copia exacta, sin pérdida.
  Congelado, lo que se toca se oye pero no genera ecos. Al soltar, se apaga en una vuelta. La duración queda fijada al pulsar
  (no sigue cambios de tempo). No se guarda con el proyecto ni en los presets. Es automatizable.
- **Presets:** 19 de fábrica (`Source/Presets.cpp`) y los del usuario en `Documentos/The Bouncing/Presets/*.json`. No guardan Mezcla,
  Tempo ni Congelar. Los de fábrica los ha hecho Claude sin poder escucharlos: falta que el usuario los oiga y los corrija.
- **LFO:** preguntado por el usuario; propuesta de Claude por decidir: un solo LFO, con una cantidad para Balanza, Reparto y Apertura.

## Decisiones del usuario
- Repeticiones exactas (hasta 32); tiempo total = donde cae la última, de 1 ms a 10 s; balanza y reparto invertibles.
- MONO / STEREO; en STEREO, Normal y Wide (ping-pong). Caja propia por canal, con Link. Pre-delay que mueve la caja.
- Feedback que sale de cada repetición. Apartarse, opcional. Que suene muy limpio.

## Decisiones de Claude, por confirmar
- MONO y Wide trabajan con la suma de los dos canales; en Normal cada lado repite lo suyo. El original nunca se toca.
- Al mover un mando mientras suena: fundido de 40 ms (los ecos no cambian de tono).
- Nivel automático (encendido de serie): (1) ecos a menos de 10 ms entre sí se reparten el volumen; (2) si la suma de los ecos
  supera en más de 1 dB el nivel de lo que entró, se bajan. Un sonido corto no se toca. Se puede apagar.
- Mezcla al 50 % = original y ecos enteros (como el prototipo). En una pista de retorno, 100 %.
- Apartarse mide el original respecto a su propio nivel habitual, así funciona igual con pistas flojas o fuertes.
- Wide sin Link: la izquierda toca los ecos impares de su caja y la derecha los pares de la suya.
- Los retoques del dibujo se guardan con el proyecto, pero no son automatizables. Textos en español.

## Cómo funciona
- Ecos colocados entre muestras con un filtro sinc de 24 puntos por eco, calculado solo al cambiar un ajuste.
- Feedback A: bucle común, dividido por la suma de volúmenes (no se puede descontrolar). B: un bucle por eco; su memoria
  (unos 60 MB por lado a 48 kHz) solo se reserva al elegir B.
- Sin latencia. Pico de uso medido: alrededor del 5 % de un núcleo con 32 repeticiones a 48 kHz.

## Ideas sin decidir
Balanza de brillo, balanza de tono, afinar el delay desde el teclado, retoques automatizables.

## Delay más parecido
Eventide UltraTap (tiempo total, reparto, balanza, pre-delay, ancho). Nombre, textos y aspecto, siempre propios.
