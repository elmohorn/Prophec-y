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

## Sesiones continuas · decisión sobre el desplazamiento fijo

[Resultados de 48 sesiones](../calibration/dsp03/session.csv). Se prepara el motor una vez por programa y variante en los 16 programas con dos voces de Unison. Se ejecutan dos vueltas de 12 s sin reiniciar la fase, las voces ni los efectos. Cada tramo dura 4 s e incluye su cola y la historia de los anteriores. Se mantiene el modo de prioridad y redisparo del preset.

- Hold. MIDI 36 durante 3,5 s.
- Repeat. Seis notas MIDI 48 de 250 ms a intervalos de 500 ms.
- Legato. MIDI 36, 43, 48, 46, 41 y 36 de 600 ms a intervalos de 500 ms.

La velocidad es 0,8 y la tasa 48 kHz a 2×. La versión de control a 0° reproduce los 96 registros numéricos originales y los archivos flotantes de 088 y 263 byte a byte. Las comparaciones son por ventana, con distinta historia entre vueltas. No equivalen a réplicas independientes.

| Fase adicional | Mediana del cambio mono | Sube más de 1 dB | Baja más de 1 dB | Mayor aumento del pico |
|---|---:|---:|---:|---:|
| 90° | +0,20 dB | 24/96 | 10/96 | +2,86 dB |
| 180° | +0,37 dB | 36/96 | 12/96 | +3,80 dB |

En 088 el nivel mono absoluto de la primera nota sostenida sube 13,07 dB a 90° y 16,05 dB a 180°. En la segunda vuelta baja 0,38 y 3,16 dB respectivamente. La pérdida al sumar a mono en el original cambia de 13,81 a 1,76 dB. En la segunda vuelta de 263, 90° reduce el nivel mono de las repeticiones 2,12 dB y el legato 2,05 dB. Los picos se miden antes del Master.

Se descarta un desplazamiento fijo global. La cancelación cambia dentro de la sesión. Esta prueba no distingue por sí sola la contribución del tiempo previo, las colas y la modulación. Mantener los osciladores libres. Al estudiar DSP-04 conservar la misma secuencia, variar el tiempo de inicio y separar la primera nota de los ataques posteriores.

Para reproducir después de generar phase.cpp con el procedimiento previo, usar una carpeta separada para las muestras de sesión.

```sh
mkdir -p "$work/session" "$work/control"
g++ -std=c++20 -O2 -Iinclude tools/dsp03_session.cpp "$work/phase.cpp" build/libp6core.a -o "$work/session-test"
g++ -std=c++20 -O2 -Iinclude -DDSP03_ORIGINAL tools/dsp03_session.cpp build/libp6core.a -o "$work/control-test"
"$work/control-test" 0 "$work/control" > "$work/control/result.csv"
for d in 0 90 180; do
  "$work/session-test" "$d" "$work/session" > "$work/session/$d.csv"
done
cmp "$work/control/result.csv" "$work/session/0.csv"
for n in 88 263; do cmp "$work/control/$n-0.raw" "$work/session/$n-0.raw"; done
awk 'NR==1||FNR>1' "$work/session/0.csv" "$work/session/90.csv" "$work/session/180.csv" > "$work/sessions.csv"
python tools/dsp03_listen.py "$work/session" "$work/audio"
```

Los archivos de escucha usan una ganancia común por preset. El extracto de 088 alterna las fases original y +90° en mono en ambas vueltas. Se aplican fundidos breves en los cortes.
