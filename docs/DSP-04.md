# DSP-04 · Dinámica y articulación

19 de diciembre de 2026 · Rama `alpha/sonic-01`

## Glide

El [manual del Prophet-6](https://sequential.com/wp-content/uploads/2021/02/Prophet-6-Operation-Manual-2.1.pdf#page=60) vincula los modos A al solapamiento de teclas. El motor confundía la cola de release con una tecla pulsada. Ahora el motor comunica si ya había teclas pulsadas al asignar la voz. La envolvente conserva su criterio de continuidad independiente del glide. Una voz aislada sin información de teclado usa su etapa de release para detectar la separación.

En el salto MIDI 48 → 72, con release de 1 s y glide de 100 ms, solo cambiaron 24 de 144 trayectorias entre [antes](../calibration/dsp04/glide_before.csv) y [después](../calibration/dsp04/glide.csv). Las 24 corresponden a los modos 1 y 3 tras 50 ms sin teclas pulsadas. Ahora empiezan en 72. Con solapamiento (gap 0), Fixed Rate A tarda 200 ms y Fixed Time A tarda 100 ms. Se conservaron los resultados con 1200 ms de silencio entre pulsaciones y en los modos continuos 0 y 2.

La prueba de integración compara 1024 muestras de unísono de una voz a 48 kHz y 2× con y sin sustain. Tras soltar la tecla deben coincidir con glide desactivado. Al solapar deben coincidir con el modo continuo equivalente y diferir del sonido sin glide.

## Dinámica y transitorios

El banco usa OSC1 triangular y filtros omitidos para medir dinámica y saltos. Combina 44,1, 48 y 96 kHz con 1×, 2×, 4× y 8×. En [72 medidas](../calibration/dsp04/velocity.csv) el ataque alcanzó el umbral de 0,99999 en 20 ms con un margen de una muestra. El RMS creció en cada paso de velocidad MIDI de 1 a 127, con una diferencia de 42,08 dB entre extremos.

En [480 eventos](../calibration/dsp04/edges.csv) se divide el mayor cambio absoluto entre muestras durante los 2 ms posteriores al evento por el mayor de los 10 ms previos en el canal izquierdo. Cada fila de la tabla resume 96 eventos.

| Evento | Mediana | Máximo |
| --- | ---: | ---: |
| Legato de 48 a 60 | 1,91 | 2,05 |
| Mismo cambio con reinicio desde cero | 32,97 | 152,51 |
| Repetición tras 10 ms | 0,90 | 1,03 |
| Robo de la voz más antigua | 0,75 | 2,03 |
| Reutilización de la voz liberada | 0,74 | 1,52 |

Los 192 eventos polifónicos conservaron seis voces y sustituyeron la nota prevista. Los CSV de dinámica y transitorios fueron idénticos antes y después. El cociente depende de la pendiente previa y de la fase. Un valor alto señala dónde escuchar, sin establecer audibilidad ni fidelidad al hardware. Conviene comparar el reinicio actual con una transición breve en presets reales antes de modificar el ataque.

## Reproducción

Desde la raíz, con la biblioteca estática de p6core compilada en build, ejecutar en Linux con las comprobaciones activas.

```sh
g++ -O2 -std=c++20 -Iinclude tools/dsp04_dynamics.cpp build/libp6core.a -o /tmp/dsp04
/tmp/dsp04 /tmp/dsp04-results
```

El archivo histórico de glide procede de la revisión 600b7ab previa a la corrección. El banco actual comprueba el comportamiento corregido.
