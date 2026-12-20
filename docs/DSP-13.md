# DSP-13 · Curva del filtro pasaaltos

20 de diciembre de 2026 · alpha/sonic-01 · base 77df85a

## Decisión

Conservar el HPF actual, el paneo DSP-11, el Master y los programas originales. La prueba compara tres leyes de frecuencia en copias de diagnóstico. No añade controles al plugin.

## Barrido y resonancia

Se probaron las 165 posiciones del control con resonancia 0, 0,5 y 1. La intermedia es la media geométrica de las frecuencias base antes de modular y limitar. La variante experimental usa solo la ley HPF de Reference A, con base 40 Hz, extremo 20 kHz y exponente 4. Se conserva la ley del LPF en los tres casos.

| Medición | Actual | Intermedia | Experimental |
|---|---:|---:|---:|
| Corte al mínimo | 8,18 Hz | 18,08 Hz | 40 Hz |
| Corte en 76 | 659 Hz | 187 Hz | 53 Hz |
| Corte en 95 | 1976 Hz | 399 Hz | 81 Hz |
| Ganancia a 50 Hz, mínimo y resonancia 0 | −0,23 dB | −1,07 dB | −4,30 dB |
| Ganancia a 50 Hz, mínimo y resonancia máxima | +0,23 dB | +1,21 dB | +8,55 dB |
| Ganancia a 110 Hz, HPF en 76 y LPF en 440 Hz, sin resonancia | −32,40 dB | −12,88 dB | −2,88 dB |

El [barrido](../calibration/dsp13/sweep.csv) registra el corte solicitado por la voz sin modulación, limitado a 43,2 kHz internos. Se midió la respuesta a un impulso de amplitud 0,01 durante 5 s a 96 kHz mediante Goertzel. La última columna añade el LPF con drive 1. La resonancia puede invertir el efecto sobre el grave incluso con el control de corte al mínimo.

## Material del Prophet-6

Los cinco programas asociados a [grabaciones recuperadas](../calibration/dsp13/references.csv) tienen HPF en cero. Con notas reconstruidas y ventanas del manifiesto, se comparó la energía relativa por banda entre 20 Hz y 16 kHz. Los límites interiores son 150, 500, 2000 y 8000 Hz. La última columna promedia el error absoluto en dB de las cinco bandas con igual peso, incluidas bandas de energía muy baja.

En Brassed Off y Carpenter Square la curva actual se acerca más a la proporción de graves grabada. En Solid Bass la experimental reduce el error de graves de 7,27 a 7,18 dB. Persiste una diferencia mucho mayor que la mejora. Sync Stack y PolyModster son exploratorias. Los barridos públicos sin posición sincronizada del mando tampoco permiten calibrar los valores 76 y 95. La evidencia disponible no permite establecer la curva física.

## Banco completo

[Factory](../calibration/dsp13/factory.csv) y [OMOM](../calibration/dsp13/omom.csv) suman 770 programas, cada uno con rueda abajo y arriba. Se usó el gesto de tres segundos de DSP-08, 48 kHz, 2×, Master −29 dB y atenuación de fábrica. Todas las mediciones son previas a igualar el audio de escucha. Se considera bajo un RMS estéreo inferior a −60 dBFS. Cruzar ese umbral no demuestra que el programa suene como el original.

| Resultado por 1540 tomas | Actual | Intermedia | Experimental |
|---|---:|---:|---:|
| Tomas de nivel bajo | 23 | 13 | 11 |
| Tomas que salen del grupo de nivel bajo | 0 | 10 | 12 |
| Tomas que entran al grupo | 0 | 0 | 0 |
| Cambio absoluto ≥3 dB RMS fuera del grupo original | 0 | 175 | 227 |
| Pérdida ≥3 dB en graves con graves originales sobre −60 dBFS | 0 | 39 | 100 |
| Programas distintos con esa pérdida | 0 | 28 | 68 |
| Pico de muestra antes de protección, dBFS | −6,53 | −6,47 | −5,21 |

Graves de 20 a menos de 150 Hz mediante Welch, ventanas Hann de 12.000 muestras y solapamiento del 50 %, promediando potencia de ambos canales. Ninguna toma activó la protección ni produjo valores no finitos. El RMS de control reproduce DSP-08 con las actualizaciones DSP-09 y DSP-11 dentro de 0,001 dB. Se contrastaron también los 36 pares de DSP-12. Sin prueba en DAW.

### Escucha A/B/C

Cada bloque contiene actual, intermedia y experimental en ese orden, con RMS igualado y 0,5 s de silencio entre ejemplos. Los valores de la tabla son RMS originales en dBFS.

| Inicio | Programa y rueda | A | B | C |
|---|---|---:|---:|---:|
| 0 s | Magic Flourish, abajo | −81,79 | −68,28 | −63,05 |
| 10,5 s | Pedestrian Pad MD, abajo | −73,34 | −44,17 | −34,92 |
| 21 s | Solid Bass, arriba | −68,71 | −72,41 | −78,42 |

Para DSP-14 se propone anclar el tramo bajo a la curva actual y probar una transición suave en la zona media. Medir de nuevo pérdidas, resonancia y cambios fuera del grupo. Mantener el experimento fuera del plugin mientras falte evidencia para adoptar el cambio.

### Reproducción

Linux, g++ C++20, biblioteca estática de la misma revisión, Python con NumPy y SciPy. Usar una ruta de trabajo nueva con unos 6 GB libres. Las grabaciones y los SysEx privados se excluyen de Git. Sin el directorio privado se omite la comparación con grabaciones.

```sh
bash tools/dsp13_run.sh build/libp6core.a /tmp/dsp13
bash tools/dsp13_probes.sh build/libp6core.a /tmp/dsp13 stock mid ref
python tools/dsp13_analysis.py /tmp/dsp13 /tmp/dsp13/results /tmp/dsp13/listen.wav
```
