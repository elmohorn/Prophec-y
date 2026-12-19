# DSP-07 · Protección de salida

19 de diciembre de 2026 · alpha/sonic-01

## Uso

El parámetro de host **Output Protection** aparece al final de la lista de automatización. Se activa en instancias nuevas. Al recuperar una sesión anterior, el bit de protección está ausente y la salida conserva su comportamiento lineal. Cada sesión guarda el valor en el bit 3 de extras[6]. El ajuste es global, queda fuera del SysEx y se conserva al cambiar de preset. No se agregaron controles al panel.

Mantener el Master inicial de −29 dB permite conservar margen. Con niveles altos la protección reduce la dinámica y puede modificar el ataque. Para comparar con el sonido original, bajar primero el Master y desactivar la protección. El medidor PRE sigue midiendo la entrada de la etapa y el final mide la señal protegida.

## Implementación

Después del Master y la atenuación de fábrica, el mayor valor absoluto de ambos canales determina una ganancia común. El techo de muestra es −1,5 dBFS. La reducción empieza en la misma muestra, sin anticipación, búfer adicional ni asignaciones. Se mantiene 25 ms tras la última reducción y recupera 60 dB/s hasta la unidad. Al desactivar la protección, cualquier reducción pendiente vuelve a unidad durante 20 ms. El detector conserva su estado entre bloques. Sin reducción, se devuelve la salida original.

La protección controla picos de muestra. La estimación de picos entre muestras se hace fuera de línea y el techo no garantiza un máximo universal de dBTP. Tampoco corrige distorsión generada antes de la etapa de salida.

## Ensayo

Se reprodujeron exactamente los CSV de [DSP-06](DSP-06.md). El banco aplica la clase OutputStage a los 44 renders de ganancia unitaria en cinco niveles y mide picos interpolados a 4× en estéreo. Los [220 resultados](../calibration/dsp07/levels.csv) incluyen cambio de RMS y cuadros modificados. La columna de intervención cuenta casos con alguna muestra distinta.

| Master | ≥ 0 dBTP antes | Intervención | ≥ 0 dBTP después | Máximo después |
| --- | ---: | ---: | ---: | ---: |
| −29 dB | 0 | 0 | 0 | −11,13 dBTP |
| −18 dB | 0 | 7 | 0 | −1,50 dBTP |
| −12 dB | 12 | 25 | 0 | −1,41 dBTP |
| −6 dB | 35 | 36 | 0 | −1,11 dBTP |
| 0 dB | 40 | 40 | 0 | −1,11 dBTP |

Los casos cercanos a 0 dB pueden activar el margen de seguridad. A −18 dB la mayor caída de RMS fue 0,0954 dB. A 0 dB llegó a 15,08 dB. Church Organ AB, notas 36/40/43 a velocidad 127 y Master 0 dB, pasó de +4,37 a −1,48 dBTP con una caída de RMS de 2,48 dB. En la prueba polifónica seca pasó de +9,97 a −1,46 dBTP con una caída de 7,27 dB.

## Reproducción y pendientes

Tras generar los archivos de DSP-06 en /tmp/check06, ejecutar desde la raíz en Linux.

```sh
g++ -std=c++20 -O2 tools/dsp07_guard.cpp -o /tmp/guard
python tools/dsp07_analysis.py /tmp/check06 /tmp/guard > /tmp/levels.csv
python tools/dsp07_listen.py /tmp/check06 /tmp/guard /tmp/organ-abc.wav
```

La escucha iguala RMS tras procesar cada segmento. A es la referencia flotante con margen de reproducción, B simula recorte posterior a ±1 y C usa la protección. Primero suena la tríada y después la secuencia polifónica. El ajuste de RMS permite comparar timbre y oculta las diferencias de nivel indicadas en la tabla de datos.

Pasaron las pruebas del núcleo, OutputStage a 44,1/48/96/192 kHz, códec de sesión, estado del arpegiador e integridad WebView. Quedan pendientes la prueba de integración JUCE, la compilación de Windows y la validación en LUNA de la recuperación de sesiones, la automatización y el ataque.
