# DSP-10 · Reparto de voces y compatibilidad mono

20 de diciembre de 2026 · alpha/sonic-01 · Motor fdcb314

## Decisión

Se conserva el motor. Los nueve desequilibrios de canal y las seis pérdidas en mono de DSP-08 que quedan tras DSP-09 corresponden a 12 programas distintos. Tres están en ambos grupos. Las medidas apuntan a tres causas diferentes. El candidato más prometedor es asignar la voz libre que lleva más tiempo sin tocarse en pasajes polifónicos cortos. Probar en el banco antes de integrarlo.

## Balance entre canales

[Desglose de las 24 tomas originales](../calibration/dsp10/sources.csv). Los signos positivos indican predominio izquierdo. Se muestra la posición de rueda con mayor desequilibrio final de cada programa. Valores en dB.

| Programa | Rueda | Antes de FX A/B | Salida | Observación |
| --- | --- | ---: | ---: | --- |
| Factory 323 Tinker Factory | arriba | Solo izquierda | +21,05 | Las seis pulsaciones sucesivas reutilizan la primera voz |
| Factory 027 Soft key | abajo | +0,59 | +6,26 | El desequilibrio aparece en los efectos |
| Factory 257 Flight of the Funk | abajo | −8,80 | −7,27 | Unísono de seis voces |
| Factory 303 A Nice Wet Pluck | arriba | −10,42 | −7,36 | Unísono de seis voces |
| Factory 348 Deep Pocket | abajo | −14,14 | −8,76 | Unísono de seis voces |
| Factory 354 Double Transistor | arriba | −10,67 | −10,75 | Dos voces, la segunda aporta 75 % de la energía individual |
| Factory 469 Warp Speed | arriba | −9,10 | −7,53 | Unísono de seis voces |
| OMOM 172 Gutsy Square Bass JL | arriba | −9,66 | −10,48 | Unísono de seis voces |
| OMOM 187 Synced Hammer JR | arriba | −11,83 | −6,93 | Unísono de seis voces |

En los seis programas de seis voces la potencia individual ponderada por la panorámica predice menos de 1,4 dB de diferencia en esas tomas. Al sumar las ondas reales, las relaciones de fase cambian el resultado. Los efectos atenúan algunos desequilibrios y acentúan otros. La prueba no determina qué parte es intencional en el instrumento físico.

## Tinker Factory

[Comparación de asignación](../calibration/dsp10/allocation.csv). El motor busca la primera voz inactiva. En el gesto escalonado de 323, cada voz ya terminó antes de la siguiente pulsación. La primera posición está totalmente a la izquierda. Con acorde simultáneo y rueda arriba la diferencia de salida ya es de solo 0,35 dB.

En una compilación de prueba se eligió la voz inactiva de menor edad registrada, es decir, la utilizada hace más tiempo. Se conservó el algoritmo de robo si las seis estaban activas. En 323 con rueda arriba el gesto original pasó de +21,05 a +0,13 dB y la repetición de una misma tecla de +21,71 a −0,47 dB. La panorámica se desplaza entre notas. El resultado medio no implica que cada nota esté centrada. RMS estéreo del gesto original +1,20 dB y nivel lateral −3,55 dB respecto a la referencia. En 027 el cambio no resolvió la asimetría. Falta evaluar si la alternancia resulta musical y si cambia el glide, la afinación o las colas en otros presets.

## Boa Bass y mono

[Gestos, aperturas y rueda](../calibration/dsp10/gestures.csv). Los seis programas con caídas superiores a 6 dB fueron Boa Bass, Distorted Tri Lead, Deep Pocket, Double Transistor, StereoPlasticBass DN y Synced Hammer JR. Para Boa Bass, rueda arriba y gesto original, la pérdida de 10,35 dB ya está presente antes de los efectos. Las dos voces se cancelan parcialmente. Empezar 1,5 s más tarde cambia esa pérdida a 4,60 dB.

| Pan Spread | RMS estéreo | RMS mono | Mono menos estéreo | L−R |
| --- | ---: | ---: | ---: | ---: |
| Original | −41,17 | −51,52 | −10,35 | +1,22 |
| Mitad | −44,89 | −48,95 | −4,06 | +5,16 |
| Cero | −48,06 | −48,06 | 0,00 | 0,00 |

Con la mitad de apertura se recuperan 2,57 dB de señal mono pero se pierden 3,72 dB de nivel estéreo y 5,47 dB de señal lateral. Centrar todo elimina la separación. Se mantienen la apertura y fase originales, en línea con [DSP-03](DSP-03.md).

## Método y reproducción

48 kHz, 2×, Master −29 dB y protección activa. Los 12 programas se probaron con rueda abajo y arriba. Se reutiliza el [gesto DSP-08](DSP-08.md) y se varían la apertura, el orden, el tiempo previo y la articulación. El acorde y el solo usan velocidad 96. La repetición usa 12 notas MIDI 60 de 125 ms separadas por 125 ms. Al invertir el orden se conserva la velocidad de cada nota. En unísono el orden puede cambiar la nota ganadora.

El banco registra la salida final y la señal previa a FX A/B. En una copia temporal captura las seis voces antes de panorámica con distorsión desactivada. Compara la suma de potencias individuales con la potencia de la suma de muestras. Las métricas de mono usan (L+R)/2 y las laterales (L−R)/2. Los niveles absolutos se expresan en dBFS y las diferencias en dB. Se aplica un suelo de −180 dB a los logaritmos. Los cocientes extremos con un canal a cero no son medidas de rango dinámico.

192 tomas de salida, 24 de diagnóstico por voz y 16 de asignación alternativa. La referencia instrumentada coincidió byte por byte con el motor sin instrumentar en 96 controles. Pruebas fuera del DAW. Desde la raíz con p6core estático y NumPy en Linux ejecutar

```sh
bash tools/dsp10_run.sh build/libp6core.a /tmp/dsp10
OPENBLAS_NUM_THREADS=1 python tools/dsp10_analysis.py /tmp/dsp10
python tools/dsp10_listen.py /tmp/dsp10 /tmp/dsp10.wav
```

El WAV alterna original y variante. Tinker Factory abre la prueba de asignación. Boa Bass sigue en estéreo y luego en mono, comparando apertura completa y mitad. Cada programa conserva una ganancia de escucha común.
