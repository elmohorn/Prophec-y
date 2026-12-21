# DSP-14 · Filtro pasaaltos híbrido

20 de diciembre de 2026 · alpha/sonic-01 · base 05faee5

## Hipótesis y diseño

En [DSP-13](DSP-13.md) las variantes levantaban el corte mínimo. Para aislar ese efecto se conserva la curva original de 0 a 36 (8,18 a 65,41 Hz). Entre 36 y 44 la pendiente baja gradualmente de 1 a 0,4 semitonos por paso. Se mantiene hasta 96 y un tramo cúbico de Hermite recupera el extremo original en 164. Los empalmes conservan valor y pendiente. La transformación afecta únicamente al control de base del HPF antes de la modulación.

El [barrido](../calibration/dsp14/sweep.csv) incluye 165 posiciones por tres resonancias. El corte nunca retrocede. En 76 pasa de 659 a 189 Hz y en 95 de 1976 a 294 Hz. La compensación en el extremo superior hace que el mando avance hasta 1,91 semitonos por paso cerca de 134. El límite interno de 43,2 kHz se alcanza en 153 sin modulación. Los cinco programas de referencia de DSP-13 tienen HPF en cero, por lo que sus grabaciones no permiten elegir entre ambas leyes en la zona modificada.

## Método

Se renderizaron de nuevo [Factory](../calibration/dsp14/factory.csv) y [OMOM](../calibration/dsp14/omom.csv) con el motor actual y con una copia experimental. El gesto de DSP-08 dura tres segundos, con seis notas escalonadas y pedal. Dos posiciones de rueda, 48 kHz, 2×, Master −29 dB, efectos del programa, atenuación de fábrica y protección activa. El análisis comprueba el RMS de cada control contra DSP-13 y compara los dos canales byte a byte antes de igualar el nivel de escucha.

Se usa −60 dBFS RMS como umbral de diagnóstico. Los graves se miden entre 20 y menos de 150 Hz mediante Welch con 12.000 muestras por ventana, promediando potencia de ambos canales. Se cuentan pérdidas de al menos 3 dB cuando los graves originales superaban −60 dBFS. Los datos de graves de los controles se reutilizan de DSP-13. Las cifras describen este gesto concreto y no acreditan fidelidad al hardware.

## Resultados y decisión

| Medición | Actual | Intermedia DSP-13 | Híbrida DSP-14 |
|---|---:|---:|---:|
| Tomas bajo −60 dBFS | 23 | 13 | 14 |
| Tomas que salen del grupo | 0 | 10 | 9 |
| Tomas nuevas en el grupo | 0 | 0 | 0 |
| Tomas fuera del grupo original con cambio absoluto ≥3 dB RMS | 0 | 175 | 149 |
| Tomas con pérdida de graves ≥3 dB | 0 | 39 | 27 |
| Presets distintos con esa pérdida | 0 | 28 | 20 |

En las 3080 tomas no hubo valores no finitos ni intervenciones de protección. El pico máximo de la híbrida fue −6,56 dBFS. Los 542 programas con HPF hasta 36 fueron idénticos en ambas posiciones de rueda, al igual que Plick-Plock con HPF en 82. Las nueve recuperaciones corresponden a cinco programas. Las 149 tomas con cambios de nivel fuera del grupo original corresponden a 91 programas.

**Mantener la ley actual en el plugin.** La híbrida preserva el tramo bajo, pero dos posiciones tan próximas como 93 y 95 producen resultados muy distintos según el programa. Para DSP-15 conviene aislar la envolvente del HPF, Poly Mod y el LFO en Space Duck AB, Tin Man y Pedestrian Pad MD. Comparar también la señal antes y después del LPF. La prueba offline no modifica el paneo ni sustituye una validación en DAW.

## Escucha y reproducción

En cada par se oye primero la curva actual y luego la híbrida, con rueda abajo. El WAV iguala los seis segmentos a −25,70 dBFS RMS para comparar timbre. La tabla muestra los cambios antes de igualar.

| Inicio | Programa | HPF | Cambio RMS | Cambio en graves |
|---|---|---:|---:|---:|
| 0 s | Magic Flourish | 76 | +13,44 dB | +16,36 dB |
| 7 s | Pedestrian Pad MD | 95 | +33,05 dB | +34,62 dB |
| 14 s | Space Duck AB | 93 | −4,71 dB | −17,09 dB |

Desde la raíz con g++ C++20, p6core estático de la misma revisión, NumPy y SciPy, usar un directorio de trabajo nuevo con 4 GB libres.

```sh
bash tools/dsp14_run.sh build/libp6core.a /tmp/dsp14
python tools/dsp14_analysis.py /tmp/dsp14 /tmp/dsp14/results /tmp/dsp14/listen.wav
```
