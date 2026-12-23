# DSP-27 · Carga visual de Character FX

23 de diciembre de 2026 · alpha/sonic-01 · [Windows 4634a0e](https://github.com/elmohorn/Prophec-y/actions/runs/51301981142)

**Decisión.** Priorizar el redibujado del panel de salida y después las animaciones de Character FX. Se mantienen intactos la interfaz y el DSP de producción. Las 38 tomas pasaron los controles de actividad. Las salidas de cada efecto fueron idénticas muestra por muestra en todas sus condiciones, incluidas ambas tomas sin ventana.

### Resultados en 427.500 bloques

| Efecto | Modo | Excesos 1 | Excesos 2 | Total | % de bloques | P99 (ms) | Hilo de renderizado |
|---|---|---:|---:|---:|---:|---:|---:|
| Neon | closed | 10 | 6 | 16 | 0,07 % | 1,63 | — |
| Neon | synth | 882 | 922 | 1804 | 8,02 % | 2,89 | 31,19 % |
| Neon | still | 15 | 27 | 42 | 0,19 % | 1,79 | 1,04 % |
| Neon | static | 878 | 960 | 1838 | 8,17 % | 2,90 | 32,50 % |
| Neon | live | 6365 | 6262 | 12627 | 56,12 % | 12,45 | 48,48 % |
| Neon | half | 2747 | 2604 | 5351 | 23,78 % | 3,29 | 27,86 % |
| Neon | noScope | 4913 | 4823 | 9736 | 43,27 % | 12,28 | 46,32 % |
| Tube | closed | 8 | 6 | 14 | 0,06 % | 2,06 | — |
| Tube | synth | 1371 | 1482 | 2853 | 12,68 % | 3,69 | 31,20 % |
| Tube | still | 40 | 36 | 76 | 0,34 % | 2,29 | 0,97 % |
| Tube | static | 1627 | 1661 | 3288 | 14,61 % | 3,71 | 34,02 % |
| Tube | live | 2978 | 3055 | 6033 | 26,81 % | 4,60 | 37,22 % |
| Tube | half | 2091 | 2103 | 4194 | 18,64 % | 3,98 | 22,84 % |
| Rotary | closed | 0 | 0 | 0 | 0,00 % | 1,28 | — |
| Rotary | synth | 15 | 15 | 30 | 0,13 % | 2,34 | 32,88 % |
| Rotary | still | 1 | 3 | 4 | 0,02 % | 1,45 | 1,13 % |
| Rotary | static | 33 | 24 | 57 | 0,25 % | 2,39 | 34,08 % |
| Rotary | live | 134 | 142 | 276 | 1,23 % | 2,77 | 39,20 % |
| Rotary | half | 37 | 21 | 58 | 0,26 % | 2,43 | 22,17 % |

### Lectura de los contrastes

- **Medidores de salida.** Con el panel de efectos estático, suspender además setOutputTelemetry redujo los excesos de 1838 a 42 en Neon, de 3288 a 76 en Tube y de 57 a 4 en Rotary. El hilo del renderizador cayó de 32–34 % a cerca del 1 %. La telemetría seguía llegando. El panel de síntesis con los medidores funcionando también mostró retrasos.
- **Efectos.** Al reactivar las animaciones sobre los medidores activos, los excesos subieron en los tres efectos. Neon tuvo el mayor aumento y acumuló retraso respecto al reloj de la prueba. En live la mediana de 2,727 ms ya superaba el plazo. Las 30 s de audio de cada toma requirieron más de 30 s de procesamiento. Los excesos no representan interrupciones independientes.
- **Osciloscopio.** Omitir solo la traza de Neon redujo los excesos en un 22,9 %. El hilo del renderizador permaneció en 46,32 %. La iluminación, el indicador de efecto y los medidores seguían activos. No hay fundamento para eliminar el osciloscopio.
- **Frecuencia.** Alternar las actualizaciones redujo los excesos en 57,6 % para Neon, 30,5 % para Tube y 79,0 % para Rotary. Aun así quedaron 5351, 4194 y 58 excesos, respectivamente. La fluidez visual a esa frecuencia no se ha validado.
- **Comparación histórica.** Con la ventana cerrada, la mediana de Neon pasó de 1,019 ms en [DSP-26](DSP-26.md) a 1,429 ms en esta ejecución. Son agentes de CI distintos con diferente margen de partida. Se comparan las condiciones dentro de DSP-27. No se deduce una regresión del motor a partir de los totales de dos ejecuciones.

### Siguiente ensayo

En la pantalla Glass, setOutputTelemetry actualiza los LED y el texto en dB y escribe la transformación de las dos agujas incluso cuando el modo visible es LED. También comprueba el estado de clip, MIDI y calidad. El ensayo agrupó esas operaciones. Conviene medir por separado cada una, guardar el último estado y actualizar solo la vista visible, restaurándola inmediatamente al cambiar de modo. Mantener intactos la detección de clip y el cálculo de niveles. Comparar con el mismo VST3 antes de decidir si se cambia la frecuencia de dibujo.

## Comparaciones

El [host de DSP-26](../tools/dsp26_vst3.h) carga cuatro instancias en serie y abre como máximo la primera ventana. Se usa el preset inicial con el mismo efecto en cada instancia. Se mantiene el audio a 48 kHz, 128 muestras y 2×. El plazo común es 2,667 ms. La [secuencia MIDI](../tools/dsp25_events.h) dura dos segundos y se repite sin detener el procesamiento. Se descartan los dos segundos iniciales. Cada condición se mide dos veces durante 30 segundos, invirtiendo el orden de los efectos y de las condiciones. Son 22.500 bloques por condición, en 38 tomas de 11.250.

| Modo | Qué se mantiene durante la prueba |
|---|---|
| closed | Sin ventana |
| synth | Síntesis y medidores generales. La capa nativa deja de enviar los campos específicos de Character FX |
| still | Panel de efectos visible y mensajes completos. Se omiten las actualizaciones visuales del efecto y de los medidores generales |
| static | Igual que still, con medidores generales y actividad MIDI activos |
| noScope | Solo en Neon. Se omite setTrace, manteniendo los demás indicadores |
| live | Actualización habitual del panel y los medidores |
| half | Se procesa visualmente uno de cada dos mensajes del efecto y de los medidores. La transmisión nativa sigue al ritmo original |

La [instrumentación](../tools/dsp27.mjs) se aplica en el host de ensayo mediante Playwright después de abrir cada ventana. Las primeras cinco actualizaciones permiten inicializar los indicadores. Se aprovecha la comprobación de visibilidad de los dos oyentes de Character FX para omitir el dibujo sin cambiar la clase CSS del panel. Se contabilizan llamadas a las funciones, no fotogramas físicos de GPU. Los modos estáticos no desactivan animaciones CSS independientes, tareas del navegador ni el transporte de datos. En Neon, pausar la traza incluye el halo y el contorno que dibuja el mismo componente.

El [editor nativo](../plugin/ui/web/ProphecYWebEditor.cpp) programa el envío a 20 Hz. La comparación entre synth y still también cambia el tamaño de la ventana y el contenido de los mensajes. No aísla por sí sola el coste de serializarlos. El porcentaje de renderizador procede de ThreadTime de Chromium dividido por el tiempo de observación. No mide la GPU ni la CPU total. Se excluye el contador de hilo de audio de Windows por la limitación de [DSP-26](DSP-26.md).

## Datos y reproducción

[Resumen](../calibration/dsp27/summary.csv) · [Detalle por toma](../calibration/dsp27/takes.csv). Los tiempos de processBlock se expresan en µs. Un exceso es una duración por encima de 128/48000 segundos. El desfase al despertar se registra por separado. late_seconds cuenta intervalos de un segundo con al menos un exceso. repeat_late cuenta posiciones tardías en ambas pasadas. same_audio compara las salidas completas de las cuatro instancias con la primera ejecución sin editor. Una entrega tardía puede contener muestras correctas. El ensayo no incluye una interfaz de audio física ni el planificador de un DAW.

El flujo webview-v3-ci ejecuta la prueba cuando el mensaje de push contiene `[dsp27]`. También se puede usar el host de Windows con playwright-core. El ZIP de análisis contiene dsp27-summary.csv y la carpeta dsp27. Se necesitan Python 3 y NumPy.

```sh
node tools/editor_load.mjs host/Release/p6_vst3_load.exe "ruta/P6 Core.vst3" --dsp27 > dsp27-summary.csv
python tools/dsp27.py Windows-editor-load-1.zip calibration/dsp27
```
