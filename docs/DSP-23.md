# DSP-23 · Compatibilidad mono en cinco programas

22 de diciembre de 2026 · alpha/sonic-01 · base 19dc3b6

**Decisión.** Conservar el reparto de voces aprobado y los bancos. Los cinco casos ya estaban en DSP-08 y las siete tomas afectadas son idénticas muestra por muestra en la comparación [DSP-21](DSP-21.md). Reducir Pan Spread en una copia ayuda si interesa priorizar mono. El coste en amplitud estéreo y en nivel depende del timbre y del registro.

## Resultado

Los cinco usan Pan Spread 127. Boa Bass, Double Transistor y StereoPlasticBass DN apilan dos voces con FX A/B apagados. Distorted Tri Lead usa seis voces y Deep Pocket usa Chord. Los canales tienen correlación negativa en las siete tomas. Al centrar las voces la pérdida queda por debajo de 0,1 dB. Se repite al sustituir la pila o el acorde por una sola voz, lo que también cambia el timbre. La apertura separa voces que se cancelan parcialmente al sumarlas.

Cada fila usa el gesto con mayor pérdida del programa. A y B corresponden a los dos patrones MIDI distintos de [DSP-20](DSP-20.md). La comparación de apertura conserva el mismo gesto, la distorsión y los efectos. Todas las diferencias están en dB.

| Inicio WAV | Programa | Gesto | Mono − estéreo original | Pan alternativo | Mono − estéreo alternativo | Cambio RMS mono | Cambio RMS estéreo |
|---|---|---|---:|---:|---:|---:|---:|
| 0 s | Factory 215 Distorted Tri Lead | A | −7,65 | 96 | −4,02 | +2,94 | −0,69 |
| 12 s | Factory 088 Boa Bass | B | −10,33 | 64 | −4,10 | +2,55 | −3,68 |
| 24 s | Factory 348 Deep Pocket | A | −6,50 | 96 | −4,12 | +1,16 | −1,21 |
| 36 s | Factory 354 Double Transistor | A | −6,75 | 96 | −5,01 | +0,88 | −0,86 |
| 48 s | OMOM 098 StereoPlasticBass DN | A | −7,10 | 96 | −4,68 | +1,18 | −1,24 |

En 215 A, sin distorsión la pérdida baja a 4,87 dB pero el nivel mono cae 6,03 dB. En 348 A, apagar FX A/B reduce la pérdida a 4,64 dB. En 354 A, retirar la distorsión la deja en 5,95 dB. En 088 y OMOM 098 la cancelación persiste sin distorsión ni efectos.

## Sensibilidad al registro

Con los dos gestos a −12, 0, +7 y +12 semitonos se obtienen 40 tomas por apertura. Superan 6 dB de pérdida 20 con 127, cuatro con 96 y ninguna con 64. Con 96 quedan tres casos en Boa Bass y uno en Double Transistor. Con 64, Boa Bass A una octava abajo queda justo en el límite (−5,9956 dB) y pierde 4,33 dB de nivel estéreo. Este conjunto selecciona casos problemáticos, no estima la frecuencia en el banco completo.

## Reproducción

Linux, g++ C++20, Python y NumPy. Desde la raíz, con LIB apuntando al archivo estático p6core y una ruta de salida inexistente.

```sh
bash tools/dsp23.sh "$LIB" /tmp/dsp23
python3 tools/dsp23.py /tmp/dsp23
```

[170 mediciones](../calibration/dsp23/mono.csv) a 48 kHz, 2×, 3 s por toma. Se comprueban las diez referencias de nivel y suma mono con tolerancia de 0,001 dB. La pérdida firmada compara potencia de (L+R)/2 con la media de las potencias L y R. Los deltas usan la apertura original en el mismo registro. clean apaga distorsión y FX A/B. wide y half usan 96 y 64. Los controles modifican una copia temporal del ejecutor. El WAV alterna cada tres segundos original estéreo, original mono, variante estéreo y variante mono. Cada grupo conserva una ganancia común y fundidos finales de 10 ms. Las mediciones usan el audio previo al ajuste de escucha. Pendiente escucha en DAW.
