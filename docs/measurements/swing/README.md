# Swing del arpegiador y del secuenciador

En **Division**, elige **1/8SW** o **1/16SW**. Ambos modos retrasan el segundo ataque de cada par hasta dos tercios de su duración. El siguiente par comienza a tiempo. La proporción fija de 2 a 1 es una elección musical de Prophec-Y. Queda por medir la del Prophet-6 físico.

| División a 120 BPM | Primer intervalo | Segundo intervalo | Pulsos MIDI a 24 PPQN |
|---|---:|---:|---:|
| 1/8 | 250 ms | 250 ms | 12 + 12 |
| 1/8SW | 333,33 ms | 166,67 ms | 16 + 8 |
| 1/16 | 125 ms | 125 ms | 6 + 6 |
| 1/16SW | 166,67 ms | 83,33 ms | 8 + 4 |

Se conservan NRPN 163, los valores 4 y 7 y los formatos de sesión y SysEx. Un proyecto anterior que ya usaba esos valores ahora tendrá swing. Para recuperar el ritmo anterior elige 1/8 o 1/16. No se añade un parámetro de intensidad.

## Implementación y evidencia

El [reloj](../../../src/P6Clock.cpp) alterna los intervalos y conserva la fracción de muestra. En sincronización con el DAW ubica cada par desde la posición musical absoluta, incluso antes del compás inicial. MIDI usa pulsos F8 enteros. El [planificador](../../../src/P6PerformanceScheduler.cpp) comparte el reloj entre ambos reproductores y avanza la frase por la duración efectiva de cada paso.

El [informe de divisiones](clock_divisions_120bpm.csv) se regenera con [timing_probe](../../../tools/timing_probe.cpp). Los valores nominales son promedios. Las dos últimas columnas muestran los intervalos programados.

Las [pruebas del motor](../../../tests/test_main.cpp) comprueban los ataques reales del reloj, el avance de ambos reproductores, la entrada inmediata, cambios de tempo interno, saltos de posición, parada y continuación MIDI y cambio de reproductor entre pulsos. A 137 BPM comparan 16 pares por división a 44,1, 48 y 96 kHz con bloques de 32, 127 y 512 muestras. El reloj interno y el DAW simulado coinciden en las muestras de disparo.

## Verificación pendiente en DAW

Usar un sonido corto, sin delay, a 120 BPM. Alternar 1/16 y 1/16SW con el mismo patrón. Comprobar que el segundo ataque se desplace unos 41,67 ms y el tercero conserve su posición. Repetir con corcheas, bucle, cambio de tempo y reloj MIDI externo. Para comparar el arpegiador, detener Play del secuenciador y activar Beat Sync. No aplicar swing adicional desde el DAW durante la prueba.
