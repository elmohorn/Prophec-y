# DSP-03 · Fase y compatibilidad mono

19 de diciembre de 2026. Diagnóstico sobre 6f4af4c. Se conserva el sonido del plugin. La prueba de fase solo modifica una copia temporal de P6Voice.cpp.

## Boa Bass 088

El programa activa dos voces en Unison, Pan Spread 127, Slop 19 y dos osciladores de pulso por voz. No hay distorsión ni efectos digitales activos. Las primeras dos posiciones de panorama son −1 y +0,6. Se midieron notas individuales MIDI 36, 48, 60 y 72 a velocidad 0,8. Duración de 1,5 s más 0,5 s de cola, 48 kHz y 2×. Se probaron ocho tiempos de ejecución previa entre 0 y 3 s. Cambian la fase y la historia del motor. No son ocho instrumentos independientes.

[Datos por nota](../calibration/dsp03/boa.csv). Fold es el nivel RMS de (L+R)/2 menos el RMS estéreo en dB. Una señal solo a la izquierda pierde 3,01 dB con esta convención incluso sin cancelación. Las columnas bass miden 20–150 Hz sobre el clip completo. Los valores de voz corresponden a las señales después del filtrado y ganancia, reconstruidas a partir de la matriz de panorama. En 16 comparaciones los cálculos para panorama medio y centrado coincidieron con el render del motor dentro de 1e−10 por muestra.

| MIDI | Correlación entre voces | Fold original | Slop a cero | Segunda voz +90° | Segunda voz +180° |
|---|---:|---:|---:|---:|---:|
| 36 | −0,95 | −13,16 | −10,98 | −2,10 | −0,35 |
| 48 | −0,77 | −7,36 | −6,56 | −1,88 | −0,41 |
| 60 | −0,54 | −4,63 | −4,56 | −1,41 | −0,43 |
| 72 | −0,83 | −7,31 | −6,43 | −1,66 | −0,29 |

Medianas sobre los ocho inicios. Sin Unison queda una voz a la izquierda y el fold es −3,01 dB. Con Slop cero persiste la cancelación. En las 32 pruebas, centrar el panorama sube la señal mono una mediana de 2,67 dB pero reduce la estéreo 3,61 dB. A media apertura los cambios respectivos son +2,03 y −2,28 dB. Centrar la imagen es insuficiente para corregir la anticorrelación.

Se desplazó la fase inicial de ambos VCO de la segunda voz, sin cambiar suboscilador, semillas de ruido, Slop ni redisparo. Es un desplazamiento al preparar el motor, no una rotación del audio ni un reinicio en cada nota. La variante de 0° reproduce las 32 salidas originales de forma exacta. Con MIDI 36 y arranque inmediato, +90° sube el grave mono de −19,97 a −6,45 dB, mientras el grave estéreo pasa de −5,71 a −4,26 dB. Es una recuperación de señal mono. Con 180° se reduce mucho la separación y suben los picos.

## Control en otros programas

[384 renders](../calibration/dsp03/bank.csv) de los 16 programas con Unison activo y modo 1, cuatro notas, dos inicios (0 y 1,5 s) y tres desplazamientos. En Boa Bass, +90° eleva el nivel mono en los ocho casos y el pico aumenta hasta 3,06 dB antes del Master. En los 120 casos restantes, 46 ganan más de 1 dB en mono y 8 pierden más de 1 dB. El peor es 263 SquareFunk en MIDI 48 tras 1,5 s (−5,00 dB). A +180° diez pierden más de 1 dB. Estas cifras son de nivel mono absoluto, no de fold. No se infiere clipping del VST a partir del pico interno.

Mantener los ajustes originales. La prueba no establece qué hace el Prophet-6 físico. Siguiente control propuesto para 088 y 263, medir notas repetidas y sostenidas dentro de una sesión sin reiniciar el motor, con margen de pico y escucha a igual nivel. No generalizar una fase fija a todo el banco.

## Reproducción en Linux

Desde la raíz con g++, NumPy y biblioteca estática p6core sin LTO. La variante enlaza la copia de P6Voice antes del archivo estático para sustituir solo esa unidad. Usar una carpeta temporal nueva.

```sh
set -e
work=$(mktemp -d)
python tools/dsp03_phase.py "$work/phase.cpp"
g++ -std=c++20 -O2 -Iinclude tools/dsp03_unison.cpp build/libp6core.a -o "$work/original"
g++ -std=c++20 -O2 -Iinclude -DDSP03_PHASE_PROBE tools/dsp03_unison.cpp "$work/phase.cpp" build/libp6core.a -o "$work/probe"
g++ -std=c++20 -O2 -Iinclude tools/dsp03_bank.cpp "$work/phase.cpp" build/libp6core.a -o "$work/bank"
for n in 36 48 60 72; do
  "$work/original" "$work" "$n"
  "$work/probe" "$work" "$n"
  "$work/bank" "$n" > "$work/bank$n.csv"
done
awk 'NR==1 || FNR>1' "$work"/bank*.csv > "$work/results.csv"
OPENBLAS_NUM_THREADS=1 python tools/dsp03_analysis.py "$work" "$work/boa.csv"
```
