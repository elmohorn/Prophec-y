# Sonic Mixer 02

Control experimental de la DAW en alpha/sonic-01. Activar **Sonic Mixer 02** con **Sonic Alpha 01** activo para reproducir la comparación. También se puede usar por separado. Ambos se inician apagados. El panel gráfico y los datos SysEx no cambian. El bit 2 de extras[6] guarda el mezclador en la sesión. Abrir copias de las sesiones si se vuelve a una versión anterior que desconoce ese bit.

La suma por voz de los dos osciladores, sub y ruido pasa por Warmth si está activo. Antes del paso alto, Sonic Mixer conserva muestras de magnitud hasta 0,65. Para el exceso t sobre ese umbral usa t / sqrt(1 + 0,85t²), conservando el signo. Se mezcla la mitad de esta señal con la mitad de la original. Es una curva simétrica, monótona, sin ganancia añadida. Los osciladores interactúan cuando su suma supera el umbral. El control se suaviza con la constante de 3 ms de la voz. No sustituye el limitador ni garantiza picos inferiores después de la resonancia y los efectos.

## Decisión

Prueba en 500 programas, voz aislada, MIDI 48 a velocidad 0,85, primeros 500 ms, 48 kHz y 2×. Sin LFO global, secuenciador ni efectos. A incluye Sonic Alpha 01. B añade únicamente la saturación. La columna above_knee_pct observa la última submuestra de cada muestra de salida. Los niveles usan un piso de −180 dB. Las comparaciones de nivel incluyen también los ataques lentos.

| Mezcla | Mediana RMS B−A | Rango en dB | Cambios absolutos mayores de 1 dB |
|---|---:|---:|---:|
| [100 %](../calibration/sonic02/full.csv) | −0,604 | −4,35 a +1,03 | 164 |
| [50 %](../calibration/sonic02/voices.csv) | −0,304 | −1,92 a +0,19 | 34 |

Se eligió 50 % para reducir la alteración de niveles. El programa 164 tuvo la mayor caída. No se ha medido esta curva en un Prophet-6 físico. Las pruebas del núcleo comprueban la simetría y monotonía de la curva, la transparencia con un oscilador bajo y el cambio al sumar dos osciladores altos a 1×, 2×, 4× y 8×. Los ocho renders de sonic01_demo con el mezclador apagado coinciden byte por byte con 2ef4cf4.

## Escucha y reproducción

La frase de seis notas con efectos internos dura 5 s. El WAV alterna A y B con un segundo de pausa e iguala el RMS dentro de cada par. El ZIP usa ganancia común por par y mantiene las diferencias de nivel. Cambios RMS en el motor antes del fundido final de 50 ms, en orden de escucha.

| Programa | A / B en segundos | B−A dB |
|---|---|---:|
| 088 Boa Bass | 0 / 6 | −1,10 |
| 067 Carpenter Square | 12 / 18 | −1,05 |
| 000 Brassed Off | 24 / 30 | −0,28 |
| 082 Low Drone | 36 / 42 | −0,83 |

Desde la raíz con p6core estático, C++20 y NumPy. Para reproducir la prueba al 100 % se utilizó el mismo código con el factor .5 de mixerBlend_ sustituido por 1 en P6Voice.cpp en una compilación aparte.

```sh
g++ -O2 -std=c++20 -Iinclude tools/sonic02_mixer.cpp build/libp6core.a -o /tmp/mixer
/tmp/mixer > /tmp/voices.csv
mkdir -p /tmp/mix
/tmp/mixer /tmp/mix
python tools/sonic02_listen.py /tmp/mix /tmp/listen
```
