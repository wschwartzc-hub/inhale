#include "GenreData.h"

// SALSA: vamps de montuno (I–IV–V–IV, i–iv–V7), ii–V–I y vueltas de bolero; piano montuno anticipado y
// bajo tumbao (2y y 4, sin el 1).
namespace hum::data
{
const GenreDef& salsa()
{
    static const GenreDef d {
        .id = "salsa",
        .es = "SALSA",
        .en = "SALSA",
        .minor = 0.5f,
        .vocabMajor = "I:10 IV:9 V:7 V7:10 ii7:8 ii:4 vi:4 vi7:5 iii7:4 I6:6 Imaj7:4 I69:3 IVmaj7:3 II7:5 VI7:5 "
                      "III7:3 I7:4 iv:3 #io7:3 biiio7:2 V7b9:4 V9:3",
        .vocabMinor = "i:10 iv:9 V7:10 V:4 iih7:8 iio:3 VI:6 VImaj7:4 VII:5 VII7:3 III:5 IIImaj7:3 i6:5 i7:4 i9:2 "
                      "iv7:5 iv9:2 iv6:2 I7:4 bII:3 V7b9:5 #viio7:3 i/VII:2 v:2",
        .progressions = {
            // en todas partes
            { 'M', "I IV V IV", "hit", 5 },
            { 'm', "i iv V7 iv", "hit", 5 },
            { 'M', "ii7 V7", "hit", 4 },
            { 'm', "iih7 V7", "tension", 4 },
            { 'M', "I V7", "classic", 4 },
            { 'm', "i V7", "classic", 4 },
            { 'M', "ii7 V7 I I", "twofive", 4 },
            { 'm', "iih7 V7 i i", "twofive", 4 },
            { 'M', "I V7 V7 I", "classic", 4 },
            { 'm', "i iv V7 i", "classic", 4 },
            // muy comunes
            { 'M', "I IV V7 I", "classic", 3 },
            { 'M', "I6 vi7 ii7 V7", "romantic", 3 },
            { 'M', "I VI7 ii7 V7", "jazzy", 3 },
            { 'M', "iii7 VI7 ii7 V7", "jazzy", 3 },
            { 'M', "I IV", "groovy", 3 },
            { 'M', "IV V7 I I", "bright", 3 },
            { 'M', "I IV I V7", "latin", 3 },
            { 'm', "i iv", "groovy", 3 },
            { 'm', "i VII VI V7", "andalusian", 3 },
            { 'm', "i iv VII III VI iih7 V7 i", "romantic", 3 },
            { 'm', "i VI iih7 V7", "melancholic", 3 },
            { 'm', "i iv i V7", "classic", 3 },
            { 'm', "iv V7 i i", "dark", 3 },
            { 'm', "i V7 V7 i", "latin", 3 },
            // comunes
            { 'M', "I II7 V7 I", "hopeful", 2 },
            { 'M', "I I7 IV iv", "romantic", 2 },
            { 'M', "I #io7 ii7 V7", "chromatic", 2 },
            { 'M', "iii7 biiio7 ii7 V7", "chromatic", 2 },
            { 'M', "IV V7 iii7 vi7", "emotional", 2 },
            { 'M', "I vi IV V7", "fifties", 2 },
            { 'M', "I V vi IV", "hopeful", 2 },
            { 'M', "vi7 ii7 V7 I", "nostalgic", 2 },
            { 'M', "ii7 V7 I VI7", "jazzy", 2 },
            { 'M', "IV V7", "tension", 2 },
            { 'M', "ii7 V7 I IV", "bright", 2 },
            { 'm', "i I7 iv V7", "tension", 2 },
            { 'm', "VI V7 i i", "sad", 2 },
            { 'm', "i VI iv V7", "sad", 2 },
            { 'm', "i iv bII V7", "dark", 2 },
            { 'm', "i i/VII VI V7", "melancholic", 2 },
            { 'm', "i iv VII III", "nostalgic", 2 },
            { 'm', "iv i V7 i", "classic", 2 },
            { 'm', "iv7 iih7 V7 i", "nostalgic", 2 },
            { 'm', "iv V7", "tension", 2 },
            // de vez en cuando
            { 'M', "I V7 I IV I V7 I I", "classic", 1 },
            { 'M', "I III7 vi II7 ii7 V7 I I", "nostalgic", 1 },
            { 'M', "IV iv I VI7 ii7 V7 I I", "romantic", 1 },
            { 'M', "IV I V7 I", "classic", 1 },
            { 'M', "Imaj7 IVmaj7", "smooth", 1 },
            { 'm', "i I7 iv iv iih7 V7 i i", "romantic", 1 },
            { 'm', "i III iv V7", "tension", 1 },
            { 'm', "i v iv V7", "dark", 1 },
            { 'm', "i9 iv9", "jazzy", 1 },
            { 'm', "iih7 V7 i VI", "romantic", 1 },
            { 'm', "VI V7", "dark", 1 },
            { 'm', "i III VII VI", "emotional", 1 },
        },
        .grooves = {
            // montuno de 2 compases con anticipación en el 4y; bajo tumbao (2y y 4, sin el 1): el 4 anticipa
            // el acorde que viene y queda ligado sobre la barra
            { "X.x...x.x.....x...x.x...x.x...x.", "------F-----N---------F-----N---" },
            // montuno en corcheas con acentos; tumbao con la fundamental en el 1
            { "X.x.x.X.x.X.x.x.", "R.....F-----N---" },
            // golpes de mambo sobre la clave 3-2; tumbao ligado
            { "X.....x.....x.......x...x.......", "------F-----N---------F-----N---" },
            // bolero-son: acorde largo, bajo en 1 y 3 con anticipación
            { "X-------x-----x-", "R-------F-----N-" },
            // guajeo que evita el 1 y el 3; tumbao con octava y nota de paso en el 4
            { "..x.x.x...x.x.x.", "......F---O-A---" },
        },
        .color = 0.6f, .richness = 0.35f, .humanize = 0.3f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 64, .bassLow = 28, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 150, .bpmHigh = 200,
    };
    return d;
}
} // namespace hum::data
