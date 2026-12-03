#include "GenreData.h"

// GOSPEL: 1-4-5 y 2-5-1 con novenas y trecenas, subidas con disminuidos de paso (#iv°7, #i°7), el 4 menor del
// domingo, puerta trasera (iv-bVII-I), 3-6-2-5 con 7#9 y vamps. Órgano y piano con empuje en el "y" del 4.
namespace hum::data
{
const GenreDef& gospel()
{
    static const GenreDef d {
        .id = "gospel",
        .es = "GOSPEL",
        .en = "GOSPEL",
        .minor = 0.3f,
        .vocabMajor = "Imaj9:10 IVmaj9:10 V13:9 ii9:9 vi9:8 IV/V:8 iii7:6 I/3:6 I/5:6 #ivo7:6 iv9:6 III7#9:6 "
                      "VI7#9:6 I7/3:5 #io7:5 viih7:4 bVII9:4 II9:4 V/3:3 IV/I:3 biiio7:3 bVImaj7:3 I9:3 IV9:3",
        .vocabMinor = "i9:10 iv9:9 V7#9:9 VImaj7:8 VII9:7 iih7:7 IIImaj7:6 IV9:6 v9:5 i/VII:5 I7:5 #ivo7:4 "
                      "i/5:4 bII7:3 #viio7:3",
        .progressions = {
            // las de siempre
            { 'M', "ii9 V13 Imaj9 Imaj9", "hit", 5 },
            { 'M', "IVmaj9 V13 iii7 vi9", "hit", 5 },
            { 'M', "Imaj9 I/3 IVmaj9 #ivo7 I/5 VI7#9 ii9 V13", "classic", 5 },
            // muy comunes
            { 'M', "IVmaj9 #ivo7 I/5 V13", "classic", 4 },
            { 'M', "iii7 VI7#9 ii9 V13", "twofive", 4 },
            { 'M', "Imaj9 vi9 ii9 V13", "classic", 4 },
            { 'M', "IVmaj9 iv9 Imaj9 Imaj9", "emotional", 4 },
            { 'M', "Imaj9 I7/3 IVmaj9 iv9", "emotional", 4 },
            { 'M', "ii9 V13 Imaj9 VI7#9", "uplifting", 4 },
            { 'M', "IVmaj9 IV/V Imaj9 Imaj9", "spiritual", 4 },
            { 'M', "Imaj9 I/3 IVmaj9 V13", "hopeful", 4 },
            { 'M', "Imaj9 IVmaj9 Imaj9 V13", "classic", 4 },
            { 'M', "Imaj9 #io7 ii9 V13", "chromatic", 4 },
            { 'm', "iih7 V7#9 i9 i9", "twofive", 4 },
            { 'm', "VImaj7 V7#9 i9 i9", "emotional", 4 },
            { 'm', "i9 VII9 VImaj7 V7#9", "andalusian", 4 },
            { 'm', "i9 IV9", "groovy", 4 },
            { 'm', "i9 iv9 i9 V7#9", "uplifting", 4 },
            // comunes
            { 'M', "ii9 IV/V Imaj9 Imaj9", "smooth", 3 },
            { 'M', "Imaj9 #io7 ii9 iii7 IVmaj9 #ivo7 I/5 V13", "chromatic", 3 },
            { 'M', "iv9 bVII9 Imaj9 Imaj9", "smooth", 3 },
            { 'M', "viih7 III7#9 vi9 vi9", "tension", 3 },
            { 'M', "IVmaj9 iv9 iii7 VI7#9 ii9 V13 Imaj9 Imaj9", "emotional", 3 },
            { 'M', "Imaj9 V/3 vi9 I/5 IVmaj9 I/3 ii9 V13", "classic", 3 },
            { 'M', "ii9 V13 iii7 vi9", "bittersweet", 3 },
            { 'M', "IVmaj9 I/3 ii9 IV/V", "smooth", 3 },
            { 'M', "Imaj9 iii7 IVmaj9 IV/V", "uplifting", 3 },
            { 'M', "vi9 IVmaj9 Imaj9 V13", "emotional", 3 },
            { 'M', "IVmaj9 V13 Imaj9 vi9", "hopeful", 3 },
            { 'M', "iii7 biiio7 ii9 V13", "jazzy", 3 },
            { 'M', "vi9 ii9 V13 Imaj9", "smooth", 3 },
            { 'M', "ii9 iii7 IVmaj9 IV/V", "uplifting", 3 },
            { 'M', "IVmaj9 #ivo7 I/5 vi9", "emotional", 3 },
            { 'M', "I9 IV9 I9 V13", "groovy", 3 },
            { 'M', "bVImaj7 bVII9 Imaj9 Imaj9", "triumphant", 3 },
            { 'M', "III7#9 VI7#9 ii9 V13", "jazzy", 3 },
            { 'M', "IVmaj9 IV/V", "spiritual", 3 },
            { 'm', "iv9 VII9 IIImaj7 VImaj7 iih7 V7#9 i9 i9", "classic", 3 },
            { 'm', "VImaj7 VII9 i9 i9", "triumphant", 3 },
            { 'm', "i9 i/VII VImaj7 V7#9", "melancholic", 3 },
            { 'm', "iv9 #ivo7 i/5 V7#9", "tension", 3 },
            { 'm', "i9 I7 iv9 iv9", "emotional", 3 },
            { 'm', "IIImaj7 VImaj7 iih7 V7#9", "smooth", 3 },
            { 'm', "i9 VImaj7 iih7 V7#9", "bittersweet", 3 },
            { 'm', "i9 iv9", "spiritual", 3 },
            // de vez en cuando
            { 'M', "Imaj9 IV/I", "spiritual", 2 },
            { 'M', "ii9 V13", "groovy", 2 },
            { 'M', "Imaj9 II9 IVmaj9 Imaj9", "hopeful", 2 },
            { 'M', "Imaj9 bVII9 IVmaj9 Imaj9", "groovy", 2 },
            { 'M', "Imaj9 III7#9 vi9 I7/3 IVmaj9 iv9 Imaj9 Imaj9", "emotional", 2 },
            { 'M', "II9 IV/V Imaj9 Imaj9", "bright", 2 },
            { 'M', "IVmaj9 iv9 iii7 biiio7 ii9 V13 Imaj9 Imaj9", "chromatic", 2 },
            { 'm', "i9 iv9 v9 i9", "smooth", 2 },
            { 'm', "iih7 bII7 i9 i9", "jazzy", 2 },
            { 'm', "VImaj7 #viio7 i9 i9", "tension", 2 },
            { 'm', "i9 IV9 VII9 IIImaj7", "hopeful", 2 },
            { 'm', "i9 iv9 iih7 V7#9", "classic", 2 },
        },
        .grooves = {
            { "X-----x---x---x-", "R-----R---F---A-" },     // balada gospel: empuje en el "y" del 4
            { "X---------------", "R-------F-------" },     // órgano sostenido
            { "x.x.X.x.x.x.X.x.", "R.O.R.O.R.O.R.O." },     // shout: octavas y acentos en 2 y 4
            { "x...X...x...X...", "R...3...F...A..." },     // negras de iglesia, bajo caminando
            { "X..x..x...x..x..", "R..R..F...R..A.." },     // gospel moderno sincopado
            { "X-----x---x-----X-----x-----x-x-", "R-----R---F-----R-----F---O---A-" },
        },
        .color = 0.6f, .richness = 0.7f, .humanize = 0.35f, .swing = 0.2f,
        .voices = 5, .spread = 1, .center = 62, .bassLow = 31, .change = 1, .rhythm = 2, .sound = 4,
        .bpmLow = 60, .bpmHigh = 140,
    };
    return d;
}
} // namespace hum::data
