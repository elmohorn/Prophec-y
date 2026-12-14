# Estabilidad de transporte y cambios de programa

14 de diciembre de 2026 · Motor de la alfa 3347272 · [Resultados en CSV](results.csv)

Cada ciclo de cuatro segundos recorre seis notas directas, arpegiador, secuenciador y parada. El reloj simula PPQ del host a 90–150 BPM con retorno cada cuatro pulsos. Se alternan semicorcheas rectas y swing, y se automatizan pitch bend, rueda de modulación, volumen MIDI y Warmth. Analog se habilita en ciclos alternos. La parada incluye sustain, liberación y All Sound Off. La variante --live carga otro programa a mitad de la fase de secuencia y restablece Play como hace el procesador del plugin.

| Ensayo | Factor | Audio | Cargas | Bloques | p99 (µs) | Fuera de plazo |
|---|---:|---:|---:|---:|---:|---:|
| Prolongado | 2× | 600 s | 150 | 225000 | 602 | 99 |
| Cambios durante Play | 2× | 120 s | 60 | 45000 | 594 | 15 |
| Comparación | 2× | 60 s | 15 | 22500 | 592 | 6 |
| Comparación | 4× | 60 s | 15 | 22500 | 1277 | 101 |
| Comparación | 8× | 60 s | 15 | 22500 | 2101 | 139 |

Todas las muestras fueron finitas. Hubo avance de pasos en cada ciclo, incluidos los 30 cambios durante Play. Tras All Sound Off no quedaron voces activas ni sostenidas. Esto no descarta notas retenidas antes de ese mensaje, discontinuidades audibles ni cambios de fase. El ensayo reproduce explícitamente la restauración de Play del wrapper, sin ejecutar JUCE.

El plazo para 128 muestras a 48 kHz es 2666,67 µs. A 8× el p99 ocupa un 79 % del plazo. Las tres comparaciones usan los mismos 15 programas y eventos. Las pausas del sistema y otras tareas concurrentes afectan estos tiempos de pared en Linux virtualizado (AMD EPYC 9V45, GCC 14.2, C++20, -O3 -DNDEBUG). Un retraso registrado no acredita un corte en el DAW. Los picos y RMS son anteriores al Master y a la atenuación de presets. Queda medir la salida real con Character FX, interfaz y automatización del host.

## Reproducción

Desde la raíz del repositorio, con CMake en Release y el banco de fábrica incluido. El orden de las filas del CSV corresponde a las cinco ejecuciones siguientes.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target p6_session_soak
ctest --test-dir build -C Release -R '^p6_session_transport$' --output-on-failure
bank=plugin/assets/presets/sequential_factory.syx
build/p6_session_soak "$bank" 150 2
build/p6_session_soak "$bank" 30 2 --live
for factor in 2 4 8; do build/p6_session_soak "$bank" 15 "$factor"; done
```

La regresión breve ejecuta dos ciclos con recarga durante Play. Los tiempos se registran como diagnóstico y no determinan la aprobación del test.
