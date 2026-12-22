# DSP-22 · Ataque de There's Still Hope

22 de diciembre de 2026 · alpha/sonic-01 · base 894aba1

Se mantiene la sincronización de DSP-18. Para recuperar la entrada de [Factory 025 antes de DSP-18](DSP-21.md) se ofrece una variante de edición a **30 BPM**, Sync activo, con LFO Freq (NRPN 88) de 28 a 64. El programa original queda intacto. Se conserva el movimiento de las cuatro rutas y la ganancia. A otros tempos el LFO de la variante seguirá siendo casi cuatro veces más rápido que el del original. No se ha verificado la tabla de divisiones del Prophet-6.

## Qué retrasa el sonido

A 30 BPM la frecuencia de 0,08760 Hz se reduce a 0,02190 Hz. El triángulo comienza en −1. Con la rueda al máximo, el motor suma esa señal a la envolvente de amplitud y limita el resultado a cero por abajo. El filtro también se abre lentamente. En la nota 48 sostenida, quitar solo la ruta a volumen adelanta la primera muestra sobre −100 dBFS de 1760 a 398 ms. Quitar solo la ruta al paso bajo la adelanta a 1682 ms, pero el cruce de −60 dBFS pasa de 3582 a 1713 ms. Las rutas interactúan y esas diferencias no se suman.

| Rueda al máximo | Antes de DSP-18 | DSP-21 | Variante 64 |
|---|---:|---:|---:|
| Nota sostenida, cruce de −100 dBFS | 1075 ms | 1760 ms | 1078 ms |
| RMS del gesto B de 3 s | −37,90 | −98,11 | −38,09 |
| RMS de la toma de 12 s | −38,28 | −42,19 | −38,24 |

RMS en dBFS. La referencia histórica procede de DSP-21. Con 64 el cruce de −60 dBFS ocurre a 1176 ms. Con rueda abajo el gesto A sube 2,00 dB y la nota sostenida sube 0,09 dB. El valor 64 es el entero más cercano al ajuste que compensa la relación de tempo. También fue el más próximo al RMS histórico del gesto B entre 63, 64 y 65. [36 tomas](../calibration/dsp22/attack.csv). Las celdas vacías indican que no se alcanzó el umbral.

De 770 programas, seis tienen Sync activo y tempo guardado de hasta 60 BPM. En los otros cinco, el gesto B cruza −100 dBFS en 6,6 ms o menos y el tiempo cambia como máximo 0,06 ms al repetir a 120 BPM. [Controles](../calibration/dsp22/controls.csv). Esta prueba cubre el reloj interno, sin DAW ni hardware.

## Reproducción

Linux, C++20, Python y NumPy. Desde la raíz, con LIB apuntando a libp6core.a y un directorio nuevo de salida.

```sh
g++ -O3 -std=c++20 -Iinclude -Iplugin tools/dsp20.cpp "$LIB" -o /tmp/render22
python tools/dsp22.py /tmp/render22 /tmp/results22
python tools/dsp22_controls.py /tmp/render22 /tmp/results22
```

El ejecutor de DSP-20 procesa a 48 kHz y 2×. El WAV usa una ganancia común y fundidos finales de 10 ms. Gesto B a 0 y 3,5 s. Nota sostenida a 7 y 19,5 s. En cada par se escucha primero el original. El SysEx Still Hope 30 BPM es un Edit Buffer sin destino de banco. El audio se midió editando la velocidad en una copia temporal del banco antes de renombrar la variante.
