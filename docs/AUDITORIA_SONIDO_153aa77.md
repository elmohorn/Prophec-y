# Auditoría de sonido de Prophec-y

**Registro histórico del diagnóstico.** Las recomendaciones y los números siguientes corresponden al código anterior a las correcciones. Para su seguimiento, consultar la [comparación posterior y el estado de la rama](ESTADO_RAMA_SONIDO_Y_CHARACTER.md).

Rama `feature/native-sequencer-character-v1`, código DSP `153aa77`, 28 de noviembre de 2026.

## Dictamen

El motor ofrece una base funcional y los Character FX tienen respuestas diferenciadas, pero hay defectos medibles que conviene resolver antes de dar por cerrada la calidad sonora. Los dos principales son una corrección incorrecta de bordes del oscilador de pulso y la falta de antialiasing propio en la distorsión global. También quedan discontinuidades de controles, un exceso transitorio de Auto Level y recorridos de ganancia que debilitan algunos efectos al aumentar su intensidad.

Esta revisión usa código y mediciones, conforme a la decisión de dejar fuera la escucha. No determina por sí sola belleza tímbrica, realismo de hardware o «wow factor». No se modificó el DSP del producto. La única variante de algoritmo se compiló en una copia temporal para comprobar la causa de S01.

![Resultados principales](measurements/sound_audit_153aa77/sound_audit.png)

## Alcance y metodología

- 422 renders principales de dos segundos. Character None y los seis dispositivos a 44,1/48/96 kHz, tonos de 997/7001 Hz, defaults, 100 % wet, controles exigentes, silencio e impulso. Motor con triángulo, sierra, pulso, hard sync y resonancia alta, notas MIDI 45/69/93, sobremuestreo 1×/2×/4×/8×. Distorsión global aislada mediante el insert real del motor, con entrada senoidal idéntica.
- 43 renders adicionales. Pares idénticos para aislar modificaciones de controles, nueve FX estándar a 48 kHz y cambios de amplitud con Auto Level activado/desactivado.
- 84 casos de la matriz de niveles existente, ejecutados nuevamente. Seno, nota y acorde de cuatro notas a cuatro escalas, comparados con None.
- Seis renders de pulso aislado y seis de una variante temporal para localizar S01. Comprobación adicional de Neon frente a un render a 192 kHz mediante la herramienta existente.
- Las 20 suites CTest del build Release pasan. Son pruebas de funcionamiento y regresión, no un certificado de calidad sonora.

El espectro principal usa el segundo completo de cada render, ventana Hann, banda 40 Hz–20 kHz y exclusión de ±3 Hz alrededor de armónicos de la fundamental. El residual se expresa respecto a la energía de esa banda. Incluye modulación, transitorios y otras componentes además de aliasing. **No debe leerse como aliasing en Rotary, resonancia autooscilante o reverberaciones.** En las pruebas estacionarias de distorsión y pulso, la inspección de las líneas y el aislamiento del algoritmo permiten atribuciones más concretas.

Los niveles son anteriores al Master. Un valor superior a 0 dBFS en la cadena flotante no prueba clipping de salida. El Master inicial de −29 dB atenúa el resultado pero no elimina aliasing ni corrige discontinuidades relativas. El pico interpolado usa `resample_poly` a 4× y es una estimación, no una medición certificada de true peak. El campo `first_edit_difference` solo corresponde a los pares de automatización. Los nombres `hot` representan los controles definidos en el probe, no la misma distorsión física en todos los efectos.

## Hallazgos

### S01 · Alta · El modo 8× puede empeorar el pulso

**Reproducción.** Motor a 48 kHz, nota 93 (1760 Hz), un oscilador de pulso con ancho 50 %, sin slop ni distorsión global. Residual espectral de −77,48 dB a 4× frente a −41,01 dB a 8×. También se reproduce con 96 kHz/4×, que comparte la frecuencia interna de 384 kHz. Las líneas adicionales incluyen 480, 800, 1120 y 1440 Hz.

**Causa localizada.** `src/PolyBLEPOscillator.cpp`, líneas 181–192. `walk()` comprueba `width < span` para decidir si el borde termina dentro de la muestra. Falta considerar la distancia `reached` hasta el comienzo del borde. Si este empieza cerca del final, el cierre puede corresponder a la muestra siguiente, pero se adelanta mediante `min(reached + width, span)`.

**Verificación independiente.** Pulso puro a 1760 Hz y frecuencia interna 384 kHz. Con fase inicial 0, residual de −40,88 dB tras remuestrear a 48 kHz. Con fase 0,12345, −82,33 dB. En una copia temporal, comprobar `reached + width < span` llevó el caso de fase 0 a −82,34 dB. La prueba localiza el problema, aunque todavía no valida toda la interacción con hard sync y morph.

