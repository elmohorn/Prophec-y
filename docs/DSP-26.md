# DSP-26 · Carga de varias instancias y efecto del editor

23 de diciembre de 2026 · alpha/sonic-01 · [host 43121b5](https://github.com/elmohorn/Prophec-y/commit/43121b587ed88e3a91d8405eb8479f9ca2fbc254) · [ejecución en Windows](https://github.com/elmohorn/Prophec-y/actions/runs/51233880264)

**Resultado.** En 270.000 bloques, abrir un editor se asoció con más excesos de plazo en las seis comparaciones. Una instancia pasó de 0 a 46 excesos entre 67.500 bloques por estado. Cuatro instancias pasaron de 96 a 427 entre 67.500, un factor de 4,45. La prueba breve de editor en la misma ejecución terminó sin excesos.

| Efecto | Instancias | Excesos cerrado | Excesos abierto | P99 cerrado | P99 abierto |
|---|---:|---:|---:|---:|---:|
| Neon | 1 | 0 | 19 | 0,350 ms | 0,614 ms |
| Tube | 1 | 0 | 23 | 0,494 ms | 0,743 ms |
| Rotary | 1 | 0 | 4 | 0,286 ms | 0,465 ms |
| Neon | 4 | 17 | 225 | 1,535 ms | 2,665 ms |
| Tube | 4 | 77 | 184 | 2,135 ms | 2,583 ms |
| Rotary | 4 | 2 | 18 | 1,381 ms | 1,674 ms |

Cada cifra de excesos corresponde a 22.500 bloques. Los 225 de Neon visible con cuatro instancias se distribuyeron en 55 de los 60 segundos, 146 en la primera pasada y 79 en la segunda. Ningún exceso de Neon coincidió en la misma posición de ambas pasadas. El máximo fue 28,97 ms. Tube mostró la mayor duración media con cuatro instancias, 58,29 % del plazo abierto y 50,72 % cerrado. Con el editor abierto llegó a siete excesos consecutivos.

Las cuatro huellas de audio coinciden para cada pareja de efecto y número de instancias. El resultado respalda probar primero el coste de mostrar el editor y la competencia por recursos. No identifica una rutina gráfica concreta ni demuestra que los clics del DAW correspondan a estos excesos. Para grabar conviene probar con el editor cerrado después de ajustar el timbre.

**Siguiente prueba.** Mantener la ventana visible y comparar el panel de síntesis, el panel de efecto estático y el mismo panel animado bajo idéntico MIDI. Separar el coste de las animaciones y la telemetría antes de ajustar frecuencias de repintado. Incluir Tube por su carga con el editor cerrado. Mantener el motor y la estética originales mientras se mide.

## Qué se midió

Se cargó el VST3 de Windows de la misma ejecución en un host JUCE independiente. Cada proceso usa el preset inicial, 48 kHz, bloques de 128 muestras y 2×. Se ejecutan una o cuatro instancias en serie sobre un hilo de audio con un plazo común de 2,667 ms. Las cuatro reciben el mismo MIDI y usan el mismo efecto. Se compara el editor cerrado en todas con el panel del efecto visible en la primera. Se comprueba la actividad de ese panel mediante la telemetría de WebView2.

Cada toma comienza con dos segundos de calentamiento y sigue con 30 segundos medidos, sin reiniciar las voces ni los efectos entre ciclos. La [secuencia](../tools/dsp25_events.h) incluye acordes de seis notas, una séptima, cambios de intensidad, pedal y rueda. Dos pasadas por condición, invirtiendo el orden de dispositivos, número de instancias y estado del editor. El reloj de inicio se programa a intervalos regulares. Una toma usa 11.250 bloques. Se analizan 22.500 por condición.

- **Tiempo de procesamiento.** El cronómetro rodea las llamadas a processBlock de todo el grupo. Preparar el MIDI, limpiar búferes y copiar las salidas quedan fuera de esa medida. Se registra por separado el desfase al comenzar el bloque respecto a la hora programada. Hay exceso cuando el procesamiento por sí solo dura más de 2,667 ms.
- **CPU.** GetThreadTimes devolvió múltiplos de 15,625 ms, incluso cero en tres tomas con audio. Se conserva cpu_ms_raw para diagnóstico y se descarta como estimador fiable. block_time_pct mide la duración media de las llamadas como porcentaje del plazo, incluyendo posibles pausas del sistema. No equivale a utilización de CPU. El porcentaje del renderizador corresponde al hilo de WebView medido por CDP.
- **Audio.** Se conservan en memoria las salidas estéreo de todas las instancias. Se comparan sus huellas al finalizar. Una pausa de planificación puede entregar tarde muestras correctas. La prueba carece de controlador de audio y no reproduce las decisiones de distribución de trabajo de un DAW.
- **Alcance.** Las dos tomas se ejecutaron en el mismo agente de Windows. El orden invertido mitiga la influencia del orden de ejecución. Dos pasadas no bastan para cuantificar la probabilidad de fallo en otro equipo. No se midieron GPU ni memoria.

[Resumen por condición](../calibration/dsp26/summary.csv) · [Detalle por toma](../calibration/dsp26/takes.csv). Los percentiles se expresan en microsegundos. repeat_late cuenta posiciones que excedieron el plazo en ambas pasadas. longest indica la mayor racha de bloques tardíos en una toma. unique_audio cuenta huellas distintas entre las cuatro tomas del mismo efecto y número de instancias.

## Reproducción

El flujo webview-v3-ci activa la prueba prolongada solo cuando el mensaje del commit de push incluye `[dsp26]`. En Windows con el host p6_vst3_load y playwright-core instalados se puede ejecutar desde la raíz. El ZIP para el análisis debe contener dsp26-summary.csv y el directorio dsp26 con los 24 CSV. Se necesita Python 3 y NumPy.

```sh
node tools/editor_load.mjs host/Release/p6_vst3_load.exe "ruta/P6 Core.vst3" --dsp26 > dsp26-summary.csv
python tools/dsp26.py Windows-editor-load-1.zip calibration/dsp26
```
