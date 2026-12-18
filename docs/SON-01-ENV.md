# SON-01 · Curvas del filtro y del amplificador

Prueba aislada sobre a3096d8. El generador modifica una copia temporal del motor y verifica los puntos medios de la voz. Conserva los tiempos originales, sin la extensión del [ensayo anterior](SON-01-VCA.md). Las constantes RC son adimensionales. El ataque usa 1 y se probó con 0,25 y 2. Caída y liberación comparten 3,5 y se probaron con 2 y 5. Se recalcularon los objetivos para conservar las duraciones desde cero. Se ensayaron ocho variantes individuales y luego una combinación exploratoria.

## Brassed Off

Medianas de cuatro prerrodajes a 48 kHz y 2x. Las primeras tres columnas son errores. El centroide de referencia ronda 233 Hz.

| Perfil | Espectral dB | Bandas dB | Envolvente MAE | Centroide Hz |
|---|---:|---:|---:|---:|
| Actual | 6,220 | 2,055 | 0,12817 | 269,5 |
| Filtro 2 | 6,071 | 1,888 | 0,12794 | 274,5 |
| VCA 5 | 6,189 | 2,050 | 0,12508 | 272,3 |
| Ambos | 6,045 | 1,907 | 0,12488 | 277,3 |

Los cuatro controles actuales reproducen las métricas del ensayo anterior. Ambos cambios juntos reducen los tres errores en cada prerrodaje, pero aumentan la desviación del centroide. El filtro solo consigue el menor error de bandas. La combinación se eligió sobre el mismo ejemplo y las cuatro realizaciones comparten interpretación. RA000 tiene Sustain de amplitud máximo, por lo que no valida la caída del VCA. Mantener los valores actuales hasta contrastar con otras referencias verificadas y separar caída de liberación.

## Prueba controlada

Nota 60 con velocidad máxima, etapas de un segundo, Sustain 40 %, filtro pasabajos con control 48 y recorrido de cinco octavas. Se comprobaron 36 puntos medios a 44,1, 48 y 96 kHz. A 48 kHz, a mitad de caída, el corte aplicado sube de 712 a 915 Hz y la envolvente de amplitud baja de 48,9 % a 44,6 % con ambos cambios. El RMS de salida en 100 ms apenas varía (−17,08 a −17,03 dBFS). A mitad de liberación cambia de −55,47 a −57,06 dBFS. El corte es un control interno de la voz y el RMS se mide sobre el audio.

[Resultados completos](../calibration/son01/contours/). Desde la raíz en Linux, con las dependencias de análisis y RA000 privado disponible, usar un directorio de trabajo nuevo.

```sh
python tools/son01_contours.py /tmp/cont
profiles=$(python -c 'import json;print(",".join(json.load(open("/tmp/cont/profiles.json"))["profiles"]))')
OPENBLAS_NUM_THREADS=1 python tools/compare_online_suite.py calibration/recovered_reference_suite_v019.csv --renderer /tmp/cont/render --profiles-file /tmp/cont/profiles.json --profiles "$profiles" --output /tmp/cc2 --cases RA000 --source-sha a3096d8e9882d43572008206d6e380bca5615686 --source-branch alpha/analog-behavior
```

El sondeo se guarda en /tmp/cont/probe.csv. Para escuchar usar los renders con prerrodaje cero y ganancia común con margen, ya que el WAV flotante excede la unidad.
