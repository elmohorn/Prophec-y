# Control de corte y filtro de cuatro polos

Referencia cfcc89a, GCC 14.2 con C++20, -O3 -DNDEBUG, Linux virtualizado. Se midió el motor sin el wrapper ni Character FX. Las pruebas A/B alternaron el orden AB, BA, BA, AB.

## Motor con seis voces a 8×

Mediana de los cuatro p50 por bloque de 64 muestras, en microsegundos. Cada pasada incluye 64 bloques de calentamiento y 300 medidos por escenario. [Datos del motor](engine.csv).

| Frecuencia | Base antes → después | Reducción | Modulado antes → después | Reducción |
|---|---:|---:|---:|---:|
| 44,1 kHz | 233,0 → 215,4 | 7,6 % | 561,3 → 546,1 | 2,7 % |
| 48 kHz | 233,9 → 216,0 | 7,7 % | 565,2 → 549,2 | 2,8 % |
| 96 kHz | 234,3 → 216,7 | 7,5 % | 575,7 → 558,5 | 3,0 % |

A 96 kHz con modulación el plazo es de 666,7 µs. La mediana de los p99 pasó de 908,5 a 754,6 µs y los retrasos de 65 a 47 sobre 1200. En la segunda pasada hubo más retrasos con el cambio. El entorno compartido introduce variaciones y la primera pareja coincidió con otras pruebas. No se garantiza un plazo de tiempo real.

El cambio calcula una vez por muestra de salida las contribuciones de LFO, presión y alimentación al corte. Evita copiar los parámetros de ambos filtros y reutiliza el destino de los diagnósticos. Envolventes, suavizado, Poly Mod y ambos filtros siguen avanzando a la frecuencia interna.

## Experimento descartado

[Mediciones aisladas](experiment.csv) de la versión original y una variante que reutilizaba explícitamente la saturación al converger Newton. A 768 kHz internos, con barrido de corte y resonancia 0,65, las medianas fueron 36,54 y 36,57 ns por muestra. El código generado ya reutilizaba el resultado. Se conservó el algoritmo original. Estos datos describen el experimento descartado y no la comparación del motor.

El nuevo objetivo p6_audit_ladder permite evaluar futuras variantes con 201 bloques de 4096 muestras tras 12 de calentamiento. Modo 0 sin resonancia, 1 corte fijo con resonancia, 2 barrido con resonancia y 3 barrido con resonancia máxima y drive variable.

## Reproducción

Compilar p6_audit_oversampling en ambas revisiones. Ejecutar en directorios de salida separados y comparar los pares de archivos con cmp. La salida de la matriz coincidió en las cuatro pasadas. La prueba de bancos cubrió las primeras 4096 muestras por canal de cada programa a 96 kHz y 8×.

```sh
build/p6_audit_oversampling matrix.f64 > matrix.csv
build/p6_audit_oversampling banks.f64 plugin/assets/presets/sequential_factory.syx plugin/assets/presets/sequential_omom.syx
build/p6_audit_ladder ladder.f64 > ladder.csv
```

| Audio idéntico antes y después | SHA-256 |
|---|---|
| 24 escenarios | ee21a28da82b4ca2b82d90f6f6c5572760f653fd9d46d19189eb4efad6420738 |
| 770 programas | ac20c0679b5a786d37909ad009c10cf226f02b01bc68110e4cea86c60d17f0f2 |

La prueba de regresión en test_main compara corte y salida de los dos filtros antes de decimar a 2×, 4× y 8× contra una voz a frecuencia interna. Incluye cambios de enrutamiento, presión, LFO, alimentación y Poly Mod.
