# Carga de Character FX con el editor abierto y cerrado

## Validación completa en Windows · alfa 1914cb0

El [flujo de Windows](https://github.com/elmohorn/Prophec-y/actions/runs/49436037555) completó ambos trabajos. El [VST3 probado](https://github.com/elmohorn/Prophec-y/actions/runs/49436037555/artifacts/16832580268) corresponde a la rama `alpha/analog-behavior`. La compilación y pluginval pasaron. El host JUCE independiente cargó el VST3 y realizó 24 mediciones con WebView2, en reposo y con seis notas. [CSV original](windows_final.csv).

En las 12 parejas el audio coincidió bit a bit con el editor abierto y cerrado. Ninguno de los 18.000 bloques medidos superó los 2666,7 µs disponibles. El máximo fue de 1599.6 µs. Los resultados siguientes corresponden al acorde a 48 kHz, 128 muestras y 2×.

| Efecto | p50 cerrado (µs) | p50 abierto (µs) | p99 abierto (µs) | Hilo principal de WebView2 (% de un núcleo) |
|---|---:|---:|---:|---:|
| Tube | 492.1 | 507.5 | 1063.9 | 25.20 |
| Plasma | 345.3 | 347.3 | 928.9 | 25.46 |
| Spring | 314.5 | 327.8 | 684.2 | 23.12 |
| Ferrofluid | 290.4 | 293.5 | 602.5 | 27.31 |
| Neon | 368.2 | 384.3 | 847 | 25.06 |
| Rotary | 305.5 | 387.2 | 727.5 | 30.76 |

Tube registró el mayor p50 de audio y Rotary la mayor ocupación del hilo del navegador. Una pasada breve por condición no basta para atribuir causalidad. No se midió la GPU. Quedan pendientes una sesión prolongada en LUNA con dispositivo físico y la comprobación del transitorio de Neon desde el primer bloque, excluido por el calentamiento.

Se comparan seis efectos, con y sin un acorde de seis notas (48, 52, 55, 60, 64 y 67), a 48 kHz, 128 muestras y 2×. Cada caso arranca en un proceso nuevo y alterna qué estado del editor se mide primero. Hay 150 bloques de calentamiento y 750 medidos. El plazo es de 2666,67 µs. Los tiempos miden la ejecución de cada bloque, sin incluir la espera hasta el siguiente. Los retrasos del sistema al despertar el hilo quedan fuera de esta métrica.

## Prueba local

Motor, programador MIDI e insert de producción con controles de fábrica. La telemetría del efecto se entrega a 20 Hz al HTML del plugin en Chromium, con puente simulado. Se usa el pico conjunto para ambos medidores. La prueba omite el wrapper, la atenuación de presets y el Master. Los picos superiores a uno corresponden a esta etapa interna. El porcentaje del editor mide el hilo principal de Chromium, expresado como porcentaje de un núcleo, e incluye el calentamiento. Quedan fuera los demás procesos y la GPU.

Resultados de [pasada 1](linux1.csv) y [pasada 2](linux2.csv) con GCC 14.2, -O3 -DNDEBUG y Linux virtualizado. Promedios de los dos p50, en microsegundos por bloque de audio. La segunda pasada coincidió con otras tareas de diagnóstico. Las diferencias pequeñas son orientativas.

| Efecto | Reposo cerrado | Reposo abierto | Acorde cerrado | Acorde abierto | Hilo del editor en reposo → acorde |
|---|---:|---:|---:|---:|---:|
| Tube | 239,6 | 240,4 | 265,8 | 275,5 | 4,2 → 12,2 % |
| Plasma | 159,0 | 162,8 | 178,4 | 181,9 | 3,4 → 13,6 % |
| Spring | 117,8 | 118,4 | 142,1 | 145,6 | 3,3 → 11,2 % |
| Ferrofluid | 112,6 | 113,5 | 135,3 | 136,2 | 3,7 → 14,8 % |
| Neon | 139,1 | 140,7 | 178,9 | 181,4 | 5,3 → 13,6 % |
| Rotary | 114,6 | 120,7 | 129,5 | 135,7 | 5,9 → 12,3 % |

Coincidieron los hashes de las 24 parejas de audio estéreo float32. Hubo 4 bloques tardíos de 18000 con editor cerrado y 7 de 18000 con editor abierto. Esta muestra no permite atribuir esos picos al editor. Tube ocupa más tiempo de audio incluso sin notas. El [ensayo sin interfaz](standalone.csv) usa otra configuración de controles y otros tamaños de bloque, y también sitúa a Tube por encima de los demás a 96 kHz y 128 muestras.

## Arranque de Neon

La [entrada nula](idle.csv) permite distinguir un transitorio de una salida sostenida. Las columnas son picos de ventanas consecutivas entre 0, 100, 400, 1000, 2000 y 3000 ms. Los tipos 1 a 6 corresponden al orden de la tabla. A 48 kHz, Neon arranca con un pico interno de 0,04327 (−27,3 dBFS) en los primeros 100 ms. Entre el primer y segundo segundo el pico cae a 0,00000207 (−113,7 dBFS). Se reproduce con el efecto solo, antes del Master, sin editor y sin MIDI. Conviene comprobar el inicio del circuito de bias y el bloqueo de continua antes de cambiar el DSP.

## Reproducción y alcance

Instalar playwright-core y definir CHROME con la ruta del ejecutable de Chromium. Desde la raíz del repositorio:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target p6_editor_load p6_character_startup p6_character_benchmark
node tools/editor_load.mjs build/p6_editor_load > linux.csv
build/p6_character_startup > idle.csv
build/p6_character_benchmark > standalone.csv
```

En el flujo WebView v3 integration, editor-load descarga el VST3 ya validado de ese mismo run. El host JUCE independiente carga el bundle mediante el formato VST3, envía las notas y compara dos segundos de audio por condición. Con el editor visible, Playwright observa el WebView2 del proceso de prueba en el runner aislado, abre Character FX y comprueba la selección y la telemetría nativa. El proceso de prueba usa un perfil temporal y puertos locales separados por caso. El CSV Windows-editor-load se conserva incluso si falla una comparación. La métrica de CPU del navegador no sustituye una medición de GPU. La prueba con host independiente sigue pendiente de contraste en LUNA con dispositivo de audio.

## Primera validación en Windows

[Datos parciales](windows_initial.csv) de 4cf25c9 en el [run 49432595749](https://github.com/elmohorn/Prophec-y/actions/runs/49432595749). Pasaron la compilación, las pruebas de regresión, pluginval y la carga del artefacto. Las primeras 11 comparaciones produjeron hashes idénticos y ningún bloque tardío. Faltó el acorde de Rotary por un fallo de conexión al navegador. Al repetir ocurrió con Ferrofluid. Ahora cada apertura usa un puerto y perfil independientes. Solo se reintenta la conexión previa al comienzo de la medición.
