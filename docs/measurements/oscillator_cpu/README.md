# Costo de los osciladores y paridad de audio

Base 4e50f41. Linux virtualizado, GCC 14.2, C++20, -O3 -DNDEBUG, mismo equipo y opciones. Motor sin JUCE, Character FX ni interfaz.

## Perfil de partida

Se enlazó session_soak con -pg -no-pie y los objetos normales del motor. Se ejecutaron seis ciclos con el banco sequential_factory a 8×, 48 kHz y 128 muestras. El perfil plano de gprof estima el reparto del tiempo propio muestreado dentro del ejecutable. Excluye el tiempo de bibliotecas dinámicas. Las funciones integradas por el compilador se atribuyen a sus llamadores. Las cifras dependen de la selección de presets.

| Funciones | Porcentaje |
|---|---:|
| Osciladores, process y walk | 36,19 % |
| Voz, processInternal y process | 29,55 % |
| Filtro de paso bajo de cuatro polos | 18,88 % |
| Filtro de paso alto de dos polos | 3,02 % |
| Cálculo de frecuencia de corte | 2,77 % |
| Efectos internos, tapLinear, Slot::process y reverb | 0,60 % |

Se evita borrar una traza de sincronización ya vacía y se reutiliza la fase calculada al cruzar el final del ciclo. La forma fija del suboscilador se configura al preparar la voz y la normalización de los osciladores se actualiza al cambiar parámetros. La modulación sigue operando en cada submuestra.

## Comparación

[Cuatro pasadas por versión](timings.csv) con p6_audit_oversampling, en orden AB, BA, BA, AB. Seis notas iniciales, 64 muestras por bloque, 64 bloques de calentamiento y 300 medidos por escenario. Mediana de los cuatro p50 a 48 kHz, en microsegundos por bloque.

| Factor | Base antes → después | Reducción | Modulado antes → después | Reducción |
|---|---:|---:|---:|---:|
| 2× | 81,6 → 57,4 | 29,6 % | 171,8 → 145,0 | 15,6 % |
| 4× | 166,7 → 119,8 | 28,1 % | 344,6 → 290,4 | 15,7 % |
| 8× | 326,1 → 233,9 | 28,3 % | 663,4 → 562,8 | 15,2 % |

El caso modulado de 96 kHz a 8× pasó de 675 a 50 bloques tardíos sobre 1200. En una pasada adicional de p6_session_soak con seis ciclos, 8× y --profile, el p99 pasó de 1915 a 1271 µs y los bloques tardíos de 19 a 6 sobre 9000. Persisten picos. Los retrasos dependen de la carga de la máquina y no equivalen a cortes confirmados en Windows.

## Verificación

Se compararon con cmp las salidas estéreo f64 de ambas versiones. Los dos pares fueron idénticos. También pasó test_main con aserciones activadas, incluida la comprobación de la traza al salir de hard sync.

- 24 combinaciones de 44,1/48/96 kHz, 1/2/4/8× y modulación apagada o encendida. SHA-256 `ee21a28da82b4ca2b82d90f6f6c5572760f653fd9d46d19189eb4efad6420738`.
- Primeras 4096 muestras por canal de 500 programas de fábrica y 270 OMOM a 96 kHz y 8×, con mod wheel, pitch bend y robado de voz. SHA-256 `ac20c0679b5a786d37909ad009c10cf226f02b01bc68110e4cea86c60d17f0f2`.

Para reproducir, compilar en Release los objetivos p6_audit_oversampling y p6_session_soak en cada revisión. Guardar las salidas en directorios separados.

```sh
build/p6_audit_oversampling matrix.f64 > matrix.csv
build/p6_audit_oversampling banks.f64 plugin/assets/presets/sequential_{factory,omom}.syx
build/p6_session_soak plugin/assets/presets/sequential_factory.syx 6 8 --profile 2>blocks.csv
sha256sum matrix.f64 banks.f64
```
