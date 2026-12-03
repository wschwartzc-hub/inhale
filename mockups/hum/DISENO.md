# HUM · de la voz a los acordes (diseño)

Tercer plugin de ECO Audio, hermano de INHALE y EXHALE. Cantas o tarareas lo que tienes en la cabeza y HUM lo
convierte en acordes MIDI (2 a 5 voces), con bajo y melodía, en el género que elijas. Eliges escuchando, sin
necesidad de saber teoría; el nombre de cada acorde y por qué funciona aparecen para ir aprendiendo.

Renders: `renders/hum-es.png`, `renders/hum-en.png` y `renders/hum-colores.png` (verde oliva, salvia y granate).
Se generan con `Mockup.cpp` (ver `CMakeLists.txt`), que usa las mismas piezas de la interfaz que INHALE y EXHALE.

## Cómo se usa

1. Pones HUM en la pista de tu voz (en FL Studio, en el canal del mixer de tu micrófono) y eliges el género.
2. Dices qué vas a cantar (**¿QUÉ CANTAS?**) y pulsas **REC**: graba sincronizado con el DAW, como INHALE.
   También se puede soltar un audio sobre la pantalla VOZ.
3. Al parar aparecen tus notas en **VOZ** y debajo la fila de **ACORDES**, ya enlazados entre sí.
4. **ESCUCHAR** los toca con el sonido de prueba encima de tu beat.
5. Tocas un acorde y eliges entre sus **3 opciones**; los vecinos se reajustan solos.
6. Ajustas voces, color, riqueza, ritmo… y arrastras **ACORDES**, **BAJO**, **MELODÍA** o **TODO** a FL Studio.

## Secciones

**Barra superior**: presets, **IN** (los acordes suenan en su lugar de la línea de tiempo), **SYNC**/BPM del DAW,
**MIDI** (MIDI en vivo hacia otro instrumento del DAW, donde el DAW lo permita), idioma, guardar, reiniciar, menú.

**VOZ**
- REC y ESCUCHAR.
- ¿QUÉ CANTAS?: **MELODÍA** (arma la progresión que acompaña tu melodía), **NOTA ALTA** (tu nota es la de arriba
  del acorde y lo arma debajo), **BAJO** (tu nota es el bajo y lo arma encima), **ACORDE** (un tarareo largo = un
  acorde, con sus opciones) y **CAPAS** (cantas voz por voz, hasta 4 capas, y las ajusta al acorde real más cercano).
- Pantalla con tus notas sobre los compases, la curva real de tu voz detrás, notas dudosas punteadas, afinación
  general corregida (en cents), el compás elegido resaltado y el cabezal de reproducción. Las notas se pueden
  arrastrar para corregirlas.
- TONO (detectado, con su seguridad), AUTO y FIJAR para que las siguientes tomas encajen en la misma canción.
- CAPA 1–4 y zoom.

**ACORDES**: un bloque por tramo con el nombre del acorde (cifrado americano) y su función (i, VI maj7…); el
candado marca los fijados. Debajo, los GOLPES (el ritmo de los acordes) y el BAJO. Teclas para arrastrar al DAW:
ACORDES, BAJO, MELODÍA y TODO (un .mid con las tres pistas).

**PROGRESIONES**: la biblioteca de progresiones ganadoras del género, ordenadas por cuánto encajan con lo que
cantaste (%) y por cuánto se usan en éxitos (puntos). Cada una muestra su función, sus acordes en tu tono y su
carácter (la más usada, con tensión, épica, oscura, nostálgica…). Elegir una la aplica a tu melodía. **MÍAS**
guarda tus favoritas.

**ACORDE** (el elegido)
- 3 opciones: **SEGURA**, **CON COLOR** y **ATREVIDA**, con su función y cuánto encajan.
- Teclado con las notas del acorde y tu nota en ámbar.
- Por qué funciona, en una línea (qué es tu nota dentro del acorde y cómo entra desde el anterior).
- FIJAR, MÁS COMO ESTE (las siguientes propuestas se inclinan a ese color), SORPRÉNDEME y FAVORITA.

**GÉNERO** (20): pop, trap, R&B, neo-soul, reggaetón, dembow, afrobeats, amapiano, house, lo-fi, gospel, drill,
bachata, corridos, salsa, balada, EDM, cine, jazz y rock. Cada uno define qué acordes usa, cuántas notas, en qué
registro, sus progresiones típicas, su ritmo y su humanizado.

**COLOR** (oscuro → luminoso), **RIQUEZA** (simple → rico: de tríadas a acordes con 7ª, 9ª, 11ª, 13ª),
**HUMANIZAR** (tiempo y fuerza) y **SWING**.

**ARREGLO**: **VOCES** 2–5, **DISPOSICIÓN** (cerrada, abierta, amplia), **REGISTRO** (octava −2 a +2),
**CAMBIO** (un acorde cada 2 compases, 1, 1/2 o 1/4) y **RITMO** (sostenido, tu voz, el del género, arpegio,
rasgueo, stabs).

**SONIDO DE PRUEBA**: piano, piano eléctrico, pad, cuerdas, órgano y pluck (sintetizados, sin muestras), y su
volumen. Solo sirve para escuchar: al DAW va el MIDI.

## Motor

Detección de notas propia (pYIN) sobre la toma, corrección de afinación general, segmentación que ignora vibrato
y entradas desde abajo, tono por perfiles de mayor/menor y modos, candidatos por tramo puntuados por encaje con lo
cantado + estilo del género + transiciones de la biblioteca, mejor camino (Viterbi) con las 3 mejores opciones por
tramo, voces con enlace suave (programación dinámica sobre inversiones y disposiciones) y MIDI con `juce::MidiFile`.
La biblioteca y las reglas de cada género están escritas por nosotros: sin bases de datos de terceros ni IA, sin
problemas de licencia y con resultados predecibles.
