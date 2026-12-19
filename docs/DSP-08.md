# DSP-08 · Auditoría de los 770 programas

19 de diciembre de 2026 · Motor 55ab95e · Rama alpha/sonic-01

## Banco completo

[500 Factory](../calibration/dsp08/factory.csv) y [270 OMOM](../calibration/dsp08/omom.csv). Dos ejecuciones independientes por programa con rueda al mínimo y al máximo. Motor C++ a 48 kHz y 2×, calibración estándar, efectos propios, sin Character adicional, Master −29 dB, ajustes fijos de fábrica y protección DSP-07. Sin DAW ni transporte del secuenciador.

Durante tres segundos entran las notas MIDI 48, 52, 55, 60, 64 y 67 cada 250 ms con velocidades 96, 48, 80, 112, 127 y 127. El pedal se activa al soltar todas a 1,75 s y se levanta a 2,25 s. En unísono se respeta el apilamiento del programa. Las columnas n1 a n6 son ventanas sucesivas de 250 ms, sustain cubre el pedal y end los últimos 250 ms. Las ventanas no aíslan el efecto de la velocidad.

En las 1540 tomas no hubo silencio digital completo, valores no finitos, sobrecarga ni intervención de la protección. Pico máximo estimado a 4× de −6,528 dBTP en Bat Cavern SH. La mayor media absoluta por canal fue −59,195 dBFS. RMS mediano −33,382 dBFS y percentiles 10 y 90 de −44,63 y −25,83 dBFS. El RMS incluye release y no mide sonoridad perceptual.

## Repeticiones y diagnóstico

[Pruebas sostenidas](../calibration/dsp08/focus.csv) de los 45 programas señalados y OMOM 031. Se repitieron ambas posiciones con seis notas simultáneas a velocidad 127 durante seis segundos y dos de release. Los grupos se solapan. La última columna cuenta programas que vuelven a cumplir el criterio en alguna posición.

| Criterio inicial | Programas | Con acorde sostenido |
| --- | ---: | ---: |
| RMS inferior a −60 dBFS | 15 | 9 |
| Diferencia absoluta L/R superior a 6 dB | 16 | 10 |
| Caída mono superior a 6 dB | 6 | 3 |
| Inicio de 250 ms a −90 dBFS RMS o menos | 14 | 8 con primer pico de −80 dBFS después de 250 ms |

La última fila cambia de métrica para detectar ataques tardíos. Los 46 programas alcanzaron −80 dBFS de pico en ambas posiciones. Magic Flourish siguió muy bajo, con RMS de −82,68 y −81,67 dBFS. MW HP Trip CM produjo señal en las dos secuencias, y con notas aisladas 36, 48, 60, 72 y 84. Su RMS inicial de −49,67 y −50,60 dBFS está unos 16–17 dB por debajo de la mediana. El silencio reportado en el host sigue sin reproducirse.

[Control con Pan Spread a cero](../calibration/dsp08/pan.csv). Ninguno de los 16 programas superó 6 dB de diferencia al repetir el gesto inicial centrado. Siete usan unísono de una voz. El motor asigna esa voz a la primera posición, a la izquierda. LightStringy (159) con apertura máxima pasó de +28,70 a −0,08 dB con rueda abajo. En mono Boa Bass (088) perdió 10,35 dB con rueda arriba. El descenso mono compara RMS de (L+R)/2 con RMS estéreo. Centrar todo alteraría también los programas de varias voces. La siguiente prueba propuesta es centrar exclusivamente el unísono de una voz y comparar antes de cambiar el motor.

## Picos tardíos

[Seis tomas de 60 s](../calibration/dsp08/rotary.csv) con Rotary activo y Auto Level apagado. Se usaron las configuraciones críticas de [la calibración anterior](measurements/factory_headroom/README.md). Los picos siguientes están en dBTP estimados a 4×.

| Programa | Sin ajuste ni protección | Solo ajuste | Ajuste y protección |
| --- | ---: | ---: | ---: |
| Brainscanners · 96 kHz · Rotary al final | +0,257 | −1,243 | −1,500 |
| Bat Cavern SH · 48 kHz · Rotary al inicio | +2,356 | −1,144 | −1,498 |

Mantener ambos ajustes. Los gestos cortos no predicen los máximos de cadenas largas. No se editaron presets ni ganancias.

## Reproducción

Desde la raíz, con p6core y el ejecutable p6_audit_bank_render compilados, NumPy y SciPy. Usar una carpeta de trabajo vacía. El renderizador de banco acepta como último argumento 1 para el acorde largo, una nota MIDI para el solo o −1 para la comparación centrada.

```sh
set -e
mkdir -p ../audio08 ../focus08 ../center08 ../long08
g++ -O3 -std=c++20 -Iinclude -Iplugin tools/dsp08_bank.cpp build/libp6core.a -o /tmp/bank
seq 0 7 | xargs -n1 -P8 sh -c '/tmp/bank ../audio08 "$0" 8 >../audio08/$0.csv'
python tools/dsp08_analysis.py ../audio08 calibration/dsp08
python tools/dsp08_focus.py | xargs -P8 -n1 sh -c '/tmp/bank ../focus08 0 1 "$0" 1 >../focus08/$0.csv'
for n in 36 48 60 72 84; do /tmp/bank ../mw$n 0 1 omom_31 $n >../mw$n.csv; done
python tools/dsp08_focus.py .. >calibration/dsp08/focus.csv
python tools/dsp08_focus.py | xargs -P8 -n1 sh -c '/tmp/bank ../center08 0 1 "$0" -1 >../center08/$0.csv 2>../center08/$0.txt'
python tools/dsp08_pan.py ../center08 >calibration/dsp08/pan.csv
for bank in factory omom; do
  if [ "$bank" = factory ]; then args="481 96000 60 6 1"; wheel=0; else args="269 48000 60 6 0"; wheel=1; fi
  for mode in raw trim guard; do
    collection=sequential-$bank
    guard=0
    if [ "$mode" = raw ]; then collection=none; fi
    if [ "$mode" = guard ]; then guard=1; fi
    build/p6_audit_bank_render plugin/assets/presets/sequential_$bank.syx $args ../long08/${bank}_$mode.raw $wheel 0 $collection $guard
  done
done
python tools/dsp08_analysis.py ../long08 calibration/dsp08 long
```