**Acción.** Corregir el reparto de bordes entre muestras y añadir regresiones que barran fase, pitch, ancho, morph y sync. Hasta entonces, 8× no garantiza mejor calidad que 4×.

### S02 · Alta · Distorsión global sin antialiasing propio

**Reproducción.** Entrada senoidal 7001 Hz, pico 0,25, 48 kHz. Residual en banda de −113,22 dB con Distortion 0, −29,34 dB con 50 % y −23,91 dB con 100 %. Aparece una línea a 12995 Hz, correspondiente al repliegue de 5 × 7001 Hz sobre 48 kHz. La entrada al bloque es idéntica y los resultados no mejoran al cambiar el sobremuestreo del motor.

**Causa.** `src/P6Engine.cpp`, `applyCandidateDistortion()` y `process()`. La no linealidad asimétrica se aplica después de decimar las voces. Elegir 4× u 8× en el motor no sobremuestrea esta etapa.

**Impacto esperado.** Componentes no armónicas en notas brillantes o señales complejas. Con Distortion máximo, el tono de 997 Hz pasa de −15,05 a +3,09 dBFS RMS antes del Master, por lo que también cambia mucho la excitación de los FX siguientes.

**Acción.** Dar a esta etapa un tratamiento antialiasing propio y comparar a igual nivel de salida. Mantener el orden Start → Distortion → FX A/B → End y verificar latencia, bypass y compatibilidad de presets.

### S03 · Media · Persisten saltos de señal en controles y bypass

**Evidencia.** Dos instancias idénticas, una editada en t = 1 s. Cambiar Program Volume de 1 a 0,5 produce una diferencia de 0,1484 en la primera muestra. Cambiar Distortion de 0 a 0,5 produce 1,0176. Son diferencias respecto al control sin editar, no el movimiento normal de la onda.

Rotary Output de 0,5 a 1 produce una diferencia inmediata de 0,2242. Tube Output, con el mismo tipo de comparación y su recorrido correspondiente, comienza en cero y dispone de suavizado interno. `CharacterFx::setState()` asigna `rotaryGain` directamente.

Al desactivar globalmente los FX estándar en un seno continuo, el salto de muestra con Hall es 0,2166, frente a un máximo normal próximo de 0,0277. Chorus y varios otros FX muestran incrementos similares respecto a su movimiento normal. `P6Effects::process()` retorna el dry inmediatamente cuando `enabled` es falso. Cutoff y Shape también se actualizan sin una política general de suavizado en `P6Voice::setParams()`.

**Interpretación.** Las discontinuidades están confirmadas. Su audibilidad concreta depende del nivel, la fase y la señal. No se atribuye un clic a toda edición de filtro por el mero cambio de timbre.

**Acción.** Suavizar controles continuos y hacer crossfade del bypass. Mantener eventos de nota y modulación a velocidad de audio separados de ese suavizado para conservar ataques y respuesta musical. Verificar el recorrido real de automatización del host, que hoy lee parámetros por bloque.

### S04 · Media · Auto Level puede exagerar el ataque de Ferrofluid

**Reproducción.** Defaults, seno 997 Hz. Un segundo a pico 0,03 seguido de un segundo a 0,3. Auto Level ha acumulado compensación durante la entrada suave y no la retira a tiempo al abrirse el filtro con la entrada fuerte.

| Ventana | Auto Level OFF | Auto Level ON |
|---|---:|---:|
| Primeros 50 ms después del aumento | −11,43 dBFS RMS | −1,30 dBFS RMS |
| Últimos 200 ms del render | −11,32 dBFS RMS | −13,08 dBFS RMS |

La compensación añade unos 10,1 dB durante el ataque inicial respecto al mismo efecto sin Auto Level. `plugin/CharacterFx.cpp` usa seguimiento de potencia de 1,1 s para Ferrofluid y suavizado de ganancia de 0,2 s, con corrección permitida hasta aproximadamente +12 dB.

**Acción.** Revisar la velocidad de retirada de ganancia y su comportamiento ante saltos de nivel, con ataque/release diferenciados o una estrategia específica por dispositivo. Evaluar también ataques tras silencio y reducción de amplitud. La solución debe conservar el envelope follower y no convertir el efecto en un compresor involuntario.

### S05 · Media · El recorrido de Drive de Plasma pierde demasiada salida wet

**Reproducción.** Plasma Hybrid, 100 % wet, Output fijo en default, seno 997 Hz a pico 0,25. Subir Drive de 35 % a 90 % reduce RMS de −21,09 a −40,59 dBFS, aproximadamente 19,5 dB. Se reproduce a 44,1, 48 y 96 kHz.

