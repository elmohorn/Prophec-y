# DSP-30 · Voces en reposo

Referencia de la alfa [4b19bdf](https://github.com/elmohorn/Prophec-y/commit/4b19bdf51820bd9ea50dbb36a994820e7dee3b12). El cambio se limita al motor. No modifica los programas, los ajustes de sobremuestreo ni el estado de sesión.

## Condiciones de uso

A 2×, 4× y 8× se calcula el primer paso interno completo de cada muestra del host. Solo se reutilizan los controles de ese paso si la voz está inactiva, ambas envolventes han terminado, el glide ha llegado a destino, el fundido ha acabado, el historial del decimador contiene solo ceros y los aportes de Slop y del oscilador 2 a Poly Mod tienen profundidad cero. El resto sigue el recorrido completo. Se mantienen la fase, la sincronización, el generador de ruido, la evolución de Slop, la mezcla y ambos filtros a la frecuencia interna. En 1× no se reutilizan controles.

En todos los modos se mantienen los límites de frecuencia, forma y ancho de pulso mediante funciones en línea. Si el paso no toca ningún borde ni cierre de rampa, se omite el recorrido de correcciones BLAMP. En los límites de fase, dentro de un margen de 1e−12 ciclos y ante hard sync, se aplica la rutina original.

## Reproducción

Compilar la herramienta [dsp30.cpp](../tools/dsp30.cpp) contra cada versión de p6core con sus propias cabeceras. El objetivo CMake de la alfa se llama p6_dsp30. Sin argumentos imprime tiempos. Con una ruta de salida adicional guarda muestras estéreo intercaladas en double nativo para comparar archivos byte por byte. Ejecutar cada toma por separado y alternar el orden.

Linux virtualizado, GCC 14.2, C++20, -O3 -DNDEBUG. Un motor sin Character, interfaz ni DAW, con un parche de prueba, 4096 muestras de calentamiento y 300 bloques equivalentes de 64 muestras por escenario. Se divide el tiempo transcurrido del bucle por 300. Esta medida no estima p99 ni cortes de audio. Se informa la mediana de dos series de ocho ejecuciones por versión, fijadas a los procesadores lógicos 3 y 5 respectivamente, invirtiendo el orden inicial. [Tomas](../calibration/dsp30/times.csv) · [Resumen](../calibration/dsp30/summary.csv).

## Paridad

Los archivos de 960.000 pares estéreo (24 casos × 40.000 muestras) fueron idénticos al reactivar voces tras silencio, apagado inmediato MIDI, cambios de presión, pitch bend, hard sync, Analog Behavior, Slop, Poly Mod y reasignación. SHA-256 de la captura local `55c760e72ab86527cf985f4bd431fe556dbe0a5a2927f37e7d77b5d35b035075`. Los 21 escenarios de p6_perf_benchmark conservan sus sumas de comprobación. La prueba [idle_voice_test](../tests/idle_voice_test.cpp) compara una voz elegible con otra que usa el recorrido completo mediante una fuente sin destinos. También compara las salidas de diagnóstico del mezclador y los filtros mientras el VCA está cerrado.

La [prueba de oscilador](../tools/dsp30_osc.cpp) se compila contra cada versión y se comparan sus salidas binarias en Linux. Coincidieron 3.000.000 de muestras con cambios de forma, frecuencia, PWM, reinicios y ambos modos de hard sync.

## Tiempo por bloque

Mediana conjunta de las 16 mediciones por versión en µs. Se muestran los tiempos de DSP-29 y DSP-30 y el porcentaje de ahorro.

| Frecuencia | Factor | Reposo | Una voz | Seis voces |
|---|---|---|---|---|
| 48 kHz | 1× | 39.19 → 37.17 (5.2 %) | 39.64 → 35.83 (9.6 %) | 40.39 → 38.12 (5.6 %) |
| 48 kHz | 2× | 74.95 → 62.31 (16.9 %) | 76.01 → 64.3 (15.4 %) | 84.29 → 82.1 (2.6 %) |
| 48 kHz | 4× | 141.77 → 109.05 (23.1 %) | 150.03 → 118.56 (21.0 %) | 175.53 → 164.05 (6.5 %) |
| 48 kHz | 8× | 277.33 → 212.9 (23.2 %) | 292.17 → 223.44 (23.5 %) | 340.53 → 314.32 (7.7 %) |
| 96 kHz | 1× | 38.64 → 37.94 (1.8 %) | 38.12 → 37.18 (2.5 %) | 40.2 → 37.95 (5.6 %) |
| 96 kHz | 2× | 74.23 → 63.58 (14.4 %) | 76.08 → 64.43 (15.3 %) | 86.31 → 77.16 (10.6 %) |
| 96 kHz | 4× | 143.76 → 105.72 (26.5 %) | 151.6 → 117.04 (22.8 %) | 179.54 → 162.52 (9.5 %) |
| 96 kHz | 8× | 277.15 → 192.49 (30.5 %) | 292.77 → 212.77 (27.3 %) | 338.69 → 309.93 (8.5 %) |

A 2×, 4× y 8× los tiempos medianos disminuyeron en ambas series. A 96 kHz y 1× con seis voces una serie mejoró 12,8 % y la otra empeoró 7,6 %. El entorno virtualizado presenta variabilidad. No extrapolar a todas las configuraciones, a cuatro instancias ni a los plazos de Windows. En particular los presets con Slop o Poly Mod desde el segundo oscilador conservan el cálculo completo de los controles.
