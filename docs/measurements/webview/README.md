# Rendimiento del editor WebView · 8 de diciembre de 2026

Comparación con `eaa68a2`. El cambio mantiene la actualización a 20 Hz, la resolución de los lienzos y los controles. El motor de audio permanece intacto.

## Resultados

Promedios de dos pasadas, en orden directo e inverso. El tiempo del manejador mide la ejecución síncrona de los receptores JavaScript por evento. La ocupación mide el tiempo de tareas del hilo principal del navegador durante el intervalo completo. Incluye trabajo posterior de estilos y composición en ese hilo.

| Escenario | Manejador antes → después, µs | Hilo principal antes → después | JSON antes → después, bytes |
|---|---:|---:|---:|
| Cerrado, silencio | 375 → 106 | 7,14 → 0,95 % | 434 → 173 |
| Cerrado, con señal | 325 → 113 | 11,12 → 10,28 % | 1331 → 277 |
| Tube | 439 → 321 | 15,15 → 15,18 % | 1331 → 596 |
| Plasma | 582 → 458 | 15,50 → 16,05 % | 1331 → 596 |
| Spring | 464 → 388 | 15,77 → 15,64 % | 1331 → 596 |
| Ferro | 757 → 606 | 16,25 → 16,75 % | 1331 → 596 |
| Neon | 591 → 455 | 19,68 → 19,26 % | 1331 → 1276 |
| Rotary | 1209 → 966 | 17,10 → 14,46 % | 1331 → 651 |

[Antes](before.csv) y [después](after.csv). El p95 entre callbacks de animación se mantuvo entre 16,7 y 16,8 ms. Con señal y el panel cerrado, las mutaciones observadas en Character bajaron de 240 a cero por cada 60 eventos. En silencio también desaparecieron las 360 mutaciones de la pantalla principal. El ahorro más claro se da en reposo. Tube, Plasma y Ferro muestran ocupaciones parecidas o ligeramente mayores pese a ejecutar menos JavaScript. Dos pasadas son insuficientes para interpretar diferencias pequeñas.

Rotary sigue teniendo el manejador más caro. Neon ocupa más tiempo total del hilo principal. Antes de modificar su brillo o resolución conviene medir las capas y la pintura en WebView2 dentro del DAW.

## Cambios

* JUCE reutiliza los enlaces a parámetros durante la vida del editor y crea el mensaje de parámetros solo si hay cambios. Sigue enviando el estado completo al inicializar o restaurar la vista.
* La apertura de Character se comunica junto con el tamaño solicitado, incluso si el host mantiene las dimensiones. Con el panel cerrado se omite la telemetría específica de efectos. Siguen disponibles los medidores, avisos de saturación, MIDI y posición de reproducción. La selección y el bypass son independientes de la visibilidad.
* Solo Neon activo recibe las 32 muestras de la traza. Solo Rotary recibe los ángulos. El navegador ignora paquetes visuales tardíos cuando se cierra el panel y evita reescribir etiquetas y LED sin cambios.
* Rotary reutiliza un fotograma idéntico y omite los 12.958 píxeles sin transmisión del mapa de 240 × 240. Neon evita repintar un osciloscopio ya vacío. Se compararon los [hashes RGBA](frames.sha256.txt) de 12 fotogramas activos de cada lienzo. Los 24 coincidieron. Esto comprueba el contenido de los lienzos para esas entradas, sin cubrir toda la composición CSS.

## Alcance y reproducción

Chromium 141.0.7390.0 sin ventana en Linux, Playwright Core 1.55.0, 2100 × 1000. La sonda abre el HTML del plugin e inyecta el mismo script de Character que JUCE. Simula el puente y envía 60 eventos por escena a intervalos solicitados de 50 ms, tras calentamiento. La columna JSON estima el tamaño del contenido sintético en ASCII antes de encapsularlo. La precisión numérica y el transporte real de JUCE pueden variar. No se midieron el coste nativo del temporizador, el proceso GPU, la CPU total del VST ni los cortes de audio con varias instancias.

Ejecutar desde la raíz con Chrome instalado, o indicar el ejecutable Chromium mediante la variable CHROME. Para comparar la revisión anterior, ejecutar la misma sonda desde una copia de sus archivos web.

```sh
npm install --no-save --no-package-lock playwright-core@1.55.0
python tests/webview_v3_integrity.py
node tests/webview_v3_browser.mjs
probe="$PWD/tools/audit_webview.mjs"
old=$(mktemp -d)
git archive eaa68a2 plugin/ui/web | tar -x -C "$old"
(cd "$old" && node "$probe" --legacy) > before.csv
node "$probe" > after.csv
(cd "$old" && node "$probe" --pixels) > before.frames
node "$probe" --pixels > after.frames
cmp before.frames after.frames
```
