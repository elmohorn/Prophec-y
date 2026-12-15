# Carga de Character FX con el editor abierto y cerrado

## Windows · alfa b7a1ae2 · 15 de diciembre de 2026

[Flujo de Windows](https://github.com/elmohorn/Prophec-y/actions/runs/49439865013) · [CSV de esta ejecución](windows_b7a1ae2.csv) · [Plan maestro](../../PLAN_TRABAJO_ACTUAL.md)

El host de prueba cargó el VST3 a 48 kHz, 128 muestras y 2×. Se probaron seis efectos, con y sin notas y con el editor abierto y cerrado. Las doce parejas produjeron audio idéntico entre estados del editor. Ninguno de los 18.000 bloques medidos excedió 2666,7 µs. El máximo fue 2013,6 µs.

- Tube en reposo con editor cerrado pasó de 446,5 µs en [1914cb0](https://github.com/elmohorn/Prophec-y/actions/runs/49436037555/artifacts/16832845538) a 210,3 µs de mediana por bloque, un descenso del 52,9 % entre ejecuciones. Con el editor abierto pasó de 458,9 a 216,3 µs.
- Neon sin notas tuvo pico cero tanto al arranque como después, con el editor abierto y cerrado. La columna `startup_peak` incluye el primer bloque de sincronización.
- Rotary con notas registró 28,24 % de un núcleo en el hilo del navegador frente a 30,76 % en la ejecución anterior. Una pasada por condición no aísla el efecto de la optimización. Quedan pendientes GPU y sesión en LUNA.

## Rotary, Tube y Neon

Comparación local en Linux frente a f76a18e. Las cifras resumen la mediana de tres [pares de ejecuciones](character_comparison.csv). Son tiempos del entorno de prueba y pueden variar con la carga.

- **Rotary**. En Chromium 140, el p50 de la actualización síncrona bajó de 365,6 a 240,6 µs (34 %). Se calculan los colores para 256 direcciones y se omiten píxeles opacos del mapa óptico. El DSP estéreo permanece intacto. Con `node tools/audit_webview.mjs --rotary` se miden 30 lotes de 32 eventos tras descartar cinco lotes iniciales. Incluye la telemetría y el dibujo en canvas. No mide la composición ni la GPU. Con `--pixels` coincidieron las 12 capturas de Rotary y las 12 de Neon.
- **Tube**. A 48 kHz, 2×, bloques de 128 y editor cerrado, el p50 del motor en reposo bajó de 233,3 a 88,9 µs (62 %). La entrada debe ser exactamente cero en ambos canales y la salida procesada inferior a 1e-9 durante 200 ms consecutivos. Cualquier entrada reactiva el previo en esa misma muestra. Se mantienen el retardo de la señal directa y la medición de nivel. El audio con seis notas coincidió byte a byte durante los dos segundos comparados. Hubo un bloque tardío por versión en las tres pasadas en reposo, con máximos de 2,73 y 15,47 ms respectivamente. Faltan pruebas prolongadas.
- **Neon**. Se resta el valor de reposo calculado al activar el dispositivo, antes del filtro de tono. El valor queda fijo para conservar la respuesta a cambios de Bias. En la prueba con entrada nula, el pico inicial a 48 kHz pasó de 0,04327 a cero. Los tres segundos fueron silenciosos a 44,1, 48 y 96 kHz. Comparar [antes](idle.csv) y [después](idle_after.csv). El ensayo de carga registra ahora `startup_peak` durante los 400 ms iniciales e incluye el primer bloque de sincronización del VST3. Con Neon sin notas, exige un pico inferior a 1e-6 durante toda la prueba.

En el [ensayo local de carga](core_after.csv) coincidieron las 12 parejas de audio con el editor abierto y cerrado. Siete de los 18.000 bloques excedieron el plazo de 2,67 ms. La causa queda sin determinar. La prueba de navegador local usó asignación directa para dos controles numéricos por una limitación de Chromium al rellenarlos. La prueba de CI se conserva sin esa adaptación.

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

## Arranque de Neon antes de la corrección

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
