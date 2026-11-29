# Auditoría de presets y cadena completa — 2026-11-29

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
