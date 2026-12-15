# Aceptación de Prophec-Y 0.20

El [plan maestro](PLAN_TRABAJO_ACTUAL.md) define las prioridades vigentes. La [alfa b7a1ae2](measurements/editor_load/README.md) pasó las pruebas automáticas en Windows. Usar la [planilla](#planilla-de-aceptación-en-daw) para registrar el binario probado en LUNA. Las referencias y propuestas del 8 de diciembre son históricas.

## Revisión histórica de main

Revisión del 8 de diciembre de 2026 sobre [main en 527790c](https://github.com/elmohorn/Prophec-y/commit/527790cce8f5a85a58a265d094f23cd904a9ef1f). **Apto para probar en el DAW. Sigue en desarrollo.** Esta revisión ordena la evidencia existente y propone cómo cerrar el hito. No se repitieron las mediciones ni se publicó una versión estable.

**Actualización posterior a la revisión.** Se implementó el punto 1 de restauración para las sesiones nuevas. Ver [compatibilidad y pruebas](ESTADO_RAMA_SONIDO_Y_CHARACTER.md). El binario de referencia de abajo es anterior al cambio. Para validar la restauración usa una compilación posterior que lo incluya. La [auditoría de controles](AUDITORIA_CONTROLES_WEBVIEW.md) cubre el punto 2 de WebView. El [Swing ternario](measurements/swing/README.md) también está implementado.

### Binario histórico

El [VST3 Windows con WebView2](https://github.com/elmohorn/Prophec-y/actions/runs/47987207124/artifacts/16135688905) corresponde a esa revisión. Para instalarlo, sigue el [README](../README.md). Actions informa el SHA-256 del ZIP `a69af239f00c78501ec93b645ebb4a765311073764d509d7b985998698d5fb95` y vencimiento el 8 de marzo de 2027. Si caduca, registra el nuevo paquete y su hash.

Pasaron [WebView Windows](https://github.com/elmohorn/Prophec-y/actions/runs/47987207124) y [plugin-ci](https://github.com/elmohorn/Prophec-y/actions/runs/47987207188). Entre ambos cubren regresiones del navegador, restauración del procesador, pruebas nativas Windows/Linux, sanitizadores en Linux y pluginval en nivel 10. La búsqueda en GitHub no devolvió issues ni PR abiertos. La [bitácora](ESTADO_RAMA_SONIDO_Y_CHARACTER.md) conserva pendientes que no figuran allí.

### Propuestas del 8 de diciembre

Orden recomendado antes de congelar el binario de prueba.

1. **Recuperar el preset al reabrir el proyecto.** El [procesador](../plugin/PluginProcessor.cpp) restaura el sonido y llama a `adoptPreset` con ID vacío. Se pierde la referencia de biblioteca para señalar ediciones. Probar original, editado, copia de usuario, nombres repetidos y entrada borrada. Conservar el audio guardado incluso si cambió el banco. Recuperar selección y marca de edición cuando la referencia sea inequívoca. Mantener lectura de sesiones antiguas y comprobar niveles v11/v12.
2. **Revisar los controles visibles.** Para cada control registrar en la [matriz](PROPHET6_PARITY_MATRIX.md) su parámetro o acción, efecto observable, automatización y persistencia cuando correspondan. Probar también teclado, edición precisa, FX estándar, Init y el editor de diagnóstico. Corregir o identificar cualquier opción inactiva. El selector Swing conserva los valores originales. Queda verificar la sincronización en el DAW.
3. **Medir dónde se consume el tiempo a 96 kHz.** Repetir la carga modulada con seis voces y bloques de 64. Separar motor, modulación y efectos. Registrar percentil 99, máximo y bloques tardíos frente al plazo de 667 µs. Comparar audio y coste con la referencia antes de integrar optimizaciones. Recomendar 2× para esa carga mientras se verifica el plugin completo. Evitar cambios silenciosos del factor elegido.
4. **Preparar un candidato reproducible desde main.** La etapa de publicación de [plugin-ci](../.github/workflows/plugin-ci.yml) sigue condicionada a `v0.20-ui` y empaqueta variantes nativas. El [flujo histórico](../.github/workflows/publish-validated-checkpoints.yml) usa revisiones prefijadas. Preparar un borrador manual que exija ambas CI verdes para el mismo commit, descargue los artefactos ya probados, compruebe hashes y falle si falta alguno. Identificar Windows WebView2 como descarga principal y las variantes nativas por separado. Incluir versión visible, commit, hashes, instalación, compatibilidad v12 y límites conocidos. Probar instalación limpia. Publicar solo tras validar ese paquete.

### Mediciones de esa revisión

| Área | Resultado y límite |
|---|---|
| [Clics y latencia](measurements/processor_8e20e10/README.md) | En 192 comparaciones de reasignación, el salto máximo bajó 15,8 o 22,2 dB según el cambio de velocidad. Los 42 impulsos de Character alcanzaron el pico en la muestra 71. Falta comprobar compensación del host y escuchar transiciones. |
| [Margen de salida](measurements/factory_headroom/README.md) | En 34 pruebas de 60 s el peor pico tras calibrar fue −1,144 dBTP. Brainscanners baja 1,5 dB y Bat Cavern SH baja 3,5 dB al cargarlos de biblioteca. Son ajustes fijos. Otros ajustes de Master, acordes o cadenas pueden superar ese margen. |
| [Sobremuestreo](measurements/oversampling/README.md) | En Windows a 96 kHz con modulación intensa hubo 0 de 900 bloques tardíos a 2× y 900 de 900 tanto a 4× como a 8×. La comparación de 770 programas en Linux cubre ataques. |
| [Editor](measurements/webview/README.md) | Los 24 fotogramas comparados de Neon y Rotary coinciden. La prueba en Chromium simula el puente. Queda medir WebView2 real, pintura y GPU. |
| [Secuenciador](measurements/sequence_bank/README.md) y [arpegiador](measurements/arp_phrase/README.md) | Hay seis pistas de hasta 64 pasos y cuatro estilos de arpegio. La [prueba de restauración](../tests/restore_interleaving_probe.cpp) verifica que al cambiar de preset durante Play se reinicia el patrón en el paso inicial y sigue avanzando. Si estaba detenido sigue detenido. |

## Planilla de aceptación en DAW

Registrar el SHA y el hash del binario que se evalúa en cada sesión. Copiar la tabla por sesión. Anotar commit, hash, DAW y versión, sistema, CPU/GPU, interfaz, controlador, frecuencia, bloque, sobremuestreo e instancias. Empezar en Windows con LUNA a 48 kHz, 128 muestras y 2×. Para cada fallo adjuntar preset, MIDI o proyecto mínimo, instante y resultado observado.

| Prueba | Criterio para aprobar | Resultado y evidencia |
|---|---|---|
| Guardar y reabrir | Comparar render, selección y automatización antes y después. Incluir sesión antigua, copia calibrada y biblioteca ausente. Master global y ajustes guardados deben sobrevivir. Verificar también salir de un preset editado y volver sin guardar. | Pendiente |
| MIDI y transporte | Con FA-08 o MIDI reproducible probar canales, bend en ambos sentidos y centro, CC 1/7/64/121/123, HOLD y liberación. Probar Play con host detenido, tempo, salto, bucle y cambio de preset. Automatizar tensión desde cero. Sin notas colgadas ni parada inesperada. | Pendiente |
| Escucha y picos | Church Organ AB con tres notas, MW HP Trip CM con modulación y séptima nota fuerte/suave con pedal. Comparar con y sin Character a volumen igualado. Registrar clics, silencio inesperado y dBTP. Repetir los dos calibrados durante 60 s con los ajustes de referencia. | Pendiente |
| Compensación | Exportar el mismo MIDI con y sin compensación cuando el host lo permita. Comparar con la referencia temporal del procesador a igual frecuencia y factor. Registrar desfase en muestras y comprobar bypass. Separar ataque, retardo declarado y latencia de interfaz. | Pendiente |
| Editor y efectos | Abrir, cerrar, reabrir y desplegar Advanced. Verificar tamaño, automatización, Auto Level, cola de Spring al cambiar ruta, reacción de Neon y Spring, y Rotary estéreo visible y detenido con Mix en cero. | Pendiente |
| Carga | Repetir con una y cuatro instancias, editor cerrado y abierto en Neon y Rotary. Medir CPU, GPU y cortes. Añadir 96 kHz/64 a 2× y registrar 4×/8× por separado como estrés. Documentar qué configuraciones funcionan sin cortes. | Pendiente |

## Propuesta histórica de cierre

Cerrar 0.20 cuando haya trazabilidad de los controles, pruebas de restauración, paquete identificable y resultados de DAW sin pérdidas de estado, bloqueos, notas colgadas ni cortes reproducibles en la configuración recomendada. Si cambia el binario, repetir las pruebas afectadas y registrar el nuevo hash. Mantener la matriz amplia de hosts Windows/Linux, sesiones prolongadas y revisión de distribución para la beta 0.21.

El [plan original](V0_20_UI_PLAN.md) incluye comparación A/B. Antes de cerrar, demostrar el recorrido Init, edición, comparación y vuelta sin pérdida, o registrar explícitamente el aplazamiento de A/B. Verificar también navegación, importación y exportación SysEx con conservación de los 1024 bytes del programa, incluidos campos desconocidos.

Propongo dejar para después el escalado, Studio/Inspector, filtros adicionales y deshacer avanzado de la [revisión de producto](V0_20_PRODUCT_REVIEW.md). También la combinación bidireccional Seq/Arp, porque el [planificador](../src/P6PerformanceScheduler.cpp) hoy da prioridad a la secuencia y combinar ambos cambia el comportamiento musical. Mantener aparte SysEx en vivo, salida MIDI generada y comparaciones con hardware. Estos aplazamientos son propuestas y no cierran las tareas.
