# DSP-29 · Tube y Neon

[Alfa Windows 3fe6932](https://github.com/elmohorn/Prophec-y/actions/runs/51449041604) · [Cambios](https://github.com/elmohorn/Prophec-y/compare/c6f6af7...3fe6932)

Tube deja de crear y borrar un canvas de 480 × 311 sin contenido. En los dos efectos la luz utiliza un degradado fijo con opacidad variable y la barra de señal cambia mediante una transformación horizontal. Neon mantiene el trazado de las muestras wet, el halo y la frecuencia de actualización. El reflejo naranja varía en su propia capa. El degradado del trazo se reutiliza hasta que cambia el tamaño del lienzo. Se conserva la transición de iluminación local de CharacterVoices.

No cambian el motor de audio, los bancos ni el estado de sesión. Pasaron los 23 tests de CTest, la interacción en Chromium y pluginval con strictness 10. La prueba del navegador cubre la ausencia de canvas en Tube, la actividad y el silencio del medidor, el apagado de los reflejos y la limpieza de la traza al hacer bypass.

## Prueba de carga

El marcador `[dsp29]` en el mensaje del commit activa la comparación contra el VST3 verificado de [DSP-28](https://github.com/elmohorn/Prophec-y/actions/runs/51316675100). El ensayo requiere que el artefacto siga disponible. Para repetir con copias locales se ejecuta `node tools/editor_load.mjs host.exe nuevo.vst3 --dsp29 anterior.vst3` con las rutas de ambos bundles.

Cuatro instancias en serie en Windows, una ventana visible, 48 kHz, 128 muestras, 2×. Dos pasadas de 30 segundos en orden inverso por condición, 22.500 bloques por fila. Rotary sirve de control. En static se congela el dibujo de Character tras cinco mensajes, con Glass activo. El tiempo del hilo de renderizado se mide mediante Chromium ThreadTime. El plazo conjunto es 2,667 ms. Un retraso en el host de prueba puede incluir pausas del sistema. La aceptación auditiva y la medición de cortes del controlador en LUNA quedan pendientes.

## Resultados

Las 16 tomas (180.000 bloques) coinciden por SHA-256 de audio con las referencias archivadas en DSP-28 para cada efecto. Los registros de actividad verifican que la ventana estaba visible y que el osciloscopio de Neon recibió trazas en los modos animados. [Resumen por condición](../calibration/dsp29/summary.csv) y [tomas individuales](../calibration/dsp29/takes.csv). P99 por rango superior sobre ambas pasadas combinadas.

| Efecto | Hilo de renderizado antes → después | P99 antes → después | Bloques tardíos antes → después | Con animación congelada en DSP-29 |
|---|---:|---:|---:|---:|
| Neon | 35,68 → 24,18 % | 17,70 → 3,86 ms | 18.134 → 4.711 | 2.793 |
| Tube | 22,11 → 20,16 % | 5,21 → 4,56 ms | 8.475 → 5.663 | 4.800 |
| Rotary | 24,45 → 24,47 % | 3,40 → 3,40 ms | 3.612 → 3.753 | — |

Los retrasos se redujeron en las dos pasadas de Neon y Tube. En conjunto bajaron 74,0 % y 33,2 % respectivamente. Los cambios se evaluaron juntos. No se puede asignar una fracción precisa del ahorro a cada capa. Rotary no muestra una mejora y su máximo subió de 10,32 a 25,94 ms. Comparar solo dentro de esta ejecución porque la máquina virtual arroja tiempos muy diferentes a los de la ejecución anterior.

La carga de cuatro instancias continúa excediendo el plazo incluso al congelar la animación. La prueba breve de una instancia con seis efectos registró 16 retrasos en 18.000 bloques y audio idéntico en las 12 parejas con y sin editor. La prueba de acordes y sustain registró dos retrasos de 23.610 bloques, ambos con Tube. Conviene medir los cuatro insertos en serie con el editor cerrado y perfilar el hilo de audio en el equipo de uso antes de reducir la calidad gráfica.
