# Telemetría de Analog y Character FX · 14 de diciembre de 2026

La alfa 7b01b26 enviaba ambos grupos de datos al abrir cualquiera de los dos paneles. El editor ahora informa del modo incluso al cambiar de panel sin alterar las dimensiones. El puente envía los datos del panel visible y mantiene los medidores principales. Los eventos de FX en tránsito se descartan en Analog. No se modifica el procesador de audio.

| Panel visible | Señal simulada | Bytes por evento antes → después | Mutaciones del panel por 60 eventos antes → después |
|---|---|---:|---:|
| Analog | Neon activo | 1466 → 466 | 720 → 509 |
| Analog | Reposo | 378 → 233 | 60 → 0 |
| Character FX | Neon activo | 1466 → 1276 | 180 → 180 |
| Character FX | Rotary activo | 840 → 651 | 300 → 300 |
| Ninguno | Con señal | 277 → 277 | 0 → 0 |

En Analog con señal, el tiempo medio del manejador bajó de 523 a 246 µs. La CPU del hilo principal pasó de 38,4 % a 39,1 % de un núcleo. No se demuestra una reducción de CPU global. Las dos series se solaparon parcialmente con otras pruebas de navegador en un entorno compartido. Conviene repetir los tiempos en una máquina dedicada.

## Reproducción

Con playwright-core y Chrome instalados, ejecutar desde la raíz. Para otro Chromium, definir CHROME con la ruta del ejecutable. Para la referencia usar el script actualizado en un checkout de 7b01b26.

```sh
node tools/audit_webview.mjs --combined > before.csv
node tools/audit_webview.mjs > after.csv
node tools/audit_webview.mjs --pixels
```

[Antes](before.csv) y [después](after.csv) contienen dos pasadas en orden inverso entre sí, 60 eventos a 20 Hz por escena, Chromium 140.0.7339.0 sin ventana en Linux. El puente JUCE se simula. Los tamaños indican JSON de prueba en ASCII. La columna thread_cpu_pct usa el incremento de ThreadTime dividido por tiempo transcurrido. task_pct incluye el tiempo de las tareas del hilo principal, incluso esperas. El p95 mide intervalos entre callbacks de animación.

El escenario closed mantiene abierto el editor principal y cierra el panel lateral. Quedan pendientes el costo de la GPU, WebView2 con el editor completo abierto y cerrado y la reproducción real en DAW. La prueba de píxeles comprueba cuadros no vacíos de Neon y Rotary. La prueba integral local requirió simular la entrada en campos numéricos porque Chromium ignoró fill incluso en un campo aislado. El test de CI conserva la interacción original.
