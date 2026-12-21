# DSP-21 · Comparación con el motor de DSP-08 y aislamiento de transitorios

21 de diciembre de 2026 · alpha/sonic-01 · base e1a7670

**Decisión.** Conservar el motor y el paneo. Se confirma una mejora de balance estéreo y se detecta un caso de ataque tardío asociado al seguimiento del tempo. No aplicar suavizado global al filtro.

## Comparación controlada

Se recompiló el motor de DSP-08 (55ab95e en su informe, revisión local f3405f0 con los resultados) con sus propias cabeceras y el ejecutor DSP-20. Se replicaron los dos gestos de [DSP-20](DSP-20.md), 770 programas, 48 kHz, 2× y Master −29 dB. Se cotejaron los resultados del motor actual contra los CSV publicados de DSP-20. La prueba histórica de DSP-08 usaba notas directas y el mismo acorde en ambas posiciones de rueda. Su comparación sin controlar el gesto daría 16 frente a 13 programas desequilibrados y 6 frente a 5 con pérdida mono.

[Resultados Factory](../calibration/dsp21/factory.csv) · [Resultados OMOM](../calibration/dsp21/omom.csv). Cada clave termina en 0 para el gesto A y 1 para el gesto B. Las dos versiones usaron los mismos archivos de presets.

| Misma ejecución en ambos motores | Motor DSP-08 | Motor DSP-20 |
|---|---:|---:|
| Presets con diferencia L/R absoluta mayor de 6 dB | 21 | 13 |
| Tomas con esa diferencia | 33 | 17 |
| Presets con pérdida mono mayor de 6 dB | 5 | 5 |
| Presets bajo −60 dBFS RMS | 15 | 16 |
| RMS mediano, dBFS | −33,53 | −33,49 |
| Pico máximo estimado a 4×, dBTP | −5,42 | −5,42 |
| Presets con marcas de transitorios | 119 | 124 |
| Marcas del detector | 1010 | 1022 |

De 1540 pares, 1250 fueron idénticos byte por byte. Cambiaron 290 tomas de 163 programas. Nueve salieron de la lista de desequilibrio y entró uno. En LightStringy B la diferencia pasó de +26,64 dB a −0,002 dB. Los cinco casos de pérdida mono son los mismos. Boa Bass B conserva su pérdida de 10,33 dB. El banco usa reloj interno y no ejercita la mejora de MIDI Clock de DSP-19. Las mediciones de CPU de ejecuciones paralelas con distinta carga no permiten inferir mejoras de rendimiento. La ausencia de sobrecarga no descarta distorsión interna.

### Excepción en Factory 025

There's Still Hope, gesto B, pasó de −37,90 a −98,11 dBFS. Se comprobó que el motor de DSP-17 (6b08e61) reproduce las muestras de DSP-08 en este caso. Su LFO sincronizado a 30 BPM pasó de 0,0876 a 0,0219 Hz en DSP-18. La envolvente de filtro tiene ataque de 4,04 s. Con la nota 48 sostenida y la rueda al máximo, la primera muestra sobre −100 dBFS pasó de 1,075 a 1,760 s. En 12 segundos el RMS pasó de −38,28 a −42,19 dBFS. El efecto se concentra en el inicio. Revisar la relación provisional de tempo a valores bajos antes de cambiar la ganancia de fábrica.

## Aislamiento

[72 ejecuciones](../calibration/dsp21/isolation.csv). El punto de partida reproduce exactamente el gesto B de los seis programas. Se mide en cada variante la máxima segunda diferencia absoluta de los canales en una ventana de 99 muestras centrada en la marca más intensa del original. Los eventos se vuelven a contar en la toma completa. La curvatura es un indicador de cambios rápidos, no una medida de audibilidad.

Las máscaras 0 a 11 seleccionan respectivamente original, puente HPF, puente LPF, resonancia HPF a cero, resonancia LPF a cero, sin envolvente directa al HPF, sin envolvente directa al LPF, sin Poly Mod a filtros, sin LFO a filtros, sin añadir el acorde, sin séptima nota y sin soltar. Las tres últimas se verifican muestra a muestra hasta el evento omitido.

- En PluckedSonar y PluckedSonar DN el máximo aparece 29 muestras después del acorde. En Sonar Drums aparece 29 muestras después de la séptima nota. Los tres máximos desaparecen al omitir el disparo y casi desaparecen al quitar la envolvente del LPF. Los tres audios originales son idénticos a DSP-08. Preservar los ataques de estos programas percusivos.
- En Steam Engine Arp SH la curvatura local pasa de 0,224 a 0,030 al quitar la modulación de LFO a filtros y a 0,068 sin resonancia del LPF. Pasó de 24 a 31 marcas entre motores. En Synthecisms pasó de 27 a 25. En Error las dos marcas ya estaban en DSP-08. El ensayo no demuestra que sean los clics aleatorios del DAW.

## Experimento de escucha

[24 ejecuciones adicionales](../calibration/dsp21/slew.csv) con un suavizado exponencial de 0, 50, 100 y 250 microsegundos exclusivamente en la ruta LFO hacia LPF. A 100 µs Steam Engine Arp SH pasa de 31 a 30 marcas, Synthecisms de 25 a 0 y Error de 2 a 6. En este último el máximo marcado sube de 0,105 a 0,242 aunque el evento original se reduzca. El control de 0 µs reproduce las muestras originales. Las tres pruebas sin envío LFO al LPF permanecen idénticas en las cuatro variantes.

El WAV compara la versión actual con 100 µs en cada par, con una sola ganancia y 10 ms de fundido al final de cada fragmento. Steam Engine Arp SH a 0 s, Synthecisms a 7 s y Error a 14 s. Sin cambios en el plugin. Para DSP-22 se propone reproducir el ataque tardío a distintos tempos y comparar el comportamiento de Factory 025 con otros programas sincronizados lentos.

## Reproducción

Desde la raíz en Linux, con g++ C++20, Python, NumPy y SciPy. PRE apunta al árbol DSP-08 compilado, LIB a la biblioteca estática actual y NEW al directorio de audio de DSP-20 generado con dsp20_run.sh. Usar rutas nuevas.

```sh
mkdir /tmp/old21
g++ -O3 -std=c++20 -I"$PRE/include" -I"$PRE/plugin" tools/dsp20.cpp "$PRE/build/libp6core.a" -o /tmp/old21/render
seq 0 7 | xargs -P8 -n1 sh -c '/tmp/old21/render /tmp/old21 "$0" >"/tmp/old21/$0.csv"'
python tools/dsp21_compare.py /tmp/old21 "$NEW" /tmp/results21
bash tools/dsp21_isolate.sh "$LIB" /tmp/isolated21
python tools/dsp21_compare.py /tmp/isolated21 "$NEW" /tmp/results21
bash tools/dsp21_slew.sh "$LIB" /tmp/slew21
python tools/dsp21_listen.py /tmp/slew21 "$NEW" /tmp/results21
```
