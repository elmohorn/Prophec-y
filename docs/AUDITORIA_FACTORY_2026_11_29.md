# Auditoría de presets y cadena completa — 2026-11-29

Las filas de la repetición tras `e824ec7` están disponibles para [Default](measurements/factory_retest_e824ec7/default/measurements.csv) y [Reference A](measurements/factory_retest_e824ec7/reference_a/measurements.csv). El [estado de la rama](ESTADO_RAMA_SONIDO_Y_CHARACTER.md) recoge la validación posterior de Character.

Base de DSP: `e40afb2`; arreglo de configuración de probes Windows: `6d7e243`.
Esta pasada añade mediciones; no cambia el timbre ni las calibraciones.

## Método y alcance

Se decodifican los 500 presets oficiales de `sequential_factory.syx`. Cada perfil
se prueba a 48 kHz, oversampling 2× y Master inicial −29 dB. Los efectos estándar
y el voicing guardados en cada preset permanecen activos.

- 1.500 casos por perfil: 1, 3 y 6 notas MIDI, velocidad máxima, un segundo.
- 1.536 casos adicionales por perfil: ocho presets de mayor pico de cada una de
  cuatro particiones (32 presets), seis Character FX, posiciones Start/End,
  velocidades 0,25/1 y voicing guardado/Unison forzado de seis voces. Dos segundos.
- Notas MIDI: 48, 52, 55, 60, 64, 67. Note-off al 75% de cada render.
- Controles de Character en sus valores iniciales. Esto no cubre sus extremos.
- Se mide pico de muestra, RMS estéreo, relación RMS mono/estéreo, media DC y
  finitud. `mono_loss_db` usa mono=(L+R)/2; no mide pérdida de sonoridad perceptual.
- La columna histórica `voices` indica notas enviadas, no voces DSP activas.
  `unison=0` conserva el modo del preset; `unison=1` fuerza seis voces con una nota.
- `device`: 0 None, 1 Tube, 2 Plasma, 3 Optical Spring, 4 Ferrofluid,
  5 Neon Wavefolder, 6 Rotary. `position`: 0 Start, 1 End.
- La selección de los 32 presets se hace independientemente en cada perfil.

Los resultados iniciales de Reference A no representan la calibración Default:
`PluginProcessor::createParameterLayout` selecciona Default en una instancia nueva.
Los datos se conservan por separado y no se mezclan para comparar perfiles.

## Resultados de las matrices completas

| Perfil | Casos | Pico máximo sin Character | Pico máximo con Character | Casos ≥0 dBFS | No finitos |
|---|---:|---:|---:|---:|---:|
| Default | 3.036 | −4,842 dBFS | −3,667 dBFS | 0 | 0 |
| Reference A v0.9 | 3.036 | −7,465 dBFS | −5,974 dBFS | 0 | 0 |

Total: 6.072 casos de matriz más 46 renders de seguimiento de diez segundos.
Las 20 suites locales Release pasan. Las tablas CSV y resúmenes JSON están en
`docs/measurements/factory_sound_2026_11_29/`.

## Hallazgos confirmados

### A01 — Cinco presets mudos con Reference A v0.9

Índices cero-based: 209 Plick-Plock, 451 P5 51, 456 P5 56,
481 Brainscanners y 486 Zapp. Salida exactamente cero incluso en un render de
10 segundos. Todos tienen ambos osciladores, sub y ruido en cero.

`referenceACandidateV09()` hereda `lowPassResonanceScale=0.7` de V07.
El filtro necesita resonancia normalizada >4/4,6≈0,869565 para iniciar su
oscilación (`CandidateLowPass4Pole::start`). La calibración nunca llega a ese
umbral. Default usa escala 1 y los cinco presets sí generan audio.

Pendiente: diseñar una ley de resonancia que conserve el ajuste de Reference A en
la zona inferior y permita autooscilación en la superior. Medir nivel, afinación,
arranque y estabilidad a distintas frecuencias de muestreo antes de cambiarla.
Una simple subida global de resonancia alteraría todos los presets de ese perfil.

### A02 — Cancelación mono importante en algunos presets

