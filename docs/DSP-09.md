# DSP-09 · Centrado del unísono de una voz

19 de diciembre de 2026 · alpha/sonic-01 · Referencia 489aed0

## Qué cambia

La primera voz ocupa el extremo izquierdo de la distribución de Pan Spread. En unísono de una sola voz siempre se usaba esa posición sin otra voz que la compensara. El motor ahora centra la fuente antes de los efectos con panorámica de potencia constante. La apertura almacenada sigue disponible para polifonía, unísono múltiple y Chord. Las demás voces conservan su posición durante las colas. Al cambiar de modo con la voz activa, el ángulo recorre la transición en 5 ms.

No se editaron los archivos de presets. También cambia la reproducción de sesiones anteriores que usen unísono de una voz con Pan Spread abierto. Es una decisión de diseño de Prophec-Y sin validación directa contra un Prophet-6 físico.

## Comparación

Se repitieron las 1540 tomas de [DSP-08](DSP-08.md) con ambas versiones del motor. El [CSV](../calibration/dsp09/compare.csv) detalla los 40 programas de una voz en las dos posiciones de la rueda. Con apertura cero, 23 programas quedaron idénticos. Con apertura distinta de cero, los 17 restantes redujeron su diferencia absoluta entre canales en ambas posiciones. Los otros 730 programas también fueron idénticos. En total 1506 pares coincidieron byte por byte a la salida estéreo flotante de 32 bits.

| Programa con rueda abajo | L−R anterior | L−R nuevo |
| --- | ---: | ---: |
| Factory 159 · LightStringy | +28,70 dB | −0,08 dB |
| Factory 103 · Terrormin | +18,18 dB | −0,31 dB |
| OMOM 197 · W. Sync Solo MD | +13,11 dB | +0,10 dB |

En los 34 casos modificados el desequilibrio máximo bajó de 28,70 a 2,58 dB. El pico máximo estimado a 4× quedó en −16,49 dBTP y la pérdida máxima en mono fue 0,95 dB. Las etapas posteriores pueden cambiar el nivel al recibir una distribución distinta. El RMS varió entre −0,89 dB en Low Drone y +2,78 dB en Telemetry SH. Conviene escuchar estos extremos antes de compensar ganancias.

Quedan nueve de los 16 programas inicialmente señalados con una diferencia superior a 6 dB. Boa Bass usa dos voces y conserva la pérdida en mono documentada en DSP-08. Próxima comparación propuesta en acordes y notas aisladas, separando panorama de cada voz y efectos.

## Reproducción

Compilar el renderizador de DSP-08 en cada revisión con sus propios encabezados y biblioteca. Usar las rutas /tmp/before y /tmp/after para los dos ejecutables, respectivamente. Desde la raíz actual ejecutar en Linux con NumPy y SciPy.

```sh
for version in before after; do
  mkdir -p ../${version}09
  seq 0 7 | xargs -P8 -n1 sh -c '/tmp/"$1" "../${1}09" "$2" 8 >"../${1}09/$2.csv"' _ "$version"
done
g++ -O2 -std=c++20 -Iinclude tools/dsp09_inventory.cpp build/libp6core.a -o /tmp/inv09
/tmp/inv09 >/tmp/inventory09.csv
python tools/dsp09_compare.py ../before09 ../after09 /tmp/inventory09.csv >/tmp/compare.csv
python tools/dsp09_listen.py ../before09 ../after09 /tmp/ab.wav
```

El WAV reproduce en orden los tres programas de la tabla. En cada par suena primero la referencia y después la corrección con ganancia común. Pasaron las pruebas del núcleo, incluidas transiciones a 44,1/48/96 kHz y 1×/2×/4×/8×, y la integridad WebView. Queda validar el plugin en un DAW.
