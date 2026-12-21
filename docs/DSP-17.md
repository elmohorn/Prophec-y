# DSP-17 · Reinicio de fase y sincronización de tempo

21 de diciembre de 2026 · alpha/sonic-01 · base 44c487b

**Actualización [DSP-18](DSP-18.md).** La alfa ya sigue el tempo con una relación continua. Los resultados de frecuencia fija que siguen corresponden a la versión previa.

**Resultado.** Sync reinicia la fase del LFO con la primera tecla física. Falta vincular su frecuencia al tempo. Se conserva el sonido actual y se amplían las pruebas de regresión. El [manual de Sequential](https://www.sequential.com/wp-content/uploads/2021/02/Prophet-6-Operation-Manual-2.1.pdf) describe ambos comportamientos en LFO Sync y BPM. La correspondencia entre los 255 valores de NRPN 88 y las divisiones musicales sigue sin verificarse.

## Alcance de DSP-16

En DSP-16 se llamó directamente a P6Engine::noteOn con fases impuestas. Ese procedimiento evita el reinicio que hace P6PerformanceScheduler::noteOn y omite el arpegiador de Tin Man. Los 17,20 dB describen sensibilidad a la fase bajo esas condiciones. Para interpretar el preset en uso normal corresponde mirar la última fila de esta tabla.

[Variación de RMS entre cuatro ataques](../calibration/dsp17/attacks.csv) con Tin Man 280, nota 48 a velocidad 127, CC1 58 y dos segundos de tecla sostenida. Se dejó avanzar el LFO hasta 0°, 90°, 180° o 270° antes del evento MIDI. El tiempo de espera cambia también el historial del motor. La fase se comprobó directamente antes y después de la pulsación.

| Arpegiador | Sync | Dispersión | Fase al pulsar |
|---|---|---:|---|
| Apagado | Apagado | 17,77 dB | Conservada |
| Apagado | Encendido | 0,30 dB | 0° |
| Encendido | Apagado | 9,41 dB | Conservada |
| Encendido | Encendido | 0,31 dB | 0° |

El WAV reproduce las cuatro filas a 0, 5, 10 y 15 segundos. Cada par muestra fases previas de 0° y 180° con una ganancia común. La tabla incluye también 90° y 270°.

La prueba automatizada en control_contract_test.cpp cubre mensajes MIDI repetidos sin soltar, notas superpuestas, note-on de velocidad cero, liberación bajo pedal y repetición después de soltar la última tecla. Se comprueba con ambos estados de Sync y del arpegiador.

## Reloj y transporte

[18 recorridos](../calibration/dsp17/transport.csv) con y sin Sync, reloj interno, posición musical del host simulada cada 256 muestras y MIDI Clock a 24 pulsos por negra. Se inició a 60, 120 o 150 BPM y se cambió a 120, 60 o 120 BPM respectivamente tras un segundo de nota sostenida. Se verificó el tempo recibido en ambos tramos. La fase de Tin Man avanzó 0,114518 ciclos por segundo en todos los casos.

Se observó continuidad de fase al iniciar, detener y reanudar el transporte externo con la tecla sostenida. Con el host detenido se reprodujo el cambio a reloj interno de PluginProcessor::applyHostTransport. En MIDI se usaron Start, Stop y Continue. Se siguió procesando audio durante 125 ms de pausa. La fila de reloj interno sirve de control y no envía órdenes de transporte. Las fases se expresan en ciclos. El cálculo por resta directa corresponde a este preset lento sin vuelta de fase en la ventana.

El procesador entrega la posición del host al scheduler. El scheduler actualiza el reloj y los efectos. P6Engine::applyPatch configura el LFO desde la frecuencia libre mapeada y usa el indicador Sync para el reinicio de tecla. Iniciar el transporte por sí solo no constituye una tecla. No hay evidencia suficiente para imponer un reinicio extra en Play.

**DSP-18 propuesto.** Separar la conversión de tempo y división a Hz de la tabla de NRPN 88. Probar cambios de BPM con fase continua y verificar las divisiones antes de activar la sincronización en presets existentes. Mantener la frecuencia libre con Sync apagado.

## Reproducción

Motor de producción a 48 kHz y 2×, router MIDI, scheduler y salida de fábrica. Se revisó el código de integración del plugin. Queda pendiente validación del VST3 en un DAW real. Las pruebas de núcleo, contrato de controles y asignaciones en tiempo real pasaron en Linux.

```sh
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp17.cpp build/libp6core.a -o /tmp/probe17
/tmp/probe17 /tmp/dsp17
python tools/dsp17_listen.py /tmp/dsp17
```
