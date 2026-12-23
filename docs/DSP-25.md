# DSP-25 · Plazos de procesamiento con sustain y cambios de acorde

22 de diciembre de 2026 · alpha/sonic-01 · motor bd1b0eb · host a83a170

El plazo de cada bloque es su tamaño dividido por la frecuencia de muestreo. Por ejemplo, 128 muestras a 48 kHz dejan 2,667 ms para toda la cadena. Las pruebas procesan el audio de forma continua sin interfaz de audio ni transporte de un DAW. Un bloque lento indica riesgo. Confirmar una interrupción audible requiere registrar el comportamiento del host.

## Carga común

[Partitura MIDI](../tools/dsp25_events.h). Tras 250 ms de preparación, rueda a 96, ocho acordes de seis notas con velocidades alternas 127 y 48, una séptima nota y pedal de sustain. Se miden los bloques completos contenidos en los dos segundos finales. Cuando el bloque cruza el límite inicial, su evento de ataque se procesa pero queda fuera de la estadística. Sin pausas entre bloques ni escritura a disco durante cada serie.

## Windows · plugin compilado

[Host independiente](../tools/dsp25_vst3.h) y [ejecución de Windows](https://github.com/elmohorn/Prophec-y/actions/runs/51229510084). Una instancia del VST3 de esa compilación, preset inicial a 2×, editor cerrado. Se mide el tiempo transcurrido dentro de processBlock, incluyendo el procesamiento MIDI y Character FX. Los mensajes se preparan antes del cronómetro. Una pasada por configuración.

**Resultado.** Los 23.610 bloques de las 18 combinaciones terminaron dentro del plazo. [Resultados de Windows](../calibration/dsp25/windows.csv) en microsegundos. En la tabla se muestra el P99 como porcentaje del plazo, redondeado.

| kHz | Muestras | Tube | Neon | Rotary |
|---|---:|---:|---:|---:|
| 48 | 64 | 22,0 % | 12,6 % | 13,4 % |
| 48 | 128 | 20,1 % | 11,2 % | 13,8 % |
| 48 | 256 | 20,2 % | 14,4 % | 14,0 % |
| 96 | 64 | 42,0 % | 24,6 % | 28,2 % |
| 96 | 128 | 41,1 % | 37,1 % | 28,1 % |
| 96 | 256 | 35,2 % | 32,2 % | 28,2 % |

Tube tuvo el mayor P99 en las seis configuraciones. El bloque individual más cercano al plazo fue Tube a 96 kHz y 128 muestras, con 765,4 de 1.333,3 µs. A 48 kHz y 128 muestras la prueba respalda mantener 2× como referencia. Las mediciones de Linux y Windows difieren en presets, equipo y rutas de procesamiento. Evitar comparar directamente sus porcentajes.

### Editor abierto y cerrado

[Comparación de cuatro compilaciones](../calibration/dsp25/editor.csv) con la prueba preexistente a 48 kHz, 128 muestras y 2×. Seis efectos, reposo o acorde sostenido, editor abierto o cerrado y 750 bloques por condición. Es una prueba con pausas entre bloques y sin los cambios de acorde del ensayo anterior. En a83a170 ninguno de los 18.000 bloques excedió el plazo. El audio de cada pareja coincidió byte a byte en las cuatro compilaciones.

En [bd1b0eb](https://github.com/elmohorn/Prophec-y/actions/runs/51149255117), Neon con notas y editor abierto tuvo 7 excesos de 750 y un máximo de 10,58 ms frente a 0,60 ms cerrado. No se repitieron en 894aba1, 1f9f692 ni a83a170. En esta última el máximo abierto fue 1,83 ms y cerrado 0,44 ms. DSP-25 solo cambia las herramientas. No se puede atribuir la anomalía a un cambio del motor ni descartar pausas del sistema.

**Próximo ensayo.** Repetir Neon visible y oculto con varias instancias, sesiones más largas y controles Tube y Rotary. Medir a la vez tiempo del hilo de audio y tiempo transcurrido en Windows. Registrar las interrupciones reales en DAW antes de cambiar el motor o la interfaz.

## Linux · núcleo

[Resultados por programa y pasada](../calibration/dsp25/core.csv) y [coincidencia de excesos](../calibration/dsp25/repeat.csv). AMD EPYC 9V45 virtualizado, g++ 14.2, un hilo fijado a CPU 2, FTZ y DAZ. Factory 215 y 440, OMOM 014 y 117. Dos pasadas con orden de sobremuestreo invertido. En total 96 tomas y 170.936 bloques. El lector MIDI, motor, efectos internos y salida protegida se miden juntos. Se excluyen WebView, Character FX y la envoltura JUCE. Los tiempos son porcentajes del plazo por bloque. P99 es el valor por debajo del cual queda el 99 % de los bloques.

| kHz | Muestras | Factor | CPU mediana | CPU P99 | CPU fuera de plazo | Tiempo transcurrido fuera de plazo |
|---|---:|---:|---:|---:|---:|---:|
| 48 | 64 | 2× | 7,54 % | 14,78 % | 12 | 12 de 11.992 |
| 48 | 128 | 2× | 7,69 % | 21,14 % | 0 | 0 de 5.992 |
| 48 | 256 | 2× | 7,77 % | 13,77 % | 0 | 0 de 2.992 |
| 96 | 64 | 2× | 14,87 % | 33,87 % | 66 | 67 de 24.000 |
| 96 | 128 | 2× | 15,33 % | 32,06 % | 47 | 51 de 11.992 |
| 96 | 256 | 2× | 15,48 % | 28,66 % | 3 | 3 de 5.992 |
| 96 | 64 | 4× | 28,48 % | 53,00 % | 48 | 53 de 24.000 |
| 96 | 64 | 8× | 53,13 % | 118,80 % | 337 | 344 de 24.000 |

A 2× ningún exceso de CPU se repitió en el mismo programa y posición entre pasadas. Los 12 de 48 kHz y 64 muestras se concentraron en la segunda. En 96 kHz y 64 muestras a 8× se repitieron seis posiciones. La duración extrema depende de la ejecución y la virtualización. Los dos relojes no permiten aislar toda la interferencia de la máquina anfitriona. El número de excesos no siempre aumenta con el sobremuestreo. Para comparar carga típica conviene observar las medianas y percentiles. La energía total registrada con seis cifras significativas se mantiene por programa, frecuencia y factor al cambiar de bloque.

## Reproducción

Linux x86-64, desde la raíz con LIB apuntando a libp6core.a compilada en Release. Elegir una CPU disponible. Usar Python 3 y NumPy.

```sh
g++ -O3 -DNDEBUG -std=c++20 -Iinclude -Iplugin tools/dsp25.cpp "$LIB" -o /tmp/d25
taskset -c 2 /tmp/d25 > /tmp/d25.csv
python3 tools/dsp25.py /tmp/d25.csv /tmp/report25
```

En Windows, el flujo webview-v3-ci ejecuta p6_vst3_load.exe con --dsp25, la ruta del VST3 y dsp25-windows.csv. Conservar los ZIP Windows-editor-load de las ejecuciones 50861618876, 51124800561, 51149255117 y 51229510084. El último debe incluir ambos CSV.

```sh
python3 tools/dsp25_windows.py /tmp/report25 894aba1=21.zip 1f9f692=23.zip bd1b0eb=24.zip a83a170=25.zip
```
