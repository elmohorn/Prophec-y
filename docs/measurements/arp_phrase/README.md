# Fraseo del arpegiador · 5 de diciembre de 2026

Base `1b93595`. [Primera implementación de TENSION](../arp_tension/README.md).

![Advanced en Chromium con puente JUCE simulado](Phrase.png)

Con TENSION en cero se omite la transformación. Original conserva el algoritmo anterior. Para oír el arco de frase, seleccionar uno de los tres estilos nuevos.

| Estilo | Comportamiento |
| --- | --- |
| Flow | Aproximaciones diatónicas y acentos suaves |
| Pulse | Acentos rítmicos y saltos de octava |
| Noir | Aproximaciones cromáticas que alternan la dirección |

KEY permite estimación automática o fijar una de 24 tonalidades mayores y menores. PHRASE agrupa 2, 4 u 8 compases de cuatro negras. Las puertas cerradas consumen tiempo. La tensión crece hasta tres cuartos de la frase y luego baja. En el último cuarto, con TENSION desde 25 %, el cierre favorece la tónica si está en el acorde y en su defecto el bajo. Una resolución pendiente tiene prioridad.

Los proyectos anteriores cargan Original, Auto y 4 compases. El estado v11 guarda los controles. Conservar una copia antes de guardar si se prevé volver a una versión anterior, que no podrá leer v11.

## Reproducción

Compilar p6_arp_tension_render y ejecutar desde la raíz, ajustando la ruta del binario si corresponde.

    for s in 0 1 2 3; do
        build/p6_arp_tension_render 1 "$s" 1 1 > "$s.f32" 2> "$s.csv"
        ffmpeg -f f32le -ar 48000 -ac 2 -i "$s.f32" "$s.wav"
    done

Orden Original, Flow, Pulse y Noir. Cada toma dura 9 s. Dm7, G7/B, Cmaj7, Am7 y La final a 120 BPM, 48 kHz y 2×. Tensión máxima, Do mayor, cuatro compases. La comparación distribuida iguala RMS entre tomas. [Notas por paso](notes.csv). El CSV permite revisar alturas, pero los acentos se comprueban en el audio.

Pasaron test_main, arp_character_test, arp_state_test, plugin_state_test, state_compatibility_test, control_contract_test y realtime_contract_test. arp_disabled_render conserva f37bf4184ec6663e. Se verificaron integridad HTML e interacción en Chromium con puente simulado. Queda validar automatización, reapertura y transporte en DAW, en particular al saltar dentro de una frase y al usar otros compases.
