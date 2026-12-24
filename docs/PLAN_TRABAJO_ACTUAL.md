# Plan maestro de Prophec-Y

**23 de diciembre de 2026 · 0.20 en desarrollo · rama `alpha/sonic-01`**

Este archivo reúne las prioridades y el estado vigente. La [bitácora](ESTADO_RAMA_SONIDO_Y_CHARACTER.md) conserva las decisiones, la [matriz de paridad](PROPHET6_PARITY_MATRIX.md) describe el instrumento y la [planilla de aceptación](V0_20_CLOSEOUT.md#planilla-de-aceptación-en-daw) recoge resultados por binario. Las listas anteriores se conservan en el [historial de noviembre y diciembre](https://github.com/elmohorn/Prophec-y/blob/b7a1ae266c893e8ac88a843370c6e9c8bca2a139/docs/PLAN_TRABAJO_ACTUAL.md).

**SEQ-01 · Alcance cerrado con la propuesta SEQ-03.** Integrado en el WebView de desarrollo. Se conserva el arpegiador R5 y se deja el secuenciador sin nuevas ampliaciones. Queda la comprobación del VST3 en el DAW.

**Estado de la alfa.** [Panel 02](AUDITORIA_CONTROLES_WEBVIEW.md) integrado en el WebView del plugin. Falta confirmar esta revisión en Windows y LUNA. El [VST3 anterior b7a1ae2](https://github.com/elmohorn/Prophec-y/actions/runs/49439865013/artifacts/16833845400) pasó [24 casos en Windows](measurements/editor_load/README.md) a 48 kHz, 128 muestras y 2×. Los 18.000 bloques cumplieron el plazo. Coincidieron las 12 comparaciones de audio con editor abierto y cerrado. Falta aceptación en LUNA. La publicación de 0.20 sigue abierta.

## Cómo mantener este plan

- Mantener el identificador de cada tarea. Al avanzar, actualizar aquí el estado, el siguiente paso y el enlace a la prueba o decisión. Registrar los resultados extensos en el documento técnico correspondiente.
- **Pendiente** indica trabajo por hacer. **Parcial** indica qué existe y qué falta. **Validar** significa que existe una implementación o prueba previa y falta la comprobación indicada. **Decidir** identifica una propuesta sin alcance aprobado. **Aplazado** conserva una decisión de posponer. **Hecho** se limita al alcance probado.
- El orden de desarrollo es una recomendación. Las condiciones de publicación se detallan en la sección de cierre. Las propuestas sin versión asignada no se convierten automáticamente en requisitos de 0.20.

## Desarrollo priorizado

| Orden | ID | Estado | Trabajo y criterio de cierre |
|---|---|---|---|
| 1 | UI-01 | Validar | [Panel 02 integrado](AUDITORIA_CONTROLES_WEBVIEW.md). Incluye Sync, Fine, destino de presión y filtro pasaaltos completo. Verificar edición y automatización desde el VST3, apertura de proyectos históricos y legibilidad con DPI real. |
| 2 | FX-01 | Validar | Edición compartida de A y B implementada con mezcla, parámetros por algoritmo y sincronía de delays. Grabar los dos bancos, cambiar de algoritmo y reabrir. Escuchar con Character al inicio y al final. |
| 3 | SEQ-01 | Implementado | Vista inicial de 16 pads y ADVANCED con seis pistas de 64 pasos y un solo timbre. ARP EDIT abre R5 por separado. |
| 4 | CH-01 a CH-07 | Validar | Revisar las seis voces de Character a volumen igualado. Documentar por separado sonido, aspecto y coste. Ver tabla siguiente. |
| 5 | CPU-01 | Parcial | Perfilar seis voces moduladas a 96 kHz y 64 muestras en Windows, con 2× como referencia y 4×/8× como estrés. Separar voces, osciladores, filtro, modulación y FX. Comparar p50, p99, máximo, bloques tardíos y paridad estéreo antes y después. |
| 6 | PRE-01 | Decidir | Definir Init, Compare y A/B de presets, incluido el tratamiento de Character y parámetros globales. Demostrar edición, comparación y retorno sin pérdida o registrar el aplazamiento antes de cerrar 0.20. Definir por separado Undo/Redo, su historial y los límites al cambiar de preset. |
| 7 | SON-01 | Parcial | [Sonic Alpha 01 · osciladores](SONIC-01.md).  [Referencias por componente](SON-01-ELEMENTOS.md). 25 archivos verificados, 40 renders y prueba VCA. [VCA experimental](SON-01-VCA.md) evaluado en 500 programas. Pendiente validar el tramo superior a 96. [Curvas del filtro y VCA](SON-01-ENV.md) en evaluación. [Respuesta del LPF](SON-01-LPF.md) medida en ambos perfiles y 21 programas en cuatro registros. Diagnóstico de ataques 300 y 458 completado. Conservar resonancia Default. Sonic Alpha 01 y [Sonic Mixer 02](SONIC-02.md) opcionales en la DAW. Mantener [exclusiones por identidad](SON-01-IDENTIDAD.md). Sin instrumento propio. |
| 7a | DSP-01 a DSP-31 | Banco implementado | [Banco y primeras mediciones](DSP-01.md). Sin corrección global de brillo o panorama. [DSP-03](DSP-03.md) confirma cancelación en 088. Sesiones continuas completadas en 16 presets. Se descarta el desfase global. [DSP-04](DSP-04.md) corrige glide legato y verifica la asignación de voces. [DSP-05](DSP-05.md) suaviza el retrigger en unísono. [DSP-06](DSP-06.md) mide la séptima nota y sobrecarga de salida. [DSP-07](DSP-07.md) añade protección estéreo después del Master. [DSP-09](DSP-09.md) centra el unísono de una voz. Pendiente validación en DAW. |
| 8 | REL-01 a REL-04 | Parcial | Preparar, aceptar y publicar un candidato reproducible. Ver condiciones de cierre. |

## Character FX y Analog Behavior

Usar los [renders por voz](measurements/character_voices/README.md), la [comparación de FX](V0_20_FX_COMPARISON.md) y la [investigación de algoritmos](V0_20_CHARACTER_FX_RESEARCH.md). Las mejoras de rendimiento de diciembre no implican aprobación estética ni sonora.

| ID | Dispositivo y estado | Siguiente comprobación |
|---|---|---|
| CH-01 | Tube · Validar | Comparar con Juice a nivel igualado, escuchar saturación y medir armónicos. Probar automatización en reposo, cola y primera nota al despertar. Ahorro en Windows documentado abajo. |
| CH-02 | Rotary · Validar | Revisar profundidad, óvalo, luz y sombras. Confirmar estéreo y suma mono, velocidad y mod wheel. Mix cero detiene la imagen y la mantiene visible. Separar CPU del editor y GPU en Windows. |
| CH-03 | Optical Spring · Validar | Revisar realismo de resortes y reacción a la energía real. Escuchar captación, decaimiento y continuidad de cola al cambiar de ruta. Comparar con Spring de FX B. |
| CH-04 | Plasma · Validar | Comparar Hybrid y Legacy en ataques, acordes y silencio. Revisar intermodulación, respuesta de encendido, aspecto y compatibilidad de sesiones. |
| CH-05 | Neon · Validar | El arranque silencioso pasó en Windows. Escuchar plegado y automatización de Drive y Bias. Contrastar terminales, brillo y osciloscopio con la señal. |
| CH-06 | Ferrofluid · Validar | Contrastar sensibilidad, barrido, resonancia, respuesta a la dinámica y animación con bajo y lead. |
| CH-07 | Conjunto · Validar | Probar Auto Level, bypass único, posición, cambios de preset y transiciones sin clics. Revisar distribución de diales y mini-faders en Advanced y persistencia de los seis dispositivos. |
| CH-08 | Investigación · Decidir | Retomar respuestas impulsionales y modelos físicos. Revisar licencias, referencias, latencia y coste antes de elegir prototipo. Conservar la [propuesta de Optical Tremolo](V0_20_TUBE_OPTICAL_TREMOLO_TECH_REVIEW.md), con prueba de Depth cero y comparación DSPark/Patina. Varios Character simultáneos requieren otra decisión de arquitectura. |
| ANA-01 | Analog Behavior · Validar | Ya existen paneles separados y cambios de Warmth y Drift. Diferenciar Slop y Drift por escucha, aislar Warmth con y sin resonancia, probar Sag, Coupling y Recovery al pasar de una a seis notas. Medir CPU, margen, medidor Supply, bypass, convivencia con Character y restauración en el host. [Protocolo de la alfa](ANALOG_BEHAVIOR_ALPHA.md). |

## Interfaz, presets e interpretación

| ID | Estado | Alcance pendiente |
|---|---|---|
| UI-02 | Parcial | PEAK y VU reciben datos reales. El LFO está deshabilitado en el VST. Conectar telemetría real, comprobar frecuencia y forma, y conservar el retorno tras editar. Verificar Master en dB, ajuste fino, clipping antes y después del Master y reinicio. |
| UI-03 | Validar | Revisar grafito C bajo distintas condiciones de pantalla, alineación de la barra izquierda, surco, LED sobre aluminio, legibilidad de Panel, OLED y tamaño al abrir Advanced. Comprobar foco, teclado, ayudas, contraste y reducción de movimiento. |
| UI-04 | Decidir | Revisar botones capacitivos inferiores, Studio/Inspector, foco por sección, curvas nominales de filtro y visualización contextual de FX. Compartir unidades y fórmulas con el motor. Evaluar reutilización de componentes sin sustituir el diseño aprobado. |
| UI-05 | Aplazado | Escalado configurable y adaptación a pantallas pequeñas. Conservar las verificaciones de tamaño y DPI de la ventana actual. |
| PRE-02 | Parcial | Revisar biblioteca, banco, programa, nombre, procedencia, orden, categorías, etiquetas y favoritos. Distinguir metadatos inferidos. Verificar búsqueda sin resultados, carga, guardado y Guardar como. Conservar originales oficiales. |
| PRE-03 | Validar | La restauración de identidad y asterisco existe. Probar sesiones antiguas genuinas, versiones v11/v12, copias calibradas, catálogo ausente o cambiado, nombres UTF-8, ediciones revertidas y automatización. Comparar audio al reabrir. |
| PRE-04 | Validar | Importar y exportar programas y bancos SysEx. Comprobar ida y vuelta de los 1024 bytes del programa, incluidos campos desconocidos, y manejo de datos malformados. |
| SEQ-02 | Validar | Arrastre y rueda por semitono, Mayús por octava, límites MIDI 12–108, nota en REST, Velocity cero y cambio de página. Probar retroceso circular en siete OLED y un gesto de automatización por edición. |
| SEQ-03 | Validar | Revisar visibilidad de Play, cambio de preset en marcha y conmutación ARP/SEQ con sustain. Distinguir pausas del patrón de una parada real con FIT y NEXT. Probar Host, Internal y reloj MIDI, transporte detenido, saltos, bucles, tempo y liberación de notas. |
| ARP-01 | Validar | R5, Swing ternario y fraseo ya existen. Probar BPM editable solo en Internal, Rhythm de nueve posiciones, ocho pads, Dynamics, Tension, longitud, estilos y resolución al saltar. Contrastar proporción de Swing con hardware cuando haya referencia. |
| MIDI-01 | Validar | Con FA-08 o MIDI reproducible probar Omni y canales, pitch bend en ambos sentidos y centro, mod wheel, presión, volumen, sustain, Hold y CC 121/123. Revisar indicación del rango por dirección y conservar datos originales. |
| MIDI-02 | Parcial | Documentar cobertura CC/NRPN y ampliar solo con evidencia. Revisar diagnóstico de canal y eventos filtrados. Separar [SysEx en vivo](SYSEX_DAW_WORK_IN_PROGRESS.md) de archivos SysEx. El decodificador existe y falta conectar la recepción segura desde el host. |
| MIDI-03 | Decidir | Salida MIDI de notas generadas, combinación bidireccional SEQ/ARP, biblioteca bidireccional con hardware y sincronización en la nube. Evaluar cada función por separado. |

## Sonido, rendimiento y aceptación

| ID | Estado | Prueba o acción que falta |
|---|---|---|
| SON-02 | Validar | Confirmar en DAW Church Organ AB con tres notas graves (banco [DSP-06](DSP-06.md) completado) y probar MW HP Trip CM con y sin modulación (señal presente y etapas medidas en [DSP-12](DSP-12.md)). Probar séptima nota fuerte y suave, pedal, reasignación, CC7, Program Volume, Master alto y cambios de preset/FX. Registrar audio, clics, silencios, picos por etapa y dBTP antes de modificar ganancias. |
| SON-03 | Banco completado | [DSP-08](DSP-08.md) cubre los 770 presets, rueda, velocidades, sustain, releases, mono y estéreo. Completadas las pruebas de 60 s con Rotary. Centrado selectivo verificado en [DSP-09](DSP-09.md). [DSP-10](DSP-10.md) separa asignación, fase y efectos. [DSP-11](DSP-11.md) integra rotación polifónica con apertura y sin Glide. Pendiente escuchar Woody Pianetta, FM Plunker Drums y Tub-Plucker en DAW. |
| DSP-12 | Diagnóstico completado | [Niveles bajos](DSP-12.md). Sin compensación global. |
| DSP-13 | Comparación completada | [HPF](DSP-13.md). Se conserva la curva actual tras 4620 tomas. |
| DSP-14 | Experimento completado | [HPF híbrido](DSP-14.md). 543 presets idénticos y 20 con pérdida de graves. Se mantiene la curva actual. |
| DSP-15 | Diagnóstico completado | [Modulación de filtros](DSP-15.md). Inversión con rueda aislada en dos programas. |
| DSP-16 | Sensibilidad medida | [Rueda y fase del LFO](DSP-16.md). Se conserva el motor. |
| DSP-17 | Sincronización parcial | [Primera tecla y tempo](DSP-17.md). Reinicio verificado. |
| DSP-18 | Implementado en alfa | [LFO y tempo](DSP-18.md). Relación continua a 120 BPM de referencia. Pendientes divisiones de NRPN 88 y validación en DAW. |
| DSP-19 | Integrado en alfa | [MIDI Clock y Labyrinth JH](DSP-19.md). Estimación estabilizada. Sin compensación de ganancia. Pendiente validación en DAW con reloj externo. |
| DSP-20 | Auditoría completada | [770 presets y rendimiento](DSP-20.md). Revisar compatibilidad mono de cinco presets y validar bloques lentos en DAW. |
| DSP-21 | Comparación y aislamiento completados | [Transitorios y comparación con DSP-08](DSP-21.md). Se descarta el suavizado global. |
| DSP-22 | Diagnóstico completado | [Ataque de Factory 025](DSP-22.md). Variante opcional a 30 BPM. Se conservan el motor y los bancos originales. |
| DSP-23 | Diagnóstico completado | [Compatibilidad mono](DSP-23.md). Mantener paneo y presets. Aperturas alternativas para escucha. |
| DSP-24 | Corrección parcial en alfa | [Fin de voz con modulación](DSP-24.md). Verificar clics restantes en DAW. |
| DSP-25 | Auditoría completada | [Plazos por bloque](DSP-25.md). VST3 Windows 2×, 23.610 bloques dentro de plazo con acordes y pedal. Repetir Neon visible por el pico aislado de DSP-24. |
| DSP-26 | Auditoría parcial · CPU-02 | [Carga del editor en Windows](DSP-26.md). Cuatro instancias en serie, 96 excesos con editor cerrado y 427 con uno abierto. Contador de tiempo de hilo insuficiente. |
| DSP-27 | Auditoría completada | [Carga visual](DSP-27.md). El mayor coste común aparece en las actualizaciones del panel de salida. Neon añade carga con la animación. Audio idéntico entre modos por efecto. |
| DSP-28 | Integrado en alfa | [Glass optimizado](DSP-28.md). Actualizar la vista visible eliminó trabajo de agujas ocultas. Audio idéntico a DSP-27 en 26 tomas. Pendiente escuchar en DAW. |
| DSP-29 | Integrado en alfa | [Tube y Neon](DSP-29.md). Audio idéntico en 16 tomas. Menos bloques tardíos con ambos paneles. Persisten retrasos con cuatro instancias aun congelando la animación. Pendiente validar en LUNA. |
| DSP-30 | Integrado en alfa | [Voces en reposo](DSP-30.md). Se conservan los estados internos. Ahorro con polifonía parcial en sobremuestreo. Pendiente comprobar tiempos en el DAW. |
| DSP-31 | Corrección parcial en alfa | [Apertura del VCA y Pan Spread](DSP-31.md). 770 programas comparados. Audio idéntico entre tamaños de bloque en 12 comparaciones Windows. Falta reproducir los clics aleatorios de LUNA. |
| CPU-02 | Validar | DSP-26 cubre plazos de una y cuatro instancias. Falta validar CPU de hilo, GPU, memoria y cortes reales en DAW. Investigar los 7 bloques tardíos de 18.000 en Linux por separado del ensayo de Windows. |
| CPU-03 | Validar | Medir latencia de extremo a extremo a 1×, 2×, 4× y 8×, incluyendo bypass y rutas de Character. Comparar con y sin compensación del host. Separar ataque, retardo declarado y dispositivo físico. Las 71 muestras medidas en Character son una referencia parcial. |
| DAW-01 | Pendiente | Empezar en LUNA con interfaz física a 48 kHz, 128 muestras y 2×. Completar las seis filas de la planilla con versión, hash, equipo, preset y evidencia. Grabar y reproducir automatización, mantener una sesión prolongada y repetir las pruebas afectadas tras cualquier corrección. |

Referencias para repetir las mediciones de [osciladores](measurements/oscillator_cpu/README.md), [filtro](measurements/ladder_cpu/README.md), [sobremuestreo](measurements/oversampling/README.md), [procesador](measurements/processor_8e20e10/README.md), [sesión prolongada](measurements/session_soak/README.md) y [picos a 8×](measurements/session_soak/profile.md).

## Cierre de 0.20

1. **REL-01 · Pendiente.** Revisar diferencias de la alfa con `main` y los PR abiertos [#17](https://github.com/elmohorn/Prophec-y/pull/17) y [#18](https://github.com/elmohorn/Prophec-y/pull/18) de componentes, [#20](https://github.com/elmohorn/Prophec-y/pull/20) de grafito y [#21](https://github.com/elmohorn/Prophec-y/pull/21) de voces. Identificar cambios ya incorporados antes de integrar o archivar. Documentar el alcance final, especialmente PRE-01 y UI-04.
2. **REL-02 · Parcial.** El [empaquetado manual](V0_20_CANDIDATE.md) está preparado en la alfa. Tras integrar, exigir `plugin-ci` y `WebView v3 integration` correctos para el mismo SHA de `main`. Generar ZIP, manifiesto y SHA-256. Verificar licencias, identidad del plugin, instalación limpia y compatibilidad.
3. **REL-03 · Pendiente.** Ejecutar DAW-01 sobre el candidato identificado. Documentar limitaciones y corregir pérdidas de estado, bloqueos, notas colgadas o cortes reproducibles en la configuración recomendada. Si cambia el binario, renovar hash y repetir los casos afectados.
4. **REL-04 · Pendiente.** Tras aceptar ese binario, actualizar instrucciones, notas de versión, compatibilidad y descarga principal de Windows. Publicar la versión aceptada.

## Evidencia ya disponible

| Estado | Resultado y límite |
|---|---|
| Hecho · Windows b7a1ae2 | Tube en reposo con editor cerrado pasó de 446,5 a 210,3 µs de mediana por bloque frente a 1914cb0. Neon dio cero desde el primer bloque sin notas. Se midió el hilo de WebView2, no la GPU. [Datos y método](measurements/editor_load/README.md). |
| Hecho · WebView | [Edición de pasos y OLED](ESTADO_RAMA_SONIDO_Y_CHARACTER.md), [R5 del arpegiador](ESTADO_RAMA_SONIDO_Y_CHARACTER.md#2026-12-12--advanced-del-arpegiador--estudio-07-r5-aprobado) y selector de dispositivos integrados. La revisión manual sigue en UI-03, SEQ-02 y ARP-01. |
| Hecho · Motor | [Swing real](measurements/swing/README.md), [transiciones](ARP_TRANSICIONES.md), [FIT y NEXT](measurements/sequence_bank/README.md) y [fraseo](measurements/arp_phrase/README.md) disponen de pruebas. El núcleo reconoce 14 tipos de acorde. Falta decidir su presentación. |

## Propuestas posteriores sin versión comprometida

| ID | Estado | Opciones |
|---|---|---|
| FUT-01 | Decidir | Estabilización de beta en hosts Windows y Linux, sesiones prolongadas, MIDI y reloj, 44,1/48/96 kHz, bloques de 32 a 512, distribución y licencias. La matriz histórica proponía 0.21 para esta fase. |
| FUT-02 | Decidir | Musicalidad. Matriz LED de acordes, arpegios armónicos, círculo de quintas, variaciones, humanización y evolución de tensión y resolución. La hoja de diciembre también proponía 0.21 para este trabajo. Resolver el orden junto con FUT-01. |
| FUT-03 | Decidir | Sonido. Convertir las comparaciones de SON-01 en mejoras de calibración, explorar nuevos Character y preparar un banco propio. Referencia tentativa 0.22. |
| FUT-04 | Aplazado | Vista PLAY. Macros, controladores, transiciones y uso en directo siguen como propuestas de interpretación para una posible 0.23. |
