# DSP-40 · Tube Vintage

Tube usa una sola curva en las instancias nuevas. Se conserva el modelo Vintage de la comparativa DSP-39 en todo el recorrido de Drive. Sag sigue controlando la caída de alimentación. No hay cambios de modelo al girar los controles, ni parámetros nuevos. Warm y Hot quedan como posibles experimentos futuros.

La etapa de entrada procesa cada canal a la frecuencia interna de la válvula, con sobremuestreo 2x. La señal positiva por encima de 0,45 excita una memoria de polarización con constantes de 4 y 65 ms. La curva asimétrica y progresiva se aplica antes del triodo. La memoria se reserva durante prepare y se limpia al reiniciar. Se mantienen el circuito de graves, Auto Level, la mezcla, el visor y la latencia de DSP-38.

## Compatibilidad

El perfil se guarda en la versión de sesión v17. Las sesiones hasta v16 mantienen el procesamiento previo, incluso al cambiar de preset. Para escuchar Vintage en un proyecto viejo se puede crear otra instancia y cargar el preset. Evitar abrir sesiones v17 con versiones anteriores.

## Validación

En 20 presets de character_body a 48 kHz, Mix 100 %, Sag 66, Auto Level activo y Drive 55 y 80, las salidas estéreo float32 coinciden muestra por muestra con el experimento Vintage. La ruta v16 coincide con DSP-38 en la misma matriz. Se comprobaron 72 condiciones de nivel en los seis efectos con character_match_test. La prueba de estado cubre v16 y v17 con metadatos de preset. Comprobar en el DAW el cambio de preset, la automatización de Drive y Sag y la reapertura del proyecto.
