# Plan de trabajo de Prophec-Y

## Hoja de ruta del 12 de diciembre de 2026

Base revisada en main, `3b02956`. La meta es cerrar 0.20 con un VST3 Windows WebView2 reproducible y probado en el DAW. El orden refleja prioridades, sin fechas comprometidas. La [bitácora](ESTADO_RAMA_SONIDO_Y_CHARACTER.md) registra la evidencia y la [planilla de aceptación](V0_20_CLOSEOUT.md) define las pruebas. El binario de esa planilla es histórico.

### Fase 1 · Interfaz

1. **Implementado en WebView, pendiente de validar en DAW.** Arrastre vertical y rueda por semitonos en los pasos. Mayús + rueda cambia octavas. Conservar pista, velocidad, silencio y límites MIDI 12–108.
2. **Implementado en WebView, pendiente de validar en DAW.** Clic derecho para retroceder en los siete OLED. Verificar el salto entre extremos y un solo gesto de automatización por cambio.
3. **R5 aprobado e integrado** en `006c39c`. Advanced del arpegiador agrupa Rhythm, activación y ocho pads.
4. **PR #19 integrada** en `2b008c0`. Las pruebas de navegador cubren selección, transporte, páginas y pistas. Falta confirmar la combinación en WebView2.
5. **Auditoría de interacción en curso.** Los cuatro diales R5 admitían rueda y arrastre. Se añadió foco visible, flechas por unidad, Inicio/Fin y Re Pág/Av Pág por diez unidades (un pulso para Rhythm). BPM sólo en Internal. La escritura usa el mismo puente que la rueda. Pruebas de lógica en aislamiento y regresión de navegador añadida. Pendientes de validación en DAW. Se extendió el foco visible y la edición por teclado a diales, faders y Velocity. Flechas ajustan 1 % (Shift para 0,1 %) o una unidad MIDI. Inicio y Fin llevan a los extremos. Velocity 0 silencia el paso.
6. Se inició la carga de Panel en la cabecera para evitar un fallo en Chromium. Confirmar legibilidad y expansión de Advanced en WebView2. Escalado aplazado.

### Fase 2 · Rendimiento y estabilidad

