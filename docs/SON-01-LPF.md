# SON-01 · Resonancia del pasabajos

El VST usa CandidateLowPass4Pole después del paso alto en P6Voice. Default es la selección inicial del procesador. Reference A v0.9 cambia el recorrido del NRPN 46, entre otros parámetros. Este ensayo aísla el pasabajos y aplica solo el mapeo de resonancia de cada perfil. No simula la cadena completa ni mide un Prophet-6 físico.

## Hallazgos

Con corte a 1 kHz e interno a 96 kHz, la ganancia a 50 Hz de Default pasa de −0,043 a −0,705 dB entre 0 y 221 con señal débil. El código ya compensa los graves. La ganancia teórica en continua para pequeña señal es (1 + 0,9k)/(1 + k), con k igual a 4,6 veces la resonancia normalizada.

| Perfil | NRPN 46 | Ganancia a 50 Hz | Pico en barrido | Ganancia débil | Ganancia fuerte a esa frecuencia |
|---|---:|---:|---:|---:|---:|
| Default | 128 | −0,60 dB | 850 Hz | 9,18 dB | 7,56 dB |
| A v0.9 | 128 | −0,53 dB | 750 Hz | 4,97 dB | 4,64 dB |
| Default | 208 | −0,69 dB | 975 Hz | 26,87 dB | 10,61 dB |
| A v0.9 | 208 | −0,66 dB | 950 Hz | 16,48 dB | 9,54 dB |

La saturación reduce la diferencia entre perfiles con entradas fuertes. El máximo de pequeña señal puede caer entre los puntos del barrido. La ganancia se expresa respecto de la entrada, no en dBFS.

La autooscilación desde reposo al iniciar nota comienza en 222 (Default) y 236 (A v0.9). De 500 programas, 60 y 39 respectivamente alcanzan ese rango. Los 21 intermedios son candidatos para comprobar la salida completa con el mismo parche y cambiando únicamente el mapeo del pasabajos. El conteo por valor guardado no garantiza una autooscilación audible. Tampoco predice el inicio al mover el dial durante una nota.

Conservar la compensación y ambos perfiles. Las [grabaciones disponibles](SON-01-ELEMENTOS.md) no fijan posición, nivel y corte suficientes para decidir cuál reproduce el hardware con mayor precisión.

## Reproducción

Desde la raíz con p6core estático ya compilado en Linux.

```sh
g++ -std=c++20 -O2 -Iinclude tools/son01_ladder.cpp build/libp6core.a -o /tmp/ladder
/tmp/ladder > calibration/son01/ladder/response.csv
```

[198 combinaciones](../calibration/son01/ladder/response.csv) de dos perfiles, once valores por perfil, tres tasas internas y tres cortes. Drive fijo en 1. El ensayo sin entrada llama a start y mide RMS en el último cuarto de un segundo, con umbral 0,0001. Se busca el primer valor activo en 96 kHz y corte 1 kHz y se verifica la frontera en las otras combinaciones. Se omiten ganancias en autooscilación.

Las senoidales tienen amplitudes pico 0,001 y 1. Se descartan 200 ms y se proyectan 200 ms sobre la fundamental. El barrido de 50 a 1500 Hz en pasos de 25 Hz solo se hace con corte de 1 kHz y tasa interna de 96 kHz. La entrada fuerte se evalúa a la frecuencia de máximo débil.

## Comparación de los 21 programas en la salida del motor

Base bbc23c6. A usa Default. B copia únicamente lowPassResonanceScale y lowPassFullResonanceRange de Reference A v0.9. Las demás asignaciones y los efectos internos se conservan. Cada render comienza en un motor nuevo a 48 kHz y 2× con velocidad 96/127. Se comparan 168 pares estéreo más un control de igualdad exacta por nota con resonancia forzada a cero. El CSV de MIDI 36 coincide byte por byte con cohort.csv del ensayo previo.

Se midió RMS de la salida flotante antes del Master del plugin. Un pico positivo en dBFS no demuestra recorte en el VST. La nota larga dura 8 s y se analiza durante 9 s. La frase corta incluye cuatro ataques de 150 ms separados por 500 ms entre inicios y se analiza durante 3 s. Ambas ventanas incluyen la cola. Las columnas muestran mediana de B menos A y cantidad de programas con cambio absoluto de al menos 3 dB, umbral descriptivo.

