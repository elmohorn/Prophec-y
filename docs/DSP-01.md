# DSP-01 · Banco de caracterización del motor

19 de diciembre de 2026. Comparación del motor de 0dae782 con los controles de diagnóstico del renderizador. Los ajustes experimentales de esta página no afectan al plugin.

## Ejecución

Desde la raíz con Python, NumPy, SciPy y el motor compilado. La opción de referencia necesita FFmpeg y el audio privado de RA000. Sin ella se ejecuta el banco de fábrica completo de esta prueba. Usar una carpeta nueva por ejecución.

```sh
cmake --build build --target p6_render_events_cal
OPENBLAS_NUM_THREADS=1 python tools/dsp_bench.py build/p6_render_events_cal /tmp/dsp-run --baseline calibration/dsp01/bank.csv
python tests/dsp_bench_check.py /tmp/dsp-run
```

Añadir `--reference` al comando del banco para comparar Brassed Off. [Protocolo y huellas](../calibration/dsp01/run.json). [Resultados](../calibration/dsp01/bank.csv). El informe changes.csv compara cada programa, frase y configuración con la ejecución anterior. Una huella distinta indica un cambio de muestras, incluso por redondeo entre compiladores. Las diferencias numéricas son valores nuevos menos anteriores. Los tiempos son milisegundos de CPU del bucle por segundo de audio. Dependen del equipo y de la compilación. No son una medición de latencia del DAW.

Se eligieron diez programas de fábrica. Dos frases fijas por programa, cuatro ataques cortos y una tríada simultánea. La tríada puede resolverse como una sola nota en Unison. Cada caso arranca con motor nuevo a 48 kHz y 2×. Se prueban Default, Alpha, Mixer y ambos. Para la tríada también se desactivan individualmente panorama, efectos digitales y unísono sobre Default. Los controles que ya estaban apagados deben producir muestras idénticas. Los casos con identidad externa discutida se usan solo como programas internos. Los picos se miden antes del Master. El nivel mono compara RMS de (L+R)/2 con RMS estéreo. La fracción aguda expresa en dB la energía entre 2 y 12 kHz respecto de 40 Hz a 12 kHz.

## DSP-02 · Brillo

[RA000](../calibration/dsp01/ra000.csv) usa el fragmento y eventos reconstruidos de [SON-01](SON-01.md), con verificación del audio, eventos y SysEx. Las medianas corresponden a cuatro fases de la misma interpretación. El centroide de la referencia es 233,5 Hz y su relación lateral/central es 0,138. Los errores más bajos indican menor distancia solo en esa métrica.

| Variante | Centroide Hz | Lateral/central | Error espectral dB | Error por bandas dB | Error de envolvente |
|---|---:|---:|---:|---:|---:|
| Default | 269,5 | 0,216 | 6,220 | 2,055 | 0,1282 |
| Alpha | 277,3 | 0,215 | 6,043 | 1,925 | 0,1242 |
| Mixer | 272,5 | 0,216 | 6,220 | 2,085 | 0,1269 |
| Ambos | 280,5 | 0,214 | 6,047 | 1,972 | 0,1228 |
| Default, panorama ×0,65 | 269,5 | 0,140 | 6,230 | 2,055 | 0,1292 |
| Default, corte 77 → 74 | 258,8 | 0,216 | 6,687 | 3,220 | 0,1286 |

Bajar el corte acerca el centroide y empeora la distribución espectral. Conservar la calibración actual. No se justifica oscurecer todo el banco a partir de un único fragmento.

## DSP-03 · Estéreo

En RA000 los efectos digitales, distorsión y Unison están apagados. El ensayo de panorama usa 65 % del valor original de Pan Spread (46/127). La relación global se aproxima, pero el [balance por nota](../calibration/dsp01/balance.csv) no sigue una reducción uniforme. Mediana del nivel derecho menos izquierdo en dB por ventanas interiores, con posibles colas de voces anteriores.

| MIDI | Referencia | Default | Panorama ×0,65 |
|---|---:|---:|---:|
| 60 | −1,47 | −5,23 | −3,29 |
| 63 | +0,60 | +1,28 | +0,83 |
| 65 | −2,57 | −0,32 | −0,20 |

La tercera nota se aleja. Revisar el orden de asignación de voces, la primera voz activa y las colas antes de modificar la ley de panorama. La relación lateral/central también responde al desequilibrio de canales.

### Compatibilidad mono de 088 Boa Bass

Con Pan Spread 127, Unison activo y efectos digitales apagados, el estímulo de tríada en Default pierde 7,98 dB al sumar a mono. Con [ejecución previa](../calibration/dsp01/phase88.csv) de 0,5, 1,5 y 3 segundos pierde 7,48, 4,37 y 5,33 dB respectivamente. Cambian conjuntamente fase e historia de voz. Con panorama a cero la pérdida desaparece. Desactivar Unison cambia también la asignación de las tres notas y no aísla únicamente el estéreo. Repetir con una sola nota y distintos registros antes de decidir una compensación. La grabación de escucha alterna estéreo y mono a igual ganancia para 0 y 1,5 s de ejecución previa.

### Verificación y próximos pasos

159 renders en la primera ejecución (80 de perfiles, 30 controles, 21 de fase y 28 de RA000). Al repetir la parte pública las 110 huellas de bank.csv coincidieron. No se extrae una conclusión de rendimiento con una sola muestra de CPU por caso. Ningún cambio de nivel en programas internos se clasifica como mejora de fidelidad.

- DSP-04 y DSP-05. Envolventes por velocidad, legato, polifonía y pérdida en mono de bajos con Unison.
- DSP-06. Modulación, PWM y sincronización en movimiento.
- DSP-07 y DSP-08. Escucha ciega a igual nivel y selección de variantes para la versión estable.
