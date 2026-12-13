# Analog Behavior · alfa para WebView

La rama alpha/analog-behavior parte de 3645c90. El módulo se abre en Character FX y actúa dentro de las seis voces antes de los efectos. Su encendido es independiente del selector de Tube, Spring, Rotary, Plasma, Ferro y Neon. El selector PRE/POST de esos efectos no mueve este módulo.

| Control | Valor inicial | Respuesta |
| --- | --- | --- |
| On | Apagado | Entrada y salida suavizadas con constante de 10 ms |
| Drift | 35 % | Deriva independiente de cada oscilador, hasta ±4 cents al máximo |
| Coupling | 75 % | Cuánto influyen las otras voces sobre la que ya está sonando |
| Sag | 50 % | Caída de alimentación, con constante de 80 ms |
| Recovery | 500 ms | Recuperación ajustable entre 100 y 900 ms |
| Warmth | 25 % | Aumenta el drive del filtro hasta un 50 % adicional |

## Modelo y procedencia

La referencia fue [SappSynth, SynthEngine.cpp](https://github.com/localteampartners/sappsynth/blob/9d082c5c819489173cc80ee7e5e427688dbeeb55/source/engine/SynthEngine.cpp#L288-L305). Se implementó el modelo de manera independiente y se reutilizó AnalogSlop de Prophec-Y con semillas propias. No se incorporó código externo.

La demanda suma las envolventes de amplitud previas a la muestra actual, con su profundidad y la velocidad cuando corresponde. Se divide por seis. Cada voz interpola entre su propia contribución filtrada y el estado común. A carga y Sag máximos, la afinación baja 3 cents, el corte del LPF baja 1,44 semitonos y el drive aumenta 35 % antes de Warmth. Los coeficientes usan la frecuencia del host. Sin latencia adicional ni reservas dinámicas en el modelo.

Los ajustes por defecto conservan los bytes v11/v12. Las ediciones usan v13 y requieren esta alfa o una versión compatible para recuperarlas. Los archivos anteriores y la importación SysEx dejan el módulo apagado. No hay cambios al payload Prophet-6.

## Validación y escucha

En Linux se comparó el motor original y la alfa apagada con una nota sostenida, cinco notas superpuestas y sus liberaciones, durante medio segundo por combinación a 44,1, 48 y 96 kHz con 1x, 2x, 4x y 8x. Las 752 400 muestras individuales de ambos canales coincidieron bit a bit. La comparación parte de motores recién preparados. Tras activar y desactivar el módulo durante una nota, las fases ya han evolucionado de manera diferente.

Para aislar la respuesta en el DAW, usar un sonido sostenido con LPF parcialmente cerrado. Poner Drift y Warmth en cero y Sag al máximo. Mantener una nota y añadir cinco. Comparar Coupling al mínimo y al máximo. Soltar las cinco notas y alternar Recovery entre sus extremos. Probar después con ajustes iniciales y guardar y reabrir la sesión. Quedan pendientes la escucha y la medición de CPU en el host de destino.

La comparación se puede repetir con `python3 tools/compare_analog_bypass.py` en Linux con g++ y el commit de referencia disponible en el historial.
