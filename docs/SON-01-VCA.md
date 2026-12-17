# SON-01 · Envolvente de amplitud

El VST conserva sus tiempos. El renderizador de calibración permite probar tres alternativas para programas estáticos. [PresetPatch](https://www.presetpatch.com/article/prophet-6-vca-envelope-adr-stages) orienta los máximos experimentales de ataque, caída y liberación a 22, 22 y 14 segundos. El tiempo hasta el ruido de fondo depende del umbral y no equivale exactamente al fin de etapa. Faltan mediciones intermedias del instrumento.

Se conserva el mínimo de 0,5 ms y el exponente 3,5. Full amplía toda la escala. Tail80 y Tail96 interpolan el máximo de 10 s al objetivo con 3x² − 2x³, donde x recorre de 0 a 1 entre el umbral y 127. Se mantienen el contorno de cada etapa, Sustain y la envolvente del filtro.

## Resultados

[Datos y perfiles](../calibration/son01/vca/). Sobre 500 programas SysEx, los recuentos indican cambios de tiempo, sin inferir diferencias audibles. La última columna excluye los casos donde solo cambia la caída con Sustain máximo.

| Perfil | Cambios | Con exclusión |
|---|---:|---:|
| Full | 491 | 488 |
| Tail80 | 278 | 246 |
| Tail96 | 172 | 132 |

Las curvas son monótonas en los 128 valores. Se midieron 108 combinaciones de perfil, posición y frecuencia de muestreo (44,1, 48 y 96 kHz). A 48 kHz Tail96 conserva 3,76 s en 96. En 112 alcanza 10,49 s de ataque y caída y 7,79 s de liberación. En 127 la liberación cruza −60 dB a los 13,87 s.

Brassed Off (RA000, referencia provisional), 48 kHz, 2x. Medianas de cuatro prerrodajes en segundos (0, 0,5, 1,5 y 3). Menor error es mejor.

| Perfil | Espectral dB | Bandas dB | MAE envolvente |
|---|---:|---:|---:|
| Actual y Tail96 | 6,220 | 2,055 | 0,1282 |
| Full | 6,322 | 3,012 | 0,1367 |
| Tail80 | 6,233 | 2,058 | 0,1292 |

Los cuatro WAV de Tail96 son idénticos a los actuales. El ADSR 42/89/127/96 queda dentro del tramo conservado. Esto comprueba compatibilidad y deja abierta la fidelidad por encima de 96. Mantener las exclusiones de [identidad](SON-01-IDENTIDAD.md).

## Reproducción desde la raíz

Con CMake configurado, biblioteca estática Linux y referencias privadas disponibles. El SHA identifica la base previa al experimento. El hash del renderizador identifica el binario experimental.

```sh
cmake --build build --target p6_render_events_cal
g++ -std=c++20 -O2 -Iinclude tools/son01_vca_audit.cpp build/libp6core.a -o /tmp/audit
/tmp/audit
python tools/compare_online_suite.py calibration/recovered_reference_suite_v019.csv --renderer build/p6_render_events_cal --profiles-file calibration/son01/vca/profiles.json --profiles default,full,tail80,tail96 --output /tmp/vca --cases RA000 --source-sha 268217ddebd250128b32abe09c2b1b95c30323ee --source-branch alpha/analog-behavior
python tools/son01_vca_listen.py build/p6_render_events_cal reference_private/vca reference_private/vca.html
```

La escucha compara dos renders de Prophec-Y con ganancia común por pareja. A es el motor actual y B es Tail96. Usar Talking Engine para ataque, DurrBells para caída y Lost Coast para liberación. Los programas pueden tener más de una etapa modificada.