Orbital Car Wash (274) llega a −17,73 dB de relación mono/estéreo en Default
(una nota, un segundo). No hay Character activo en ese caso. Es una medición
real de cancelación, pero por sí sola no demuestra una regresión o un error de
fase: incluye el diseño estéreo y los efectos guardados en el preset.

Comparación con ventanas iguales de 10 segundos para Higher thanthe Sweep (316):

| Perfil | Sin Character | Rotary Start | Rotary End |
|---|---:|---:|---:|
| Default | −9,652 dB | −10,284 dB | −10,994 dB |
| Reference A | −9,860 dB | −10,215 dB | −11,315 dB |

Rotary End añade aproximadamente 1,34/1,45 dB a una pérdida que ya existía.
Aislamiento adicional de Brainscanners (Default, 10 segundos):

| Cadena | Sin Character | Rotary End |
|---|---:|---:|
| Efectos estándar del preset activos | −16,161 dB | −19,235 dB |
| Efectos estándar desactivados | −0,018 dB | −2,804 dB |

La cancelación principal se introduce en la cadena de efectos estándar. El
preset tiene Chorus y Room, este último a mezcla 100%. El pickup de la reverb
es un candidato concreto: para A=y0+y2 y B=y1+y3, su componente Mid es
0,06(A+B) y Side es 0,28(A−B); las reflexiones tempranas también se suman con
signos opuestos (L +0,45; R −0,35). Esta estructura favorece Side y merece
una prueba por bandas. No se ha aislado todavía cada slot por separado.

Pendiente: medir cada slot individualmente, medir Mid/Side por bandas y diseñar
un pickup más compatible con mono sin cambiar a ciegas toda la imagen estéreo.

### A03 — Las ventanas cortas no certifican headroom de colas largas

Brainscanners con Default, sin Character y en 10 segundos llega a −2,592 dBFS de
pico de muestra, con relación mono/estéreo −16,161 dB. Con Rotary End alcanza −2,108 dBFS. Los 14 casos sostenidos (sin Character
y los seis dispositivos, ambas posiciones) son finitos y no superan 0 dBFS.
Esto justifica ampliar las pruebas sostenidas. No equivale a una medición de true peak ni permite prometer
que un preset no sature con otro Master o con parámetros diferentes.

## Secuenciador y validación de distribución

`e40afb2` corrige el modo Host: Play explícito del secuenciador ya no llama a
`alignToHostPpq(..., false)` en cada bloque cuando el DAW está detenido. Usa el
reloj interno al BPM del host y se realinea al iniciar el transporte del DAW.
La prueba de procesador verifica energía de salida tras editar una nota y pulsar
Play mediante el parámetro real con un AudioPlayHead detenido.

Ese commit también espera a que el canvas de Neon tenga tamaño y trazado antes
de leer sus píxeles en Chromium. El VST compiló, pero los probes no encontraban
WebView2.h; `6d7e243` enlaza el SDK en los dos ejecutables que compilan módulos
JUCE por separado.

Validación Windows completada en el run `46312432111` sobre `6d7e243`:
22 suites aprobadas; `Sequence Play with stopped host: 1`; pluginval con
strictness 10 aprobado. El commit posterior de auditoría añade únicamente
herramientas/datos/documentación, sin cambios en el código del VST.

