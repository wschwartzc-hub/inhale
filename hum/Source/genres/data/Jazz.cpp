#include "GenreData.h"

// JAZZ: ii-V-I mayor y menor, vueltas (I-vi-ii-V, iii-VI-ii-V), sustitutos de tritono (bII7), rhythm changes,
// blues de jazz, cliché de línea en menor y vamps modales. Comping de swing y bajo caminando.
namespace hum::data
{
const GenreDef& jazz()
{
    static const GenreDef d {
        .id = "jazz",
        .es = "JAZZ",
        .en = "JAZZ",
        .minor = 0.35f,
        .vocabMajor = "Imaj7:10 ii7:10 V7:10 vi7:8 VI7:8 iii7:7 I6:7 II7:7 IVmaj7:7 bII7:6 III7:5 I7:5 IV7:5 "
                      "iv7:5 bVII7:5 #io7:4 #ivo7:4 viih7:4 #ivh7:4 v7:4 VII7:3 biiio7:3 bIII7:3 V7sus4:3 "
                      "bIIImaj7:2 bVImaj7:2 bIImaj7:2 II/I:2",
        .vocabMinor = "i7:10 iih7:10 V7b9:10 iv7:8 i6:7 VImaj7:7 VI7:7 IIImaj7:7 VII7:6 IV7:6 bII7:5 i:4 "
                      "imaj7:4 v7:4 I7:4 bii7:3 bIImaj7:2",
        .progressions = {
            // las de siempre
            { 'M', "ii7 V7 Imaj7 Imaj7", "hit", 5 },
            { 'M', "Imaj7 vi7 ii7 V7", "hit", 5 },
            { 'm', "iih7 V7b9 i7 i7", "twofive", 5 },
            // muy comunes
            { 'M', "iii7 VI7 ii7 V7", "classic", 4 },
            { 'M', "ii7 V7 Imaj7 VI7", "twofive", 4 },
            { 'M', "Imaj7 VI7 ii7 V7", "jazzy", 4 },
            { 'M', "ii7 bII7 Imaj7 Imaj7", "twofive", 4 },
            { 'M', "ii7 V7 Imaj7 IVmaj7 viih7 III7 vi7 vi7", "classic", 4 },
            { 'M', "I6 VI7 ii7 V7 iii7 VI7 ii7 V7", "classic", 4 },      // rhythm changes, parte A
            { 'M', "III7 III7 VI7 VI7 II7 II7 V7 V7", "classic", 4 },    // rhythm changes, puente
            { 'M', "I7 IV7 I7 I7 IV7 #ivo7 I7 VI7", "groovy", 4 },       // blues de jazz, compases 1-8
            { 'm', "iv7 VII7 IIImaj7 VImaj7 iih7 V7b9 i7 i7", "classic", 4 },
            { 'm', "i7 IV7", "modal", 4 },
            { 'm', "i imaj7 i7 i6", "melancholic", 4 },                // cliché de línea
            { 'm', "i7 VI7 iih7 V7b9", "jazzy", 4 },
            // comunes
            { 'M', "ii7 V7 I7 VI7", "groovy", 3 },                       // blues de jazz, compases 9-12
            { 'M', "Imaj7 #io7 ii7 V7", "chromatic", 3 },
            { 'M', "iv7 bVII7 Imaj7 Imaj7", "smooth", 3 },               // puerta trasera
            { 'M', "ii7 V7 iii7 VI7", "jazzy", 3 },
            { 'M', "iii7 biiio7 ii7 V7", "chromatic", 3 },
            { 'M', "Imaj7 II7 ii7 V7", "bright", 3 },
            { 'M', "Imaj7 I7 IVmaj7 iv7", "nostalgic", 3 },
            { 'M', "v7 I7 IVmaj7 iv7 iii7 VI7 ii7 V7", "classic", 3 },  // rhythm changes, segunda mitad
            { 'M', "#ivh7 VII7 iii7 VI7 ii7 V7 Imaj7 Imaj7", "jazzy", 3 },
            { 'M', "ii7 V7", "groovy", 3 },
            { 'M', "iii7 VI7 ii7 bII7", "jazzy", 3 },
            { 'M', "Imaj7 bIII7 ii7 bII7", "chromatic", 3 },
            { 'M', "I6 vi7 ii7 V7", "fifties", 3 },
            { 'M', "IVmaj7 iv7 Imaj7 Imaj7", "nostalgic", 3 },
            { 'M', "Imaj7 vi7 ii7 bII7", "smooth", 3 },
            { 'M', "ii7 V7 Imaj7 vi7", "twofive", 3 },
            { 'M', "Imaj7 VI7 II7 V7", "jazzy", 3 },
            { 'M', "iii7 VI7 vi7 II7 ii7 V7 Imaj7 Imaj7", "classic", 3 },
            { 'm', "i7 i7 bii7 bii7", "modal", 3 },
            { 'm', "i7 iv7 i7 i7 iv7 iv7 i7 i7", "groovy", 3 },          // blues menor, compases 1-8
            { 'm', "VI7 V7b9 i7 V7b9", "groovy", 3 },                    // blues menor, compases 9-12
            { 'm', "iih7 bII7 i7 i7", "jazzy", 3 },
            { 'm', "iv7 VII7 IIImaj7 VImaj7", "smooth", 3 },
            { 'm', "IIImaj7 VImaj7 iih7 V7b9", "bittersweet", 3 },
            { 'm', "i7 iv7 iih7 V7b9", "classic", 3 },
            { 'm', "iih7 V7b9 i7 VI7", "twofive", 3 },
            // de vez en cuando
            { 'M', "IVmaj7 #ivo7 iii7 VI7 ii7 V7 Imaj7 Imaj7", "nostalgic", 2 },
            { 'M', "iii7 bIII7 ii7 bII7 Imaj7 Imaj7", "chromatic", 2 },
            { 'M', "Imaj7 bIIImaj7 bVImaj7 bIImaj7", "jazzy", 2 },
            { 'M', "Imaj7 II/I", "modal", 2 },                           // lidio
            { 'M', "ii7 V7sus4 V7 Imaj7", "smooth", 2 },
            { 'M', "IVmaj7 iv7 iii7 biiio7 ii7 V7 Imaj7 Imaj7", "chromatic", 2 },
            { 'M', "I7 IV7 I7 v7", "groovy", 2 },
            { 'M', "Imaj7 IVmaj7", "dreamy", 2 },
            { 'M', "Imaj7 II7 ii7 bII7", "latin", 2 },                   // bossa
            { 'M', "vi7 II7 ii7 V7", "jazzy", 2 },
            { 'm', "i6 i6 iih7 V7b9", "dark", 2 },
            { 'm', "v7 I7 iv7 iv7", "jazzy", 2 },
            { 'm', "i7 bIImaj7", "mysterious", 2 },                      // frigio
            { 'm', "i7 VII7 VImaj7 V7b9", "andalusian", 2 },
            { 'm', "i7 VImaj7", "dreamy", 2 },
            { 'm', "I7 iv7 VII7 IIImaj7", "bittersweet", 2 },
        },
        .grooves = {
            { "X.....x.........", "R...3...F...A..." },     // charleston y bajo caminando
            { "x...X...x...X...", "R...F...O...A..." },     // cuatro por compás
            { "X.......x.....x.", "R-------F-----A-" },     // a dos (two-feel)
            { "X-----------x---", "R-------F-------" },     // balada
            { "..x...X...x...X.", "R...F...3...A..." },     // comping a contratiempo
            { "X.....x.........x.....X.....x...", "R...3...F...A...R...F...O...A..." },
            { "X..x..x...x..x..", "R-----F-F-----A-" },     // bossa
        },
        .color = 0.55f, .richness = 0.45f, .humanize = 0.45f, .swing = 0.6f,
        .voices = 4, .spread = 1, .center = 60, .bassLow = 28, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 70, .bpmHigh = 200,
    };
    return d;
}
} // namespace hum::data