**Causa.** `plugin/CustomCharacter.cpp`, línea 239. Se divide la salida saturada por un factor proporcional al Drive. Una vez saturada la forma de onda, la amplitud deja de crecer mientras la compensación continúa aumentando.

**Interpretación.** Es una ley de ganancia, no una inestabilidad numérica. Puede ser intencional como compensación de pequeña señal, pero perjudica la sensación de intensidad al aumentar Drive. Con mezcla parcial, la señal seca oculta la pérdida y cambia la proporción efectiva dry/wet.

**Acción.** Replantear la compensación para la zona saturada y medir pendiente entrada/salida, factor de cresta y energía por bandas. Preservar el modo Legacy y considerar compatibilidad para presets Hybrid existentes.

### S06 · Media · Neon aún necesita límites de calidad en ajustes extremos

**Evidencia.** A 48 kHz, seno 7001 Hz y defaults, residual de −76,19 dB. Con 100 % wet, Drive/Folds en 90 % y los demás controles por defecto, el residual sube a −16,06 dB. Plasma Hybrid exigido de forma análoga llega a −17,56 dB. Estas cifras describen esos escenarios concretos, no el sonido habitual de los dispositivos.

La implementación de Neon ya tiene ADAA y 4× internos. El problema pendiente está en su dominio extremo. La prueba existente contra 192 kHz, con otra configuración de Drive/Folds en 80 %, da diferencia de onda alineada de −51,17 dB a 251 Hz, −29,10 dB a 997 Hz y −31,48 dB a 4001 Hz. Esa comparación contiene diferencias de discretización y filtrado, no mide aliasing puro.

**Acción.** Definir un presupuesto espectral en todo el recorrido, especialmente entrada brillante y múltiples folds. Comparar ajustes antialiasing a igual salida y con una referencia de frecuencia elevada. No aumentar indiscriminadamente el sobremuestreo de todo el instrumento.

## Evaluación de todos los Character FX

| Dispositivo | Resultado favorable | Pendiente sonoro |
|---|---|---|
| Tube | Sin residuos significativos en los tonos estacionarios medidos incluso con Drive 90 %. Output suavizado. | Caracterización más amplia con acordes, IMD, sag y cambios rápidos. No hay un defecto nuevo confirmado en esta pasada. |
| Plasma Hybrid | Defaults coherentes entre frecuencias de muestreo. Sin señal residual apreciable en silencio. | S05, residuos con Drive alto y validación adicional de gating en notas muy suaves. Legacy no fue barrido en esta pasada. |
| Optical Spring | Respuesta al impulso presente y defaults consistentes entre 44,1/48/96 kHz. | En el caso wet exigido, sumar a mono pierde 7,58 dB de RMS con seno 997 Hz. Con defaults pierde solo 0,33 dB. Evaluar coherencia por bandas y entrada de banda ancha antes de tocar la matriz de pickups. |
| Ferrofluid | Diferencia de RMS menor de 0,01 dB entre las tres frecuencias en el tono default de 997 Hz. | Sobrecompensación transitoria S04 y comportamiento dependiente del nivel de entrada. |
| Neon Wavefolder | Defaults mucho más limpios que los ajustes extremos y RMS prácticamente idéntico entre las tres frecuencias en el tono de 997 Hz. | S06 y recorrido de niveles. En seno 440 Hz, defaults pasan de +4,45 dB relativos con entrada pico 0,1 a −7,31 dB con entrada pico 0,5. Es parte de su no linealidad, pero requiere una decisión musical sobre compensación. |
| Rotary | Silencio numéricamente despreciable. Movimiento y señal lateral conservados. | Suavizar Output. Validación mono en múltiples notas y velocidades. Su residual no armónico contiene el Doppler/AM intencional y no debe utilizarse como ranking de aliasing. |

La matriz de nivel confirma que la comparación entre dispositivos cambia con el nivel y el espectro. Una igualdad de posiciones de los controles no equivale a igualdad de volumen ni de distorsión. Auto Level no resuelve automáticamente todas esas diferencias.

## Motor y FX estándar

En el caso A6 a 48 kHz, pasar de 2× a 4× reduce el residual de sierra de −56,45 a −74,74 dB y el de hard sync de −51,42 a −69,02 dB. El triángulo llega a −111,74 dB a 4×. Son indicios favorables de la implementación existente y justifican conservarla al resolver S01.

Con resonancia de 0,95, el RMS del escenario medido varía aproximadamente 0,06 dB entre 2×/4×/8×. La componente autooscilante no coincide necesariamente con los armónicos de la nota y no se interpreta como aliasing.

