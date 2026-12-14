# Picos de procesamiento en el motor a 8×

Dos pasadas de 48 segundos de audio por pasada, 48 kHz, 128 muestras, sobremuestreo 8×, banco de fábrica y los mismos 12 programas. El plazo es de 2666,67 µs. Cada bloque se mide con reloj monotónico y tiempo de CPU del hilo en Linux. Las lecturas del segundo reloj añaden un pequeño coste. El CSV individual se escribe tras la última muestra.

| Pasada | Bloques | p99 transcurrido (µs) | p99 CPU (µs) | Máximo transcurrido (µs) | Tarde | Tarde y CPU sobre plazo |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 18000 | 1513 | 1506 | 5057 | 15 | 11 |
| 2 | 18000 | 1578 | 1570 | 9198 | 25 | 24 |

| Fase | Bloques en ambas pasadas | Tarde | Tarde y CPU sobre plazo |
|---|---:|---:|---:|
| Carga inicial y acorde | 24 | 0 | 0 |
| Directa | 8976 | 12 | 11 |
| Arpegiador | 9000 | 8 | 6 |
| Secuenciador | 9000 | 15 | 14 |
| Liberación | 9000 | 5 | 4 |

Los máximos cambiaron de fase y programa entre pasadas. La primera alcanzó su máximo en secuenciador con el índice 259 y la segunda en directa con el 148. En 37 de 40 retrasos había seis voces al terminar el bloque, pero también las había en 31240 de los 36000 bloques totales. No hay suficiente evidencia para atribuir los picos a un único preset, a la carga inicial o a una rutina concreta. Conviene perfilar las voces y los efectos por separado antes de cambiar el DSP. Estos ensayos no incluyeron recarga durante Play, Character FX, JUCE ni un dispositivo de audio.

Para repetir con GCC 14.2, -O3 -DNDEBUG y el ejecutable de [estabilidad](README.md), en Linux:

```sh
for pass in 1 2; do
  build/p6_session_soak plugin/assets/presets/sequential_factory.syx 12 8 --profile 2> "blocks-$pass.csv"
done
```

El perfil requiere CLOCK_THREAD_CPUTIME_ID. La regresión normal de CTest sigue siendo multiplataforma.
