# The Bouncing

Delay de Javhastudios en el que decides **cuántas repeticiones** hay y **dónde cae la última**. Efecto VST3 / AU y aplicación.

- **Repeticiones** (1–32) y **Tiempo total** (1–64 semicorcheas, o de 1 ms a 10 s): la caja y lo que hay dentro.
- **Pre-delay**: mueve la caja entera.
- **Reparto**: junta las repeticiones al principio o al final. **Balanza**: inclina su volumen. Las dos se invierten.
- **STEREO**: Normal o Wide (ping-pong, con Anchura y Apertura). Sin **Link**, cada lado tiene su propia caja.
- **Feedback** desde cada repetición: **A** lanza la caja entera otra vez; **B** hace que cada una se repita a su ritmo.
- **Dibujo**: clic = callar una repetición, arrastrar = su volumen, doble clic = como estaba.
- **Apartarse**: los ecos bajan mientras suena el original. **Nivel automático**: los contiene cuando se pisan.
- **Silenciar** los ecos de la izquierda o de la derecha.
- **Congelar**: repite sin fin lo último que han sonado los ecos.
- **Presets** de fábrica y propios (`Documentos/The Bouncing/Presets`).

## Descargar

Pestaña **Actions** → la última ejecución en verde → **Artifacts**. Cada paquete lleva un `LEEME.txt` con la instalación.

## Qué hay dentro

| Carpeta | Contenido |
|---|---|
| `Source/dsp/Layout.h` | Colocación de las repeticiones (la usan el motor y el dibujo) |
| `Source/dsp/Engine.h` | Motor en C++ sin JUCE |
| `Source/Presets.*` | Presets de fábrica y formato de archivo |
| `Source/PluginProcessor.*`, `PluginEditor.*`, `ui/` | Plugin e interfaz |
| `tests/engine_test.cpp` | Comparación con las cuentas del prototipo, limpieza, extremos, cambios en marcha |
| `tests/smoke.cpp` | Prueba del plugin completo y capturas |

Los detalles y lo pendiente están en [ESTADO.md](ESTADO.md).
