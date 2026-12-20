# DSP-11 · Rotación de voces libres

20 de diciembre de 2026 · alpha/sonic-01 · Referencia 6c4ccc3

## Decisión

En polifonía, si Pan Spread está abierto y Glide está desactivado, el motor elige entre las voces inactivas la que recibió la nota más antigua. Las voces sin uso salen primero en orden de índice. Cada voz conserva su fase, afinación, panorama y estado analógico. Se evita que una secuencia corta que acaba antes de la siguiente pulsación se reproduzca siempre desde el mismo extremo. Puede oírse desplazamiento entre notas.

Con Glide activo se conserva la selección previa porque la memoria de afinación pertenece a cada voz. Se mantiene también la asignación previa sin apertura. El unísono y los acordes de unísono tienen su propia ruta. Cuando no hay voces libres se conserva la prioridad de las notas soltadas y luego de la tecla más antigua. No se modifica el formato de sesión ni el banco. Sesiones anteriores con pasajes elegibles pueden sonar distintas. La decisión se basa en pruebas del motor, sin comparación con hardware.

## Banco completo

[Inventario y cambios por programa](../calibration/dsp11/bank.csv) · [Casos con audio distinto](../calibration/dsp11/changes.csv) · [Totales](../calibration/dsp11/totals.csv).

Tres interpretaciones por cada uno de los 770 programas en ambas versiones. Se repitieron las dos secuencias de [DSP-08](DSP-08.md) y se añadieron doce pulsaciones de MIDI 60 a velocidad 96, 125 ms de tecla y 125 ms de pausa, rueda abajo. Motor C++ a 48 kHz y 2× con Master −29 dB, ajustes de fábrica y protección. El banco no usa el transporte del host. Los conteos de fila son independientes.

| Interpretación | Diferencia L/R > 6 dB antes | Después | Caída mono > 6 dB antes y después | Tomas que cambiaron |
| --- | ---: | ---: | ---: | ---: |
| DSP-08 rueda abajo | 7 | 6 | 5 | 12 |
| DSP-08 rueda arriba | 6 | 5 | 3 | 12 |
| Tecla repetida | 21 | 4 | 1 | 109 |

De 2310 pares, 2177 fueron idénticos byte por byte. Cambiaron 133 tomas de 111 presets. En 115 disminuyó la diferencia absoluta L/R. El peor resultado modificado fue Tub-Plucker, que pasó de 1,28 a 4,63 dB. No se registraron muestras no finitas, silencios digitales completos ni picos de muestra de escala completa. En las tomas modificadas, el máximo estimado por interpolación a 4× fue −16,03 dBTP. Ninguna toma modificada perdió más de 6 dB al sumar a mono. Boa Bass permaneció idéntico.

Con repetición, Tinker Factory pasó de +20,46 a −0,02 dB L/R y Buchla Steam Beat de +21,81 a −0,24 dB. Los cuatro casos restantes sobre 6 dB son Soft key, Random Arp Orch, Chopped Corn MD y Horn Solo AB. Este último usa unísono y Chopped Corn MD tiene Glide activo.

El RMS de las tomas modificadas varió entre −2,18 y +3,82 dB. Revisar en DAW Woody Pianetta (+3,82 dB), FM Plunker Drums (+3,79 dB) y Tub-Plucker. No se compensaron ganancias. El WAV presenta Tinker Factory, Buchla Steam Beat y Woody Pianetta, primero la referencia y después DSP-11 con ganancia común por par.

## Afinación y continuidad

[Control](../calibration/dsp11/pitch_ref.csv) · [Rotación](../calibration/dsp11/pitch_new11.csv). Doce notas, un oscilador triangular, filtros omitidos, medición entre cruces ascendentes interpolados de la suma L+R entre 200 y 450 ms. El control sin modulación se mantuvo a menos de 0,001 cents del objetivo de 440 Hz. Los cuatro modos Glide alternaron 220 y 440 Hz con idénticos registros. Los 175 presets con Glide activo fueron idénticos en las tres pruebas. El banco de trayectorias DSP-04 y las transiciones DSP-05 también reprodujeron sus CSV.

| Perfil | Desviación estándar antes, cents | Después, cents |
| --- | ---: | ---: |
| 1 · Slop estándar 25 % | 2,42 | 2,84 |
| 2 · Slop Vintage 25 % | 0,85 | 1,13 |
| 3 · Analog Behavior activo con valores iniciales | 0,30 | 0,35 |

La rotación expone las diferencias entre voces. Estos resultados describen una secuencia determinista. Pasaron las pruebas del núcleo, arpegiador, asignación en tiempo real e integridad WebView. Las nuevas pruebas cubren rotación, pedal, release, robo de voz, Pan Spread cerrado y Glide. Pendientes la compilación del plugin y la escucha en LUNA.

## Reproducción

Compilar las dos bibliotecas con las mismas opciones, sin fast-math. Desde el árbol actual ejecutar con NumPy y SciPy. Usar directorios de salida nuevos. El primer argumento del script es la biblioteca estática original y el segundo la de DSP-11.

```sh
bash tools/dsp11_run.sh /tmp/ref.a /tmp/new11.a /tmp/dsp11
```
