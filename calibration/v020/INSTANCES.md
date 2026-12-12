# Carga de varias instancias del motor

Motor de la PR #21 en `ef8a5c4`. Cada instancia reproduce el mismo acorde MIDI sostenido (48, 55, 60, 64, 67 y 72 con velocidad 0,9), a 120 BPM con modulación, phaser y Hall. Un hilo procesa las instancias en serie dentro del plazo común de cada bloque. El plazo es 2666,7 µs a 48 kHz y 128 muestras, y 666,7 µs a 96 kHz y 64 muestras. Cambian simultáneamente frecuencia y tamaño de bloque.

## Cómo repetir la medición

En Linux con /proc/self/smaps_rollup, desde la raíz del repositorio y con una CPU lógica disponible para la prueba (aquí se usó la 3).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target p6_perf_benchmark
taskset -c 3 python3 tools/measure_instances.py build/p6_perf_benchmark > instances.csv
```

[Datos completos](instances.csv). AMD EPYC 9V45 virtualizado, GCC 14.2 con C++20, -O3 -DNDEBUG. Se ejecutó el comando de medición dos veces, cada vez con tres pasadas en distinto orden. Se concatenaron ambas series numerando las pasadas de 1 a 6. Cada caso arranca en un proceso nuevo, calienta 150 ms por motor y mide 500 bloques. La suma de comprobación por motor coincidió dentro de cada configuración de frecuencia y sobremuestreo, independientemente del número de instancias.

La CPU representa segundos de proceso por segundo de audio, en porcentaje de un núcleo. Sobre 100 % el procesamiento en serie consume más CPU que el tiempo de audio disponible. RSS incluye el proceso completo al finalizar el render con los motores aún activos. Las columnas resumen la mediana de seis mediciones, salvo la última, que suma los bloques fuera de plazo. Los tiempos de pared incluyen pausas del sistema. Un bloque tardío indica riesgo de corte. La prueba no registra cortes audibles, reparto entre núcleos del DAW, VST3, Character FX ni editor.

| kHz | Factor | Instancias | CPU (%) | RSS (MiB) | p50 (µs) | p99 (µs) | Tardíos / 3000 |
|---|---|---|---|---|---|---|---|
| 48 | 2× | 1 | 12.8 | 2.93 | 238 | 2742 | 31 |
| 48 | 2× | 2 | 23.1 | 4.01 | 492 | 2853 | 40 |
| 48 | 2× | 4 | 45.3 | 6.16 | 1010 | 3683 | 129 |
| 48 | 4× | 1 | 21.7 | 2.94 | 438 | 2544 | 37 |
| 48 | 4× | 2 | 44.4 | 4.03 | 871 | 3690 | 143 |
| 48 | 4× | 4 | 78.3 | 6.20 | 1785 | 4687 | 402 |
| 48 | 8× | 1 | 37.3 | 2.96 | 795 | 3076 | 81 |
| 48 | 8× | 2 | 73.3 | 4.05 | 1678 | 4468 | 366 |
| 48 | 8× | 4 | 148.6 | 6.25 | 3499 | 7899 | 3000 |
| 96 | 2× | 1 | 20.1 | 3.98 | 115 | 405 | 29 |
| 96 | 2× | 2 | 43.2 | 6.12 | 234 | 1998 | 81 |
| 96 | 2× | 4 | 89.1 | 10.39 | 474 | 2685 | 332 |
| 96 | 4× | 1 | 41.6 | 4.00 | 201 | 2143 | 120 |
| 96 | 4× | 2 | 77.3 | 6.14 | 414 | 2407 | 291 |
| 96 | 4× | 4 | 156.8 | 10.43 | 841 | 3331 | 3000 |
| 96 | 8× | 1 | 72.8 | 4.02 | 371 | 2522 | 297 |
| 96 | 8× | 2 | 155.3 | 6.17 | 756 | 3684 | 3000 |
| 96 | 8× | 4 | 288.5 | 10.48 | 1524 | 4555 | 3000 |

## Lectura para el DAW

A 48 kHz y 128 muestras conviene empezar la validación en LUNA con 2×. Cuatro instancias en serie consumieron 45,3 % de un núcleo y aun así se retrasaron 129 de 3000 bloques. Con 8× se retrasaron los 3000. A 96 kHz y 64 muestras bastaron dos instancias a 8× para superar el plazo en todos los bloques. El consumo de memoria varió poco al cambiar el factor. Mantener la selección manual y contrastar la carga del hilo de audio con los indicadores de cortes del host en Windows.