El decimador 2× de 31 taps atenúa solo unos 17,18 dB a 26 kHz internos cuando el host funciona a 48 kHz. Su transición cerca de Nyquist es un compromiso de diseño que conviene incluir en las futuras pruebas, especialmente con Poly Mod. Esta respuesta por sí sola no prueba un defecto audible en un preset.

Los nueve FX estándar pasaron las pruebas adicionales de tono e impulso sin valores no finitos. Hay suavizado de parámetros en la topología activa. Queda el bypass discontinuo de S03 y la evaluación más larga de colas, densidad y cambios de tipo. No se ha demostrado aquí que las reverberaciones necesiten cambiar de algoritmo.

## Lo que salió bien y límites

No hubo NaN/Inf en los 465 renders nuevos. El DC medio máximo, excluyendo señales de diferencia de automatización, fue aproximadamente 1,98 × 10⁻⁵. En las pruebas de silencio, los dispositivos fueron cero numérico salvo Rotary, con RMS alrededor de −274,7 dBFS. Los seis Character mantuvieron RMS default a 997 Hz entre las tres frecuencias con una diferencia máxima de aproximadamente 0,14 dB, correspondiente a Rotary. Esto no implica equivalencia espectral completa.

Esta auditoría ejecutó el DSP compartido por el VST en Linux, sin instanciar el VST3 en un DAW. No volvió a recorrer los 500 presets de fábrica con cada combinación de efectos. Tampoco mide colas completas de hasta 180 s, todas las rutas y combinaciones de voces, jitter de automatización del host, Poly Mod completo, IMD exhaustiva, ni fidelidad contra hardware. El test de impulsos dura dos segundos y no permite afirmar un RT60 completo para reverbs largas. La matriz anterior de headroom no se presenta como recién ejecutada.

## Orden recomendado

1. S01, corregir bordes del pulso y asegurar la mejora monotónica de calidad en los escenarios de regresión.
2. S02, antialiasing local de la distorsión global y control explícito de su ganancia.
3. S03, suavizar controles continuos y bypass con pruebas de diferencia contra instancia de control.
4. S04 y S05, corregir transitorios de Auto Level y la ley de compensación de Plasma.
5. S06, acotar los extremos de Neon/Plasma con mediciones de banda y referencias a mayor frecuencia.
6. Extender la batería con acordes, IMD, Poly Mod, impulsos largos, compatibilidad mono por bandas y presets completos. Conservar las decisiones tímbricas que no tengan un defecto demostrado.

## Evidencia y reproducción

- `tools/sound_audit.cpp` genera los 422 renders principales. Un tercer argumento activa los 43 adicionales en otro directorio.
- `tools/analyze_sound_audit.py` calcula la tabla espectral y temporal con NumPy/SciPy.
- `tools/sound_pulse_probe.cpp` reproduce el oscilador aislado. Su formato es mono float32, distinto del estéreo del probe principal.
- [Métricas principales](measurements/sound_audit_153aa77/main/sound_metrics.csv), [pruebas adicionales](measurements/sound_audit_153aa77/extra/sound_metrics.csv) y [matriz de niveles](measurements/sound_audit_153aa77/character_level_matrix.csv).

Desde la raíz del repositorio, con CMake, compilador C++20 y Python con NumPy/SciPy instalados

```bash
cmake -S . -B build-sound -DCMAKE_BUILD_TYPE=Release
cmake --build build-sound --target p6character p6_character_level_matrix p6_neon_rate_probe -j2
g++ -O2 -std=c++20 -Iinclude -Iplugin tools/sound_audit.cpp build-sound/libp6character.a build-sound/libp6core.a -o build-sound/sound_audit
build-sound/sound_audit sound-renders
build-sound/sound_audit sound-extra extra
python3 tools/analyze_sound_audit.py sound-renders sound-results/main
python3 tools/analyze_sound_audit.py sound-extra sound-results/extra
build-sound/p6_character_level_matrix > sound-results/character_level_matrix.csv
g++ -O2 -std=c++20 -Iinclude tools/sound_pulse_probe.cpp build-sound/libp6core.a -o build-sound/sound_pulse_probe
build-sound/sound_pulse_probe sound-pulse
```

Para medir los archivos del pulso, descartar el primer segundo, remuestrear el segundo a 48 kHz con `scipy.signal.resample_poly`, aplicar Hann y calcular el residual en 40 Hz–20 kHz excluyendo ±3 Hz de cada armónico de 1760 Hz. La variante temporal utilizada solo cambia la condición de cierre mencionada en S01. No está incorporada al código productivo.