[Paquete Windows VST3 verificado](https://github.com/elmohorn/Prophec-y/actions/runs/46312432111/artifacts/15330389828)


## Reproducción

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target p6_factory_sound_audit
# Ejecutar shard=0,1,2,3 y conservar los cuatro CSV por perfil.
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx default-0.csv --shard 0 4
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx reference-0.csv --reference-a --shard 0 4
python tools/analyze_factory_sound_audit.py --profile Default --output results/default default-0.csv default-1.csv default-2.csv default-3.csv
# Seguimiento: presets mudos y comparación mono con ventanas iguales.
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx focus-default.csv --focus
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx focus-reference.csv --focus --reference-a
# Brainscanners durante diez segundos con cada Character en ambas posiciones.
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx long-default.csv --long-chain
build/p6_factory_sound_audit plugin/assets/presets/sequential_factory.syx long-no-standard-fx.csv --long-chain --no-standard-fx
```

No se ha evaluado escucha subjetiva. Quedan fuera de esta pasada la certificación
de aliasing/IMD del conjunto, true peak, todas las frecuencias de muestreo,
automatización extrema y todas las colas largas de los 500 presets.

## Correcciones y nueva verificación

**A01.** Reference A v0.9 conserva la curva de resonancia hasta el 70 % del
control y llega de forma continua a 1,0 en el extremo superior. Los cinco
presets recuperaron audio en renders de diez segundos a 44,1, 48 y 96 kHz,
con 2× y Master −29 dB. Los picos de muestra de esos quince renders
quedaron entre −19,66 y −7,39 dBFS.

**A02.** Se corrigió la suma estéreo en el modelo que comparten Hall, Room,
Plate y Spring. La salida central recoge el patrón de excitación de las
líneas de retardo y comparte las reflexiones tempranas entre canales.
La señal lateral usa una combinación independiente de las líneas, con lo
que el efecto conserva anchura. Cambia la imagen estéreo de esas reverbs
en sesiones guardadas, especialmente con una mezcla de efecto alta.

Brainscanners, Default, misma secuencia de seis notas y ventana de diez segundos.

| Ruta | Pérdida mono anterior | Pérdida mono nueva |
|---|---:|---:|
| Solo Chorus (A) | −0,02 dB | −0,02 dB |
| Solo Room (B) | −16,12 dB | −1,92 dB |
| Chorus y Room | −16,16 dB | −1,81 dB |
| Chorus y Room con Rotary al final | −19,23 dB | −5,12 dB |

Para repetir el aislamiento, ejecutar el probe de fábrica con
`--long-chain --only-slot A` o `--long-chain --only-slot B`.
Para la comprobación de resonancia, usar `--focus --reference-a --sample-rate 44100`
y repetir a 48000 y 96000 Hz.

En la respuesta a impulso de las cuatro reverbs con controles 0,65/0,55
a 48 kHz, la pérdida mono en las bandas 20–250, 250–2.000, 2.000–8.000
y 8.000–20.000 Hz pasó del intervalo −16,74 a −12,28 dB al intervalo
−2,49 a −1,17 dB. Se añadió una prueba de regresión que comprueba energía
en ambas componentes, central y lateral. Pasaron las 20 suites locales.
Las dos suites modificadas pasaron con ASan y UBSan. LeakSanitizer se
desactivó porque no puede inspeccionar procesos en este entorno.

La repetición íntegra de la matriz dio 6.072 casos finitos sin picos de muestra
a 0 dBFS o superiores (48 kHz, 2×, Master −29 dB).

| Perfil | Pérdidas en mono mayores de 6 dB, antes → después (1.500 casos) | Pico máximo sin Character | Pico máximo con Character |
|---|---:|---:|---:|
| Default | 47 → 10 | −6,96 dBFS | −2,77 dBFS |
| Reference A v0.9 | 43 → 8 | −7,47 dBFS | −5,97 dBFS |

«Orbital Car Wash» pasó de −17,73 a −1,27 dB de relación mono/estéreo
en Default en su prueba de una nota. En «Double Transistor» (seis notas),
quedan −8,39 dB con los dos slots estándar apagados. Al centrar las voces
la diferencia cae a 0 dB, señal de que su caso depende del paneo del motor.

Una estimación del pico entre muestras mediante interpolación 8× en seis
renders de diez segundos (Orbital Car Wash, Brainscanners y Alien Rainforest,
cada uno sin Character y con Rotary al final) dio un máximo de −2,75 dBTP.
La prueba abarca esos seis renders y el Master inicial.

En el filtro aislado, a 88,2/96/192 kHz internos, la frecuencia de
autooscilación se mantuvo a menos de 0,02 % del corte programado a
110/440/1.760 Hz, con resonancia 0,887 y 1,0. Esta prueba mide el modelo DSP
y su estabilidad entre tasas, sin constituir una calibración contra hardware.

El VST3 de Windows de `e824ec7` pasó las 22 suites, la regresión de Play
con el transporte detenido y pluginval con exigencia 10.
[Paquete VST3 de esta corrección](https://github.com/elmohorn/Prophec-y/actions/runs/46340783560/artifacts/15341539955).
