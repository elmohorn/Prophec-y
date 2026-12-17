# SON-01 · Auditoría de identidad de Reference A

17 de diciembre de 2026 · Rama alpha/analog-behavior, revisión 4a2f176. El motor de calibración coincide con la medición inicial de SON-01. No se modificaron presets ni DSP.

## Decisión

Mantener RA000 como referencia provisional de regresión. No recalibrar el motor con una única fuente. Excluir RA024, RA067, RA099 y RA266 del comparador general y de la escucha general por defecto. Conservar los nombres históricos para poder repetir los experimentos. No asignar los recortes a los programas alternativos ni inferir un desplazamiento de banco.

## Cobertura

Se contrastaron las 16 filas del inventario original y RA266, que solo figuraba en la serie recuperada. Los 17 números concuerdan con los nombres del banco de fábrica, incluidas tres abreviaturas P5. Esto solo valida el catálogo. Cinco extractos tienen WAV, SysEx y eventos verificables por SHA-256. Los SysEx de esos cinco coinciden byte a byte con el banco. Las otras doce entradas quedan pendientes de audio. Ver [inventario unificado](../calibration/son01/identity/inventory.csv).

Los manifiestos privados de la versión 0.7 documentan 13,390–18,064 s para Brassed Off, 118,514–123,064 s para Solid Bass y 306,214–311,364 s para Carpenter Square. Para el primero se usa el recorte recuperado, no el intervalo alternativo que comienza en 13,173 s. El informe syncstack_report_v09.json de 0.9 registra 1176,164–1181,364 s de la demo de Wolfgang S Vukan. Solo se dispone de 1,6 s aislados para esta prueba. El seguimiento histórico de PolyModster contiene varias notas MIDI 36. El recorte de 0,52 s no identifica por sí solo cuál fue. No se pudo verificar visualmente el cambio de programa en la fuente completa. Los paquetes de escucha reutilizan extractos y no son tomas independientes.

## Resultados

Errores espectrales logarítmicos medianos en dB con el MIDI reconstruido sin transposición. Menor es mejor. La alternativa es el vecino con menor error, excluyendo la etiqueta. La última columna muestra el primer puesto por mediana al bajar una octava, mantenerla y subirla.

| Recorte | Etiqueta histórica | Puesto de 9 | Error | Alternativa | Error | Primeros por octava |
|---|---|---:|---:|---|---:|---|
| RA000 | Brassed Off | 1 | 6,22 | 007 DeepSyncLead | 8,76 | 007 / 000 / 000 |
| RA024 | Solid Bass | 9 | 13,92 | 023 TwinCity Kitty | 8,54 | 023 / 023 / 023 |
| RA067 | Carpenter Square | 4 | 11,14 | 064 AiryPhazepluk | 7,91 | 062 / 064 / 064 |
| RA099 | PolyModster | 3 | 13,11 | 098 Synth Noise Drips | 8,89 | 098 / 098 / 098 |
| RA266 | Sync Stack | 3 | 10,38 | 264 SoStacked | 7,23 | 264 / 264 / 264 |

- **000.** Primero en espectro y forma por bandas, en los cuatro arranques por error espectral a la altura original. Es una coincidencia relativa.
- **024.** Se mantiene la [decisión anterior](SON-01-RA024.md). El resultado de 8,54 usa el MIDI histórico, diferente de las reconstrucciones corregidas del análisis anterior.
- **067.** El 064 también gana por bandas y envolvente sin transponer. El 067 tiene ambos osciladores una octava abajo y sin efectos activos. En 3,54–4,00 s la referencia y el render 067 sin ejecución previa presentan un pico dominante cercano a 44 Hz frente a 87 Hz en 064. La coincidencia global del 064 no basta para descartar errores de timbre o interpretación. No ajustar PWM con este recorte.
- **099.** 098 gana en espectro, pero 099 gana en envolvente a las tres alturas. La ventana corta y el inicio reconstruido limitan la inferencia.
- **266.** 264 gana en espectro en los doce cruces. Sin transponer, 265 gana por bandas y 266 por envolvente. El 266 tiene sync activado y los programas 264 y 265 lo tienen desactivado. No ajustar hard sync según este resultado. La métrica armónica histórica busca cerca de 88 Hz y no debe interpretarse como detector independiente al transponer.

## Método y controles

Cinco recortes por nueve programas por tres alturas por cuatro ejecuciones previas (0, 0,5, 1,5 y 3 s) dan 540 renders, no 540 grabaciones independientes. Selección por distancia numérica, desempate hacia el número menor, sin envolver el banco y sin utilizar los ocho programas reservados. Son controles locales, no una búsqueda por similitud en los 500 sonidos. El banco no está ordenado por similitud acústica. La reconstrucción MIDI puede depender del programa supuesto. Un error propio del emulador puede favorecer otro preset.

48 kHz, 2×, cola de 2 s y métricas de [SON-01](SON-01.md). Cada comparación usa el mismo MIDI para los nueve candidatos. La transposición cambia las notas en ±12 semitonos, manteniendo la referencia fija. Los 20 resultados base originales coinciden dentro de 0,000001 en las tres métricas. El reproductor de auditoría usa la octava reconstruida, ejecución previa cero, RMS común y el mismo recorte temporal para ambos renders. No selecciona la mejor fase. La comparación perceptual es exploratoria.

[Resultados base](../calibration/son01/identity/scores.csv) · [Octavas](../calibration/son01/identity/octaves.csv) · [Clasificación](../calibration/son01/identity/ranking.csv)

## Reproducción

Con el entorno y los archivos privados de SON-01, desde la raíz del proyecto.

```sh
python tools/son01_identity.py build/p6_render_events_cal reference_private/identity calibration/son01/identity
python tools/son01_identity.py build/p6_render_events_cal reference_private/identity calibration/son01/identity --octaves
python tools/son01_rank.py
python tools/test_son01_identity.py
python tools/son01_identity_player.py reference_private/identity reference_private/identidad.html
```

El test de consistencia solo necesita las tablas publicadas y las dependencias Python. La opción --include-disputed del comparador permite reproducir los resultados históricos. Para validar una etiqueta se requiere el programa identificado en la toma original o una fuente independiente con programa y ejecución documentados. Priorizar 067 y 266. El usuario no necesita un instrumento físico.
