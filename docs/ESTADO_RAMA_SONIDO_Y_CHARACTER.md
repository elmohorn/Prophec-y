# Retomar la auditoría de sonido y Character FX

## 2026-12-16 · SEQ-01 integrado según la maqueta SEQ-03

El editor abre con los 16 pads de la pista elegida. ADVANCED los sustituye por seis filas del mismo programa y cuatro páginas de 16 pasos. ARP EDIT conserva el arpegiador R5. Las vistas usan el mismo transporte, reloj, longitud y datos del procesador. Division mantiene las opciones de swing del motor. Se excluyen el sintetizador de prueba, el patrón de muestra y el reloj JavaScript de la maqueta.

Seleccionar con clic, activar o silenciar con doble clic o clic derecho, ajustar por arrastre vertical o rueda. Mayús cambia por octavas en NOTE. VELOCITY edita la intensidad. COPY PAGE y PASTE abarcan las seis filas. UNDO mantiene un historial local de la edición avanzada. M y S filtran nuevos disparos mientras está abierto el editor del plugin y se restablecen al cerrarlo. No se guardan en el preset.

Pruebas de regresión en `tests/test_main.cpp` y `tools/test_seq03.mjs` con puente simulado. En Windows falta verificar el tamaño al desplegar, el audio durante la edición, el cambio de preset en marcha y la restauración de la sesión. Se cierra el alcance aquí, sin multitimbralidad ni reconocimiento de acordes.


## 16 de diciembre de 2026 · Panel 02

Se integraron las dos filas aprobadas en el WebView de la alfa. El [inventario y las pruebas](AUDITORIA_CONTROLES_WEBVIEW.md) recogen los 32 parámetros adicionales, la separación de Distortion y las cinco ondas del LFO. El DSP y los formatos de sesión se mantienen. Falta la aceptación de Panel 02 en el host.

## 15 de diciembre de 2026 · Consolidación y validación en Windows

El [plan maestro](PLAN_TRABAJO_ACTUAL.md) concentra el seguimiento. Los pendientes de entradas anteriores corresponden a la fecha de cada revisión. El [ensayo de b7a1ae2](measurements/editor_load/README.md) confirmó el arranque de Neon en silencio y el menor coste de Tube en reposo. La aceptación en LUNA continúa pendiente.

## Rotary, Tube y Neon · 14 de diciembre de 2026

