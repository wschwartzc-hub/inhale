# INHALE · Swell Generator

**ECO Audio** · VST3 / Audio Unit / app independiente · macOS y Windows · interfaz en español e inglés

INHALE crea el swell que entra **antes** de cada palabra: graba la voz, eliges las palabras y el efecto
«inhala» hacia cada una, terminando exactamente donde empieza la palabra.

- **12 modos:** Clásico (reverb en reversa), Eco, Shimmer, Cinta, Grano, Vacío, Dub, Gate, Reversa, Nube, Riser y Lo-Fi.
- **Ritmo:** suave o con patrones (parejo, puntillo, tresillo, swing, 3-3-2, clave, dembow, galope, acelera, azar o tu propio patrón de 16 pasos).
- **Espacio:** mono, ancho o **ping-pong** entre izquierda y derecha.
- **Stutter:** cortes de la palabra (o del swell) que se repiten y se aceleran hacia la palabra, con redoble, afinación y gate.
- **IN:** con IN encendido, los swells suenan en su lugar en la línea de tiempo de tu DAW, antes de cada palabra elegida. Sin arrastrar nada.
- **Arrastra al DAW:** o lleva el swell a una pista como audio (WAV de 24 bits).
- 18 presets de fábrica, presets propios, y todo (incluida la toma) se guarda con tu proyecto.

![INHALE](docs/inhale.png)

## Instalar

Descarga el instalador de la [última versión](../../releases/latest) (o, mientras no haya una, de la
pestaña **Actions** → la última ejecución de «Compilar INHALE» → *Artifacts*):

| Sistema | Archivo | Qué instala |
|---|---|---|
| macOS 11 o más nuevo (Apple Silicon e Intel) | `INHALE-x.y.z-macOS.dmg` → «Instalar INHALE.pkg» | VST3, Audio Unit y app |
| Windows 10/11 (64 bits) | `INHALE-x.y.z-Windows-Setup.exe` | VST3 y app (con acceso en el menú Inicio) |

Los dos instaladores te dejan elegir qué formatos instalar, muestran la licencia y se ven en español
o en inglés según el idioma de tu sistema. Para desinstalar: en Mac, «Desinstalar INHALE» dentro del
mismo .dmg; en Windows, Configuración → Aplicaciones → INHALE.

> Sin certificados de Apple, macOS puede decir que no puede comprobar que el instalador esté libre de
> malware. Ciérralo, abre **Ajustes del Sistema → Privacidad y seguridad**, baja hasta el aviso de
> «Instalar INHALE» y pulsa **Abrir de todos modos** (en macOS 14 o anterior también sirve clic derecho →
> Abrir). Solo se pide una vez. Con los secretos de firma configurados (ver abajo) el aviso desaparece.
>
> En Windows, si aparece «Windows protegió tu PC», pulsa **Más información → Ejecutar de todas formas**.
> Ese aviso sale con los instaladores nuevos que todavía no tienen firma de código.

## Cómo se usa

1. Pon INHALE como efecto en tu pista de voz.
2. Pulsa **REC** y dale play a tu DAW: graba la toma mientras suena (pulsa REC otra vez para terminar).
   También puedes soltar un archivo de audio en la pantalla **TOMA**.
3. Haz clic en una palabra. Con Mayús (o Cmd) eliges varias; doble clic marca un inicio nuevo.
4. Elige **MODO**, **PATRÓN** y **ESPACIO**, y la **DURACIÓN** del swell (de 1/16 a 2 compases).
5. Con **IN** encendido, al reproducir, el swell suena antes de cada palabra elegida.
   **ESCUCHAR** lo prueba sin el DAW, y **ARRASTRA AL DAW** lo lleva a una pista.

## Compilar

Necesitas CMake 3.22+ y un compilador de C++20 (Xcode en Mac, Visual Studio 2022 en Windows).
JUCE 8 se descarga solo.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Pruebas (detección de palabras, todos los modos y patrones, reproducción en la línea de tiempo,
estado del proyecto y capturas de la interfaz):

```bash
cmake -S . -B build -DINHALE_BUILD_TESTS=ON
cmake --build build --target InhaleTests
build/InhaleTests_artefacts/Release/InhaleTests --shots capturas
```

