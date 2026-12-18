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
