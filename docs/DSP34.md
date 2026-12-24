# DSP-34 · Pitch bend

En MIDI, mover lentamente la palanca desde el centro hacia arriba y detenerse sin soltarla. BEND informa el desplazamiento aplicado en semitonos y el rango del programa. Debajo se muestran los ocho mensajes de bend aceptados más recientes en orden cronológico, con canal, valor y bytes bajo y alto. El monitor general también muestra entradas filtradas. CC 121 indica un reinicio explícito de controladores.

El centro es 8192. El valor debe crecer hasta 16383 hacia arriba y disminuir hasta 0 hacia abajo. El byte bajo puede volver a 0 cada 128 unidades sin que sea un fallo. En Omni varios canales pueden controlar el mismo bend. Si se alternan los canales, seleccionar el de las notas y repetir.

Al cambiar de programa se conservan la posición y la lectura del bend, con el rango del nuevo preset. El cambio de canal y CC 121 sí lo centran. No se intercambian bytes ni se altera la sensibilidad sin una captura del controlador.

La prueba p6_pitch_sweep verifica los 16384 valores en los dos sentidos en canales 1 y 16, filtrado y reset. La opción --pitch del host de Windows mide la frecuencia del VST3 con Init y un rango de dos semitonos, incluidos los cruces del byte bajo.
