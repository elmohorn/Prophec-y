# DSP-06 · Polifonía, colas y margen de salida

19 de diciembre de 2026 · alpha/sonic-01 · Motor 881154b

## Hallazgos

Church Organ AB (OMOM 014) con su configuración de fábrica supera el fondo de escala con una tríada grave y Master a 0 dB. El resultado depende del registro. Picos estimados a 4× para tríadas mayores en posición fundamental, velocidad 127 y 1,5 s de tecla pulsada.

| MIDI | Master 0 dB | Master −29 dB |
| --- | ---: | ---: |
| 36, 40, 43 | +4,37 dBTP | −24,63 dBTP |
| 48, 52, 55 | −1,72 dBTP | −30,72 dBTP |
| 60, 64, 67 | −2,86 dBTP | −31,86 dBTP |
| 72, 76, 79 | −7,78 dBTP | −36,78 dBTP |

En el primer caso 3548 cuadros estéreo superaron ±1 en al menos un canal. OutputStage conserva la señal flotante y aplica ganancia lineal. El recorte depende de la cadena posterior. Se mantiene la ganancia actual. No se añadió limitador ni se cambió la asignación de voces.

## Banco

[Resultados de los 44 casos](../calibration/dsp06/poly.csv) en 48 kHz, 128 muestras por bloque de medición, 2×, calibración estándar, Character fuera de ruta y sin arpegiador. Motor C++ y etapa de salida del plugin, sin host ni automatización. Para cada uno de Brassed Off (000), Thick Low Strings (013), Alien Rainforest (490) y Church Organ AB se probaron cuatro tríadas con el programa original y con efectos A/B y distorsión apagados, además de tres variantes polifónicas secas. Se comparó cada muestra con la ganancia esperada de cinco ajustes de Master.

| Master | Casos que alcanzan 0 dBTP | Pico estimado máximo |
| --- | ---: | ---: |
| −29 dB | 0/44 | −11,13 dBTP |
| −18 dB | 0/44 | −0,13 dBTP |
| −12 dB | 12/44 | +5,87 dBTP |
| −6 dB | 35/44 | +11,87 dBTP |
| 0 dB | 40/44 | +17,87 dBTP |

El máximo correspondió a Alien Rainforest. Las filas incluyen variaciones de un mismo caso y no estiman una frecuencia de fallos del banco completo. Estimación por interpolación polifásica 4× con ventana Kaiser. Las columnas de nivel del CSV corresponden a Master 0 dB.

## Séptima nota

Se transcribieron los eventos de poly-steal.mid a 25 muestras por tick. MIDI 69 entra en los ticks 1561 y 7033, primero con seis teclas pulsadas y luego 63,02 ms después de soltarlas. Se comprobaron seis voces activas en ambas entradas. La velocidad de la séptima nota fue 102 (poly), 16 (soft) o 127 (hard). Cada control omite solo la entrada analizada y conserva exactamente las muestras anteriores. La referencia solo_step_102 toca únicamente las dos entradas de MIDI 69 sin acordes, con otra historia de voces.

Se compara el máximo cambio entre muestras en 2 ms con los 10 ms anteriores. En Church Organ AB el cociente de 164,77 durante el release procede de una pendiente previa de solo 0,0000764. El salto de 0,01259 resulta menor que el ataque aislado de 0,02002. Con teclas pulsadas se midió 0,13725 frente a 0,13972 al omitir la nota. Estos datos no permiten atribuir un clic al robo de voces ni descartar defectos intermitentes.

El A/B alterna señal flotante y recorte simulado a ±1 antes de igualar RMS. Primero la tríada grave y luego el MIDI polifónico seco. Para aislar un clic residual conviene comparar reproducción y exportación flotante en el DAW a −29 dB, con el mismo MIDI y sin procesadores en el bus.

## Reproducción

Desde la raíz, con p6core estático, NumPy y SciPy.

```sh
g++ -std=c++20 -O3 -Iinclude tools/dsp06_poly.cpp build/libp6core.a -o /tmp/poly
mkdir -p /tmp/check06
for id in 14 0 13 490; do /tmp/poly /tmp/check06 "$id" || exit 1; done >/tmp/check06/counts.csv
python tools/dsp06_analysis.py /tmp/check06 > /tmp/poly.csv
python tools/dsp06_listen.py /tmp/check06 /tmp/organ.wav
```