7. [Referencia de rendimiento](../calibration/v020/README.md) medida a 96 kHz, seis voces y bloques de 64. Priorizar el perfil de voces y sobremuestreo a 8×. Pendiente contrastar en Windows.
8. [Optimización de osciladores y paridad de audio](measurements/oscillator_cpu/README.md) verificada en Linux tras el trabajo inicial de `ef8a5c4`. [Control de corte y filtro de cuatro polos](measurements/ladder_cpu/README.md) medidos a 96 kHz y 8×. Pendiente contrastar en Windows y revisar los bloques tardíos con modulación.
9. Referencia en serie en `8e52413`. Medir en DAW una y varias instancias con idéntico MIDI y presets. Registrar CPU, memoria y cortes.
10. [Telemetría del editor](measurements/panel_cpu/README.md) y [validación de Windows en 1914cb0](measurements/editor_load/README.md) completadas en la alfa. Pasaron los 24 casos a 48 kHz, 128 muestras y 2×. [Cambios posteriores y mediciones locales](measurements/editor_load/README.md#rotary-tube-y-neon).
    - Rotary optimizado con paridad de imagen. Falta separar GPU y CPU en Windows.
    - Tube suspende el procesamiento tras silencio sostenido. Confirmar ahorro con el VST3.
    - Neon arranca en silencio en el motor. El ensayo de Windows ahora incluye el primer bloque.
    - Repetir en LUNA con dispositivo físico.
11. [Prueba prolongada del motor y regresión de transporte](measurements/session_soak/README.md) completadas a 48 kHz y 128 muestras. Pendiente validar en DAW la continuidad audible, la automatización del host y los picos de tiempo a 8×.

### Fase 3 · Candidato y publicación

12. [Empaquetado manual para main](V0_20_CANDIDATE.md) preparado en la rama alfa. Pendiente integración y ejecución con ambos flujos verdes para el mismo SHA. [Perfil de picos a 8×](measurements/session_soak/profile.md) disponible.
13. Actualizar documentación, referencias de descarga y compatibilidad de sesiones.
14. Preparar candidato con artefactos validados, hashes, instrucciones y límites conocidos. Comprobar instalación limpia.
15. Completar la planilla en DAW empezando en LUNA, 48 kHz, 128 muestras y 2×. Incluir escucha, latencia, swing, Play, reapertura y tamaño de ventana.
16. Corregir regresiones y repetir las pruebas afectadas sobre el candidato definitivo.
17. Publicar 0.20 tras aceptar ese binario e identificar la descarga principal de Windows.

### Propuestas posteriores sujetas a revisión

- **0.21 · Musicalidad.** Reconocimiento y matriz LED de acordes, arpegios armónicos, tensión y resolución, círculo de quintas, variaciones y humanización.
- **0.22 · Sonido.** Comparación con grabaciones del Prophet-6, variabilidad por voz, deriva, saturación, evolución de Character FX y banco propio.
- **0.23 · Interpretación.** Vista Play, macros, controladores MIDI, transiciones y directo.

## Plan histórico del 11 de noviembre de 2026

## En curso, sin necesitar el equipo del usuario

1. **Trazabilidad:** distinguir claramente código de `main`, artefactos de
   Actions y releases históricas. La publicación automática actual está ligada
   a `v0.20-ui`: migrarla a un flujo explícito de `main` con CI y checksums,
   sin publicar builds no verificados.
2. **Clics y niveles:** reproducir cambios de CC7, Program Volume, robado de
   voz, envolventes, sustain, cambios de preset/FX y arpegiador. Medir por
   etapas y bajo distintas frecuencias/buffers; distinguir discontinuidades
   reales de ataques y transitorios deliberados. El suavizado de CC7 de 5 ms
   aborda sólo el cambio de ese controlador; no acredita el cierre de los
   clics reportados. Preservar timbre y comportamiento en reposo.
3. **Presets:** ampliar la matriz de 1–6 notas, velocidad, mod wheel y
   sustain; estudiar silencio, picos, DC y estados no finitos. Verificar el
   flujo de carga y mantener los SysEx originales.
4. **Rendimiento:** medir motor + wrapper + Character + UI, con p99/picos,
   44,1/48/96 kHz, buffers 32–512 y casos musicales. Las mediciones históricas
   en máquinas compartidas no sustituyen una línea base estable. Optimizar
   solamente puntos medidos con pruebas de sonido, tiempo real y estado.
5. **Latencia:** medir end-to-end el retardo de las voces y Character a cada
   factor de oversampling antes de decidir cualquier cambio en PDC.
6. **UI:** caracteres del display, tooltip del medidor, prueba de escalado y
   tamaño para pantallas pequeñas, alineación y legibilidad. Mantener el logo,
   vidrio, Master físico y diales aprobados; FX estándar sigue en el sinte.
7. **Biblioteca:** mantener categorías automáticas marcadas como inferidas;
   planificar A/B, undo y persistencia de la identidad del preset con migración
   y fallback cuando la entrada ya no exista.
8. **Arpegiador:** validar transporte, loops y cambios de reloj; Swing aún usa
   timing recto, y su paridad con hardware no está demostrada. Aclarar estados
   visuales de nota/silencio y reproducción antes de añadir nuevos patrones.
9. **Pitch bend:** el manual oficial documenta 0–12 semitonos por dirección.
   El DSP limita a 12; conservar el dominio bruto 0–24 para compatibilidad y
   aclarar la presentación, sin afirmar que 24 semitonos sea rango confirmado.
   [Manual Sequential, p. 57](https://www.sequential.com/wp-content/uploads/2021/02/Prophet-6-Operation-Manual-2.1.pdf).
10. **Gates:** la tabla de headroom tiene ahora referencia de 12 casos del
    `main` anterior y comprobación en CI. Añadir más casos pertinentes de
    transitorios y conexiones UI; los fingerprints no prueban por sí solos
    ausencia de clics ni equivalencia sonora con hardware.

En este avance se añadió una prueba de CC7 a 44,1/48/96 kHz, se completaron
signos de presets oficiales y se habilitó el hover del medidor. La validación
automática y la escucha del usuario son etapas distintas.

### Hallazgos exploratorios de niveles — 11 noviembre 2026

Se renderizaron 770 presets oficiales en el motor/scheduler a 48 kHz/2×,
0,4 s por caso, una nota o acorde de tres notas y mod wheel en 0/1: 3.080
casos, todos con muestras finitas. Sin wrapper, Character ni Master; los
valores flotantes superiores a 1 no prueban recorte dentro del motor.
Ocho casos de energía casi nula en la ventana corta sí generaron audio en
repeticiones de 3 s. Se requieren pasajes más largos para sonidos lentos.

Los presets OMOM Sweet 16 Arp SH, Deep 16 Arp SH y Steam Engine Arp SH
presentaron picos de aproximadamente 10,95, 11,13 y 15,18 respectivamente,
con una nota y mod wheel al máximo, antes de distorsión y FX, en 3 s.
En Bat Cavern SH la misma prueba produjo pico 3,39 antes de distorsión/FX
y 20,13 después de la cadena; en 10 s el máximo fue 27,18. Desactivar FX
redujo el pico a 3,07 en 10 s; desactivar la distorsión con FX activos lo
redujo a 6,57. Son escenarios específicos, no mediciones de hardware ni
justificación para cambiar la ganancia de todos los presets. Prioridad:
reproducir en el wrapper completo, localizar el aporte de cada etapa y probar
soluciones con señales/presets comparables antes de alterar su sonido.

El benchmark preliminar de motor + Character (6 voces, 48/96 kHz, buffers de
32/64/128, 250 bloques por caso) pasó el presupuesto en p99 en los 36 casos
de esta máquina; el máximo individual lo superó en 2. No incluye el wrapper,
editor ni DAW y corre en un entorno compartido: no establece rendimiento en
el PC del usuario ni sustituye una prueba de larga duración.

## Pendiente de validación con el usuario

- En DAW: abrir/guardar/cerrar/reabrir, automatización, tempo y loops, distintos
  buffers y sample rates; registrar versión exacta, preset y ajustes.
- Con Roland FA-08: entrada, canales, pitch bend, mod wheel, sustain y reloj.
- Escucha de clics, niveles, Character y presets en una versión identificada.
- Revisión visual del plugin real en el tamaño y DPI de su pantalla.

Los resultados automáticos no sustituyen estas pruebas. No se darán por
cerrados los clics, la fidelidad al Prophet-6 ni la aceptación visual hasta
tener evidencia correspondiente.
