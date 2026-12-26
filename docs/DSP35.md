# DSP-35 · Inicio del editor VST3 en Windows

El mensaje «Can't reach this page» en juce.backend indica que la interfaz integrada no llegó a cargarse. Una causa posible es el acceso al perfil de WebView2. La captura por sí sola no permite identificar el motivo exacto.

El editor prueba la escritura en %LOCALAPPDATA%/Prophec-Y/WebView2 con una subcarpeta por ejecutable anfitrión. Si falla, prueba una segunda ubicación bajo %TEMP%. Comprueba las opciones del navegador antes de navegar. Tras un error de navegación o unos seis segundos visibles sin recibir prophecyReady, destruye el navegador en el hilo de interfaz e intenta la siguiente ubicación. No cambia variables de entorno del anfitrión.

Al agotar los intentos, se abre el editor nativo anterior con los parámetros del mismo procesador. Su diseño y las funciones visibles difieren del editor web. Cerrar y volver a abrir la ventana vuelve a intentar el panel web. El motor de sonido, los identificadores VST3, los presets y el formato de sesión se conservan.

## Validación

- El host independiente abre el VST3 con WebView2 sin la variable WEBVIEW2_USER_DATA_FOLDER, con el perfil principal disponible y bloqueado. Verifica el panel, la telemetría y la igualdad de audio al abrir y cerrar la interfaz.
- P6RestoreProbe --blocked-profiles comprueba la apertura nativa dos veces y la conservación del Master cuando ambos destinos están bloqueados por un archivo.
- Verificación manual pendiente en Cakewalk Next con la instalación del usuario. Probar la apertura, el cierre y la reapertura en una pista con P6 Core.
