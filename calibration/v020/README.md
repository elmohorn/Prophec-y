# Motor a 96 kHz con seis voces

Referencia para comparar futuras optimizaciones sobre el motor de 7f258ce. A 8× el p99 de la cadena completa supera el plazo de 666,67 µs y en seco también hay retrasos. Conviene perfilar las voces y el sobremuestreo antes de cambiar los efectos. Mantener el factor elegido por el usuario.

| Factor | Señal | Media (µs) | p99 (µs) | Máximo (µs) | Fuera de plazo / 1500 |
|---|---|---:|---:|---:|---:|
| 2x | dry | 114.9 | 149.1 | 448.7 | 0 |
| 2x | fx | 121.9 | 190.7 | 1387.5 | 3 |
| 2x | mod | 134.9 | 205.5 | 535.6 | 0 |
| 2x | mod_fx | 143.0 | 222.9 | 821.4 | 1 |
| 4x | dry | 255.1 | 351.4 | 2283.8 | 15 |
| 4x | fx | 233.1 | 330.9 | 442.2 | 0 |
| 4x | mod | 246.0 | 344.0 | 719.9 | 1 |
| 4x | mod_fx | 257.3 | 445.7 | 2694.2 | 3 |
| 8x | dry | 470.8 | 692.6 | 2549.9 | 22 |
| 8x | fx | 455.4 | 687.7 | 2584.4 | 24 |
| 8x | mod | 459.5 | 626.4 | 2842.5 | 10 |
| 8x | mod_fx | 485.0 | 762.9 | 2508.1 | 37 |

Cada fila resume tres ejecuciones de 500 bloques de 64 muestras tras 150 ms de calentamiento. Se informa la media global, la mediana de los tres p99 por rango más próximo, el máximo global y la suma de bloques que excedieron el plazo exacto. Los CSV incluyen los controles a 48 kHz. El orden fijo y la planificación del sistema pueden influir en los picos. Las diferencias pequeñas entre escenarios no permiten aislar el coste de un efecto.

- dry usa el parche base. mod añade LFO a frecuencia del oscilador 1 y filtro paso bajo. fx activa la cadena interna del parche. mod_fx combina ambos.
- Una instancia de P6Engine en Linux, AMD EPYC 9V45 virtualizado, GCC 14.2, C++20, -O3 -DNDEBUG. Sin DAW, interfaz gráfica, Character ni dispositivo de audio. Los retrasos son de tiempo transcurrido e incluyen posibles pausas del sistema.
- Los 11 escenarios previos conservaron sus sumas de comprobación a nueve decimales. Los 21 escenarios fueron reproducibles en las tres pasadas para esa métrica. Para validar cambios DSP se requiere además comparar muestras.

Para repetir con CMake, compilar p6_perf_benchmark en Release y ejecutar tres veces de forma secuencial, guardando la salida CSV de cada ejecución. Comparar en la misma máquina y con las mismas opciones.

## Optimización de voces del 12 de diciembre de 2026

Comparación con `3645c90`. El muestreo inicial con gprof sobre los 21 escenarios atribuyó aproximadamente el 32 % a PolyBLEPOscillator::process, otro 6 % a walk y un 24 % al paso bajo de cuatro polos. Son proporciones del tiempo muestreado en el ejecutable, sin desglosar bibliotecas compartidas.

- El suboscilador fija su geometría en prepare y los otros dos reciben la normalización al aplicar parámetros. La forma modulada, PWM, fase y correcciones continúan a la frecuencia interna.
- La traza de hard sync se limpia sólo después de un evento. El oscilador evita floor mientras la fase sigue dentro del ciclo y reutiliza la fase final al cruzar el límite.
- El filtro reutiliza la saturación calculada al converger. Si agota los tres pasos de Newton, evalúa la saturación del último valor actualizado. Conserva tolerancia y ecuaciones.

Prueba de equivalencia en Linux x86-64, GCC 14.2, C++20, -O3 -DNDEBUG. En una copia auxiliar de tools/perf_benchmark.cpp se sustituyó la salida CSV por escritura binaria de out.left y out.right como double tras cada engine.process(), incluido el calentamiento. Se compararon con cmp 980 800 cuadros estéreo (15 692 800 bytes) de los 21 escenarios. Ambas versiones dieron SHA-256 `bfe6a2723aae4f2d5599a8991676a83cc09c0da49ab3bb924f638a77baac6c84`. La medición de tiempos se hizo aparte, con el benchmark original.

[Datos por pasada](voice_ab.csv). Mismo procesador virtual AMD EPYC 9V45, afinidad al núcleo lógico 3. Orden de ejecución AB, BA, AB con A como base. La tabla usa seis voces con modulación, phaser y Hall a 96 kHz. Se muestran medias de bloque, medianas de los tres p99 y bloques tardíos sobre 1500 por versión.

| Factor | Media A → B (µs) | p99 A → B (µs) | Tardíos A → B |
|---|---:|---:|---:|
| 2× | 173,5 → 145,2 | 1197 → 1318 | 24 → 25 |
| 4× | 389,7 → 246,6 | 493 → 1703 | 45 → 29 |
| 8× | 557,5 → 551,9 | 2521 → 2463 | 100 → 161 |

El tiempo de CPU de usuario de las pasadas completas fue 3,776 / 4,338 / 4,558 s en A y 3,583 / 3,862 / 3,169 s en B. La variación entre pasadas es considerable. En algunos escenarios empeoran los tiempos de pared. No se puede concluir que hayan disminuido los cortes en un DAW.

### Repetición aislada a 8×

[Doce pares alternando AB y BA](voice_8x_pairs.csv), con la misma compilación y afinidad. El bucle de escenarios ejecuta únicamente `96k_8x_6voice_mod_fx`. Cada proceso incluye preparación y calentamiento en la medida de CPU de usuario (ru_utime), mientras que los tiempos de bloque los excluyen. La CPU de usuario bajó en 10 de 12 pares. Las medianas fueron 371,7 y 339,6 ms (−8,6 %). La mediana de las medias de bloque bajó de 514,6 a 467,4 µs. La mediana del p99 fue 2513 y 2518 µs, con 266 y 274 bloques tardíos de 6000. Sigue abierto el plazo de 666,67 µs. Repetir con el VST3 en Windows y registrar los cortes del host antes de recomendar 8× en vivo.
