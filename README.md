# REEL-X Speed

Plugin VST3 de una sola perilla: cambia la velocidad de la cinta (varispeed) de 0.50x (una octava abajo) a 2.00x (una octava arriba). El tono y la duración cambian a la vez, como en una cinta real. En la pantalla verde, una tortuga camina, corre y saca fuego según la velocidad. Doble clic en el número para escribirlo: `0.873`, `150%` o `-3 st`.

- Por debajo de 1x el sonido se queda atrás y se alarga.
- Por encima de 1x se acelera hasta alcanzar el audio de la pista. Cuando ya no queda cinta entra el TURBO: el tono sigue arriba, sin cambiar la duración. Usa el mismo motor en el tiempo que PITCH PILL, así que el plugin informa a Ableton de 25 ms de latencia, que se compensan solos.
- En Ableton aparece en la carpeta `panconocilla`, junto a PITCH PILL.
- Al darle al play en Ableton, o al saltar a otro punto de la canción, empieza de nuevo sincronizado.
- La cinta guarda dos minutos. Si se llena, vuelve al presente con un fundido y sigue lenta.
- SYNC (1/4, 1/2, 1, 2 o 4 compases): por debajo de 1x, la cinta vuelve a engancharse a la canción en cada división del tempo.
- PRESETS con ajustes listos. Todos los saltos llevan un fundido de 8 ms para que no suene un clic.
- El LED rojo se enciende mientras el sonido va por detrás de la pista.

## Compilar

GitHub Actions lo compila para Windows (VST3) y Mac (VST3 y AU) en cada push a `main`. Los resultados quedan en las ramas `builds` y `builds-mac`. La rama `mejoras` deja los suyos en `prueba-builds`, `prueba-builds-mac`, etc. La versión de Mac no está notarizada por Apple.

En local: `cmake -S . -B build && cmake --build build --config Release --target ReelXSpeed_VST3`

# PITCH PILL

Pitch shifter VST3, en la carpeta `pitch-pill/`. Cambia el tono sin cambiar la duración: con un fader continuo; la perilla CENTS mueve el mismo valor de cent en cent. El tono tiene 4801 valores, de −24.00 a +24.00: en el fader el tirador sigue al ratón uno a uno (unos 15 cents por píxel), sin aceleración, y con Shift un cent son cuatro píxeles; la rueda va cent a cent, y los botones − y + mueven un semitono y conservan los cents. La ventana se ve al 100, 150 o 200 % (botón de arriba): el tamaño se guarda con el proyecto y lo hereda el siguiente PITCH PILL que se abra. Tiene cuatro modos: LIVE (25 ms, también con KEEP VOICE) y FAST (60 ms), con un motor en el tiempo que mantiene cuerpo y nivel en voz y bajo, y HQ (132 ms, o 162 a partir de 88,2 kHz), para acordes y mezclas: por debajo de 1,5 kHz usa un motor propio de granos con fase enganchada (`ChordShifter.h`) y por encima Signalsmith Stretch. DRUM (50 ms) es para batería. En la pantalla se elige el intervalo y se escriben la frecuencia de origen, la de destino o el ratio (0,25 a 4). FORMANT cambia el carácter de la voz, KEEP VOICE lo mantiene natural al mover la nota y MIX mezcla con el original. En la pantalla hay un blíster de 12 cápsulas: cada semitono saca media cápsula y los cents van rompiendo la siguiente. Usa Signalsmith Stretch (licencia MIT, en `pitch-pill/third_party`). El resultado de la compilación queda en las ramas `builds-pitch` y `builds-pitch-mac`.

Pruebas de audio: `tests/pitch_test.cpp`, `tests/level_test.cpp` y `tests/quality_test.cpp` (HQ contra LIVE y KEEP VOICE) se compilan solas y corren en cada subida; `tests/full_test.cpp` maneja la ventana entera `tests/mouse_test.cpp` arrastra el fader con el ratón del sistema, píxel a píxel, y `tests/host_test.cpp` carga el `.vst3` terminado en un host (se compilan con `-DPILL_TESTS=ON`). Compilar en local: `cmake -S pitch-pill -B build-pill && cmake --build build-pill --config Release --target PitchPill_VST3`.
