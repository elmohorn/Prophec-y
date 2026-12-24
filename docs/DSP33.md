# DSP-33 · Auto Level en Character FX

Las instancias nuevas usan Auto Level y la referencia de fábrica de cada dispositivo. El perfil se guarda en la versión 14 con el mismo tamaño que la 13. Los estados 1–13 conservan su compensación original, también al navegar por presets. Para probar el perfil nuevo usar una instancia nueva. Las versiones anteriores del plugin no leen el estado 14.

El detector compara la energía estéreo con ponderación K antes y después de la mezcla alineada. El cálculo excluye la diferencia manual de Output respecto de fábrica. El audio conserva la mezcla lineal, con corrección adaptada al resultado real, hasta ±12 dB. El detector se ajusta rápidamente durante los primeros 140 ms con señal y luego suaviza la ganancia con una constante de 200 ms. Al pasar a bypass la corrección vuelve a unidad siguiendo la mezcla. Se conserva el límite de recuperación de Ferro.

## Matriz reproducible

Ejecutar p6_character_match_tests con argumento 0 (apagado), 1 (anterior) o 2 (nuevo). Columnas por dispositivo, amplitud, frecuencia, diferencia ponderada de 0–200 ms, 200–2000 ms y 2–3 s en dB, pico relativo a la amplitud. Sin argumento se ejecuta el subconjunto de CI y se comprueba bypass. Son señales técnicas a 48 kHz, tres frecuencias por cuatro amplitudes, con mezcla de fábrica. La medición es previa al Master y no equivale a una prueba de escucha o LUFS integrado.

| Dentro de ±1 dB | Apagado | Anterior | DSP-33 |
|---|---:|---:|---:|
| Primeros 200 ms | 13/72 | 11/72 | 52/72 |
| Último segundo | 12/72 | 35/72 | 72/72 |

La mayor desviación estable fue 0,30 dB. El ataque varió entre −2,08 y +2,24 dB. Los resultados no garantizan igualdad en transitorios, colas, otras mezclas o al automatizar. Output y Master siguen permitiendo sobrecarga.

Prueba adicional a 220 Hz con Mix al 25, 50, 75 y 100 %. Las 24 combinaciones quedaron a menos de 0,15 dB en el último segundo. En Spring se limita la ganancia inicial durante 50 ms en función de la mezcla para evitar amplificar el intervalo previo a los primeros retornos. Con Mix al 100 % el desvío de los primeros 200 ms bajó de +4,08 a +2,04 dB.