Instaladores: `bash installer/build_mac_installer.sh` en una Mac (deja el .pkg y el .dmg en `dist/`),
y `installer/windows/inhale.iss` con Inno Setup 6 en Windows (ver los comentarios del archivo).

## Publicar una versión

1. Cambia la versión en `CMakeLists.txt` (`project(Inhale VERSION x.y.z)`) y sube el cambio a la rama principal.
2. GitHub Actions compila, prueba los dos instaladores (instala, valida con pluginval y auval, desinstala)
   y, si todo pasa, publica la Release `vx.y.z` con el .dmg, el .pkg y el .exe.
   Una versión que ya está publicada no se vuelve a publicar. (También funciona subiendo una etiqueta `vx.y.z`.)

### Firma con Apple (opcional)

Para que macOS abra el instalador sin avisos, agrega en *Settings → Secrets and variables → Actions*:
`MACOS_CERT_P12` (certificados .p12 en base64), `MACOS_CERT_PASSWORD`, `DEVELOPER_ID_APP`,
`DEVELOPER_ID_INSTALLER`, `NOTARY_APPLE_ID`, `NOTARY_PASSWORD` (contraseña de app) y `NOTARY_TEAM_ID`.

## Datos del producto

Nombre, fabricante, identificador, contacto y jurisdicción de la licencia están en `product.env`;
la licencia está en `legal/EULA.md` (español) y `legal/EULA.en.md` (inglés).

---

**English:** INHALE builds the swell that leads into every word of a vocal take: reverse reverb, echoes
flying backwards and 10 more modes, with rhythmic patterns, ping-pong and stutter. With **IN** on, the
swells play in place on your DAW timeline; or drag them onto a track. Download the macOS (.dmg/.pkg) or
Windows (.exe) installer from the latest release. The interface switches between English and Spanish
from the top bar (EN | ES).

---

# EXHALE · Throw Generator

**ECO Audio** · VST3 / Audio Unit / app independiente · macOS y Windows · interfaz en español e inglés

El hermano de INHALE. EXHALE pone efectos de un momento (throws) sobre palabras sueltas de una toma: graba
la voz, marca hasta 8 regiones sobre las palabras y dale a cada una su propio efecto, con su cola. Su código
está en `exhale/` y comparte con INHALE la toma, los ritmos y las piezas de la interfaz.

- **72 efectos en 9 familias:** eco, espacio, movimiento, estéreo, tono, textura, ritmo, filtro y especiales
  (congelar, nube, infinito, fantasma…), cada uno con sus cuatro perillas.
- **Hasta 8 regiones** por toma: arrastra sobre la voz o haz doble clic en una palabra. Cada región tiene su
  efecto, su **COLA** (de 1/2 a 8 compases), su **PATRÓN** y su **ESPACIO** (mono, ancho o ping-pong).
- **Ritmo:** ecos, trémolo, rebote y glitch siguen los mismos patrones que INHALE (tresillo, clave, dembow…).
- **Al DAW:** **CON VOZ** o **SOLO EFECTO**, y la automatización de cada región: **ENTRADA**, **SALIDA**,
  **DUCK** (la cola baja mientras la voz sigue) y **MEZCLA**.
- **Arrastra al DAW** el throw de una región o la **PISTA COMPLETA** con todas las regiones (WAV de 24 bits).
- **IN:** con IN encendido, los throws suenan en su lugar en la línea de tiempo de tu DAW. Con **VUELTA**, la
  cola que pasa del final de la toma vuelve a sonar al principio, como en un loop.
- 50 presets de fábrica, presets propios, y todo (incluidas la toma y las regiones) se guarda con tu proyecto.

![EXHALE](docs/exhale.png)

## Instalar EXHALE

Descarga el instalador de la Release **EXHALE x.y.z** en la [página de versiones](../../releases) (o, mientras
no haya una, de la pestaña **Actions** → la última ejecución de «Compilar EXHALE» → *Artifacts*):

| Sistema | Archivo | Qué instala |
|---|---|---|
| macOS 11 o más nuevo (Apple Silicon e Intel) | `EXHALE-x.y.z-macOS.dmg` → «Instalar EXHALE.pkg» | VST3, Audio Unit y app |
| Windows 10/11 (64 bits) | `EXHALE-x.y.z-Windows-Setup.exe` | VST3 y app (con acceso en el menú Inicio) |

