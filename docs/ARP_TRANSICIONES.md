# Arpegiador y secuenciador · 4 de diciembre de 2026

Base local c08f0e4, con FIT. La secuencia conserva prioridad. Mientras corre, el teclado toca directamente. Al detenerla, ARP recupera las teclas físicas y su memoria HOLD. El cambio de ruta puede volver a atacar las notas. El pedal sigue la política de sustain del motor. No se añadieron parámetros ni se cambió el formato de presets.

## Casos reproducidos y corregidos

| Prueba | Fallo previo | Resultado |
|---|---|---|
| Unlatch | Al soltar HOLD sin más pulsos MIDI quedaba una voz activa | Se inicia la liberación aunque no llegue otro pulso |
| ReturnToArp | Una nota directa tocada sobre SEQ quedaba activa después de volver a ARP y soltar la tecla | Tras el release quedan cero voces |
| HeldChord | Al iniciar SEQ se perdían teclas que ya estaban pulsadas en ARP | Las dos teclas de prueba pasan a interpretación directa |
| Internal, Midi, Host | Conmutar ARP durante SEQ cortaba la tecla directa y reiniciaba la fase | La tecla sigue activa y el siguiente paso coincide con la división prevista |

En la base se aisló también el fallo de fase omitiendo temporalmente la comprobación de voz que fallaba primero. Las pruebas definitivas exigen ambas condiciones. Se usaron 48 kHz, semicorcheas a 120 BPM para reloj interno y PPQ simulado, y seis pulsos por paso en MIDI. La prueba MIDI comprueba el recuento de pulsos. No mide jitter físico. La comprobación de voces usa envolventes de liberación corta.

## Repetición

Desde la raíz con una compilación CMake configurada, ejecutar

    cmake --build build --target p6core_tests p6_arp_character_tests p6_arp_state_tests
    ctest --test-dir build -R '^(p6core_tests|p6_arp_character_tests|p6_arp_state_tests)$' --output-on-failure

En esta pasada se compilaron directamente las mismas fuentes con g++ C++20, -O2 y aserciones activas. Pasaron las tres suites, incluidos los seis escenarios de testArpTransportHandoff en tests/test_main.cpp y las pruebas existentes de orden, octavas, reemplazo de acorde y Assign con HOLD.

Alcance pendiente para otra pasada automática: cruces con sustain, unísono y notas coincidentes. Quedan abiertas la validación del VST3 en DAW y la evaluación musical de las transiciones. No se implementaron rutas simultáneas ni tensión y resolución.

## Segunda pasada sobre e8a9be1

El escenario de referencia falló en e8a9be1. Con unísono, teclado y otro origen sobre MIDI 60, liberar la nota generada dejaba cero voces aunque la tecla siguiera pulsada. El registro de teclas ahora distingue altura y origen. Una liberación duplicada de otro origen se ignora. La captura de Chord Memory excluye notas generadas. El registro es fijo y admite 16 teclas más las seis notas de un paso.

En unísono el pedal conserva como reserva la última tecla física liberada, por debajo de las notas aún pulsadas. Cuando termina una nota generada se puede recuperar esa tecla hasta soltar CC64. Una nueva pulsación física sustituye la reserva. Transferir una tecla a ARP no equivale a soltarla con el pedal pisado. HOLD sigue siendo independiente.

### Evidencia

Pasaron las cinco suites del núcleo compiladas con g++ C++20, -O2 y aserciones activas. Para repetir con CMake, construir los objetivos y ejecutar desde la raíz

    ctest --test-dir build -R '^p6(core|_control_contract|_realtime_contract|_arp_character|_arp_state)_tests$' --output-on-failure

- testSharedPitch cubre 48 combinaciones de polifonía/unísono, pedal, orden de liberación y seis modos de prioridad.
- testSequenceRestPreservesLiveUnison procesa audio a 48 kHz y 120 BPM con dos pasos. Comprueba energía durante 1024 muestras del silencio del patrón y cero voces tras soltar la tecla.
- Se prueban la recuperación de otra altura con pedal, captura de acorde y transferencia a ARP.
- El detector pasó la prueba de cero asignaciones dinámicas durante la consulta.

### Reconocimiento armónico

P6Arpeggiator::analyzeChord() consulta las teclas de entrada o retenidas por HOLD antes de expandir octavas. Devuelve bajo MIDI y todas las lecturas exactas por clase de altura. El orden numérico de las raíces no implica preferencia. Una entrada incompleta puede quedar sin identificar. La consulta no modifica el avance del patrón.

Se cubren mayor, menor, disminuido, aumentado, sus2, sus4, séptima dominante, mayor séptima, menor séptima, semidisminuido, disminuido séptima, menor con séptima mayor y las sextas mayor y menor. Las 600 posiciones probadas incluyen las doce raíces, todas las inversiones y duplicación de la fundamental. De 4096 conjuntos de clases de altura, 72 tienen una lectura, 43 admiten varias y 3981 quedan fuera del vocabulario. Es una comprobación del diccionario, no una medición de precisión en música real.

La consulta está disponible en C++ y todavía no se muestra en el panel ni modifica las notas. Próximo paso musical propuesto: resolver ambigüedades por continuidad y bajo, y evaluar tensión y resolución con frases deterministas y comparación contra ARP clásico. Mantener el comportamiento clásico con la extensión desactivada. Quedan pendientes la prueba en DAW, las transiciones con automatización de unísono durante notas largas y la evaluación musical.

## Seguimiento del 5 de diciembre

La [primera versión de TENSION](measurements/arp_tension/README.md) incorpora el contexto tonal y las resoluciones al arpegiador. Allí se registran las comprobaciones y limitaciones actuales.
