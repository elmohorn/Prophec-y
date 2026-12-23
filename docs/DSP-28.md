# DSP-28 · Actualización de Glass

23 de diciembre de 2026 · alpha/sonic-01 · [VST3 880b773](https://github.com/elmohorn/Prophec-y/actions/runs/51316675100)

**Integrado en la alfa.** Las 26 tomas cumplieron los controles de actividad. Las huellas del audio de las cuatro instancias coinciden tanto con la referencia del mismo ensayo como con el audio archivado de DSP-27 para cada efecto. Disminuyeron la carga del hilo de renderizado y los excesos de plazo en ambas pasadas de cada efecto. Persisten retrasos, especialmente con Tube y Neon.

### Panel animado con cuatro instancias

| Efecto | Hilo de renderizado antes → después | Excesos antes → después | Reducción de excesos | P99 antes → después |
|---|---:|---:|---:|---:|
| Neon | 39,45 → 23,16 % | 2500 → 2127 | 14,9 % | 6,22 → 3,84 ms |
| Tube | 33,12 → 15,70 % | 4929 → 3935 | 20,2 % | 3,65 → 3,42 ms |
| Rotary | 35,02 → 17,26 % | 86 → 13 | 84,9 % | 2,31 → 2,13 ms |

En Tube y Neon el percentil 99 aún supera el plazo de 2,667 ms. El máximo de Tube subió de 18,86 a 19,66 ms pese a la mejora del P99. El porcentaje de bloques tardíos en la versión optimizada fue 17,49 % en Tube, 9,45 % en Neon y 0,058 % en Rotary. Las cifras corresponden a un agente virtualizado. Las comparaciones se hacen dentro de esta ejecución.

### Qué contribuyó al ahorro

Con Neon visualmente congelado y Glass en PEAK, el hilo de renderizado consumió un 28,88 % en la referencia. Al omitir únicamente las agujas ocultas bajó al 13,36 %. Omitir solo la cifra de dB dio 25,82 %, omitir los LED dio 28,58 % y omitir el texto MIDI dio 29,96 %. La actualización de las agujas ocultas fue el principal coste identificado. La lógica optimizada dio 13,09 % sin contención CSS y 13,20 % con ella. Estas dos pasadas no muestran una ventaja clara de la contención en el tiempo de renderizado.

En la prueba corta de DSP-25 con una instancia sin editor hubo siete excesos entre 23.610 bloques, todos en Rotary a 96 kHz y 64 muestras. En la prueba breve de seis efectos con y sin editor no hubo excesos entre 18.000 bloques. Estas pruebas usan cargas distintas y no sustituyen el ensayo prolongado.

**Siguiente prueba.** En DSP-29 conviene aislar la iluminación reactiva, el halo, las barras y el dibujo de las ventanas de Tube y Neon manteniendo la actualización de Glass. Conservar el osciloscopio y la cadencia actual mientras se compara la carga. Queda pendiente la escucha en el DAW.

## Cambios en la interfaz

- La pantalla guarda la última lectura de salida. PEAK actualiza únicamente las barras y cifras visibles. VU actualiza únicamente las agujas. La ventana temporal de un parámetro suspende ambos dibujos hasta que se recupera la vista. El restablecimiento de la visibilidad también solicita una actualización.
- Solo cambian los segmentos que cruzaron el umbral desde el valor anterior. La primera lectura sincroniza los 22 segmentos de cada canal. Se conservan el rango, la precisión decimal y las fórmulas originales.
- El menú MIDI recupera la última actividad al abrirse. Las indicaciones de clipping de salida y previo al Master se atienden en cada mensaje, incluso durante la vista de parámetros. El texto de nivel previo se actualiza aunque no cambie la máscara de clip.
- La región interior de la pantalla usa contención de disposición y pintura y sugiere al navegador componerla por separado. No cambia el tamaño del panel, sus colores, su cadencia de telemetría ni el algoritmo de audio.

## Validación

La prueba en Chromium comprueba que las agujas ocultas no se mueven, que las cifras de PEAK permanecen estables al mostrar VU y que ambas vistas recuperan la última lectura. También cubre señales idénticas sin mutaciones del panel, extremos de la escala LED, actividad MIDI almacenada, superposición temporal y avisos simultáneos de clip.

El [ensayo en Windows](../tools/dsp28.mjs) utiliza el mismo binario y el mismo agente para las dos variantes. Para reproducir el comportamiento anterior se instala en la ventana de prueba el manejador de salida de 3cd1cc3 con su cálculo de calidad y se desactivan las nuevas propiedades de contención. El resto del plugin es idéntico. Se comparan los costes de presentación en PEAK, sin interacción durante la toma.

El host de [DSP-26](DSP-26.md) procesa cuatro instancias en serie a 48 kHz, bloques de 128 muestras y 2×. El primer editor queda visible. La secuencia MIDI es idéntica en cada toma. Se miden dos pasadas en orden inverso, con 30 segundos de audio por toma después de 2 segundos de preparación. Cada comparación usa 22.500 bloques por condición. En total se miden 292.500 bloques. Un exceso significa que las cuatro llamadas a processBlock necesitaron más de 2,667 ms. El porcentaje de renderizado usa ThreadTime de Chromium. No es CPU total ni GPU. Un bloque tardío puede entregar muestras correctas. Esta prueba no registra cortes del controlador de audio en un DAW.

[Resumen](../calibration/dsp28/summary.csv) · [Datos por pasada](../calibration/dsp28/takes.csv). Los tiempos están en microsegundos. baseline y optimized mantienen las animaciones de Character FX. En los demás modos se congela el dibujo del efecto después de cinco mensajes de actividad, sin cortar la telemetría. reference usa el manejador anterior. skipLeds, skipDb, skipNeedles y skipMidi omiten un componente del mismo. noLayer usa la lógica nueva sin las dos propiedades CSS nuevas. isolated incluye ambas. Los cambios de coste no son aditivos porque varias operaciones pueden compartir el mismo repintado.

## Reproducción

El mensaje de push con `[dsp28]` activa el ensayo prolongado. Para repetirlo localmente desde la raíz se necesita el host de Windows y playwright-core. El archivo Windows-editor-load-1.zip incluye dsp28-summary.csv y la carpeta dsp28. El análisis requiere Python 3 y NumPy.

```sh
node tools/editor_load.mjs host/Release/p6_vst3_load.exe "ruta/P6 Core.vst3" --dsp28 > dsp28-summary.csv
python tools/dsp28.py Windows-editor-load-1.zip calibration/dsp28
```
