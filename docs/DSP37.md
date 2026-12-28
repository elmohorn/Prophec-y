# DSP-37 · Tube 12AX7

La entrada usa un filtro de graves reversible a 175 Hz y un detector de pico estéreo con recuperación de 55 ms. Al subir la señal, el circuito reduce de manera gradual la excitación de la rejilla y recupera la ganancia después de la válvula, sincronizada con las 71 muestras de latencia a 48 kHz. El filtro inverso recupera la respuesta grave. A 100 % Wet no se suma señal directa. El control de tono, la compensación interna de DSPark y Auto Level conservan su posición. Se mantiene una etapa con 2x.

Las instancias nuevas usan el perfil v15. Se restauran los valores iniciales de Tube de DSP-35 (Drive 55, Sag 66, Mix 74). Los estados hasta v14 mantienen el algoritmo anterior y sus valores guardados. Cambiar de preset conserva el perfil de la sesión. La versión nueva lee los estados antiguos. Evitar abrir estados v15 en versiones anteriores. Los otros cinco efectos conservan sus valores de DSP-36.

## Panel

SCOPE alterna entre la válvula y un historial de 96 lecturas de nivel RMS. Azul continuo indica entrada y ámbar discontinuo salida. IN y OUT corresponden al inserto antes del Master. WET mide la rama procesada antes de mezclar. PRE muestra en dB la atenuación dinámica que se revierte a la salida del circuito (OLD indica perfil anterior). AUTO muestra la corrección de Auto Level. HOLD congela solo el visor. La escala del gráfico va de −48 a +12 dB. Son envolventes, no formas de onda ni una estimación de distorsión. El editor consume la telemetría existente, sin escritura a parámetros.

## Pruebas de desarrollo

En 20 programas de character_body a 48 kHz, comparando con el original antes del Master, el cambio mediano de energía durante los primeros 200 ms fue −0,79 / −0,41 / −0,25 dB (35, 36, 37). Al 100 % Wet fue −1,33 / −0,87 / −0,29 dB. Las cifras usan la fuente directa sin desplazar la ventana por la latencia. La peor pérdida de ataque al 100 % Wet sigue en −5,51 dB. La mediana del cambio del factor de cresta a la mezcla de fábrica fue −2,36 / −1,16 / −2,06 dB. El perfil nuevo busca mantener más saturación que DSP-36, no maximizar ese factor.

Prueba aislada a 110 Hz, amplitud pico 1, Drive +14,4 dB, Sag 66 %, Auto Level desactivado, última ventana de 1 s tras 0,5 s. Los armónicos 2 a 10 relativos a la fundamental pasan de 26,26 % a 19,31 %. H2 sube de 8,80 a 11,79 % y H3 baja de 21,97 a 14,24 %. Dos etapas dieron 50,89 %. El ensayo de 440 + 659 Hz, amplitud 0,5 por seno, dio −11,2 y −13,5 dB para la relación conjunta de productos 221 y 878 Hz frente a los dos tonos. Son ensayos específicos. No acreditan ausencia de aliasing ni preferencia musical.

Pruebas automáticas en character_fx_test, plugin_state_test y webview_v3_browser. Para comprobar en DAW, crear una instancia nueva, activar Tube y alternar SCOPE y HOLD. Comparar acordes a varias velocidades con Auto Level activado y Mix al 100 % y al 74 %. Comprobar también que una sesión v14 conserve la ruta previa.

El visor bajo la válvula muestra tres diferencias entre la salida completa del inserto y su entrada alineada, en ventanas estéreo de 200 ms. BODY mide una banda aproximada de 55 a 420 Hz con filtros de primer orden. CREST muestra el cambio de factor de cresta (pico/RMS) y LEVEL el cambio de RMS. El centro es cero. Las barras alcanzan el extremo en ±6 dB y el valor numérico continúa. Un guion indica que falta señal. HOLD congela también estas tres lecturas. Al abrir Advanced se cede ese espacio a los controles.
