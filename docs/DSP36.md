# DSP-36 · Cuerpo y ataque de Character FX

El ajuste anterior priorizaba igualar el nivel global. La ganancia común no puede reponer los armónicos atenuados ni deshacer la compresión del ataque. Se calibraron los valores iniciales del plugin y del banco integrado. Se mantienen el motor de cada efecto, Auto Level, Output, el estéreo, el recorrido completo de los mandos y los valores explícitos de las sesiones guardadas. Para probar los cambios se debe cargar un preset de fábrica en una instancia nueva.

| Efecto | Mix anterior → actual | Otros controles normalizados a 100 | Mayor caída observada en la medida indicada, DSP-35 → DSP-36 |
|---|---|---|---|
| Tube | 74 → 48 | Drive 55 → 44, Sag 66 → 40 | Ataque −4,31 → −1,71 dB |
| Plasma | 62 → 43 | Drive 72 → 60 | Graves −3,30 → −1,53 dB |
| Spring | 46 → 24 | Se conserva el decaimiento | Graves −5,88 → −1,93 dB |
| Ferrofluid | 72 → 51 | Resonancia 57 → 44 | Ataque −7,58 → −1,91 dB |
| Neon | 57 → 34 | Drive 48 → 37, Folds 48 → 40 | Ataque −4,30 → −1,43 dB |
| Rotary | 78 → 42 | Se conserva la velocidad | Medios bajos −4,93 → −2,52 dB |

Son mínimos de 20 programas frente a bypass, no promedios ni garantías para otras notas. La mezcla inicial es más sutil. En Tuba AB con Rotary los graves pasan de −1,1 a −2,8 dB y los medios de 500 a 2000 Hz de −12,7 a −5,2 dB. En Plasma el peor ataque pasa de −1,54 a −1,62 dB. La valoración musical queda pendiente de escucha en el DAW.

## Reproducción

Compilar el objetivo opcional p6_character_body en Release. Para la referencia usar la misma herramienta con los valores de fábrica de CharacterFx.h de 2eae329. Ejecutar en carpetas nuevas e independientes y comparar con NumPy y SciPy.

```sh
p6_character_body plugin/assets/presets/sequential_factory.syx plugin/assets/presets/sequential_omom.syx dsp36
python tools/character_body.py dsp35 dsp36
```

A 48 kHz y 2x, cada nota o acorde dura 3 s. El programa reproduce la misma entrada a los seis efectos al final de la cadena con Auto Level activo y al bypass con la misma latencia. Mide antes del Master. Ataque corresponde al RMS de los primeros 200 ms, graves a 40–150 Hz y medios bajos a 150–500 Hz entre 0,5 y 3 s con ventana Hann. El nivel K es energía ponderada sin compuerta. Interpretar con cautela los aumentos relativos en bandas sin energía de partida apreciable.

La prueba de regresión en character_match_test.cpp exige que la fundamental de una señal con 16 armónicos a 110 Hz permanezca dentro de ±3 dB al activar Spring. DSP-35 dio −7,43 dB y DSP-36 dio −1,91 dB.
