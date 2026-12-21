# REEL-X Speed

Plugin VST3 de una sola perilla: cambia la velocidad de la cinta (varispeed) de 0.50x a 1.50x. El tono y la duración cambian a la vez, como en una cinta real. En la pantalla verde, una tortuga se duerme cuando la velocidad baja y sale disparada cuando sube.

- Por debajo de 1x el sonido se queda atrás y se alarga.
- Por encima de 1x se acelera hasta alcanzar otra vez el audio de la pista y, una vez sincronizado, sigue a 1x.
- Al darle al play en Ableton, o al saltar a otro punto de la canción, empieza de nuevo sincronizado.
- El LED rojo se enciende mientras el sonido va por detrás de la pista.

## Compilar

GitHub Actions lo compila para Windows en cada push. El resultado (`REEL-X-Speed-Windows.zip`) queda en la rama `builds`.

En local: `cmake -S . -B build && cmake --build build --config Release --target ReelXSpeed_VST3`
