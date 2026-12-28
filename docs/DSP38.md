# DSP-38 · Tube y visor CRT

Las instancias nuevas usan v16. El estado v15 conserva el sonido de DSP-37, incluso al cambiar de preset. Los perfiles anteriores mantienen su versión. Guardar los proyectos nuevos con la versión nueva del plugin.

Auto Level adapta la ganancia durante los primeros 140 ms de señal al adquirir el nivel de Tube. Actualiza el objetivo aproximadamente cada 3,3 ms y usa una constante de 6 ms. Suma a la energía ponderada un 12 % de energía sin ponderar y retira esa contribución durante los últimos 35 ms. El ajuste se aplica al inserto mezclado. La curva de la válvula, Drive 55, Sag 66 y Mix 74 se mantienen. La adquisición no se dispara con cada nota MIDI.

## Comparación con DSP-37

20 programas de character_body a 48 kHz, referencia directa sin compensar la latencia como en DSP-37. Energía de los primeros 200 ms respecto a la fuente, en dB.

| Mix | Mediana 37 | Mediana 38 | Peor 37 | Peor 38 |
|---|---:|---:|---:|---:|
| 74 % | −0,25 | −0,16 | −3,78 | −2,23 |
| 100 % | −0,29 | −0,21 | −5,51 | −3,31 |

Al 100 % la mayor subida de energía ponderada del fragmento completo pasa de +0,83 a +1,00 dB. Revisar especialmente Interstellar Lead al oído. La energía subgrave también cuenta en el indicador de ataque. No equivale a presencia percibida.

## Visor

El selector bajo el cristal alterna TUBE y SCOPE. Pulsar la pantalla pausa o reanuda la imagen y los tres indicadores. La entrada alineada aparece en ámbar y la salida del inserto en verde. Comparten escala vertical automática y disparo por cruce ascendente. La pantalla usa la media de ambos canales y puede ocultar señales en contrafase. BODY, CREST y LEVEL mantienen las mediciones estéreo de 200 ms de DSP-37.

El hilo de audio solo agrupa las muestras del visor cuando se solicita. Publica 60 ms en 600 pares de valores mediante un buzón de tres buffers. La pantalla muestra 38 ms, 2,5 ms por división. Su resolución no sirve para evaluar aliasing. Los cálculos de ganancia constantes de la etapa de salida se reutilizan. No se acreditó una bajada de CPU repetible.

Pruebas locales de codec, character_fx y character_match. Verificar en Windows la carga del editor, que abrir o pausar el visor no cambie el audio y que la sesión recuperada mantenga el perfil. La prueba de carga espera a que el editor esté montado antes de interactuar con WebView2.
