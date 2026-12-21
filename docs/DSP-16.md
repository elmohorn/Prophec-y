# DSP-16 · Rueda, fase del LFO y resonancia

20 de diciembre de 2026 · alpha/sonic-01 · base cbddc97

**Actualización [DSP-17](DSP-17.md).** Este ensayo aísla la fase con notas directas al motor. Al tocar Tin Man por la ruta MIDI con los ajustes de fábrica, Sync reinicia la fase en la primera tecla y el arpegiador está activo. En esa prueba la dispersión fue de 0,31 dB.

**Decisión.** Conservar el motor, la curva HPF y el paneo actuales. La fase inicial cambia el nivel de estos ataques mucho más que avanzar una unidad de rueda. Suavizar el movimiento de la rueda no resolvería la variación que ya existe con el control fijo. Se desconoce cuánto varía el Prophet-6 físico en las mismas condiciones.

## Rueda fija

[Resumen de sensibilidad](../calibration/dsp16/summary.csv). RMS estéreo de una nota MIDI 48 a velocidad máxima mantenida dos segundos. Cada salto compara dos ejecuciones independientes con la misma fase y posiciones consecutivas. La dispersión compara el máximo y el mínimo de cuatro fases en una misma posición. Todos los valores son dB.

| Programa y HPF | Mayor salto | Posiciones | Salto sin resonancia HPF, máximo del recorrido | Mayor dispersión por fase | CC1 |
|---|---:|---|---:|---:|---:|
| Tin Man actual | 1,38 | 27–28 | 0,24 | 17,20 | 58 |
| Tin Man híbrido | 1,04 | 7–8 | 0,18 | 15,78 | 127 |
| Space Duck AB actual | 0,84 | 114–115 | 0,35 | 8,18 | 59 |
| Space Duck AB híbrido | 1,00 | 25–26 | 0,42 | 2,19 | 17 |
| Pedestrian Pad MD actual | 0,23 | 112–113 | 0,25 | 1,35 | 66 |

En Tin Man actual, CC1 58, iniciar a 0° produjo −36,54 dBFS frente a −53,74 a 180°. Anular la resonancia reduce el salto máximo entre vecinos pero aumenta la dispersión máxima por fase a 21,48 dB en CC1 127. En Space Duck AB la híbrida reduce la dispersión mientras aumenta el mayor salto. Los indicadores responden a fenómenos diferentes.

## Duración, modulación y movimiento

- **Tin Man.** LFO triangular de 0,1145 Hz, sustain de amplitud cero. En el motor actual el segundo final quedó por debajo de −101 dBFS en todas las posiciones y fases. En la [prueba de tres ciclos](../calibration/dsp16/cycles.csv) los dos últimos alcanzan el piso de medición de −200 dBFS. Sostener la tecla no prolonga el ataque. Se usó la frecuencia interna del programa sincronizable sin reloj del host.
- **Space Duck AB.** LFO triangular de 13,69 Hz. Con rueda al máximo en la curva actual los primeros tres ciclos dieron −38,13, −35,55 y −37,54 dBFS. Esos ciclos incluyen la evolución de la envolvente.
- **Pedestrian Pad MD.** El LFO de sierra a 4,02 Hz modula la afinación de ambos osciladores. Al [desactivar esos dos envíos](../calibration/dsp16/osc_control.csv) con fase de 90° los dos extremos de rueda dieron el mismo RMS, −75,10 dBFS. Su bajo nivel persiste.
- **Rueda en movimiento.** [Comparación de barridos](../calibration/dsp16/motion.csv) del motor actual con un paso cada 31,25 ms y retorno, directo o con rampa lineal de 5 ms por cambio. Las diferencias de RMS global fueron menores de 0,02 dB. El residuo relativo en Pedestrian Pad MD fue −4,51 dB, compatible con cambios de fase al modular afinación. La similitud de nivel medio no permite descartar clics ni afirmar equivalencia audible.

## Escucha

El WAV empieza con dos ataques de Tin Man a CC1 58 a 0° y 180° con ganancia común. A los 5, 13,5 y 22 segundos se oyen Tin Man, Space Duck AB y Pedestrian Pad MD en barridos de ocho segundos, con la rueda subiendo y bajando. Se repite Tin Man cada medio segundo y se sostienen los otros dos. Ganancia fija por barrido para escuchar cada programa, sin suavizado añadido. No comparar niveles absolutos entre programas.

## Reproducción

5.120 tomas fijas, 30 de tres ciclos, dos de control de afinación y seis barridos. Cuatro fases iniciales a intervalos de 90°, 128 valores de CC1 y dos ajustes de resonancia HPF. Se compararon las dos leyes de DSP-14 en Tin Man y Space Duck AB y la actual en Pedestrian Pad MD. Los archivos por programa terminan en 0 para actual y 1 para híbrida. hp_res 1 conserva la resonancia del preset. attack abarca los primeros 250 ms y tail el segundo final. Motor a 48 kHz y 2× con efectos y salida de fábrica. Fases impuestas en una copia temporal del LFO. Prueba offline sin DAW.

Desde la raíz, con p6core estático, g++ C++20, NumPy y SciPy, usar una ruta nueva.

```sh
bash tools/dsp16_run.sh build/libp6core.a /tmp/dsp16
python tools/dsp16_analysis.py /tmp/dsp16 /tmp/dsp16/results
```

Siguiente prueba propuesta para DSP-17. Comparar el reinicio de fase al iniciar el transporte, el reloj externo y las notas repetidas con sincronización activada y desactivada.
