# Prophec-Y · Rendimiento, latencia, transitorios y niveles

Medición sobre `8e20e10`. Pasaron [WebView](https://github.com/elmohorn/Prophec-y/actions/runs/47697490580) y [plugin-ci](https://github.com/elmohorn/Prophec-y/actions/runs/47697490572). La medición original precede a las dos correcciones que se describen a continuación.

## Actualización del 7 de diciembre · Reasignación de voces

Si la envolvente de amplitud sigue abierta al recibir una nota, la velocidad que controla el VCA converge al nuevo valor con una constante de tiempo de 3 ms a la frecuencia interna. La transición también se aplica en legato. Una envolvente a cero adopta el valor de inmediato, incluso al reiniciar el ataque desde cero. El filtro sigue recibiendo la velocidad original. No se añade retardo a la señal.

La ejecución integrada de `p6_audit_voice_edges` reprodujo las 192 filas de [la prueba de suavizado](voices_trial.csv) con la precisión del CSV. Comparación con [la referencia](voices.csv) a 44,1, 48 y 96 kHz, 2× y ocho fases por caso. Se mide el mayor salto absoluto entre dos muestras consecutivas durante 20 ms.

| Cambio | Antes | Integrado | Reducción del máximo |
|---|---:|---:|---:|
| Fuerte a suave, también con pedal | 0,008128 | 0,001319 | 15,8 dB |
| Suave a fuerte | 0,007936 | 0,000613 | 22,2 dB |

Los 120 controles conservaron sus resultados con voz libre, igual velocidad, sensibilidad desactivada, CC7 y volumen de programa. Las pruebas del motor cubren la séptima nota, legato, cambios rápidos, ataques desde cero y la primera nota después de All Sound Off. Queda escuchar el fraseo con presets sensibles a velocidad. Estos valores miden discontinuidades y no descartan otros orígenes de clics.

## Actualización del 7 de diciembre · Optical Spring integrado

Al mover el mismo Spring activo entre el inicio y el final de la cadena, se conserva el estado del resorte y de Auto Level. Una curva suave atenúa la excitación en ambos lados del cambio. Así se evita inyectar un escalón en la dispersión. El fundido general de ruta sigue pasando brevemente por cero mientras se rellena el retardo. Después reaparece la cola que estaba sonando. Cambiar de dispositivo sigue reiniciando el efecto.

[Resultados integrados](spring_integrated.csv). Máxima segunda diferencia en ocho fases de una senoide de 110 Hz, medida en la salida izquierda durante los primeros 50 ms. La reducción expresa la relación entre máximos frente a la versión original. No mide sonoridad percibida.

| Hz | Original | Ensayo de 3 ms | Integrado | Reducción |
|---|---:|---:|---:|---:|
| 44100 | 0.0308947 | 0.0077357 | 0.0002060 | 43.5 dB |
| 48000 | 0.0331333 | 0.0074809 | 0.0001635 | 46.1 dB |
| 96000 | 0.0414993 | 0.0046748 | 0.0000603 | 56.8 dB |

Las otras 840 transiciones y los 42 impulsos reprodujeron los valores publicados. La prueba de regresión mueve Spring en ambos sentidos, invierte la polaridad de la fuente al cambiar de posición y verifica el límite de transitorio sin asignaciones dinámicas. En silencio de entrada, desde los 25 ms hasta los 125 ms, ambos canales de la cola coinciden muestra a muestra con un Spring sin cambio de posición. Falta escucha en DAW con efectos antes y después.

El resto del informe describe la medición original. El parche experimental es histórico y solo se debe ensayar sobre la revisión de auditoría `1d6083d`.

## Diagnóstico original

**Prioridad recomendada.** Corregir primero el salto de velocidad al reasignar voces y comprobar el ataque y el legato. Después ajustar los casos de exceso de nivel y la transición de Spring. Mantener 2× para tocar mientras se perfila 96 kHz. Falta medir con el editor abierto, varias instancias y el controlador de audio del DAW.

## Rendimiento del procesador

[Windows Release, JUCE WebView](https://github.com/elmohorn/Prophec-y/actions/runs/47735939220), editor cerrado, Init, seis notas sostenidas, velocidad 0,9. Tras unos 250 ms se midieron 600 llamadas a processBlock por configuración. El presupuesto es la duración del bloque. El p99 es el tiempo de la llamada 594 al ordenar de menor a mayor. Incluye interrupciones del sistema. Superar el presupuesto indica riesgo de cortes. La máquina virtual y el procesamiento fuera de línea limitan la extrapolación.

| Modo | Configuraciones | Mediana del p99 como porcentaje del presupuesto | Bloques fuera de plazo |
|---|---:|---:|---:|
| 1× | 9 | 17,4 % | 0 / 5.400 |
| 2× | 105 | 25,1 % | 28 / 63.000 |
| 4× | 9 | 48,8 % | 548 / 5.400 |
| 8× | 9 | 93,1 % | 1.814 / 5.400 |

[Datos por bloque y efecto](performance.csv). A 2× se probaron 32–512 muestras y todos los efectos. Los demás modos cubren 64 muestras sin Character, con Tube y con Rotary. A 44,1 y 48 kHz, 2× cumplió todos los plazos y el peor p99 fue 32 %. A 96 kHz, Plasma con 512 muestras concentró 22 de los 28 retrasos de 2×. Conviene repetir ese caso para aislar la carga del sistema. A 96 kHz y 64 muestras, Tube a 4× se atrasó 546 veces y a 8× las tres variantes se atrasaron en los 1.800 bloques.

## Latencia

Los [42 impulsos](impulse.csv) de Character, con y sin bypass, alcanzaron el máximo en la muestra **71**, igual al valor declarado. Equivale a 1,61 / 1,48 / 0,74 ms a 44,1 / 48 / 96 kHz. Puede haber respuesta antes del máximo.

En [12 ataques MIDI](onset.csv), Init sin Character, nota 60 en la muestra 17, se descontó ese desplazamiento. El canal izquierdo superó 1e−9 tras 71–72 muestras y −80 dBFS tras 71–93. El umbral depende del ataque y del filtrado del sobremuestreo. Mantendría la compensación actual hasta medir la alineación de fase del motor completo. La latencia de interfaz y del host queda fuera.

## Candidatos a clic

* **Séptima nota.** En [192 comparaciones](voices.csv) con señal de control idéntica antes del evento se midió el mayor salto entre muestras del canal izquierdo durante 20 ms. Con seis voces ocupadas, cambiar de velocidad 1 a 0,1 produjo un salto de 0,00813. [Suavizar la velocidad del VCA](voices_trial.csv) lo redujo a 0,00132 (15,8 dB). En sentido inverso bajó de 0,00794 a 0,00061 (22,2 dB). También se probaron pedal, voz libre, igual velocidad, sensibilidad desactivada y volumen. Verificar legato, ataque y pedal en presets reales antes de incorporar el cambio.
* **Optical Spring.** Entre [864 transiciones](edges.csv), mover Spring de después a antes de los efectos provocó un transitorio retardado. La ruta baja y recupera ganancia y llega a cero durante 72 muestras. Una [rampa experimental](spring_trial.csv) de 3 ms a la entrada tras el reinicio redujo la peor segunda diferencia de 0,04150 a 0,00774. Queda evaluar la interrupción de la cola. Se usó una senoide de 110 Hz en ocho fases y ventanas de 50 ms antes del Master. Las acciones 1–6 son bypass, posición, mezcla, salida, primer control y Auto Level.
* **Procesador completo.** En [84 pares](events.csv) con Tube y una nota sostenida, el error previo fue cero. Las acciones 1–7 son Master a −45 dB, CC7 a cero, bypass, Rotary, recargar Init, posición y añadir una nota. Se informa el salto máximo estéreo y el mayor cambio de pendiente respecto del control en 50 ms. La cola corresponde a los últimos 40 ms. Una diferencia grande también puede corresponder a la propia señal musical.

Las dos intervenciones están en [un parche experimental](trials.patch). Las métricas permiten repetir la comparación. Falta validar audibilidad y efectos secundarios.

## Niveles de salida

Se renderizaron 500 programas de fábrica y 270 OMOM a 48 kHz, 2×, Master de fábrica a −29 dB, notas MIDI 48, 52, 55, 60, 64 y 67 a máxima velocidad. Se usó el motor directamente, con efectos del programa y sin disparar ARP ni secuenciador. Los índices empiezan en cero. Dispositivos 0–6 corresponden a ninguno, Tube, Plasma, Spring, Ferro, Neon y Rotary. Posición 1 coloca Character al final.

En dos segundos el máximo estimado fue −5,24 dBTP [sin rueda](banks.csv) y −3,22 [con rueda al máximo](wheel.csv). En [104 pruebas de ocho segundos](extended.csv) con los ocho programas de mayor pico sin rueda, el máximo fue −0,80. En el [seguimiento](followup.csv), Church Organ AB y MW HP Trip CM dieron señal. Queda comprobar la distorsión y el comportamiento MIDI descritos en el DAW.

**Sostener el acorde cambia el diagnóstico.** Resultados seleccionados de [60 segundos](sustained.csv) a 48 kHz, en dBTP estimados.

| Programa | Sin Character | Rotary al final | Rotary al final con Auto Level |
|---|---:|---:|---:|
| Brainscanners, rueda abajo | −1,53 | +0,17 | −0,26 |
| Bat Cavern SH, rueda arriba | +0,23 | +0,88 | −1,92 |

Brainscanners con Rotary superó cero también a 44,1 y 96 kHz. Bat Cavern sin Character cruzó el límite recién a los 36,56 s. La salida flotante puede conservar esos picos, pero una conversión a rango fijo puede recortarlos. Revisar la ganancia de esos programas y Rotary antes de bajar todo el instrumento. Auto Level ayudó en estos casos y no garantiza un techo.

Interpolación 8× con SciPy. En la búsqueda corta se usó el filtro predeterminado y en 60 s un FIR Kaiser de 1.025 coeficientes con solapamiento. Son estimaciones. hot_frames cuenta instantes con alguna muestra de magnitud ≥1. Los once casos largos son dirigidos y no acotan el máximo de toda la biblioteca.

## Reproducción

Desde la raíz, con CMake, C++20, Python, NumPy y SciPy. Usar un directorio nuevo para conservar los datos publicados.

```sh
cmake -S . -B build-audit -DCMAKE_BUILD_TYPE=Release
cmake --build build-audit --target p6_audit_bank_render p6_audit_character_edges p6_audit_voice_edges
build-audit/p6_audit_voice_edges > voices-new.csv
build-audit/p6_audit_character_edges > character-new.csv
python tools/audit_bank_levels.py build-audit/p6_audit_bank_render results --workers 2
```

Separar IMPULSE y EDGE por el primer campo. Para repetir los ensayos A/B en una copia independiente de esta revisión, aplicar `git apply --unidiff-zero docs/measurements/processor_8e20e10/trials.patch`, recompilar y comparar voces y EDGE del dispositivo 3, acción 2.

Para JUCE, usar la configuración Windows WebView del proyecto con P6_BUILD_PLUGIN y P6_BUILD_UI_SMOKE activados. Compilar el objetivo P6ProcessorAudit en Release y ejecutar su binario. Separar PERF, EVENT y ONSET, quitar el primer campo y usar los encabezados de las tablas publicadas. Los tiempos dependen del equipo.
