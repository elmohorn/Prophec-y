# DSP-15 · Interacción de los filtros con la modulación

20 de diciembre de 2026 · alpha/sonic-01 · base bc16faf

**Decisión.** Mantener el motor actual. En Tin Man y Space Duck AB la rueda invierte el efecto de la curva híbrida mediante los envíos de LFO a los filtros. En Pedestrian Pad MD domina la separación de los cortes. Las mediciones permiten identificar las rutas responsables en este motor. Falta una referencia física comparable para decidir si una de ellas está mal calibrada.

## Qué cambia con la rueda

Diferencia en dB de la híbrida de [DSP-14](DSP-14.md) respecto a la curva actual, con todos los envíos del programa intactos. Las columnas internas miden RMS por voz activa y las de salida miden el estéreo completo.

| Programa | Rueda | Tras HPF | Tras LPF | Salida | Graves |
|---|---|---:|---:|---:|---:|
| Tin Man | Abajo | +10,84 | +16,14 | +15,70 | +37,68 |
| Tin Man | Arriba | −1,86 | −6,97 | −7,29 | −10,20 |
| Space Duck AB | Abajo | −6,37 | −8,20 | −4,71 | −17,09 |
| Space Duck AB | Arriba | +1,05 | +15,52 | +10,74 | +12,84 |
| Pedestrian Pad MD | Abajo | +22,41 | +33,16 | +33,05 | +34,62 |
| Pedestrian Pad MD | Arriba | +21,29 | +33,41 | +33,01 | +34,47 |

El WAV sigue las primeras cuatro filas a 0, 7, 14 y 21 segundos. Cada par reproduce la versión actual y después la híbrida con RMS igualado a −23,74 dBFS. La tabla conserva los niveles relativos originales.

## Pruebas de aislamiento

- **Tin Man.** Con rueda arriba, quitar solo LFO → HPF cambia la diferencia de salida de −7,29 a +24,00 dB. Quitar solo LFO → LPF la deja en −4,7 dB. Al anular solo la resonancia del HPF la pérdida de 10,20 dB en graves pasa a una ganancia de 5,39 dB.
- **Space Duck AB.** Con rueda abajo, quitar la envolvente directa del HPF reduce el nivel de la versión actual en 42,25 dB y el de la híbrida en 1,27 dB. Esa ruta sostiene buena parte del sonido original. Quitar solo Poly Mod → LPF amplía la diferencia de salida de −4,71 a −17,3 dB. Sin resonancia del HPF se iguala casi todo el RMS, pero persiste una pérdida de 7,96 dB de graves.
- **Control de la rueda.** En ambos programas, desactivar exclusivamente los dos envíos del LFO a los filtros con la rueda arriba reproduce muestra por muestra la rueda abajo sin intervención, en ambas curvas. Los efectos de las rutas individuales no son aditivos.
- **Pedestrian Pad MD.** Con rueda abajo, sin los seis envíos queda una diferencia de +34,77 dB. El HPF original supera al LPF durante el 100 % de las muestras de voz activa frente al 70,75 % con la híbrida. Omitir el HPF recupera 36,77 dB en el motor actual y 3,71 dB en la híbrida. El cambio de ley sigue siendo determinante.

## Reproducción y datos

Se probaron las 64 combinaciones de seis envíos, más seis controles de bypass y resonancia por programa, posición de rueda y curva. Total de 840 renders con el gesto DSP-08 a 48 kHz, 2× y tres segundos. La instrumentación opera en una copia temporal de P6Voice. Conserva las rutas de oscilador y la fuente de Poly Mod, incluida su componente de envolvente. Se comprobó el RMS y la banda de 20 a menos de 150 Hz de los 12 controles contra DSP-14. Al omitir el HPF las dos curvas produjeron audio idéntico. Ningún render activó la protección. Pruebas offline, sin DAW.

[Comparación](../calibration/dsp15/comparison.csv) y [datos por caso](../calibration/dsp15). En disabled se suman los bits de las rutas anuladas. Para HPF y LPF respectivamente, envolvente directa 1 y 2, Poly Mod 4 y 8, LFO 16 y 32, bypass 64 y 128, resonancia a cero 256 y 512. Cero conserva el programa. Las columnas delta restan actual a híbrida con la misma intervención. Las columnas effect restan el control de la misma curva. Las frecuencias son medias geométricas y cross_pct mide el porcentaje de muestras activas con HPF por encima de LPF.

Con g++ C++20, p6core estático, NumPy y SciPy, desde la raíz y en una ruta nueva con 1 GB disponible.

```sh
bash tools/dsp15_run.sh build/libp6core.a /tmp/dsp15
python tools/dsp15_analysis.py /tmp/dsp15 /tmp/dsp15/results
```

Para DSP-16 se propone recorrer la rueda en posiciones intermedias con varias fases iniciales del LFO y notas sostenidas. Medir la variación entre ciclos y la contribución de la resonancia del HPF antes de considerar una modificación global.
