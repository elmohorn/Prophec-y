# DSP-18 · Seguimiento del tempo por el LFO

21 de diciembre de 2026 · alpha/sonic-01 · comparación con 6b08e61

**Actualización [DSP-19](DSP-19.md).** Los intervalos de MIDI Clock ahora se filtran para reducir fluctuaciones. Los tiempos de respuesta de esta página describen DSP-18.

**Implementado en la alfa.** Con Sync activo, la velocidad del LFO cambia en proporción a los BPM del reloj interno, el host o MIDI Clock. Con Sync apagado se conserva la frecuencia libre. Los cambios de tempo mantienen la fase y el valor retenido de la onda aleatoria. La primera tecla física conserva el reinicio de [DSP-17](DSP-17.md).

## Alcance de la calibración

El [manual de Sequential, sección BPM](https://sequential.com/wp-content/uploads/2021/02/Prophet-6-Operation-Manual-2.1.pdf) confirma que Sync vincula la frecuencia al reloj. Sigue pendiente verificar las divisiones rítmicas que corresponden a cada valor del NRPN 88. La implementación provisional utiliza la frecuencia libre del dial multiplicada por BPM/120. La referencia fija de 120 BPM permite volver a abrir un proyecto con la misma relación sin depender del orden de edición.

La relación es continua. Una vuelta puede durar una fracción arbitraria de pulso. No hay cuantización a figuras musicales, alineación de fase a la posición de compás ni reinicio adicional al dar Play. El indicador de valor crudo permanece mientras falte una tabla verificada. La conversión está aislada en P6Engine::refreshLfoRate. El scheduler comunica el tempo al motor y a los efectos. Cargar o editar un programa respeta el tempo externo ya recibido.

## Comprobaciones

[Transporte](../calibration/dsp18/transport.csv) · [Banco](../calibration/dsp18/bank.csv)

| Tin Man con Sync | Antes | Ahora, interno y host |
|---|---:|---:|
| 60 BPM | 0,11452 Hz | 0,05726 Hz |
| 120 BPM | 0,11452 Hz | 0,11452 Hz |
| 150 BPM | 0,11452 Hz | 0,14315 Hz |

Se repitieron los 18 casos de DSP-17 con cambio de tempo durante una nota sostenida. MIDI Clock mide el intervalo entre dos pulsos. Por eso, al pasar de 120 a 60 BPM, los primeros 41,67 ms conservan la velocidad anterior y el primer segundo acumula 0,05964 ciclos. La posición de fase es continua. Los 16 ataques del banco de Tin Man a 120 BPM conservan los niveles de DSP-17.

La comparación de 770 programas utilizó un segundo por versión, nota MIDI 48 con velocidad y rueda máximas, 48 kHz y 2×, con arpegiador, tempo y efectos del programa. Se verificó la fase final de todos los programas contra la frecuencia esperada.

- 570 programas con Sync apagado y 66 sincronizados a 120 BPM produjeron audio idéntico byte a byte.
- 134 programas sincronizados usan otro tempo. Cuatro también produjeron muestras idénticas. En los otros 130 cambió el audio.
- Solo Labyrinth JH (OMOM 117, 145 BPM) superó 3 dB de diferencia RMS en este gesto, con +3,46 dB. Las mediciones breves dependen del ciclo de modulación. Se conserva la ganancia de los programas.

Pasaron las pruebas del núcleo, contrato de controles, asignaciones en tiempo real, efectos y carácter del arpegiador. El contrato incluye 44,1, 48 y 96 kHz, automatización, cambios de fuente, edición de patch y fase. El host se simuló mediante posiciones PPQ. Falta probar el VST3 en un DAW real.

## Escucha y reproducción

El WAV compara Sync apagado y encendido a los 0 y 9,5 segundos con ganancia común. Se adaptó temporalmente el programa 000 a un trémolo triangular sin efectos. El tempo avanza de 60 a 120 y 180 BPM cada tres segundos. La envolvente de salida mantiene unos 2 Hz en la primera mitad y pasa por 1, 2 y 3 Hz en la segunda.

Desde la raíz, con Linux, g++ C++20, NumPy, SciPy y bibliotecas estáticas de ambas revisiones, ejecutar en directorios nuevos. PRE apunta al árbol 6b08e61 ya compilado. Cada binario usa las cabeceras de su propia biblioteca.

```sh
bash tools/dsp18_bank.sh "$PRE/include" "$PRE/build/libp6core.a" /tmp/pre18
bash tools/dsp18_bank.sh include build/libp6core.a /tmp/post18
python tools/dsp18_compare.py /tmp/pre18 /tmp/post18 /tmp/results18
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp17.cpp build/libp6core.a -o /tmp/check18
/tmp/check18 /tmp/results18
g++ -std=c++20 -O3 -Iinclude tools/dsp18_listen.cpp build/libp6core.a -o /tmp/listen18
/tmp/listen18 /tmp/results18/demo.raw
python tools/dsp18_listen.py /tmp/results18
```

Siguiente prueba propuesta para DSP-19. Medir estabilidad con pulsos MIDI irregulares, pausas y reanudación, y revisar Labyrinth JH durante ciclos completos antes de considerar una compensación.
