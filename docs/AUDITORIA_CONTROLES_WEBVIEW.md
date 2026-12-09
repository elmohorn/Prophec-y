# Controles de Prophec-Y 0.20 en Windows WebView2

Revisión sobre `2c2c064` y correcciones incluidas con este informe. El [inventario nativo](../plugin/ui/web/WebParameters.h) contiene 125 identificadores únicos. Un mismo parámetro puede tener más de un control. Las acciones de biblioteca y las celdas de secuencia viajan por mensajes separados.

## Correcciones

- Rhythm y Motion podían quedar sin efecto hasta editar una puerta. Ahora editar cualquiera de los tres activa la capa rítmica. El botón Rhythm permite desactivarla sin borrar valores. Cero pulsos silencia el arpegio con la capa activa. La automatización que llega del host respeta el encendido guardado. Tension sigue funcionando por separado.
- El selector ofrece las diez divisiones del motor y conserva los valores originales. Desde el cambio posterior de [Swing](measurements/swing/README.md), SW identifica las dos divisiones con ritmo ternario.
- El tempo interno abarca 30–250 BPM. La pantalla sigue sus cambios y distingue HOST y MIDI. Estas etiquetas indican la fuente elegida. Al volver a Internal se recupera el tempo del programa, incluso si el reloj externo había cambiado el tempo efectivo.
- Rueda, doble clic y teclado delimitan las escrituras de automatización. Al terminar una edición, el editor vuelve a leer el valor aceptado por el host, incluso cuando el redondeo deja el parámetro en el mismo valor anterior.

## Cobertura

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

## Evidencia y límites

Pasaron localmente el [barrido de destinos](../tests/parameter_domain_audit_test.cpp), el contrato de control, arpegiador, FX, la integridad WebView y comprobaciones aisladas de los manejadores JavaScript. Para los 56 NRPN se comprobó que los extremos cambian el campo previsto del mapeo. La auditoría de dominio también cubre 7745 recorridos de valores legales y 22272 casos de bytes importados.

La [prueba JUCE](../tests/restore_interleaving_probe.cpp) comprueba los 125 parámetros en tres posiciones al guardar y reabrir, además del cambio de reloj de 120 a 60 BPM. La [prueba Chromium](../tests/webview_v3_browser.mjs) cubre, entre otros casos, las diez divisiones, la activación rítmica y los gestos en 36 diales y cuatro faders. Ambas se ejecutan en CI. Consultar el resultado del commit correspondiente antes de dar por validada la integración.

Falta grabar y reproducir automatización en un DAW, escuchar transiciones, revisar accesibilidad y comprobar el efecto audible según el preset. El editor nativo de diagnóstico queda fuera de esta revisión. Sigue pendiente la edición ampliada de FX A/B. Algunos parámetros del motor, como afinación fina, sincronía de osciladores, resonancia HP, presión y parámetros internos de FX, carecen de control dedicado en el panel WebView.
