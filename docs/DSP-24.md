# DSP-24 · Cierre de voces con modulación de amplitud

22 de diciembre de 2026 · alpha/sonic-01 · base 1f9f692

**Corrección en la alfa.** Una voz podía quedar con ganancia positiva por el LFO o la presión cuando la envolvente del amplificador entraba en reposo. La siguiente muestra interna pasaba a cero. Ahora, si aún hay señal y no hay una transición en curso, se interpola la última muestra hacia cero durante 0,4 ms antes de la decimación. Se reutiliza la transición de DSP-05. Si se reasigna la voz durante ese intervalo, la interpolación continúa hacia la nueva señal. La voz queda disponible inmediatamente. No cambian la asignación, la envolvente, los filtros, el paneo ni los bancos.

## Sesiones continuas

24 programas seleccionados por reportes previos, transitorios, rutas de amplitud o controles. Cada toma dura 12 s a 48 kHz y 2× con el Master inicial y protección activa. Se alternan notas cortas de velocidad 40 y 127, un acorde de seis notas, una séptima, sustain y cambios rápidos de acorde de velocidad 32 y 127. Se repite con la rueda al máximo y se dejan dos segundos finales. No se reinicia el motor entre secciones. La séptima encuentra seis voces activas en 38 de 48 ocasiones. Esto incluye unísono y arpegios y no demuestra por sí solo un robo de voz.

[Resultados por evento](../calibration/dsp24/events.csv). Los registros de eventos, voces activas y pedal coinciden antes y después. Once tomas completas son idénticas, incluidas Church Organ AB, MW HP Trip CM, PluckedSonar, Sonar Drums y Boa Bass. Sin valores no finitos. Pico máximo final de 0,34935 en amplitud lineal.

| Ventanas con segunda diferencia absoluta mayor de 0,01 | Ventanas | Antes | Después |
|---|---:|---:|---:|
| Descenso de voces activas durante process | 423 | 74 | 55 |
| Nota corta, inicio | 384 | 97 | 97 |
| Acorde | 432 | 154 | 154 |
| Séptima | 48 | 16 | 16 |
| Note Off | 816 | 78 | 71 |
| Soltar pedal | 48 | 7 | 6 |

Se toma el máximo entre canales desde dos muestras antes del evento hasta 39 después, usando el inicio de cada tripleta. Se agrupan mensajes simultáneos del mismo tipo. Las ventanas pueden solaparse. El umbral orientativo detecta también ataques musicales. Esta métrica local difiere del detector de DSP-20. Las 19 marcas menos no equivalen a 19 clics audibles eliminados. En Synthecisms el máximo de cierre incluso pasa de 0,01463 a 0,01488. Falta contrastar en DAW y distinguir interrupciones de procesamiento.

## Escucha y reproducción

[Instantes comparados](../calibration/dsp24/listen.csv). Cada par usa ganancia común, 2 s antes y 2 s después, con el evento en el centro de cada fragmento y fundidos de 10 ms en los extremos. Labyrinth JH a 0 s, Walking on the Beach a 4 s, MeanBeeThree a 8 s y Carnival in SF a 12 s. En Labyrinth JH la curvatura en la muestra de referencia y su entorno cae de 0,14612 a 0,00414. Otra ventana alcanza 0,05898 tras el cambio.

Desde la raíz en Linux, con g++ C++20, Bash, Python y NumPy. OLD y NEW apuntan a libp6core.a de 1f9f692 y DSP-24. Las cabeceras del motor son iguales.

```sh
bash tools/dsp24.sh "$OLD" /tmp/old24
bash tools/dsp24.sh "$NEW" /tmp/new24
python3 tools/dsp24.py /tmp/old24 /tmp/new24 /tmp/report24
```

La prueba testModulatedVcaEnd falla en la versión previa y pasa con la corrección. Comprueba ambas rutas a 44,1, 48 y 96 kHz con 1×, 2×, 4× y 8×. Verifica la continuidad inmediata a 1×, la liberación y el silencio final en todos los factores. Se ejecutó p6core_tests completo. Quedan pendientes el VST3 en el host y la escucha con el proyecto original.
