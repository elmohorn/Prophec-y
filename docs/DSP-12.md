# DSP-12 · Presets de nivel bajo

20 de diciembre de 2026 · alpha/sonic-01 · Motor 9dd4019

## Decisión

Se mantienen el paneo DSP-11, las ganancias y los archivos de fábrica. En las 23 tomas por debajo de −60 dBFS RMS de [DSP-08](DSP-08.md), pertenecientes a 15 presets, quitar ambos filtros elevó el RMS entre 19,9 y 40,4 dB. Esta prueba ubica el origen de la atenuación. Al eliminar los filtros también cambia el timbre, por lo que el incremento no sirve como receta de compensación.

En las 23 tomas, retirar solo el pasabajos recuperó al menos 10 dB en 21, retirar solo el pasaaltos en 11 y abrir el VCA en 5. Los grupos se solapan. Las 23 tomas y los tres programas de contraste se analizaron con el motor posterior a DSP-11.

## Tres casos prioritarios

Niveles de salida RMS en dBFS, con rueda abajo y el mismo gesto de tres segundos. Los cambios de HPF en la tabla afectan solo al pasaaltos. El corte indicado en el texto es la media geométrica entre voces activas y muestras internas, no la posición física del dial.

| Programa | Original | Sin HPF | Sin LPF | Curva HPF de Reference A | VCA abierto |
| --- | ---: | ---: | ---: | ---: | ---: |
| Factory 482 · Magic Flourish | −81,79 | −58,17 | −58,91 | −63,05 | −62,99 |
| OMOM 214 · Pedestrian Pad MD | −73,34 | −36,58 | −67,51 | −34,92 | −69,64 |
| OMOM 031 · MW HP Trip CM | −49,67 | −49,67 | −50,41 | −49,67 | −38,78 |

**Magic Flourish.** HPF de 477 Hz y LPF de 269 Hz. El corte del HPF fue superior al del LPF durante el 100 % de las muestras activas. Los filtros tienen pendientes graduales y aún pasa señal. El sustain de amplitud es 5/127. Con el acorde de ocho segundos el nivel siguió bajo, −82,68 dBFS. El volumen del programa ya está al máximo.

**Pedestrian Pad MD.** HPF de 2642 Hz frente a LPF de 304 Hz durante el gesto, también cruzados el 100 % del tiempo. La curva alternativa bajó el primero a 108 Hz y recuperó 38,43 dB. Retirar Poly Mod recuperó 8,59 dB. Quitar el envío directo de la envolvente de filtro hizo caer el nivel otros 27,50 dB. La envolvente ayuda a abrir la banda. El volumen de programa ya es 127/127.

**MW HP Trip CM.** Se reprodujo señal con rueda abajo y arriba (−49,67 y −50,60 dBFS). Quitar ambos filtros cambió el nivel en −0,74 y +0,19 dB. Con rueda abajo, el sustain de amplitud es 35/127, el volumen es 84/127 y la cadena de delay digital y reverb Spring reduce el RMS de la ventana en 6,53 dB. Llevar el volumen del programa al máximo recupera 3,59 dB. Abrir el VCA recupera 10,89 dB pero elimina su articulación. Quitar Poly Mod recupera 5,17 dB. Los cambios individuales no son aditivos. Sigue pendiente reproducir el silencio reportado en el host.

## Controles y límites

- En Beam Me Up AB, cambiar el gesto breve por un acorde sostenido a velocidad máxima recuperó 34,39 dB con rueda abajo. Cambian a la vez duración, velocidad y articulación.
- Con rueda arriba, desconectar el LFO recuperó 38,59 dB en Solid Bass, 33,53 en Double Transistor y 21,69 en Cinequence. Una medición puntual de bajo nivel puede depender de la fase de modulación.
- Cambiar solo la curva del HPF recuperó al menos 10 dB en 10 de las 23 tomas, pero empeoró Solid Bass en 9,71 dB con rueda arriba. La curva candidata de Reference A v0.9 no está verificada contra el instrumento físico. No se eligió la variante de mayor volumen como referencia de fidelidad.

Siguiente prueba propuesta para DSP-13. Barrer el control del HPF con señal conocida y comparar las curvas actual, Reference A e intermedia. Medir respuesta en graves, resonancia, interacción con el LPF y efectos sobre el banco completo antes de adoptar una curva nueva.

## Método y evidencia

[Parámetros crudos](../calibration/dsp12/parameters.csv) · [Mediciones por etapa](../calibration/dsp12/stages.csv) · [Diferencias por variante](../calibration/dsp12/comparison.csv).

El verificador cotejó los bytes declarados por ProgramLayout con los parámetros decodificados de los 770 programas y comprobó cortes, cantidades de envolvente, tiempos ADSR, sustain, volumen y destinos LFO frente a las reglas internas. Es una prueba de coherencia interna, no una validación independiente de las direcciones SysEx ni de las curvas físicas.

18 programas, dos posiciones de rueda, 11 condiciones, 396 renders. Se incluyen los 15 programas de bajo nivel, MW HP Trip CM y dos controles, Brassed Off y Church Organ AB. Motor a 48 kHz y 2×, sin Character adicional, Master −29 dB y protección activa. Se replicó el gesto escalonado de DSP-08. En held se pulsaron las seis notas simultáneamente con velocidad 127 durante seis segundos más dos de release.

Las columnas mixer, hp, lp y vca son RMS de muestras internas por voz activa antes de sumar, sin Master. gain es el RMS del coeficiente del VCA en dB. crossed_pct mide la fracción con HPF por encima del LPF. before_fx aplica el mismo Master nominal a la señal previa a los efectos digitales. rms y peak miden la salida estéreo completa. Los deltas usan como referencia el RMS original con la misma rueda. no_filter_env quita solo el envío directo de la envolvente a ambos filtros. open_vca fija ganancia unitaria mientras la voz está activa. hp_curve sustituye únicamente los parámetros de la ley del HPF. Los puentes de diagnóstico se hacen sobre una copia desechable de P6Voice. Los 108 renders de referencia, acorde y curva alternativa coincidieron byte por byte con los generados sin instrumentación.

Desde la raíz, con p6core estático y NumPy en Linux, ejecutar en un directorio de salida nuevo.

```sh
bash tools/dsp12_run.sh build/libp6core.a /tmp/dsp12
python tools/dsp12_analysis.py /tmp/dsp12 /tmp/dsp12.wav
```

El WAV iguala el RMS de cada segmento solo para evaluar timbre. Primero Magic Flourish y luego Pedestrian Pad MD, cada uno con la curva original y después la variante HPF, rueda abajo. Al final MW HP Trip CM con la curva original y rueda abajo y arriba. La ganancia de escucha no se aplica al motor.