Se instala aparte de INHALE (puedes tener los dos) y los instaladores funcionan igual: eliges qué formatos
instalar, muestran la licencia y se ven en español o en inglés. Para desinstalar: en Mac, «Desinstalar EXHALE»
dentro del mismo .dmg; en Windows, Configuración → Aplicaciones → EXHALE. Los avisos de macOS y de Windows
sobre instaladores sin firma son los mismos que con INHALE (ver arriba).

## Cómo se usa EXHALE

1. Pon EXHALE como efecto en tu pista de voz.
2. Pulsa **REC** y dale play a tu DAW: graba la toma mientras suena (pulsa REC otra vez para terminar).
   También puedes soltar un archivo de audio en la pantalla **TOMA**.
3. Arrastra sobre la voz para marcar una región (doble clic marca la palabra entera). Puedes tener hasta 8;
   aparecen en **REGIONES** (clic para elegir una, clic derecho para quitarla).
4. Elige la familia y el **EFECTO** de la región, sus cuatro perillas, la **COLA**, el **PATRÓN** y el
   **ESPACIO**. **ESCUCHAR** (o un clic en la pantalla **THROW**) lo prueba en su contexto.
5. Con **IN** encendido, al reproducir, cada throw suena en su lugar. O arrástralo a una pista con
   **ARRASTRA AL DAW** (**CON VOZ** o **SOLO EFECTO**), o lleva la voz con todas las regiones con
   **PISTA COMPLETA**.

## Compilar EXHALE

Se compila junto con INHALE con los mismos comandos de arriba (solo EXHALE: `--target Exhale_VST3
Exhale_Standalone`, y en Mac también `Exhale_AU`). Los plugins quedan en `build/exhale/Exhale_artefacts/Release`.

Pruebas (los 72 efectos, las regiones, la pista completa con VUELTA, la reproducción con IN, ESCUCHAR, el
estado del proyecto, exportar, los presets y capturas de la interfaz):

```bash
cmake -S . -B build -DINHALE_BUILD_TESTS=ON
cmake --build build --target ExhaleFxCheck ExhaleTests
build/exhale/ExhaleFxCheck_artefacts/Release/ExhaleFxCheck              # prueba rápida de los efectos
build/exhale/ExhaleTests_artefacts/Release/ExhaleTests --shots capturas
```

Instaladores: `bash installer/build_mac_installer.sh exhale` en una Mac (deja el .pkg y el .dmg en `dist/`),
e `installer/exhale/windows/exhale.iss` con Inno Setup 6 en Windows (ver los comentarios del archivo). Los
textos, fondos e íconos propios de EXHALE están en `installer/exhale/` y en `exhale/Resources/icon.png`; el arte
se vuelve a generar con `node installer/art/render.mjs exhale` y `python3 installer/art/to_bmp.py exhale`.

## Publicar una versión de EXHALE

1. Cambia la versión en `exhale/CMakeLists.txt` (`project(Exhale VERSION x.y.z)`) y sube el cambio a la rama
   principal.
2. GitHub Actions («Compilar EXHALE») compila, prueba los dos instaladores (instala, valida con pluginval y
   auval, desinstala) y, si todo pasa, publica la Release **EXHALE x.y.z** (etiqueta `exhale-vx.y.z`) con el
   .dmg, el .pkg y el .exe. Una versión que ya está publicada no se vuelve a publicar. (También funciona
   subiendo una etiqueta `exhale-vx.y.z`.) Las etiquetas `vx.y.z` siguen siendo de INHALE, y la Release de
   EXHALE no se marca como «la última» para que el enlace de descarga de INHALE no cambie.

El nombre y el identificador de EXHALE están en `exhale/product.env`; el contacto, la licencia y los secretos
de firma con Apple son los mismos de INHALE.

**English:** EXHALE, INHALE's sibling, puts momentary effects (throws) on single words of a vocal take: mark up
to 8 regions over the words, give each its own effect out of 72 (echo, space, motion, stereo, pitch, texture,
rhythm, filter, special), then drag the throw (effect only or with the voice) or the full track into your DAW,
or let it play in place with **IN**. Download the macOS (.dmg/.pkg) or Windows (.exe) installer from the
**EXHALE x.y.z** release (tag `exhale-vx.y.z`) on the releases page.

---

Letra Jost (SIL Open Font License) · VST is a trademark of Steinberg Media Technologies GmbH.
