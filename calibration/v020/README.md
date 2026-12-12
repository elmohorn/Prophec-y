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
