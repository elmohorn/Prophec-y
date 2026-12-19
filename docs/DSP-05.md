# DSP-05 · Reinicio de envolventes en unísono

19 de diciembre de 2026 · alpha/sonic-01

En los modos con retrigger explícito, el motor reinicia ambas envolventes desde cero. Para evitar cortar la señal de golpe, cada voz mezcla su última muestra con la señal nueva durante 0,4 ms mediante una curva cúbica de pendiente nula en ambos extremos. Se aplica antes de reducir la frecuencia de muestreo y sin reservar memoria ni retrasar la nota. Si la muestra anterior era cero se omite. Panic y reset cancelan la transición.

## Resultados

En el [banco de DSP-04](DSP-04.md), el cociente entre el mayor salto de los primeros 2 ms y el de los 10 ms anteriores pasó de 32,97 a 2,84 en la mediana de 96 reinicios. El máximo pasó de 152,51 a 5,86. Los otros 384 eventos, la velocidad y el glide dieron resultados idénticos en los CSV. Ver [eventos](../calibration/dsp05/edges.csv).

De los 500 programas de fábrica, cuatro usan unísono con retrigger, todos en modo 5. A 48 kHz y 2×, se mantiene MIDI 48 y se pulsa 55 ocho veces por programa, con velocidad 0,8. Se compara el mayor salto absoluto entre muestras de ambos canales durante los primeros 2 ms de cada evento. La tabla usa la mediana de los cocientes pareados entre [después](../calibration/dsp05/after.csv) y [antes](../calibration/dsp05/before.csv).

| Programa | Cambio del salto | Eventos con reducción |
| --- | ---: | ---: |
| 080 | −85,9 % | 8/8 |
| 263 | −10,7 % | 6/8 |
| 392 | −3,6 % | 7/8 |
| 472 | +0,01 % | 3/8 |

El mayor aumento individual fue 0,60 %. Entre 2 y 20 ms el RMS varió menos de 0,14 % en todos los casos. La variante de 0,2 ms redujo menos el salto mediano en 080 y la de 0,6 ms produjo un aumento individual de hasta 8 %. Se eligió 0,4 ms.

El salto también recoge transitorios musicales. Los resultados no prueban que desaparezcan los clics percibidos en el DAW. El A/B de 080 incluye 100 ms adicionales tras cada liberación para facilitar la escucha. Pendiente contrastar el ataque en el plugin y aislar la causa si persisten clics en modo polifónico.

## Reproducción

Compilar contra p6core de cada revisión con sus propios encabezados. Para la referencia usar b094ad2 con el mismo archivo de prueba de DSP-05. Ejecutar desde la raíz.

```sh
g++ -std=c++20 -O2 -Iinclude tools/dsp05_retrigger.cpp build/libp6core.a -o /tmp/dsp05
/tmp/dsp05 > /tmp/retrigger.csv
```
