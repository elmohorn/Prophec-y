# Seis voces de Character FX

**Lectura de la matriz histórica.** La columna `setting` conserva los nombres utilizados al renderizar. La fila `voice` corresponde al ajuste artístico completo que luego se adoptó para los presets de fábrica. Para los controles vigentes y la captura de la interfaz, consultar la [bitácora de la rama](../../ESTADO_RAMA_SONIDO_Y_CHARACTER.md).

Los seis ajustes son los valores iniciales de Character de los presets de
fábrica. El efecto se selecciona con el selector habitual. Los cambios hechos
durante el uso se guardan al guardar el preset. La ventana recibe el RMS de la diferencia
entre salida y entrada alineadas en el tiempo. La luz local responde a esa
diferencia. Spring usa además la energía de sus tomas para mover la imagen de
las espiras y Rotary orienta el reflejo según la posición del rotor de agudos.

La matriz contiene 150 renders de cuatro segundos a 48 kHz con cuatro fuentes
musicales (bajo, lead con sync, acorde y pad con Poly Mod sobre PWM), seno de
220 Hz y par de tonos de 220/337 Hz. Se sueltan las notas a los dos segundos.
Por fuente se mide bypass y, para cada dispositivo, el control principal al
20 %, de fábrica y al 85 %, además de la voz completa. Para Rotary se varía
Motion, para Ferrofluid Cutoff y para los restantes Drive. El lead cambia de
forma de onda durante la nota. Se usó un nivel fijo de entrada y Auto Level
desactivado. Las comparaciones de armónicos, brillo y envolvente son relativas
al nivel de la propia señal. La selección de los seis ajustes es artística.

**Columnas en dB.** level es la potencia estéreo ponderada K de los dos primeros
segundos. attack y tail son diferencias frente a ese nivel en 0–50 ms y
2,1–3 s. mono compara RMS de la suma normalizada y RMS estéreo. brightness mide
la fracción de energía sobre 3 kHz. harm compara los armónicos 2–10 con la
fundamental. imd compara seis productos de intermodulación seleccionados con
las dos portadoras. La FFT usa una ventana Hann de un segundo desde t=1 s.
Los indicadores espectrales son específicos del estímulo. La tabla registra
audio del motor y el insert de Character, antes del Master del VST.

| Voz | Resultado medido en el ajuste completo |
|---|---|
| Velvet Bias | Armónicos del seno −25,8 dB respecto de la fundamental |
| Arc Strike | Armónicos −14,2 dB y productos de intermodulación −15,4 dB |
| Long Wire | Cola del bajo a −6,8 dB respecto del tramo tocado |
| Magnetic Sweep | Energía sobre 3 kHz en el lead −21,2 dB frente a −8,1 en bypass |
| Amber Fold | Armónicos −0,7 dB respecto de la fundamental |
| Fast Cabinet | Relación mono/estéreo de −3,7 dB en el acorde |

El renderizador de diagnóstico recibe tipo, etiqueta y carpeta de salida.
Lee por stdin parejas de ID de parámetro y valor normalizado. Los valores están en
plugin/CharacterFx.h. Un stdin vacío utiliza
los ajustes iniciales. Los archivos f32 son estéreo intercalado.

[Demostración audiovisual de los seis ajustes](Character-FX.mp4)

Cada segmento reproduce la misma frase de cuatro segundos seca y procesada.
Para la demo se igualó la potencia estéreo ponderada K durante los primeros
tres segundos de cada frase. Las cámaras son capturas del HTML de producción
en Chromium alimentadas con la telemetría de ese render a 12 cuadros/s.

Como comprobación de margen se aplicaron los seis ajustes a trece presets
de salida alta en ambas posiciones. Los 156 renders de seis segundos fueron
finitos con Master −29 dB. El pico de muestra más alto fue −0,56 dBFS en
Brainscanners con Fast Cabinet al final. En ese mismo caso se extendió la
prueba a veinte segundos en 44,1/48/96 kHz. Los picos entre muestras estimados
a 8× fueron −0,65/−0,59/−0,62 dBTP.

En nueve renders adicionales se automatizaron ancho de pulso y corte sobre
acordes de seis notas con sync y Poly Mod a esas tres tasas. Tras soltar las
notas se midieron siete segundos de cola. Los nueve renders fueron finitos
y llegaron por debajo de −120 dBFS durante el último segundo.
