# DSP-31 · Discontinuidades de ganancia y paneo

[Motor anterior afd9212](https://github.com/elmohorn/Prophec-y/commit/afd92123e979f838905077ece4d54e66b7d2a6e0) · [Correcciones ae62643](https://github.com/elmohorn/Prophec-y/commit/ae626437c613804497a379025904d80e271e2e26) · [Pruebas de Windows](https://github.com/elmohorn/Prophec-y/actions/runs/51597778185)

## Cambios en la alfa

Al abrir una voz en reposo, el LFO y la presión pueden añadir ganancia al amplificador aunque la envolvente siga cerca de cero. El filtro de esa voz sigue funcionando con la tecla suelta. La entrada de señal podía aparecer de golpe. Durante los primeros 0,4 ms se interpola con una curva cúbica solo la ganancia positiva que excede la envolvente. Se conservan el ataque programado, la modulación negativa y los reinicios de voces que ya estaban sonando. La transición se calcula antes de la decimación. No cambia la latencia declarada.

La automatización de Pan Spread podía mover seis voces instantáneamente. La rampa de 5 ms que ya existía para centrar el unísono se aplica ahora al ángulo de cada voz activa o con cola de salida. Una actualización repetida del mismo destino no reinicia la rampa. Las voces sin señal toman el valor inmediatamente. Con una voz a 48 kHz y 2× la diferencia de la primera muestra frente a un control con paneo fijo baja de 0,631166 a 0,002069 al pasar de 0 a 100 %. Unidades lineales del motor antes del Master. El paneo final sigue desplazándose.

[Prueba de paneo](../tools/dsp31_pan.cpp) · [Antes](../calibration/dsp31/pan_before.csv) · [Después](../calibration/dsp31/pan_after.csv). Compilar el mismo programa con cada versión de la biblioteca y sus cabeceras. La prueba de regresión en p6core_tests cubre 44,1, 48 y 96 kHz con 1×, 2×, 4× y 8×.

## Sesiones continuas

[Resultados por evento](../calibration/dsp31/events.csv). Se repitieron las 24 sesiones de [DSP-24](DSP-24.md) a 48 kHz, 2×, Master −29 dB y protección activa. Compilar tools/dsp24.cpp por separado en cada revisión con sus propias cabeceras. Usar la comparación de eventos de tools/dsp24.py. Todos los registros de notas, pedal y voces activas coinciden. Doce tomas son idénticas, incluidas Church Organ AB y MW HP Trip CM.

| Tipo de ventana | Total | Antes > 0,01 | Después > 0,01 |
|---|---:|---:|---:|
| Inicio de nota corta | 384 | 97 | 82 |
| Acorde | 432 | 154 | 152 |
| Séptima nota | 48 | 16 | 16 |
| Note Off | 816 | 71 | 69 |
| Cierre de voz | 423 | 55 | 53 |
| Soltar pedal | 48 | 6 | 6 |

Se usa la segunda diferencia absoluta máxima entre canales. Las ventanas se pueden solapar y también captan ataques musicales. La reducción de 15 marcas de inicio se concentra en seis programas. No representa una cuenta de clics audibles.

En Steam Engine Arp SH se aisló el evento de la muestra 240000. Manteniendo la tecla sin cambiar la rueda se reprodujo el máximo de 0,098254. Al cambiar solo la rueda, sin pulsar la tecla, el valor cayó por debajo de 0,000001. El máximo aparece 30 muestras después del inicio y la toma sigue idéntica. Queda pendiente su clasificación auditiva. No se suavizaron globalmente los filtros ni los ataques para bajar ese indicador.

## Banco completo

[Resultados](../calibration/dsp31/bank.csv) · [Herramienta](../tools/dsp31_bank.py). Desde la raíz, ejecutar `python tools/dsp31_bank.py OLD/include OLD/libp6core.a NEW/include NEW/libp6core.a DIR` indicando las rutas reales. Requiere g++ y NumPy. Los CSV conservan nueve cifras significativas. El indicador de identidad compara todos los valores de audio float32 antes de redondear las métricas.

Se probaron 500 Factory y 270 OMOM con rueda abajo y arriba, reiniciando cada vez a 48 kHz y 2×. La nota 48 de velocidad 112 comienza en la muestra 12001 y se suelta 250 ms después. El RMS se calcula durante esos 250 ms sobre ambos canales. La ventana de ataque contiene las 42 segundas diferencias de DSP-24.

| CC1 | Tomas iguales de 770 | Marcas antes → después | Mayor variación absoluta de RMS |
|---|---:|---:|---:|
| 0 | 706 | 79 → 77 | 0,0084 dB |
| 127 | 680 | 106 → 91 | 0,1051 dB |

No aparecieron nuevas ventanas sobre el umbral ni tomas silenciadas. La mayor reducción de RMS corresponde a Factory 467 con la rueda arriba. La prueba no cubre todos los registros, velocidades ni combinaciones de automatización.

## VST3 en Windows

El binario ae62643 pasó las 24 pruebas de CTest y pluginval. El host independiente [dsp25_vst3.h](../tools/dsp25_vst3.h) captura las muestras después de cronometrar processBlock. Con Tube (1), Neon (5) y Rotary (6), a 48 y 96 kHz y 2×, se comparan bloques de 128 y 256 con la referencia de 64 para cada combinación. Se excluyen 250 ms de preparación y el extremo final que no cabe en todos los formatos. Las 12 comparaciones coincidieron en los dos canales, 1.725.504 pares de muestras comparados. [Datos](../calibration/dsp31/windows.csv).

Con acordes, rueda y pedal se cumplieron los 23.610 plazos registrados. Hubo transitorios en bloques puntuales incluso cumpliendo plazo. En la prueba separada de seis efectos a 48 kHz y 128 muestras, una instancia y editor visible u oculto, hubo un retraso en 18.000 bloques. Rotary visible alcanzó 3,257 ms frente a 2,667 ms disponibles. Las 24 huellas de audio de esta segunda prueba coincidieron con las de DSP-30. Se verifica el audio generado en memoria. El host no registra pérdidas de muestras en el dispositivo de audio. Ninguna prueba permite atribuir los clics aleatorios de una sesión real a una causa única.

La aprobación en LUNA queda abierta. Para separar un evento de síntesis de una interrupción del sistema, comparar el mismo pasaje MIDI en exportación y reproducción, conservando el estado inicial, los parámetros y la frecuencia de muestreo. Registrar el instante y los avisos de sobrecarga.