En la alfa se redujo el cálculo por píxel de Rotary, se suspendió Tube tras silencio sostenido y se corrigió la tensión inicial del wavefolder de Neon. Las [mediciones locales](measurements/editor_load/README.md#rotary-tube-y-neon) incluyen comparación con f76a18e. Falta confirmar estos cambios en Windows y en LUNA.

## Windows · alfa 1914cb0

El [ensayo completo](measurements/editor_load/README.md) reemplaza los resultados parciales de 4cf25c9. Se aislaron las conexiones de WebView2 y pasaron las 12 comparaciones de audio. El [plan](PLAN_TRABAJO_ACTUAL.md) distingue los próximos diagnósticos de la aceptación en DAW.

## Edición directa · 12 de diciembre de 2026

Primeros dos puntos del [plan de cierre](PLAN_TRABAJO_ACTUAL.md). El secuenciador nativo permite arrastre vertical (8 px por semitono), rueda y Mayús + rueda (octava). La cuadrícula conserva la captura al regenerar botones. Se reutiliza prophecySequenceEdit con la velocidad actual, incluso en REST. Los siete OLED comparten el evento de cambio al avanzar o retroceder y conservan el mapeo nativo del reloj. Sin cambios de DSP ni de formato.

Pasaron el contrato estático WebView, la sintaxis de las pruebas y una simulación Node de arrastre, cancelación, rueda, límite superior, silencio en pista 6 paso 64 y retorno circular OLED. Se ampliaron las regresiones del navegador. El entorno local carece del binario de Chromium. Comprobar Actions y después WebView2 en el DAW, incluyendo edición durante Play. Próximo paso de diseño pendiente de aprobación, Advanced del secuenciador (07 R5).

## Design Study 06 · 10 de diciembre de 2026

Integración aprobada de los puntos 1–5 de la comparación A/B:
- Sombra de contacto corta en lugar de la sombra exterior de 60 px del vidrio; el plano compartido con la biblioteca conserva su continuidad.
- Gradiente de iluminación más uniforme sobre el bitmap de grafito original, sin cambiar textura, logo o componentes.
- Panel izquierdo y sintetizador alineados arriba y abajo, incluso cuando cambia la altura del chasis. La geometría de la biblioteca y su reflejo siguen la altura del vidrio.
- Contorno derecho mediante surco mecanizado de arista oscura y reflejo interior, sin marco elevado.
- Advanced de los seis Character FX: cuadrícula horizontal de hasta cuatro columnas, alineación inferior de diales y mini-faders; se conservan controles, entradas accesibles, gestos nativos y dial de apertura.
- El punto 6 (rediseño Advanced del secuenciador) queda expresamente pendiente; no se modifican sus controles ni DSP.
- Integridad estática del WebView validada localmente; comprobación de dimensiones y distribución añadida a la regresión Chromium. Validación CI y DAW pendiente al integrar.


## Glass Study 05 · 10 de diciembre de 2026

Integrada en main la variante B aprobada por el usuario ([commit](https://github.com/elmohorn/Prophec-y/commit/6d52f957a3c950d85937baa07619a16ab81134d0)). Se conserva el vidrio ahumado, logo de neón, geometría del Master, botones capacitivos, panel derecho Studio Direct y librería de componentes.

- Selección directa LFO / PEAK / VU; se elimina el ciclo por clic sobre la pantalla. LFO está disponible en la demo, pero deshabilitado en el DAW hasta disponer de telemetría LFO real. PEAK y VU mantienen la telemetría real y el retorno tras feedback temporal.
- Nombre del preset y BROWSE abren la biblioteca existente; categoría, procedencia y favorito del preset cargado se obtienen del catálogo nativo y se sincronizan al recibir catálogo/estado. Los cambios de favorito usan el evento nativo existente. Se mantiene el asterisco de edición y se mejora el truncado con tooltip.
- Master: lectura permanente en dB, ajuste fino con Shift, resolución 0,1 dB, doble clic a −29 dB (kNewMasterDb); rango nativo −60 a 0 dB. Se conserva el envío normalizado y las fronteras de gestos existentes. Clipping accesible desde cualquier vista, incluyendo pre-master y salida, con reset nativo.
- Se unifica el tratamiento óptico y tipográfico de OLED sin alterar la superficie física ni añadir nuevas animaciones.
- La vista PLAY/identificación de acordes, botones capacitivos inferiores, escalado y nuevos datos LFO quedan explícitamente pendientes. No hay cambios DSP.
- Aprobación del prototipo por el usuario; CI y validación WebView/DAW de la implementación nativa pendientes. Verificar especialmente catálogo/favoritos, gestos y automatización del Master, clipping y cambios de vista.


## Studio Direct · 10 de diciembre de 2026

Integrada en main la variante C aprobada por el usuario del prototipo A/B/C: [commit de interfaz](https://github.com/elmohorn/Prophec-y/commit/e8ae51e356dc26901c9018baa112438d1b395fe6). El acabado mantiene el bitmap de grafito, la tipografía Panel, Glass Study 04, Master, tamaños, distribución y geometría de los controles.

- Luz superior izquierda común, biseles con reflejo estrecho, sombras inferiores derechas y ranuras mecanizadas coherentes.
- Montaje directo de diales: en el sintetizador y Character se oculta la superficie circular SVG `well`, se reduce la sombra ambiental `ao` al 65 % y se aplica la sombra proyectada al cuerpo `edge` en lugar del SVG completo. El anillo inactivo conserva una ranura oscura con un reflejo fino; el anillo LED activo, la escala y el puntero conservan su geometría y comportamiento. El aluminio original queda visible bajo los anillos.
- El bloque CSS `studio-direct-finish` es exclusivo de la interfaz WebView; no hay cambios en la librería UI, sus SVG generados, scripts, bindings, parámetros, estado, DSP ni escalado. Se excluyen el selector A/B/C y demás elementos del prototipo de la interfaz de producción.
- La comparación fue aprobada por el usuario sobre el prototipo construido a partir del HTML real. La comprobación estática confirma que el único cambio de código de producción es el bloque CSS. CI pendiente; no se dispone todavía de mediciones de pintura/GPU ni validación en un DAW con el editor abierto. Comprobar especialmente controles, apertura de Character y rendimiento con varias instancias.

## Biblioteca de presets · 9 de diciembre de 2026

Load Selected queda deshabilitado cuando la búsqueda o categoría oculta la selección, incluso si no hay resultados. Volver a mostrar la selección o elegir una fila visible habilita la carga. Se conserva el preset cargado y no se modifica el DSP ni el formato de estado. La regresión Chromium verifica búsqueda, categoría, selección visible y ausencia de mensajes de carga al intentar activar el botón deshabilitado. CI aprobada en `441f085`: [WebView v3 integration](https://github.com/elmohorn/Prophec-y/actions/runs/48342903549) y [plugin-ci](https://github.com/elmohorn/Prophec-y/actions/runs/48342903394).

## Swing · 9 de diciembre de 2026

Implementado [Swing ternario](measurements/swing/README.md) en el reloj compartido, con pruebas locales de ambos reproductores, sincronización del DAW simulada y pulsos MIDI. Queda comprobarlo en un DAW y medir la proporción del hardware. También se corrigió la prueba de restauración que exigía conservar 0,5 en un interruptor binario.

## Auditoría de controles WebView

Ambas CI de restauración de presets pasaron en `2c2c064`. La [auditoría de controles](AUDITORIA_CONTROLES_WEBVIEW.md) documenta 125 parámetros, correcciones de ritmo, tempo y automatización y las pruebas añadidas. Queda validar en DAW.

## Restauración de presets · 8 de diciembre de 2026

La sesión del DAW conserva el ID, el nombre UTF-8 y la referencia musical completa para detectar ediciones incluso después de volver al valor original. El asterisco indica diferencias con el preset, aunque el proyecto esté guardado. Master, canal MIDI y Auto Level siguen siendo globales. El editor solo vincula una entrada si coinciden ID y referencia musical. Si falta o cambió, Save abre Save As. Importar SysEx desvincula la selección anterior.

El bloque opcional PID versión 1 sigue al sonido v11/v12 e incluye longitudes y suma de comprobación. Los lectores anteriores que admiten ese sonido ignoran el bloque adicional y lo pierden al volver a guardar. Los bancos y SysEx conservan su formato. Si faltan los metadatos o fallan las comprobaciones, se usa el sonido válido del proyecto como referencia sin inferir el ID por nombre. No se lee la biblioteca en el hilo de audio.

Pruebas locales aprobadas de estado, migraciones históricas, bancos, arpegiador y contrato WebView. Se añadieron regresiones para el procesador JUCE y Chromium en CI. Falta la prueba en DAW con un proyecto real.

## Revisión de cierre · 8 de diciembre de 2026

Ambas CI pasaron en `527790c`. El [plan de cierre de 0.20](V0_20_CLOSEOUT.md) propone recuperar la identidad del preset al reabrir una sesión como siguiente cambio y reúne las pruebas pendientes.

## Rendimiento de WebView · 8 de diciembre de 2026

La CI de sobremuestreo pasó en `eaa68a2`. La [auditoría del editor](measurements/webview/README.md) mide los seis efectos y el panel cerrado. Se redujeron los datos del puente y las actualizaciones repetidas. Los 24 fotogramas de prueba de Neon y Rotary coinciden con la referencia. Queda perfilar pintura y GPU de Neon, medir varias instancias en el DAW y verificar la carga con WebView2 abierto. El rendimiento de audio con modulación intensa a 96 kHz sigue siendo un pendiente independiente.

## Sobremuestreo · 7 de diciembre de 2026

La CI de margen dinámico pasó en `5c0297a`. La [comparación del motor en Windows y Linux](measurements/oversampling/README.md) encontró audio idéntico en las 24 configuraciones por plataforma y en los ataques de 770 programas en Linux. Se mantiene el factor de sobremuestreo elegido. A 96 kHz y 64 muestras, 2× cumplió los plazos en las dos pruebas después del cambio. En Windows, 4× y 8× aún se atrasan con modulación intensa. Pendiente medir el plugin completo con el editor abierto y perfilar la ruta modulada.

## Margen dinámico · 7 de diciembre de 2026

La CI de reasignación de voces pasó en `ac99b0b`. La [calibración de salida](measurements/factory_headroom/README.md) atenúa Brainscanners 1,5 dB y Bat Cavern SH 3,5 dB al cargarlos desde la biblioteca. El Master y los proyectos anteriores conservan su nivel. El estado v12 solo se escribe cuando hace falta guardar la atenuación. Siguen pendientes el rendimiento a 96 kHz, la carga del editor y la escucha en DAW.

## Reasignación de voces · 7 de diciembre de 2026

Pasaron [WebView](https://github.com/elmohorn/Prophec-y/actions/runs/47799758127) y [plugin-ci](https://github.com/elmohorn/Prophec-y/actions/runs/47799758145) de Optical Spring en `f8b28cd`. Queda escucha en DAW.

Integrado el suavizado de velocidad del VCA cuando la envolvente está abierta. Los ataques desde cero y la velocidad del filtro mantienen la respuesta inmediata. Los [192 casos de la auditoría](measurements/processor_8e20e10/README.md) reproducen la mejora experimental. Queda revisar el margen de Bat Cavern SH y Brainscanners, el coste del sobremuestreo a 96 kHz y la validación en DAW con editor abierto.

## Optical Spring · 7 de diciembre de 2026

Integrada la transición en ambos sentidos. Se conserva la cola y se suaviza la entrada durante el cambio de posición. Se mantiene el breve fundido de la ruta y la latencia de 71 muestras. Ver [comparación y pruebas](measurements/processor_8e20e10/README.md). El ensayo anterior de 3 ms queda como referencia histórica. Sigue pendiente la escucha en DAW.

## Auditoría del procesador · 7 de diciembre de 2026

La CI de WebView y la matriz nativa pasaron en `8e20e10`. El [informe con mediciones y reproducción](measurements/processor_8e20e10/README.md) documenta el margen a 2×, la sobrecarga a 96 kHz, los 42 impulsos alineados a 71 muestras y los picos tardíos de Bat Cavern SH y Brainscanners. Priorizar la reasignación de voces con distinta velocidad. Los ensayos de VCA y Spring quedan separados del DSP de producción. Falta validar en DAW.

## Validación de los paquetes VST3 · 6 de diciembre de 2026

El flujo WebView ya corregía las comas finales que JUCE puede emitir en `moduleinfo.json`. La matriz nativa de Windows y Linux ahora ejecuta la misma comprobación antes de pluginval. Se comprueban la identidad del instrumento, su clase y el binario de la plataforma. Al normalizar el JSON se conserva la puntuación dentro de cadenas. Para repetir en un paquete nativo, ejecutar `python tests/validate_vst3_moduleinfo.py build --platform Windows` o sustituir Windows por Linux. Sin argumentos se valida WebView en `build-web`.

## Ganancia del Master en CI · 6 de diciembre de 2026

En `55c9f3e`, Windows y Linux superaron la comprobación de las voces de fábrica y fallaron al comparar los picos antes y después del Master. La prueba esperaba −18 dB. Ahora calcula la ganancia lineal desde `kNewMasterDb` (−29 dB, aproximadamente 0,035481) y la comprueba en ambos canales con tolerancia absoluta de 0,0001. Si falla, registra el canal y ambas ganancias. El valor de fábrica se define en `plugin/OutputStage.h`.

## Resoluciones al mover el transporte · 6 de diciembre de 2026

En `7219b54`, Flow podía arrastrar una resolución al saltar de posición. Con Do–Mi–Sol sostenido y una frase de cuatro compases, toca Do en PPQ 12 y Fa en 13 como aproximación a Sol. En reproducción continua corresponde Sol en 14. Si el transporte salta a 15, la resolución pendiente tomaba prioridad sobre el cierre en Do.

Ahora se compara el próximo pulso absoluto anunciado por el host con el que esperaba el motor. Si difieren, se descarta la resolución pendiente. Se conserva la última altura para elegir el registro más cercano y se mantiene el contexto tonal. El cambio también cancela la resolución al cambiar de fuente de reloj. El patrón y HOLD siguen su curso. Un desplazamiento dentro del mismo intervalo que conserva el próximo pulso se considera continuo.

La regresión `testHostPhraseJump` usa 48 kHz, 120 BPM y bloques de hasta 127 muestras. Comprueba la aproximación, la continuación a Sol, el salto hacia delante a Do y el retorno de PPQ 29 a 15 con cierre en Do o Mi según la tonalidad de destino. Falta la prueba en DAW.

La prueba del editor nativo esperaba MIX de Plasma en 0,50. El ajuste de fábrica Arc Strike usa 0,62. La prueba ahora contrasta los 40 parámetros de las seis voces al abrir una instancia con los valores definidos en CharacterFx.h.

## Reloj del host y pruebas de integración · 6 de diciembre de 2026

En `be40f45`, a 48 kHz y 120 BPM, al comenzar un bloque una muestra después de PPQ 6 el redondeo podía volver a disparar ese pulso. El fraseo calculaba por separado el siguiente paso. Ahora el reloj devuelve al arpegiador la posición del mismo pulso que va a disparar. La regresión espera hasta PPQ 7 y comprueba que Mi resuelve en Do. También cubrimos media muestra y una muestra completa en posiciones negativas, cero y positivas.

La matriz de Windows, Linux y sanitizadores compila los objetivos predeterminados de CMake antes de ejecutar CTest. La lista manual omitía la cola de controles y dos pruebas de Rotary. Pasaron las 20 pruebas locales del núcleo en Release.

La referencia de `fx_2x` aún correspondía a la reverb previa a `e824ec7`. Enlazar el motor actual con solo `P6ReverbEffects.cpp` de su padre reprodujo las cinco filas históricas, incluidos los hashes. Con la nueva suma mono el RMS de ese caso pasa de 0,228047 a 0,212763 y el RMS de la diferencia estéreo de 0,280119 a 0,127595. Se actualizó esa fila. Los doce casos de margen coinciden con la referencia.

## Fraseo y traslado a main · 6 de diciembre de 2026

Al automatizar TENSION hasta cero, el motor reiniciaba también el pulso de frase. Al volver a subir el control, una resolución en Do mayor podía tocar Mi en el último tiempo. Se reproduce en la base `e566046`. Ahora se limpia la memoria armónica y el reloj sigue avanzando. Un reinicio explícito sigue llevando la frase al comienzo.

La regresión en `testPhrases` baja TENSION en el máximo del arco, deja avanzar el reloj y vuelve a activarla en el último tiempo. Verifica la resolución en Do y el retorno al inicio para 2, 4 y 8 compases. Queda comprobar la automatización desde un DAW.

La línea de desarrollo pasa a main. La rama `archive/main-2026-12-06` conserva el main anterior en `51db7a3`. Para Windows usar el artefacto de WebView v3 integration.

## Character FX · propuesta aprobada el 5 de diciembre de 2026

Base `9ae297e`. Esta revisión sustituye el acabado de dos mapas descrito más abajo. Mantener el PNG de grafito de la referencia Tube como única textura del chasis, los módulos y Character. El degradado neutro solo aporta iluminación. La prueba de integridad comprueba el SHA-256 del mapa.

Advanced usa una palanca de níquel con nueve fotogramas renderizados. Arriba cierra y abajo abre. El elemento details conserva el control por teclado. ON controla el bypass del único procesador y conserva el dispositivo seleccionado. Si la ranura está vacía, el primer ON selecciona Tube. Ocultar el panel sigue siendo independiente del audio.

Rotary conserva el último reflejo con opacidad 0,76 al quedar seco y 0,42 en bypass. Si se abre sin imagen previa se dibuja una posición inicial. La pausa es visual. El DSP, la automatización y el formato de presets permanecen iguales.

Pruebas locales con `python tests/webview_v3_integrity.py` y `tests/webview_v3_browser.mjs` en Chromium 141 con puente simulado. Se comprueban los seis interruptores, apertura y cierre de las palancas, arranque en seco, conservación del fotograma y reanudación. Queda comprobar el comportamiento en DAW.

## Ventana, aluminio y notas importadas · 5 de diciembre de 2026

Base `9b72340`. El editor comunicaba solo el ancho de Character y JUCE imponía 865 px. Ahora se observa el contenido del documento y del chasis. Con Chromium 141 el alto solicitado pasa de 877 a 927 px al abrir Advanced y vuelve al cerrar. La medida depende de la tipografía y del ajuste de las filas. Si el host limita la ventana, se puede desplazar el contenido. Verificar el cambio de tamaño en DAW y con escalado de Windows.

El acabado usa el PNG de Glass Study 04 recuperado del estudio de aluminio del 4 de diciembre y una muestra del grano fino de la referencia Tube, tomada bajo los rótulos inferiores y reflejada para enlazar los bordes. Conservar ambos mapas incrustados. Los degradados solo matizan la iluminación. La prueba antigua exigía rayas CSS y se reemplazó por comprobaciones de integridad de los PNG. La serigrafía usa un subconjunto de Noto Sans Regular con espaciado amplio y tinta gris cálida. Se mantienen la marca y las lecturas digitales.

El editor limitaba los bytes superiores a 108 a C8 y el reproductor podía emitir MIDI 127. Ahora la vista y el motor usan el rango documentado de edición de 12 a 108. Los valores externos a ese rango se tratan como silencios editables desde C4. Es una decisión conservadora para datos sin semántica confirmada. Se conserva el byte original hasta editar la celda. Una nota 108 explícita sigue siendo C8. El banco de fábrica contiene 1691 celdas con byte 188 sin velocidad y una nota 108 activa. Entre Factory y OMOM hay 4836 celdas con byte 255 y 48 con byte cero que tenían velocidad. Ya no disparan notas extremas. Los CSV previos de secuencia son históricos.

Repetir `p6_sequence_bank_audit` por separado sobre los dos bancos de plugin/assets/presets. Se recorrieron 500 y 270 programas. Pasaron test_main, arp_character_test, webview_v3_integrity.py y webview_v3_browser.mjs. Este último comprueba expansión, contracción y desplazamiento cuando el host simulado limita el alto.

## Fraseo del arpegiador · 5 de diciembre de 2026

[Estilos, tonalidad, duración y pruebas](measurements/arp_phrase/README.md). Esta entrada actualiza la referencia de TENSION de la revisión anterior. Para probar el fraseo, abrir Advanced, elegir Flow, Pulse o Noir y subir TENSION.

## Referencia anterior

Corte del 2 de diciembre de 2026. La implementación de referencia es `64bc9a7` en `feature/native-sequencer-character-v1`. Para evaluar una incidencia nueva, localizar aquí el escenario comparable, revisar el diff desde el commit correspondiente y repetir la prueba más cercana con los mismos parámetros.

## Motor y procesamiento de efectos

El [diagnóstico de 153aa77](AUDITORIA_SONIDO_153aa77.md) conserva las hipótesis S01–S06, señales, frecuencias de muestreo, controles y comandos del probe. La corrección en `30c54b2` abarcó los bordes del oscilador de pulso, la distorsión global, las transiciones de controles y bypass, Auto Level y el comportamiento de Plasma y Neon. Se conservaron los renders de seguimiento del 28 de noviembre. Sus manifiestos identifican cada estímulo; carecen de SHA embebido. Estos son resultados históricos del seguimiento.

| Caso a 48 kHz | Métrica | Antes | Seguimiento |
|---|---|---:|---:|
| Pulso MIDI 93, 1760 Hz, motor 8× | Residual espectral | −41,01 dB | −94,42 dB |
| Distorsión global al máximo, seno 7001 Hz, motor 2× | Residual espectral | −23,91 dB | −35,43 dB |
| Plasma, ajuste extremo del probe, seno 997 Hz | RMS estéreo antes del Master | −40,59 dBFS | −21,98 dBFS |
| Neon, ajuste extremo del probe, seno 7001 Hz | Residual espectral | −16,06 dB | −35,93 dB |

Se pueden emparejar las filas por `file`. En ambos conjuntos se usa el segundo final del render de dos segundos, ventana Hann y banda de 40 Hz a 20 kHz para el residual. La modulación también aporta energía fuera de los armónicos. El seguimiento contiene 422 casos principales y 43 adicionales, todos finitos. Para transitorios, consultar las parejas de automatización y escalones de nivel del conjunto adicional. [CSV inicial](measurements/sound_audit_153aa77/main/sound_metrics.csv) · [CSV posterior](measurements/sound_retest_nov28/main/sound_metrics.csv) · [Adicional inicial](measurements/sound_audit_153aa77/extra/sound_metrics.csv) · [Adicional posterior](measurements/sound_retest_nov28/extra/sound_metrics.csv)

## Banco de fábrica y secuenciador

[Transiciones entre ARP y SEQ](ARP_TRANSICIONES.md). Se corrigieron notas retenidas, pérdida de teclas y reinicio del reloj al conmutar ARP durante la secuencia. Seis casos de regresión pasan en el motor. La segunda pasada separa notas coincidentes en unísono, corrige la interacción con sustain y añade reconocimiento de 14 tipos de acorde al núcleo. La primera versión de [TENSION](measurements/arp_tension/README.md) ya conecta el motor, el editor web y el estado v10. Falta validar el VST3.

[Auditoría de duración y Play](measurements/sequence_bank/README.md). En 201 de 500 programas el último ataque ocurre en los primeros 16 pasos de un ciclo importado de 64. Se reprodujo la pausa en Brassed Off con el reloj activo. FIT permite ajustar LEN al último ataque de las seis pistas. NEXT indica cuántos pasos faltan para la próxima nota.

En `e824ec7` se recuperó la autooscilación de Reference A en cinco presets y se corrigió la suma mono de las reverbs. En Brainscanners, con seis notas durante diez segundos, Chorus + Room pasó de −16,16 a −1,81 dB en mono. Con Rotary al final pasó de −19,23 a −5,12 dB. Double Transistor conserva una pérdida asociada al paneo de voces. Estos casos permiten distinguir un cambio en la reverb de un cambio en el motor o en Rotary.

La repetición completa cubrió 500 presets, perfiles Default y Reference A, 48 kHz, 2× y Master −29 dB. Los 6.072 casos fueron finitos y los picos de muestra quedaron por debajo de 0 dBFS. El máximo con Character fue −2,77 dBFS en Default y −5,97 dBFS en Reference A. Son los controles de esa pasada, anterior a la adopción de las seis voces como ajustes iniciales. Para esas voces hay una prueba posterior de 156 renders, con máximo de −0,56 dBFS. Los comandos para aislar un preset, separar los slots A/B y repetir la matriz están en la [auditoría de fábrica](AUDITORIA_FACTORY_2026_11_29.md). [Resumen Default](measurements/factory_retest_e824ec7/default/summary.json) · [Resumen Reference A](measurements/factory_retest_e824ec7/reference_a/summary.json) · [Margen de las seis voces](measurements/character_voices/README.md)

Con Play explícito y el transporte del DAW detenido, el secuenciador usa su reloj interno al tempo del host. Cuando arranca el transporte se realinea a su posición. La regresión reproduce una nota mediante el parámetro real del procesador y comprueba energía de salida. Las ejecuciones de Windows sobre `6d7e243` y `e824ec7` verificaron Play y pluginval con exigencia 10. Para investigar otro fallo de Play, registrar el commit del binario, DAW, estado del transporte, modo de reloj y patrón. [Validaciones y artefactos históricos](AUDITORIA_FACTORY_2026_11_29.md#secuenciador-y-validación-de-distribución)

## Las seis voces y su interfaz

La selección de voces se apoyó en formas de onda, espectros, colas y suma mono. La batería de 150 renders usa cuatro fuentes musicales, un seno y un par de tonos con Auto Level desactivado. El indicador más informativo cambia según el efecto.

| Efecto | Voz de fábrica | Comparación útil |
|---|---|---|
| Tube | Velvet Bias | Armónicos del seno frente a su fundamental |
| Plasma | Arc Strike | Armónicos y productos de intermodulación |
| Optical Spring | Long Wire | Energía de la cola respecto del bajo sostenido |
| Ferrofluid | Magnetic Sweep | Fracción de energía del lead por encima de 3 kHz |
| Neon | Amber Fold | Armónicos del plegado y respuesta al aumentar Drive |
| Rotary | Fast Cabinet | Relación mono/estéreo en el acorde y comportamiento al detener el rotor |

[Valores, ventanas y unidades](measurements/character_voices/README.md) · [Matriz por fuente y ajuste](measurements/character_voices/matrix.csv) · [Demo con nivel igualado](measurements/character_voices/Character-FX.mp4) · [Investigación de algoritmos](V0_20_CHARACTER_FX_RESEARCH.md)

Desde `64bc9a7`, las voces se cargan con el preset de fábrica. Editar un control modifica la sesión; guardar el preset conserva los valores editados. Volver a cargar el original de fábrica recupera sus ajustes. Los valores normalizados se mantienen en [CharacterFx.h](../plugin/CharacterFx.h).

Los seis módulos comparten una sección Advanced plegada al inicio. Su perilla metálica procede de la librería del sinte y gira un cuarto de vuelta. Los ajustes combinan diales y mini‑faders verticales, con ranura de 2 px y altura visible de 46 px. El LED rojo del cursor aumenta de intensidad con el valor del parámetro. Tube agrupa Bass y Middle entre Sag y Output. Rotary presenta Slow, Stop y Fast como estados excluyentes; en Advanced quedan Mod Wheel y Output. Tube y Rotary incorporan un bisel ovalado fino. El giro de Rotary responde a las fases del motor. El trazo de Neon se presenta detrás del vidrio con brillo de fósforo.

![Tube y Rotary con Advanced abierto en el HTML de producción, telemetría reproducida en Chromium](measurements/character_voices/advanced.png)

El acabado CSS de esta revisión histórica fue sustituido por el PNG descrito al inicio de la bitácora.

## Qué repetir cuando cambie la rama

| Cambio | Primera comprobación |
|---|---|
| Color, bisel, fader o layout | Ejecutar `python tests/webview_v3_integrity.py` y `node tests/webview_v3_browser.mjs` desde la raíz, con Chrome y playwright-core para la segunda. Abrir/cerrar Advanced, recorrer el fader y restaurar valores desde el host. Comparar a escala real con la captura. |
| Ajustes iniciales o carga de presets | Comprobar edición, guardado y recarga de usuario y de fábrica. Comparar los renders de la voz afectada y el margen con Character antes/después de los FX estándar. |
| Oscilador, filtro o etapa no lineal | Repetir primero el tono, nota, sobremuestreo y nivel del hallazgo en la auditoría inicial. Comparar espectro y RMS. Ampliar a las demás tasas si cambia el algoritmo. |
| Ganancia compartida, reverb o mezcla estéreo | Empezar por Brainscanners, Orbital Car Wash y los cinco presets de Reference A. Si cambia una etapa compartida, repetir la matriz del banco y conservar los CSV de ambos perfiles. |
| Play, reloj o sincronización | Ejecutar la regresión del procesador con host detenido y la del navegador. En DAW comprobar arranque, transición al transporte en marcha y cambio de preset. |

Para la próxima pasada, registrar el SHA o el binario exacto, qué cambió, estímulo, tasa, sobremuestreo, Master, ruta, unidad y archivos de resultados. Distinguir pico de muestra y pico entre muestras, y señalar si la medición corresponde al insert o a la salida final. La comparación con un Prophet‑6 físico y la validación musical en DAW quedan abiertas.

## 2026-12-12 · Advanced del arpegiador · Estudio 07 R5 aprobado

La vista JUCE agrupa Clock, Rhythm y Phrase con dos separadores interiores. El tempo se edita con dial o teclado en modo Internal (30–250 BPM). Rhythm tiene nueve posiciones (0–8 pulsos), junto al interruptor y sobre los ocho pads. Los LED combinan el patrón euclidiano y las posiciones habilitadas. Dynamics conserva arp_character_motion y Tension conserva arp_tension. Se mantienen los parámetros, el DSP y los presets existentes.

La prueba web cubre la rueda, los pads, la edición de tempo y la sincronización del host. Falta validar en DAW el redimensionamiento y la automatización.
