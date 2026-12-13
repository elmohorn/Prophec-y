# Analog Behavior · alfa 3 para WebView

La rama alpha/analog-behavior parte de 3645c90. El módulo se abre con ANALOG y actúa dentro de las seis voces antes de los efectos. Su encendido es independiente del selector de Tube, Spring, Rotary, Plasma, Ferro y Neon. El selector PRE/POST de esos efectos no mueve este módulo.

| Control | Valor inicial | Respuesta |
| --- | --- | --- |
| On | Apagado | Entrada y salida suavizadas con constante de 10 ms |
| Drift | 35 % | Deriva térmica común e individual, hasta ±4 cents al máximo |
| Coupling | 75 % | Cuánto influyen las otras voces sobre la que ya está sonando |
| Sag | 50 % | Caída de alimentación, con constante de 80 ms |
| Recovery | 500 ms | Recuperación ajustable entre 100 y 900 ms |
| Warmth | 25 % | Saturación asimétrica antes del HPF y hasta 12 % extra de drive en la realimentación del LPF |

## Edición y medidor

ANALOG y CHARACTER FX alternan dos vistas del mismo lateral. Repetir el botón cierra el panel. El subrayado indica la vista y los LED indican los procesos activos. Los cinco controles de Analog están siempre visibles. Advanced queda en los efectos. Voice Drift indica las voces activas y la media de deriva de los dos osciladores de cada voz, descontando Sag. Las lecturas salen del motor al final de cada bloque. Ambas vistas comparten altura y solicitan 2040 px de ancho total. Ambos siguen siendo editables con Sag en cero y sus indicadores se atenúan. El OLED muestra los cambios manuales en porcentaje o milisegundos. La restauración desde el host no dispara esa vista.

La aguja Supply muestra la alimentación disponible en la voz con mayor caída. El extremo derecho representa reposo. El izquierdo representa la caída máxima de 1,5 unidades internas. Cada bloque publica una lectura en el mismo mensaje que los efectos, incluso con el efecto seleccionado apagado. Es una escala relativa del modelo, sin equivalencia en voltios.

## Modelo y procedencia

La referencia fue [SappSynth, SynthEngine.cpp](https://github.com/localteampartners/sappsynth/blob/9d082c5c819489173cc80ee7e5e427688dbeeb55/source/engine/SynthEngine.cpp#L288-L305). Se implementó el modelo de manera independiente. No se incorporó código externo.

La demanda suma las envolventes de amplitud previas a la muestra actual, con su profundidad y la velocidad cuando corresponde. Se divide por seis. Cada voz interpola entre su propia contribución filtrada y el estado común. Hasta el 50 % de Sag se conserva la curva de afinación y corte. La mitad superior añade profundidad progresivamente. Con carga, Coupling y Sag máximos, la afinación baja 4,5 cents, el corte del LPF baja 2,16 semitonos y el drive aumenta 21 % antes de Warmth. Los coeficientes usan la frecuencia del host. Sin latencia adicional ni reservas dinámicas en el modelo.

Slop sigue usando el algoritmo original. Drift combina 35 % de movimiento compartido (objetivo cada 4 s, constante de 2,8 s) y 65 % por oscilador (objetivo cada segundo, constante de 0,85 s). Warmth procesa la entrada a la frecuencia interna de cada voz antes del HPF, que atenúa la componente continua. La compensación es fija y depende del punto de trabajo. No hay normalización dinámica.

Los ajustes por defecto conservan los bytes v11/v12. Las ediciones usan v13 y requieren esta alfa o una versión compatible para recuperarlas. Los archivos anteriores y la importación SysEx dejan el módulo apagado. No hay cambios al payload Prophet-6.

## Validación y escucha

En Linux se comparó el motor original y la alfa apagada con una nota sostenida, cinco notas superpuestas y sus liberaciones, durante medio segundo por combinación a 44,1, 48 y 96 kHz con 1x, 2x, 4x y 8x. Las 752 400 muestras individuales de ambos canales coincidieron bit a bit. La comparación parte de motores recién preparados. Tras activar y desactivar el módulo durante una nota, las fases ya han evolucionado de manera diferente.

La prueba de regresión del motor comprueba que Warmth produce un cambio de forma de onda incluso sin resonancia, descontando la ganancia lineal. En un render a 48 kHz y 2x con cutoff 90, sustain 1, release 40 ms y Drift y Sag en cero, el cambio de Warmth de 0 a 100 % produjo las siguientes diferencias en el canal izquierdo. La nota MIDI 48 dura tres segundos y se añaden 55, 60, 64, 67 y 71 durante el segundo central.

| Resonancia | RMS de la diferencia respecto de la señal inicial | Cambio de nivel RMS |
| --- | --- | --- |
| 0 % | −21,32 dB | −0,43 dB |
| 38 % | −19,44 dB | −0,54 dB |
| 80 % | −17,94 dB | −0,69 dB |

Con el módulo completo en sus ajustes iniciales, el mayor aumento RMS por tramo de un segundo en estas pruebas fue de 1,36 dB frente al bypass (1,76 dB en la alfa anterior). El pico del render a 38 % de resonancia subió 1,12 dB respecto al bypass. Estas medidas corresponden al motor antes de la etapa de salida del plugin y no garantizan el margen de todos los presets.

Para aislar la respuesta en el DAW, usar un sonido sostenido con LPF parcialmente cerrado. Poner Drift y Warmth en cero y Sag al máximo. Mantener una nota y añadir cinco. Comparar Coupling al mínimo y al máximo. Soltar las cinco notas y alternar Recovery entre sus extremos. Probar después con ajustes iniciales y guardar y reabrir la sesión. Quedan pendientes la escucha y la medición de CPU en el host de destino.

La comparación se puede repetir con `python3 tools/compare_analog_bypass.py` en Linux con g++ y el commit de referencia disponible en el historial.
