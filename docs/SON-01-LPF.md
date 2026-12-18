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

Mantener Default. Estos cambios de nivel dependen de la interpretación y no identifican por sí solos autooscilación o fidelidad al hardware. Siguiente prueba sugerida para 458 y 300 en MIDI 72, separar el primer ataque de las repeticiones y medir antes y después de los efectos.

Desde la raíz con la biblioteca estática compilada en Linux.

```sh
g++ -O3 -std=c++20 -Iinclude tools/son01_resonance.cpp build/libp6core.a -o /tmp/res
for n in 36 48 60 72; do /tmp/res "$n" > "/tmp/midi$n.csv" || exit 1; done
```