| MIDI | Larga dB | Larga ≥3 | Corta dB | Corta ≥3 |
|---|---:|---:|---:|---:|
| [36](../calibration/son01/ladder/midi36.csv) | −0,89 | 6 | −1,08 | 7 |
| [48](../calibration/son01/ladder/midi48.csv) | −0,68 | 6 | −0,99 | 8 |
| [60](../calibration/son01/ladder/midi60.csv) | −0,63 | 6 | −0,77 | 7 |
| [72](../calibration/son01/ladder/midi72.csv) | −0,89 | 7 | −0,92 | 8 |

Diez programas cruzan el umbral al menos una vez. Cuatro pierden al menos 3 dB en las ocho pruebas con B (038 Fluttering Bell, 133 Sore Throat, 175 2020 Celtic y 232 Synth Dulcimer). En MIDI 72, 458 P5 58 cae 17,94 dB con ataques cortos y 0,57 dB en sostenido. En 300 Sizzling Sweep las caídas respectivas son 13,69 y 0,54 dB.

Mantener Default. Estos cambios de nivel dependen de la interpretación y no identifican por sí solos autooscilación o fidelidad al hardware.

Desde la raíz con la biblioteca estática compilada en Linux.

```sh
g++ -O3 -std=c++20 -Iinclude tools/son01_resonance.cpp build/libp6core.a -o /tmp/res
for n in 36 48 60 72; do /tmp/res "$n" > "/tmp/midi$n.csv" || exit 1; done
```

## Diagnóstico de ataques cortos · MIDI 72

Se reprodujeron ambas diferencias de la frase corta anterior con error inferior a 0,001 dB. Se usó un insert transparente justo antes de la distorsión y los efectos digitales. Las diferencias son RMS de B menos A en dB. Cada prueba comienza con un motor nuevo. Misma velocidad, frecuencia y sobremuestreo que en la comparación de 21 programas.

| Ventana | 458 P5 58 | 300 Sizzling Sweep |
|---|---:|---:|
| Primeros 150 ms antes de efectos | −14,10 | −6,49 |
| Primeros 150 ms a la salida | −14,10 | −7,14 |
| Frase completa antes de efectos | −17,94 | −13,26 |
| Frase completa a la salida | −17,94 | −13,69 |
| Una nota de 150 ms con cola | −15,32 | −10,92 |
| Una nota de 300 ms con cola | −14,75 | −9,42 |
| Una nota de 600 ms con cola | −9,76 | −1,92 |
| Una nota de 1200 ms con cola | −1,55 | −0,82 |

Las notas individuales se integran durante tres segundos desde el inicio. La diferencia aparece con una sola voz y crece en la frase. Hay solapamiento de colas, con hasta dos voces activas al iniciar notas en 458 y cuatro en 300. Cada ventana posterior al primer ataque incluye las voces anteriores. La máscara indica los bits de las voces activas al último inicio.

### Controles

- Con ambos filtros en bypass el RMS coincide. Sin modulación de envolvente sobre el corte del LPF persisten −16,08 y −13,07 dB para una nota de 150 ms con cola. Con ataque de amplitud de 0,5 ms persisten −13,14 y −10,92 dB.
- Al silenciar el mezclador, Default produce señal y B queda en silencio. Sin la excitación inicial de la autooscilación ambos quedan en silencio (piso numérico −240 dB). Con el mezclador normal, quitar esa excitación cambia la diferencia de la frase en menos de 0,01 dB en ambos casos.
- En la prueba edge se sustituye el par habitual por resonancia interna 222/255 frente a 221/255. Cruzar solo ese paso reduce el nivel integrado de una nota corta en 1,59 y 2,11 dB. La magnitud observada depende del recorrido completo del control y de la duración.

Conservar Default. No hay indicios de que sea necesario corregir el redisparo, el inicio de la autooscilación ni los efectos por estos resultados. No se ha determinado qué perfil reproduce mejor el hardware.

[Mediciones normales](../calibration/son01/ladder/attacks.csv) y [control sin excitación inicial](../calibration/son01/ladder/no_seed.csv). Desde la raíz en Linux con p6core estático, la segunda compilación sustituye únicamente la implementación de filtros en el ejecutable de prueba.

```sh
g++ -O2 -std=c++20 -Iinclude tools/son01_attacks.cpp build/libp6core.a -o /tmp/att
/tmp/att > /tmp/attacks.csv
sed 's/s = past \* seed;/s = 0.0;/' src/CandidateFilters.cpp >/tmp/NoSeed.cpp
g++ -O2 -std=c++20 -Iinclude tools/son01_attacks.cpp /tmp/NoSeed.cpp build/libp6core.a -o /tmp/control
/tmp/control --no-seed-control > /tmp/no_seed.csv
```
