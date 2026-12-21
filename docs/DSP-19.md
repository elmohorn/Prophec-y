# DSP-19 · Estabilidad de MIDI Clock y Labyrinth JH

21 de diciembre de 2026 · alpha/sonic-01 · comparación con f66ab49

**Integrado en la alfa.** La estimación de tempo que reciben el LFO y los efectos usa una media de hasta ocho intervalos entre pulsos MIDI. El arpegiador y el secuenciador siguen contando directamente los mensajes F8. Un pulso perdido puede atrasar la secuencia un pulso. El estimador evita interpretar esa pérdida aislada como un cambio de tempo una vez estabilizado, sin insertar eventos. El reloj interno, el tempo del host y las ganancias de los programas se mantienen.

## Pruebas de reloj

[Antes](../calibration/dsp19/before.csv) · [Después](../calibration/dsp19/after.csv) · [Transporte con Tin Man](../calibration/dsp19/transport.csv)

Cada escenario usa 400 intervalos a 48 kHz, con 16 iniciales de estabilización. Se desplazaron las marcas de tiempo hasta ±48 muestras con una secuencia determinista. La desviación estándar mide el tempo estimado por intervalo. La columna phase_error_cycles integra el error de tempo respecto a una vuelta por negra. Es una medida calculada del reloj.

| Caso | DSP-18 | DSP-19 |
|---|---:|---:|
| Desviación a 120 BPM con ±1 ms | 4,934 BPM | 0,594 BPM |
| Extremos en esa prueba | 110,29–132,01 BPM | 118,64–121,41 BPM |
| Desviación con desplazamiento alterno ±0,5 ms | 5,762 BPM | 0,055 BPM |
| Mínimo al omitir un pulso cada 48 intervalos | 60 BPM | 120 BPM |
| Cambio limpio de 120 a 60 BPM | 1 intervalo | 2 intervalos |
| Cambio limpio de 120 a 125 BPM | 1 intervalo | 3 intervalos |

Una diferencia superior al 15 % del período medio requiere dos intervalos concordantes. Tres períodos casi idénticos aceleran la adaptación a cambios menores. De 120 a 60 BPM la confirmación tarda 83,3 ms y de 120 a 125 tarda 60 ms. Los cambios graduales pueden tardar hasta ocho intervalos en salir de la ventana. Cerca del límite de 250 BPM la desviación con ±1 ms bajó de 10,74 a 2,26 BPM. Queda sensibilidad cerca de los extremos.

Los diez escenarios conservaron el mismo número de pasos para los mismos pulsos. Se probó Stop con y sin F8 durante la pausa, Continue y Start. Tras Continue se vuelve a medir desde el primer pulso recibido y se excluye el silencio de la pausa. Los 18 recorridos de DSP-17 conservaron la fase en las transiciones de transporte. Pasaron núcleo, contrato de controles, tiempo real, efectos y carácter de arpegiador, con cobertura de MIDI Clock a 44,1, 48 y 96 kHz. Pruebas simuladas sin DAW ni equipo MIDI externo.

## Labyrinth JH

[Mediciones completas](../calibration/dsp19/labyrinth.csv). OMOM 117, 145 BPM internos, nota 48, velocidad máxima, 48 kHz y 2×. Se comparó el motor anterior al seguimiento de tempo (6b08e61) con el actual, que reproduce byte a byte DSP-18 en las cuatro ejecuciones de este programa con reloj interno.

| Ventana con rueda máxima | Diferencia RMS actual menos anterior |
|---|---:|
| Primer segundo sostenido | +3,46 dB |
| Doce segundos sostenidos | +0,91 dB |
| Primeros 32 ciclos completos | −0,07 dB |
| Ciclos 9 a 32 | −0,95 dB |
| Doce segundos de notas repetidas | +0,56 dB |

Los 32 ciclos duran 8,92 s antes y 7,38 s ahora. Comparar igual número de ciclos e igual duración permite ver cómo influye la ventana. El signo cambia y la primera medición sobrestima la diferencia sostenida. Se conserva la ganancia. El WAV usa ganancia común y fundido final de 20 ms. A desde 0 s corresponde a DSP-17 y B desde 13 s al motor actual. El ejemplo permite escuchar el cambio de velocidad introducido en DSP-18. No simula pulsos irregulares.

## Reproducción

Desde la raíz, con PRE17 y PRE18 apuntando a árboles compilados de 6b08e61 y f66ab49. Usar en cada caso las cabeceras de la misma versión que la biblioteca.

```sh
g++ -std=c++20 -O3 -I"$PRE18/include" tools/dsp19_clock.cpp "$PRE18/build/libp6core.a" -o /tmp/clock18
g++ -std=c++20 -O3 -Iinclude tools/dsp19_clock.cpp build/libp6core.a -o /tmp/clock19
/tmp/clock18 > /tmp/before.csv
/tmp/clock19 > /tmp/after.csv
g++ -std=c++20 -O3 -I"$PRE17/include" -Iplugin tools/dsp19_labyrinth.cpp "$PRE17/build/libp6core.a" -o /tmp/lab17
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp19_labyrinth.cpp build/libp6core.a -o /tmp/lab19
/tmp/lab17 /tmp/a19
/tmp/lab19 /tmp/b19
python tools/dsp19_compare.py /tmp/a19 /tmp/b19 /tmp/results19
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp17.cpp build/libp6core.a -o /tmp/transport19
/tmp/transport19 /tmp/results19
```
