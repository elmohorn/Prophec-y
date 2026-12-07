# Margen de salida de los presets · 7 de diciembre de 2026

La [auditoría inicial](../processor_8e20e10/README.md) detectó picos tardíos. Al ampliar la prueba, el peor caso fue Bat Cavern SH con Rotary **antes** de los efectos del programa. El primer cruce de escala completa ocurrió a los 2,11 s y el máximo a los 15,84 s a 48 kHz.

Se eligió la menor atenuación en pasos de medio dB que deja al menos 1 dB de margen en las configuraciones medidas. Se aplica por igual a ambos canales al final de la cadena. Así se mantiene la excitación de los efectos, el balance estéreo y la dinámica interna. Se comparte la rampa de 20 ms del Master al cambiar de preset. El Master de fábrica sigue en −29 dB. La calibración no añade latencia, compresión ni limitación.

| Programa | Atenuación fija | Peor pico anterior | Peor pico nuevo | Configuración del máximo |
|---|---:|---:|---:|---|
| Brainscanners | 1,5 dB | +0,257 dBTP | −1,243 dBTP | 96 kHz, Rotary al final |
| Bat Cavern SH | 3,5 dB | +2,356 dBTP | −1,144 dBTP | 48 kHz, Rotary al inicio |

## Qué cambia al abrir un proyecto

* Solo dos de los 770 programas incluidos llevan ajuste. Se identifica la colección, el banco, el programa y el nombre al construir la biblioteca. Las otras 768 entradas e Init mantienen ganancia unitaria adicional.
* Para ver el ajuste, deja el cursor sobre la fila del preset en WebView o sobre Load en el navegador nativo. La atenuación se conserva al editar y guardar una copia del programa, incluso si cambias los efectos o activas Auto Level.
* Una sesión previa conserva su ganancia al abrirse. Para adoptar la calibración, guarda las ediciones que quieras conservar y vuelve a elegir el programa de la biblioteca. La automatización del Master sigue siendo global.
* Los estados sin calibración siguen usando v11. Los que necesitan guardarla usan v12, que añade un byte en décimas de dB. Las versiones anteriores del plugin no leen v12. La importación y exportación SysEx conserva el formato del hardware y excluye este ajuste.

## Evidencia y alcance

[34 comparaciones estéreo](comparison.csv), cada una con dos renders de 60 segundos. Motor a 2×, notas MIDI 48, 52, 55, 60, 64 y 67 sostenidas a velocidad máxima, efectos originales y sin disparar ARP ni secuenciador. Rueda abajo para Brainscanners y arriba para Bat Cavern SH. A 48 kHz se probaron los seis Character en ambas posiciones y la ruta sin Character. Se añadieron casos con Auto Level y las rutas críticas a 44,1 y 96 kHz.

Los picos entre muestras se estimaron con interpolación 8× y FIR Kaiser de 1.025 coeficientes. Cada hot_frame es un instante en que al menos un canal alcanza magnitud 1. En coma flotante eso indica riesgo de recorte al convertir a rango fijo. El residuo en dB compara la energía del error con la del original después de compensar la atenuación en ambos canales. Se midió sobre el audio completo, con ganancia ya estable al iniciar el render.

Antes del ajuste, 8 de las 34 configuraciones alcanzaron escala completa en un total de 18.577 instantes. Después, ninguna la alcanzó. El mayor residuo relativo fue −133,21 dB, compatible con el redondeo de la salida float32.

Los valores de device 0–6 corresponden a ninguno, Tube, Plasma, Spring, Ferro, Neon y Rotary. La posición 0 va antes de los efectos y 1 después. El margen medido depende de las notas, duración, controles y Master. Otros ajustes todavía pueden superar 0 dBFS.

## Repetición

Desde la raíz, con NumPy y SciPy instalados, generar ambas tablas y comparar por las primeras ocho columnas. Para repetir la resta muestra a muestra, el ejecutable puede escribir directamente los dos archivos estéreo float32. El último argumento opcional selecciona la calibración de la biblioteca.

```sh
cmake -S . -B build-audit -DCMAKE_BUILD_TYPE=Release
cmake --build build-audit --target p6_audit_bank_render
r=build-audit/p6_audit_bank_render
python tools/audit_bank_levels.py "$r" original --headroom-only
python tools/audit_bank_levels.py "$r" calibrated --headroom-only --factory-trims
"$r" plugin/assets/presets/sequential_omom.syx 269 48000 60 6 0 before.f32 1 0
"$r" plugin/assets/presets/sequential_omom.syx 269 48000 60 6 0 after.f32 1 0 sequential-omom
```
