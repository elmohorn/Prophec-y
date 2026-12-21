# DSP-20 · Auditoría integral de la alfa

21 de diciembre de 2026 · alpha/sonic-01 · motor ef2197b

**Decisión.** Mantener el motor, las ganancias y el paneo aprobado. Priorizar la investigación de transitorios de filtro y la validación en DAW. El ensayo utiliza el router MIDI, scheduler, sintetizador, efectos de programa y salida protegida. No incluye la interfaz JUCE, el host ni Character FX adicional.

## Banco completo

Dos gestos de tres segundos por programa. Motor a 48 kHz, 2×, Master −29 dB, atenuación de fábrica y protección activa. Se respetan el reloj interno y el arpegiador de cada programa.

- A, gesto 0. Rueda al mínimo. Notas 48, 52, 55, 60, 64 y 67 separadas por 250 ms. Velocidades 96, 48, 80, 112, 127 y 127. Soltar bajo pedal a los 1,75 s y levantar pedal a los 2,25 s.
- B, gesto 1. Rueda al máximo. Nota 48 sola durante un segundo, añadir las otras cinco notas, añadir 72 a los 1,5 s y soltar todo a los 2 s. Velocidad 127. El RMS del primer segundo coincide con DSP-18 dentro de 0,0002 dB en los 770 programas. A y B cambian ejecución y rueda simultáneamente.

[Factory A](../calibration/dsp20/factory_0.csv) · [Factory B](../calibration/dsp20/factory_1.csv) · [OMOM A](../calibration/dsp20/omom_0.csv) · [OMOM B](../calibration/dsp20/omom_1.csv)

| Medición | Resultado |
|---|---:|
| Tomas con muestras no finitas, recorte o protección activa | 0 de 1540 |
| Mayor pico estimado con interpolación 4× | −5,42 dBTP en Bat Cavern SH |
| Mediana del RMS estéreo | −33,49 dBFS |
| RMS por debajo de −60 dBFS | 22 tomas de 16 presets |
| Pérdida superior a 6 dB al sumar a mono | 7 tomas de 5 presets |
| Diferencia absoluta entre canales mayor de 6 dB | 17 tomas de 13 presets |

La medición mono usa (L+R)/2 y se compara con la potencia estéreo media. lr es izquierda menos derecha en dB. Los valores extremos incluyen programas muy débiles. Los indicadores no definen por sí solos un fallo.

## Pruebas dirigidas

[Controles de aislamiento](../calibration/dsp20/focus.csv) · [Church Organ AB](../calibration/dsp20/church.csv)

- **Distorsión.** 195 programas tienen distorsión activa. Se repitieron 390 tomas desactivando únicamente ese control. residual expresa la potencia de la diferencia después de ajustar por mínimos cuadrados una ganancia común a la copia sin distorsión, relativa a la salida original. Incluye el efecto sobre los procesadores posteriores. No mide THD ni demuestra distorsión indeseada.
- **Church Organ AB.** Se repitió la tríada 36/40/43 de DSP-06 con el motor directo. A −29 dB el pico fue −24,63 dBTP. A 0 dB sin protección se estimaron +4,37 dBTP y con protección −1,48 dBTP con reducción de 2,48 dB RMS. El techo de muestra sigue en −1,50 dBFS. La protección cambia la dinámica a ese nivel.
- **Ataques lentos.** Con nota 48 sostenida y rueda arriba, There's Still Hope y Modern Steel cruzaron −100 dBFS de muestra a los 1,76 y 1,52 segundos. El silencio del primer segundo no implica ausencia de señal. MW HP Trip CM produjo señal en ambas posiciones, cerca de −55 dBFS RMS en el banco. Pedestrian Pad MD sigue por debajo de −76 dBFS en las dos pruebas largas.
- **Estéreo.** Boa Bass pierde 10,33 dB en B y 7,97 en A. También destacan Distorted Tri Lead, Deep Pocket, Double Transistor y StereoPlasticBass DN. Al centrar las voces en las siete tomas, la pérdida quedó por debajo de 0,06 dB. Centrar modifica el carácter y también puede alterar el nivel. No se aplicó a los programas.

## Transitorios

El [detector](../calibration/dsp20/edges.csv) selecciona el máximo absoluto de la segunda diferencia por ventana de 10 ms. Exige amplitud de al menos 0,005, cuatro veces el máximo y doce veces el RMS de los vecinos en ±5 ms excluyendo ±6 muestras. Omite bordes incompletos. Marcó 1022 candidatos en 172 tomas de 124 programas. Incluye ataques, oscilaciones y articulaciones intencionales. No equivale a un recuento de clics audibles.

Steam Engine Arp SH en B dio 31 marcas. Sin efectos digitales se mantuvieron 31, sin arpegiador 30, con 4× 24 y sin filtros cero. PluckedSonar DN en B presenta un evento 29 muestras después de añadir cinco notas. Desaparece al puentear los filtros. En Synthecisms las marcas persisten incluso sin filtros. No hay una única causa demostrada. Para DSP-21 se propone contrastar el mismo historial con y sin la nota disparadora, medir ambos filtros por separado y escuchar ventanas cortas antes de modificar el motor.

## Rendimiento

Linux AMD EPYC 9V45. Tiempo de CPU del hilo por bloque completo de 256 muestras, como porcentaje de 5,33 ms. Incluye el envío de eventos, salida y copia en memoria, excluye carga y escritura en disco. Se midieron 562 bloques completos por toma. La mediana de los P95 fue 13,97 %. En paralelo, 350 de 865.480 bloques superaron el presupuesto. La carga simultánea condiciona estas cifras.

Se [repitieron en serie](../calibration/dsp20/serial.csv) siete presets exigentes con los dos gestos tres veces. Las 42 tomas reprodujeron las muestras originales byte por byte. El mayor P95 fue 24,94 %, el mayor P99 49,89 % y cinco de 23.604 bloques superaron el presupuesto. La medición no incluye el tiempo que el sistema desprograma el hilo ni permite afirmar que haya cortes en el DAW.

## Reproducción

Linux, g++ C++20, Python con NumPy y SciPy, p6core estático de la misma revisión. Usar un directorio nuevo con 3 GB libres. Las cifras de CPU variarán entre ejecuciones.

```sh
R=/tmp/dsp20
D=$R/results
bash tools/dsp20_run.sh build/libp6core.a "$R"
python tools/dsp20_analysis.py "$R" "$D"
bash tools/dsp20_recheck.sh "$R" "$D"
bash tools/dsp20_focus.sh "$R"
g++ -O3 -std=c++20 -Iinclude tools/dsp06_poly.cpp build/libp6core.a -o "$R/poly"
g++ -O3 -std=c++20 tools/dsp07_guard.cpp -o "$R/guard"
"$R/poly" "$R/triad" 14
"$R/guard" "$R/triad/14_triad36_0.raw" >"$R/triad/guard.raw"
python tools/dsp20_focus.py "$R" "$D" "$R/triad"
python tools/dsp20_report.py "$R" "$R/Prophec-Y-DSP20.html" "$D"
```
