# SON-01 · Comparación acústica sin instrumento propio

**Actualización.** [Auditoría de identidad](SON-01-IDENTIDAD.md). Las mediciones históricas se conservan. Solo RA000 queda activa por defecto para regresión provisional.
**Revisión posterior.** [Identidad de RA024 en disputa](SON-01-RA024.md). Se conserva la medición histórica, excluida de las nuevas comparaciones y del reproductor general. Para reproducir exclusivamente las tablas originales se usa la opción explícita de abajo.
17 de diciembre de 2026 · Motor de desarrollo 0.20, revisión `142dae0a968a2e1d28e8b35fcf1355faf112d97e`. El plan utiliza grabaciones externas. No requiere adquirir, pedir prestado ni grabar un Prophet-6.

## Primera medición

De los 16 programas inventariados en Reference A recuperamos cinco extractos de los archivos privados de escucha 0.8 y 0.9. Se verificaron las 15 huellas SHA-256 de audio, SysEx y eventos. Son interpretaciones reconstruidas de una misma fuente. No son cinco réplicas independientes. Los ocho registros de Bonedo tienen descriptores históricos y no se usaron como audio nuevo.

Cada fila resume cuatro renders del motor C++ a 48 kHz y 2× con 0, 0,5, 1,5 y 3 s de ejecución previa. Esto varía fase y Slop. Se igualó el RMS estéreo y se calculó el error espectral logarítmico absoluto medio en tres resoluciones, 512, 2048 y 8192 muestras, entre 40 Hz y 12 kHz. La tabla presenta medianas. Un error menor indica más proximidad en esa medida. No equivale a un porcentaje de fidelidad. La prueba excluye el procesamiento del DAW y la cadena adicional del plugin.

| Programa | Error espectral (dB) | Centroide referencia / motor (Hz) | Uso |
|---|---:|---:|---|
| 000 Brassed Off | 6,22 | 233 / 269 | Mejor referencia de interpretación |
| 024 Solid Bass | 13,92 | 537 / 178 | Prioridad de diagnóstico |
| 067 Carpenter Square | 11,14 | 297 / 210 | Revisar timbre y estéreo |
| 266 Sync Stack | 10,38 | 530 / 704 | Nota aislada de 1,6 s |
| 099 PolyModster | 13,11 | 300 / 309 | Extracto de 0,52 s |

Los tres primeros permiten alineación de envolventes hasta ±150 ms. En Solid Bass el ajuste varió entre −135 y +135 ms. Revisar primero notas, dinámica y articulación, después Unison, suboscilador, ruido y filtro. En Carpenter Square la relación RMS lateral/central fue 0,082 en la referencia y prácticamente cero en el motor. Verificar la cadena de captura antes de tocar el panorama. Los dos últimos casos son exploratorios. No se ajustaron envolventes a esos extractos.

## Prueba del filtro

Otros 24 renders variaron únicamente la frecuencia base del mapeo del filtro. No se cambiaron parámetros de producción.

| Programa | ×0,80 | Actual | ×1,25 |
|---|---:|---:|---:|
| Brassed Off | 6,85 | 6,22 | 5,92 |
| Solid Bass | 14,05 | 13,92 | 13,87 |
| Carpenter Square | 12,01 | 11,14 | 10,32 |

Aunque ×1,25 reduce el error espectral mediano en los tres casos, el centroide de Brassed Off se aleja hasta 284 Hz y el de Solid Bass apenas se mueve a 176 Hz. Se mantiene Default. No atribuir el desajuste a una causa única.

## Validación separada

La [serie de demos de los bancos de fábrica](https://www.youtube.com/watch?v=EaWZ_EQC99o) indica que utiliza las secuencias incluidas. Es candidata para contrastar la interpretación con los pasos del SysEx. Antes de admitirla hay que verificar el audio, su independencia de Reference A, el número de programa, las notas y el tempo. Todavía no se ha utilizado para medir. Se conserva intacta la [reserva de ocho programas](../calibration/filter_depth_holdout_v019.json) para la hipótesis original de profundidad de envolvente. No se usará para elegir el multiplicador del filtro.

## Reproducción

Con el ejecutable p6_render_events_cal compilado, Python, NumPy, SciPy y FFmpeg, desde la raíz del repositorio y en la revisión de motor indicada. Los ZIP originales y el HTML generado permanecen privados. Para el comparador se corrigió la etiqueta de rama que antes estaba fija en v0.19. Los JSON conservan las huellas de ejecución y la rama corregida.

```sh
python tools/prepare_recovered_online_suite.py plugin/assets/presets/sequential_factory.syx p6_referenceA_listen_v0.8.zip p6_referenceA_listen_v0.9.zip
base=142dae0a968a2e1d28e8b35fcf1355faf112d97e
python tools/compare_online_suite.py calibration/recovered_reference_suite_v019.csv --renderer build/p6_render_events_cal --profiles current --output reference_private/son --source-sha "$base" --source-branch alpha/analog-behavior --include-disputed
python tools/compare_online_suite.py calibration/recovered_reference_suite_v019.csv --renderer build/p6_render_events_cal --profiles-file calibration/son01/profiles.json --profiles low,high --cases RA000,RA024,RA067 --output reference_private/probe --source-sha "$base" --source-branch alpha/analog-behavior --include-disputed
python tools/son01_ab.py reference_private/son reference_private/AB.html
```

El reproductor usa siempre el render con cero segundos previos, sin selección por resultado. Aplica fundidos de 5 ms, iguala RMS y limita el pico común a 0,88 por ganancia lineal. El orden se sortea por par. Es una ayuda de escucha, no un ensayo estadístico. Ver [mediciones individuales](../calibration/son01/son.csv) y [pruebas del filtro](../calibration/son01/probe.csv).
