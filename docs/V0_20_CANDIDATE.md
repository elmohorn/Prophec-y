# Candidato Windows 0.20

Ejecutar manualmente **Stage Windows 0.20 candidate** desde main cuando los dos flujos de push, plugin-ci y WebView v3 integration, hayan terminado correctamente para la misma revisión. Se requiere que el workflow ya esté en la rama predeterminada. No crea etiquetas ni publica releases.

El trabajo consulta ambas ejecuciones, exige el SHA solicitado, comprueba el SHA-256 del artefacto WebView2 y vuelve a consultar main antes de empaquetar. Rechaza artefactos ausentes, ambiguos o vencidos, cambios de identidad del instrumento, licencias ausentes y ejecutables ajenos a Windows x64. Conserva el contenido de los archivos del bundle y elimina los directorios intermedios de compilación.

El artefacto de Actions contiene el ZIP instalable, manifest.json con la revisión, ejecuciones, identificador del artefacto y hashes, y SHA256SUMS. Verificar con `sha256sum -c SHA256SUMS` desde la carpeta extraída. Conservar una copia del VST3 anterior antes de instalar la carpeta completa P6 Core.vst3 en la ruta VST3 de Windows. Seguir la [planilla de aceptación](V0_20_CLOSEOUT.md) antes de distribuirlo.

## Validación previa

Las pruebas locales simulan las respuestas de GitHub. La prueba adicional con el ZIP de la alfa b39af74 conservó los nueve archivos byte a byte. SHA-256 del ZIP de entrada `28200ca573833abf2a8d087571c066fbdaa93c23096b6b039ccdb90e7967f8ae`. El binario x64 contiene la interfaz WebView y los metadatos declaran versión 0.20.0. Esta comprobación local no acredita las dos ejecuciones de main ni reemplaza la prueba en DAW.
