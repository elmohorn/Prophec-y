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
