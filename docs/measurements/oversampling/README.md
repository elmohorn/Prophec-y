# Coste del sobremuestreo · 7 de diciembre de 2026

Comparación del motor con `5c0297a`. Se mantienen los modos 1×, 2×, 4× y 8×, el factor seleccionado por el usuario y el filtro de salida de cada modo. Para tocar a 96 kHz con bloques cortos recomiendo empezar en 2×. El coste de 8× sigue siendo alto con modulación intensa.

## Qué cambió

El perfil inicial con gprof en Linux atribuyó aproximadamente el 30 % de las muestras de tiempo propio al recorrido de los bordes del oscilador y el 20 % al método de voz que incluye la reducción de frecuencia. Esas proporciones orientan la optimización y dependen de la instrumentación.

* El FIR recorre el búfer circular en dos tramos. Se elimina el módulo por coeficiente conservando el orden de acumulación.
* El oscilador reutiliza la geometría mientras forma, ancho de pulso y normalización permanezcan iguales. La fase, las esquinas y la sincronización siguen avanzando en cada muestra interna.
* La voz reutiliza relaciones de frecuencia y bases de corte cuando coinciden exactamente sus entradas. Un cambio de calibración invalida la base aunque la perilla siga quieta.
* Los filtros reutilizan coeficientes estables y recalculan al cambiar la frecuencia correspondiente. El estado de los polos sigue evolucionando en cada muestra.

## Mediciones

[Datos de las ejecuciones](timings.csv). Seis voces, bloques de 64 muestras, tres repeticiones por versión alternando el orden. Cada caso descarta 64 bloques iniciales y cronometra 300. La tabla usa la mediana de las tres medianas. A 96 kHz hay **666,7 µs** por bloque. La última columna cuenta los bloques que excedieron ese tiempo después del cambio, sobre 900. El CSV conserva el p99 y los retrasos de ambas versiones.

| Sistema | Factor | Modulación | Antes, µs | Después, µs | Reducción | Fuera de plazo |
|---|---:|---|---:|---:|---:|---:|
| Windows | 2× | Estable | 305,0 | 155,7 | 49,0 % | 0 |
| Windows | 2× | Intensa | 491,8 | 377,8 | 23,2 % | 0 |
| Windows | 4× | Estable | 691,7 | 330,7 | 52,2 % | 0 |
| Windows | 4× | Intensa | 1057,9 | 771,0 | 27,1 % | 900 |
| Windows | 8× | Estable | 1308,4 | 650,8 | 50,3 % | 56 |
| Windows | 8× | Intensa | 2105,9 | 1512,1 | 28,2 % | 900 |
| Linux | 2× | Estable | 228,3 | 119,0 | 47,9 % | 0 |
| Linux | 2× | Intensa | 299,4 | 232,8 | 22,3 % | 0 |
| Linux | 4× | Estable | 519,2 | 250,3 | 51,8 % | 0 |
| Linux | 4× | Intensa | 646,6 | 478,0 | 26,1 % | 9 |
| Linux | 8× | Estable | 1017,9 | 504,0 | 50,5 % | 41 |
| Linux | 8× | Intensa | 1290,6 | 966,4 | 25,1 % | 900 |

El caso estable mantiene un acorde. El exigente añade sync, Poly Mod, deriva, resonancia, cambios de calibración y ancho de pulso, pitch bend y reasignación de voz. Los tiempos corresponden a P6Engine en Release, con escritura de archivos fuera del cronómetro. La carga del sistema puede producir picos. Falta medir el conjunto con JUCE, Character FX, editor y controlador de audio en el DAW. La [auditoría anterior del procesador](../processor_8e20e10/README.md) incluye trabajo adicional y sus tiempos no son directamente comparables.

## Equivalencia del audio

La matriz combina 44,1, 48 y 96 kHz, los cuatro factores y los dos escenarios. Cada comparación incluye 559.104 cuadros estéreo en doble precisión, incluido el calentamiento. Se comparan las dos versiones dentro de cada plataforma. Las tres repeticiones de Linux y las tres de [Windows Server 2022](https://github.com/elmohorn/Prophec-y/actions/runs/47906493912) dieron audio idéntico bit a bit entre ambas versiones.

En Linux también coincidieron bit a bit los primeros 4.096 cuadros de cada uno de los 770 programas incluidos a 96 kHz y 8×. A mitad del ataque se mueve la rueda, se aplica pitch bend y entra una séptima nota. Se usa el motor directamente, sin el secuenciador ni la calibración de salida del envoltorio. Esta prueba corta cubre ataques y cambios de voz. Las colas largas y el comportamiento del DAW quedan fuera.

## Reproducción

Usar el mismo compilador y opciones para ambas revisiones. En Linux se utilizó GCC 14.2 en AMD EPYC 9V74. Desde la raíz de la revisión optimizada, con un directorio temporal nuevo, se puede compilar la misma sonda contra ambos motores.

```sh
set -eu
tmp=$(mktemp -d)
mkdir "$tmp/base"
git archive 5c0297a | tar -x -C "$tmp/base"
cp tools/audit_oversampling.cpp "$tmp/base/tools/"
printf '\nadd_executable(p6_audit_oversampling tools/audit_oversampling.cpp)\ntarget_link_libraries(p6_audit_oversampling PRIVATE p6core)\n' >> "$tmp/base/CMakeLists.txt"
for v in old new; do
  src=.
  if [ "$v" = old ]; then src="$tmp/base"; fi
  cmake -S "$src" -B "$tmp/$v" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$tmp/$v" --target p6_audit_oversampling
  probe="$tmp/$v/p6_audit_oversampling"
  "$probe" "$tmp/$v.raw" > "$tmp/$v.csv"
  "$probe" "$tmp/$v-bank.raw" plugin/assets/presets/sequential_factory.syx plugin/assets/presets/sequential_omom.syx
done
cmp "$tmp/old.raw" "$tmp/new.raw"
cmp "$tmp/old-bank.raw" "$tmp/new-bank.raw"
```
