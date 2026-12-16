# Controles de Prophec-Y 0.20 en Windows WebView2

## Panel 02 · 16 de diciembre de 2026

El editor de Windows monta las dos filas aprobadas al conectar con JUCE. La vista HTML sin host conserva la demostración anterior. Para reproducir el panel integrado usar [la prueba con el puente JUCE simulado](../tests/webview_v3_browser.mjs) o el VST3 de la revisión correspondiente. El [inventario nativo](../plugin/ui/web/WebParameters.h) contiene 163 identificadores únicos, 32 más que la alfa anterior. Hay 88 NRPN, de los cuales 82 corresponden a las dos filas y seis al reloj, arpegiador y secuenciador.

El cambio conserva los parámetros del procesador, sus rangos y la serialización. Los controles nuevos escriben valores normalizados y reciben cambios parciales del host. Una actualización del host debe ser silenciosa para la automatización. La selección de banco de edición A/B es local. Ambos bancos conservan sus propios parámetros de programa.

### Guía de controles añadidos

| Sección | NRPN | Acción y comprobación |
|---|---|---|
| Osciladores | 1, 6, 10, 11 | Sync de OSC 1. Fine de OSC 2 en ±50 cents, Low Freq y seguimiento del teclado. Los niveles están en los faders del mezclador. |
| Mezclador y VCA | 64, 66 | Distortion tiene su propia columna junto a los cuatro faders. ENV Amount controla la profundidad de la envolvente del amplificador. |
| Filtros | 48, 50, 51, 52, 82 | Resonancia, seguimiento Off/Half/Full y cantidad bipolar independientes para HP. HP VEL y LP VEL están bajo Filter Envelope. Velocity de Amp Envelope controla solo el VCA. |
| LFO | 96, 98 | Destinos AMP y HP. El selector gráfico conserva el NRPN 90 y sus cinco posiciones de triangular a Sample & Hold. |
| Aftertouch | 109–115 | Cantidad bipolar y destinos Freq 1, Freq 2, LP, HP, AMP y cantidad de LFO. Probar con presión de canal y al menos un destino activo. |
| Interpretación | 28, 31, 157, 158 | Pulsación corta para activar Glide o Unison. Mantener 480 ms, usar clic derecho o Mayús + Intro para recorrer modos. Glide ofrece Rate, Rate Legato, Time y Time Legato. Unison permite 1–6 voces y Chord. Key Mode elige prioridad y redisparo. La rueda muestra 0–12 semitonos por sentido y conserva datos heredados hasta 24 al cargar. |
| FX A y B | 121–124, 129–132 | Elegir A o B. El delay alterna tiempo libre y once divisiones al activar Clock Sync. Chorus y Phaser usan Rate y Depth. Hall, Room y Plate usan Time y Early. Spring usa Time y Tone. El encendido de efectos es común. |

Los OLED avanzan con clic y retroceden con clic derecho. Los diales permiten arrastre vertical, rueda, teclado y doble clic. La pantalla principal muestra el ajuste al editar. Los valores en porcentaje representan el recorrido del control. El [registro de parámetros](../src/ParameterRegistry.cpp) y el [mapeo de efectos](../src/P6EffectMapper.cpp) detallan los rangos y las conversiones.

### Evidencia y límites de esta integración

