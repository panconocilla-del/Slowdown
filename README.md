# REEL-X Speed

Plugin VST3 de una sola perilla: cambia la velocidad de la cinta (varispeed) de 0.50x a 1.50x. El tono y la duración cambian a la vez, como en una cinta real. En la pantalla verde, una tortuga se duerme cuando la velocidad baja y sale disparada cuando sube.

- Por debajo de 1x el sonido se queda atrás y se alarga.
- Por encima de 1x se acelera hasta alcanzar otra vez el audio de la pista y, una vez sincronizado, sigue a 1x.
- Al darle al play en Ableton, o al saltar a otro punto de la canción, empieza de nuevo sincronizado.
- El LED rojo se enciende mientras el sonido va por detrás de la pista.

## Compilar

GitHub Actions lo compila para Windows en cada push. El resultado (`REEL-X-Speed-Windows.zip`) queda en la rama `builds`.

En local: `cmake -S . -B build && cmake --build build --config Release --target ReelXSpeed_VST3`

# PITCH PILL

Pitch shifter VST3, en la carpeta `pitch-pill/`. Cambia el tono sin cambiar la duración: de −24 a +24 semitonos, con cents y dos modos, FAST (unos 50 ms de latencia) y HQ (unos 120 ms, mejor para cambios grandes). En la pantalla hay un blíster de 12 cápsulas: cada semitono saca media cápsula y los cents van rompiendo la siguiente. Usa Signalsmith Stretch (licencia MIT, en `pitch-pill/third_party`). El resultado de la compilación queda en la rama `builds-pitch`.
