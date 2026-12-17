# SON-01 · Referencias por componente

17 de diciembre de 2026 · Revisión 3f1657c. No se requiere un instrumento propio. Se conservan el DSP, el banco y las exclusiones de la [auditoría de identidad](SON-01-IDENTIDAD.md).

## Fuentes comprobadas

[Inventario con direcciones, canales y SHA-256](../calibration/son01/elements/manifest.csv). Se decodificaron 25 archivos completos (892,26 s, 24 MP3 y un WAV PCM). Catorce hashes coinciden con los registros de v0.19. Once archivos adicionales, de publicaciones ya conocidas, tienen su primera huella en este inventario. Ninguno lleva todos los ajustes de hardware y eventos MIDI verificados. Los audios no se publican en Git.

| Fuente | Material recuperado | Uso |
|---|---|---|
| [Bonedo, Lasse Eilers](https://www.bonedo.de/artikel/dave-smith-instruments-sequential-prophet-6-test/) | 8 archivos. VCO1, ancho de pulso, LPF, HPF, autooscilación, Poly Mod, Unison PWM y distorsión | Ventanas estacionarias para armónicos. Acotar barridos y comportamiento. La salida grabada incluye la cadena analógica. |
| [AMAZONA, comparación OB-6 y Prophet-6](https://www.amazona.de/test-sequential-prophet-6-module-vs-oberheim-ob-6-module/) | 7 archivos. Saw, Pulse, OSC2 Shape, Sync Sweep y tres adicionales de filtro con sierra y desafinación en Unison | Solo canal derecho. El izquierdo contiene el OB-6. Posible contaminación entre canales por compresión. |
| [AMAZONA, prueba Prophet-6](https://www.amazona.de/test-sequential-prophet-6-analog-synthesizer/) | 10 archivos. Dos demos de sync ya registradas y ocho nuevas, entre ellas barridos LP/HP, distorsión y ataques musicales | Control de escucha y evolución temporal. No equiparar el número publicado con el banco actual. |

Los [descriptores del canal derecho](../calibration/son01/elements/right_channel.csv) usan ventanas de un segundo completo por encima de −55 dBFS, a 48 kHz. Se informa el pico espectral entre 20 Hz y 20 kHz y la fracción de potencia de 2–8 kHz respecto de 40 Hz–12 kHz en dB. El pico puede ser un armónico o la resonancia. No representa necesariamente la frecuencia de corte. Los nombres 0-127-164-255 no permiten fechar posiciones individuales del mando. La [descripción del ensayo](https://www.amazona.de/test-sequential-prophet-6-module-vs-oberheim-ob-6-module/2/) discute los rangos. En el banco de 500 programas del proyecto hay 25 valores LPF superiores a 127, con máximo 164. No limitar a 127 basándose en esa publicación.

Se localizó además un [WAV de suboscilador y seis voces](https://forum.sequential.com/index.php?topic=2772.0) publicado para investigar fallos. La descarga devolvió HTML y se excluyó. Tampoco se verificó una pareja de audio y estados completos para Poly Mod. Las demos no sustituyen una toma controlada.

## Oscilador

Se recompiló p6_sync_probe en modo libre y se repitió el [protocolo anterior](V0_19_BASIC_WAVEFORM_RESULTS.md) con el audio de Bonedo verificado. Los 24 resultados [nominales](../calibration/son01/elements/nominal.csv) reproducen el CSV histórico byte por byte. De los 16 [controles de sensibilidad](../calibration/son01/elements/control.csv), 15 coinciden en todos los campos. En cuadrada MIDI 72 a 8× la desviación máxima entre armónicos es 0,000021 dB. Es una comprobación de reproducibilidad sobre la misma grabación.

| Forma | Error de armónicos impares a 2×, cuatro registros | Lectura |
|---|---|---|
| Sierra | 0,07–1,22 dB | Buen punto de partida. |
| Triángulo | 4,21–5,69 dB | Shape 0,07 reduce el intervalo a 0,23–1,71 dB. |
| Cuadrada | 1,20–3,78 dB | Ciclo 51,5 % reduce el intervalo a 0,09–2,61 dB. |

Las posiciones alternativas exploran incertidumbre de los mandos y no identifican una corrección global.

## Envolvente del amplificador

[PresetPatch](https://www.presetpatch.com/article/prophet-6-vca-envelope-adr-stages) publica una captura y tiempos máximos aproximados de 22 s de ataque, 22 s de caída y 14 s de liberación hasta confundirse con el ruido. Es evidencia secundaria sin WAV ni umbral cuantificado. No extrapolar al filtro.

La [prueba del motor](../calibration/son01/elements/vca.csv) recorre la envolvente de amplitud a 44,1, 48 y 96 kHz con los valores 127. Se mide el ataque desde cero, la caída hasta sustain cero y la liberación desde sustain uno. El ataque dura 10 s y tanto la caída como la liberación terminan cerca de 10 s. La liberación cruza −60 dB hacia 9,91 s. Medimos el generador de control interno. El umbral de ruido de la captura no es directamente comparable.

Siguiente contraste recomendado: probar tiempos mayores en un perfil experimental con controles intermedios y comprobar regresiones. No multiplicar todos los tiempos de los presets por 2,2.

## Repetición

Descargar las 25 direcciones del inventario en reference_private/elements, conservando los nombres indicados. Se requiere FFmpeg, SciPy, NumPy, g++ y el ejecutable p6_sync_probe.

```sh
python tools/son01_elements.py reference_private/elements
for w in windows control_uncertainty_windows; do
  python tools/compare_basic_waveforms.py --probe build/p6_sync_probe --audio reference_private/elements/Sequential_Prophet_6_Waves.mp3 --windows calibration/v019_basic_waves/$w.csv --output reference_private/$w
done
g++ -std=c++20 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -Iinclude tools/son01_vca.cpp src/ADSREnvelope.cpp src/ParameterMapper.cpp -o /tmp/son01_vca
/tmp/son01_vca
```
