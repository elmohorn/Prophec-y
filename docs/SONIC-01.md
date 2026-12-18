# Sonic Alpha 01 · Osciladores

Rama alpha/sonic-01, base 4a1be2d de alpha/analog-behavior. La primera comparación aisló el oscilador. La integración posterior es opcional.

## Sierra y pulso

Se verificaron los hashes de los MP3 Waveform Saw y Waveform Pulse de [AMAZONA](SON-01-ELEMENTOS.md). La comparación usa el canal derecho. Ambas pistas contienen acordes. Se tomaron ventanas completas de un segundo con tres máximos en 110–220 Hz compatibles con las tríadas MIDI 48/51/54 o 50/53/56. Se estimó cada fundamental por interpolación parabólica logarítmica y se recreó individualmente con OSC1 de P6Voice a 48 kHz, 2× y filtros en bypass. FFT con ventana Hann, relleno de ceros 4× y máximo local ±3 Hz por armónico. El error es la mediana de las diferencias absolutas de magnitud en dB respecto a la fundamental, agrupando notas y armónicos.

| Forma | Notas por ventana sumadas | H2–H8 | Solo pares |
|---|---:|---:|---:|
| Sierra | 105 | 0,069 | 0,072 |
| Pulso 127/255 | 99 | 17,404 | 18,100 |
| Pulso 123/255 o 132/255 | 99 | 0,302 | 0,925 |
| Pulso experimental 48,4 % | 99 | 0,165 | 0,371 |

Las 35 y 33 ventanas reutilizan los mismos acordes. Son observaciones correlacionadas. El pulso simétrico ideal elimina los armónicos pares, mientras el segundo armónico grabado ronda −26 dB. Para un pulso rectangular la relación H2/H1 es |cos(π·duty)|, compatible con 48,4 % o 51,6 %. Se ajustó sobre la misma grabación. La magnitud no resuelve la polaridad. El ajuste real del mando, las otras voces, el filtrado y la compresión MP3 limitan la inferencia. Conservar el centro actual y probar 123 en sonidos individuales. Ninguna de estas cifras mide fidelidad global.

## Barrido interno

[219 casos](../calibration/sonic01/voice.csv) con la ruta de voz y su decimador. Se incluyen 33 posiciones estáticas entre triangular, sierra y pulso, anchos del 4 al 96 %, PWM senoidal a 5 Hz y sincronía a dos relaciones. El movimiento continuo y la correspondencia con los barridos físicos siguen pendientes. El nivel indicado como rms_db excluye la continua.

La energía fuera de ±2 Hz de múltiplos enteros de la fundamental, hasta 20 kHz y relativa a la energía en esa banda, sirve de indicador de aliasing en tonos estacionarios. Se omite para PWM porque crea bandas laterales intencionales. La sierra a 4187 Hz da −29,1, −53,3, −72,5 y −87,8 dB a 1×, 2×, 4× y 8×. Mantener 2× de partida. En triangular sincronizada a 2,73 veces 4187 Hz y 2×, la corrección opcional de pendiente empeora el indicador de −57,5 a −41,1 dB. Mantener el modo actual.

## Reproducción

Desde la raíz con p6core estático, Python, NumPy, FFmpeg y referencias locales verificadas. Los [pares espectrales](../calibration/sonic01/chords.csv) permiten revisar el resultado sin redistribuir grabaciones.

```sh
g++ -std=c++20 -O2 -Iinclude tools/sonic01_osc.cpp build/libp6core.a -o /tmp/osc
python tools/sonic01_osc.py /tmp/osc
```

## Integración en el plugin

Activar **Sonic Alpha 01** desde los parámetros de la DAW, preferentemente con Calibration en Default y entre frases. Apagado de fábrica. El estado de sesión guarda el interruptor en el segundo bit de extras[6] sin alterar el índice original de Calibration. Las sesiones antiguas lo traen apagado. Usar una copia del proyecto para pruebas, ya que una versión anterior podría interpretar ese byte como Reference A al abrir una sesión de la alfa. No cambia los datos SysEx.

- Ambos osciladores reciben un sesgo de aproximadamente −4/255 en el centro del ancho de pulso, reducido gradualmente a cero en los límites de 4 y 96 %. Se aplica antes de la modulación. Es una decisión experimental basada en una grabación con posición desconocida.
- El VCA conserva los tiempos hasta 96 inclusive. Entre 96 y 127 el máximo se interpola con la curva suave de [VCA](SON-01-VCA.md) hasta 22 s de ataque y caída y 14 s de liberación. Los tiempos del filtro permanecen intactos.
- Las curvas de caída y liberación usan constantes 5 para amplitud y 2 para filtro, como en la [prueba de contornos](SON-01-ENV.md). Se conserva la curva de ataque. La resonancia sigue el perfil Calibration seleccionado.

Para escuchar, compilar tools/sonic01_demo.cpp con C++20 y p6core, pasando como argumento una carpeta existente. Produce archivos estéreo flotantes de 32 bits a 48 kHz, 2×, antes del Master. A es Default y B añade Sonic Alpha. En 000 Brassed Off, 088 Boa Bass, 078 DurrBells y 016 Lost Coast la salida A coincidió byte a byte con el motor de d58dfbe. El cambio de nivel RMS aproximado de B fue −1,04, −0,26, +1,86 y +0,43 dB respectivamente. Verificación de motor, pendiente escucha en DAW.
