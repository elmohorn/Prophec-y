# Play y duración del banco de fábrica

Base 2b46cbb. El importador PresetBankCodec asigna longitud 63 en bruto (64 pasos). El análisis recorre un ciclo del reproductor nativo por programa y contrasta el total de eventos con las velocidades de los siete bits bajos. Los pasos se numeran desde 1. Cero indica ausencia de eventos. No se interpreta el bit alto.

Los 500 programas disparan notas al inicio. En 446 hay pasos finales sin ataques nuevos. En 201 el último ataque ocurre como máximo en el paso 16, y en 19 como máximo en el 4. Esto mide eventos, no duración audible. Véase bank.csv.

## Reproducción controlada

Brassed Off (000), motor a 48 kHz y 2×, reloj interno a 120 BPM, semicorcheas, sin MIDI externo. render.csv mide RMS estéreo por segundo desde cero, antes del Master y del procesamiento adicional del plugin. Los valores positivos son niveles internos. No permiten deducir saturación en la salida final.

Con 64 pasos hay ataques en los cuatro primeros. Entre 5 y 8 segundos el RMS cae por debajo de −120 dBFS mientras el contador avanza. Al segundo 8 vuelve el patrón. Con longitud experimental de 4 pasos el ciclo dura medio segundo y mantiene la señal. Esto explica una pausa posterior al arranque. Un fallo desde el primer instante requiere diagnóstico separado.

Conservar los silencios y las sesiones existentes. Como siguiente mejora, indicar en la interfaz cuándo sigue corriendo el reloj sin nuevos ataques y permitir ajustar la longitud explícitamente. No inferir la duración musical solo del último ataque.

## Repetición desde la raíz

    cmake --build build --target p6_sequence_bank_audit
    build/p6_sequence_bank_audit plugin/assets/presets/sequential_factory.syx > bank.csv
    build/p6_sequence_bank_audit plugin/assets/presets/sequential_factory.syx --render-first > render.csv

Ajustar la ruta del ejecutable para generadores multiconfiguración. En esta pasada se compiló directamente con g++ C++20 y las fuentes de src. Solo se renderizó el primer programa. La ampliación de restore_interleaving_probe comprueba cambio de patrón con Play y Stop en el procesador JUCE con host detenido. Queda pendiente ejecutarla y validar en DAW.

## Implementación posterior en la interfaz

FIT muestra el último paso con ataque entre las seis pistas, incluyendo las que quedan fuera del ciclo. Solo al pulsarlo cambia LEN mediante el parámetro existente nrpn_0169. Puede acortar o ampliar el ciclo. No borra notas ni modifica el banco. Para recuperar pausas finales, ajustar LEN a la duración deseada y guardar el preset si corresponde. FIT no deduce compás, intención musical ni duración de las colas.

Con Play, NEXT +N cuenta pasos hasta el próximo ataque incluyendo la vuelta al inicio. NOTE indica un evento programado, sin medir audio. EMPTY indica ausencia de notas y OUTSIDE LOOP que todas están fuera del ciclo. La línea roja identifica la página en reproducción sin desplazar la edición. Los pasos atenuados siguen siendo editables.

Pasaron webview_v3_integrity.py y webview_v3_browser.mjs en Chromium 133 con puente JUCE simulado. Se verificaron ajuste entre pistas, recuperación de longitud desde el host, página de reproducción y patrón vacío. Las capturas Play.png y Fit.png usan el patrón de Brassed Off con posición simulada. Pendiente comprobar el binario y el cambio de preset en JUCE.
