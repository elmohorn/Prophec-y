# Tensión y resolución · 5 de diciembre de 2026

Base 0057168. En Advanced Playback, TENSION controla el arpegiador independientemente de Motion y de las ocho puertas. Cero es el valor inicial y omite la transformación. Se añadió el parámetro automatizable arp_tension al final del listado. El formato de estado v10 guarda el valor en milésimas. Al leer v1–v9 se inicializa a cero. Las versiones antiguas rechazan estados v10. Conservar copias de proyectos antiguos antes de sobrescribirlos. SysEx de hardware permanece sin cambios.

![Editor HTML con puente JUCE simulado](Tension.png)

## Decisiones musicales

P6ArpHarmony evalúa 12 tonalidades mayores y 12 menores naturales. Al cambiar de acorde reconocido, pondera las notas de escala, las fundamentales candidatas, el bajo, la dominante séptima y la historia reciente. La evidencia anterior se multiplica por 0,65. Es una estimación y los empates se resuelven por orden interno. No hay selección manual de tonalidad.

En grupos de ocho ataques audibles se pueden sustituir los ataques pares, empezando por el octavo. La densidad varía de forma determinista durante 32 grupos. Se prioriza la proximidad melódica. A partir de 60 % se permite cromatismo al cerrar el grupo y desde 85 % también en las demás aproximaciones. Con una tríada estable y todas las puertas abiertas, 0, 25, 50, 75 y 100 % produjeron respectivamente 0, 32, 64, 96 y 128 sustituciones en 256 ataques.

La predicción usa una copia del patrón y de la puerta siguiente. Se conservan velocidad y tiempo. No se inicia una aproximación si la siguiente puerta está cerrada o el acorde no se reconoce. Si cambia el acorde durante la aproximación se elige una altura cercana del conjunto nuevo, admitiendo desplazamientos de octava. No hay anticipación de MIDI futuro. Si se interrumpe la frase puede quedar sin resolución. El contexto se reinicia al desactivar TENSION, cambiar el transporte ARP/SEQ, cargar un programa o enviar pánico. Se guarda la cantidad, no la posición de la frase. Freeze sigue controlando las variaciones de velocidad de Arp Character.

## Evidencia y reproducción

Compilar p6_arp_tension_render y ejecutar, por ejemplo, desde bash

    build/p6_arp_tension_render 0.5 > medium.f32 2> medium.csv
    ffmpeg -f f32le -ar 48000 -ac 2 -i medium.f32 medium.wav

Repetir con 0 y 1. La salida del motor puede superar el nivel nominal. Para la demo se aplicó una ganancia común a las tres tomas hasta un pico conjunto de 27000/32768. Cada toma dura 9 s. Se usa Dm7, G7/B, Cmaj7, Am7 y La final, a 120 BPM, corcheas, Beat Sync, 48 kHz y 2×. El CSV registra las notas observadas al final de cada paso. Los RMS lineales antes de ajustar ganancia fueron 0,1740, 0,1759 y 0,1742.

El render con cero coincidió byte por byte con la misma progresión en 0057168, omitiendo la llamada nueva. SHA-256 del estéreo float32 7a06b1538fcafcad96907391fb97894d82cebc1aa750db60d1b1fab55737bccf. Repetir al máximo también dio audio y notas idénticos entre ejecuciones. El control histórico arp_disabled_render conservó f37bf4184ec6663e.

El primer render detectó que el disparo aún usaba la altura original y la liberación usaba la transformada. Se corrigió y testSoundingTension verifica Do–Fa sostenido–Sol y liberación completa. Pasaron test_main, arp_character_test, arp_state_test, plugin_state_test, state_compatibility_test, control_contract_test y realtime_contract_test con g++ C++20 -O2. También pasaron webview_v3_integrity.py y webview_v3_browser.mjs en Chromium 133 con puente simulado.

Pendiente compilar JUCE y ejecutar plugin_ui_smoke, verificar automatización en DAW y evaluar musicalmente las frases. Próxima mejora posible: permitir fijar la tonalidad y mostrar el acorde estimado. Las rutas simultáneas ARP/SEQ siguen pendientes.