- El barrido nativo comprobó 88 destinos, 7745 recorridos legales y 22.272 casos de bytes importados. Pasaron las pruebas de motor, arpegiador, bancos de presets y compatibilidad histórica de estados.
- Pasaron el contrato HTML y la prueba local de Chromium con puente simulado. Se verificaron los 82 identificadores de las dos filas, cambios parciales, cinco formas del LFO, modos, separación de faders y gestos en 45 diales y faders incluyendo Character. Para dos entradas numéricas preexistentes, longitud y BPM, el Chromium local requirió asignación directa en una copia de prueba. El flujo de Windows conserva la escritura con Playwright.
- La [prueba JUCE](../tests/restore_interleaving_probe.cpp) exige restauración de los 163 parámetros en tres posiciones. Confirmar la ejecución de Windows sobre esta revisión y completar [la aceptación en LUNA](V0_20_CLOSEOUT.md#planilla-de-aceptación-en-daw). Las pruebas de interfaz no acreditan por sí solas la respuesta acústica, la grabación de automatización o la compatibilidad de proyectos reales.
- Los campos de secuenciador 168, 170 y 171 permanecen fuera de estas filas. Ver [el plan maestro](PLAN_TRABAJO_ACTUAL.md) para SEQ-01.

## Antecedentes del panel anterior

La siguiente cobertura corresponde al diseño anterior a Panel 02 y a sus correcciones históricas.

### Correcciones

- Rhythm y Motion podían quedar sin efecto hasta editar una puerta. Ahora editar cualquiera de los tres activa la capa rítmica. El botón Rhythm permite desactivarla sin borrar valores. Cero pulsos silencia el arpegio con la capa activa. La automatización que llega del host respeta el encendido guardado. Tension sigue funcionando por separado.
- El selector ofrece las diez divisiones del motor y conserva los valores originales. Desde el cambio posterior de [Swing](measurements/swing/README.md), SW identifica las dos divisiones con ritmo ternario.
- El tempo interno abarca 30–250 BPM. La pantalla sigue sus cambios y distingue HOST y MIDI. Estas etiquetas indican la fuente elegida. Al volver a Internal se recupera el tempo del programa, incluso si el reloj externo había cambiado el tempo efectivo.
- Rueda, doble clic y teclado delimitan las escrituras de automatización. Al terminar una edición, el editor vuelve a leer el valor aceptado por el host, incluso cuando el redondeo deja el parámetro en el mismo valor anterior.

### Cobertura

| Familia | Parámetros y destino |
|---|---|
| Osciladores y mezcla | NRPN 0, 2–5, 7–9, 27 y 32. Los niveles de los dos osciladores se repiten en el mezclador. |
| Filtros y envolventes | 45–47, 49, 67–71 y 77–81. Resonance, Key Track y Env Amt del panel actúan sobre LP. VEL controla el amplificador. |
| Interpretación | 29, 30, 33, 62, 63 y 156. VOL es volumen del programa. Master es global. |
| LFO y Poly Mod | 88–91, 93–95, 97 y 143–149. La profundidad audible depende de los destinos activos. |
| FX del programa | 119, 120, 127, 128 y 135. Selección, mezcla y encendido común de A y B. |
| Reloj, arpegio y secuencia | 160–163, 167 y 169. Play controla el transporte interno. La longitud real la consume P6SequencerPlayer. |
| Extensión del arpegiador | 15 parámetros de ritmo, movimiento, ocho puertas, tensión, estilo, tonalidad y longitud. Original desactiva la longitud de frase. |
| Character | 40 parámetros de dispositivo y siete de selección, bypass, posición, Auto Level y algoritmo Plasma. Un solo dispositivo activo. Tone de Tube controla Treble. Rotary usa los controles dinámicos del editor. |
| Globales y transporte | Siete parámetros de Master, calidad, canal MIDI, Hold, Beat Sync, fuente de reloj y Play. El sobremuestreo se aplica al reiniciar el audio. |
| Acciones | Presets, navegación, favoritos y gestión usan la biblioteca. Seleccionar una fila y cargarla son acciones distintas. Las seis pistas de 64 pasos editan nota y velocidad. FIT ajusta la longitud bajo demanda. Advanced cambia la vista. Reset de demostración y longitud de puerta simulada quedan fuera del flujo del VST. |

### Evidencia y límites

Pasaron localmente el [barrido de destinos](../tests/parameter_domain_audit_test.cpp), el contrato de control, arpegiador, FX, la integridad WebView y comprobaciones aisladas de los manejadores JavaScript. Para los 56 NRPN se comprobó que los extremos cambian el campo previsto del mapeo. La auditoría de dominio también cubre 7745 recorridos de valores legales y 22272 casos de bytes importados.

La [prueba JUCE](../tests/restore_interleaving_probe.cpp) comprueba los 125 parámetros en tres posiciones al guardar y reabrir, además del cambio de reloj de 120 a 60 BPM. La [prueba Chromium](../tests/webview_v3_browser.mjs) cubre, entre otros casos, las diez divisiones, la activación rítmica y los gestos en 36 diales y cuatro faders. Ambas se ejecutan en CI. Consultar el resultado del commit correspondiente antes de dar por validada la integración.

Falta grabar y reproducir automatización en un DAW, escuchar transiciones, revisar accesibilidad y comprobar el efecto audible según el preset. El editor nativo de diagnóstico queda fuera de esta revisión.
