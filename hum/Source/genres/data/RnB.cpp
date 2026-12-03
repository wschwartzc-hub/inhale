#include "GenreData.h"

// R&B: el moderno y el de los 90. maj7, m9, 9sus4, movimiento ii - V, acordes con bajo (IV/V, V/IV),
// dominantes secundarias y sustitutos (bII7, bVII9).
namespace hum::data
{
const GenreDef& rnb()
{
    static const GenreDef d {
        .id = "rnb",
        .es = "R&B",
        .en = "R&B",
        .minor = 0.5f,
        .vocabMajor = "Imaj7:10 ii9:9 iii7:7 IVmaj7:10 V7:6 V9sus4:7 vi9:9 IV/V:7 V/IV:4 III7:5 VI7:5 I7:3 iv9:4 "
                      "bVII9:3 bII7:3 bIIImaj7:3 I:3 I/3:4 I/5:3 V/3:4 #ivo7:2",
        .vocabMinor = "i9:10 iv9:9 v7:6 VImaj7:9 IIImaj7:7 VII:6 VII9:5 V7:7 iih7:7 IV9:5 i7:5 i7/7:4 V7sus4:4 "
                      "bIImaj7:2",
        .progressions = {
            // en todas partes
            { 'M', "Imaj7 vi9 ii9 V7", "hit", 5 },
            { 'M', "ii9 V7 Imaj7 Imaj7", "twofive", 5 },
            { 'm', "i9 iv9", "hit", 5 },
            // muy comunes
            { 'M', "IVmaj7 iii7 vi9 vi9", "sensual", 4 },
            { 'M', "Imaj7 IVmaj7", "smooth", 4 },
            { 'M', "IVmaj7 IV/V Imaj7 vi9", "romantic", 4 },
            { 'M', "IVmaj7 V7 iii7 vi9", "emotional", 4 },
            { 'm', "i7 IV9", "groovy", 4 },
            { 'm', "i9 VImaj7 IIImaj7 VII", "emotional", 4 },
            { 'm', "i9 i7/7 VImaj7 V7", "andalusian", 4 },
            // comunes
            { 'M', "ii9 V9sus4", "groovy", 3 },
            { 'M', "iii7 VI7 ii9 V7", "jazzy", 3 },
            { 'M', "IVmaj7 iii7 ii9 Imaj7", "smooth", 3 },
            { 'M', "ii9 IV/V Imaj7 vi9", "classic", 3 },
            { 'M', "IVmaj7 V/IV iii7 vi9", "sensual", 3 },
            { 'M', "IVmaj7 III7 vi9 vi9", "emotional", 3 },
            { 'M', "Imaj7 vi9 IVmaj7 V9sus4", "fifties", 3 },
            { 'm', "iih7 V7 i9 i9", "twofive", 3 },
            { 'm', "VImaj7 v7 iv9 i9", "smooth", 3 },
            { 'm', "i9 VImaj7", "dreamy", 3 },
            { 'm', "iv9 VII9 IIImaj7 VImaj7", "twofive", 3 },
            { 'm', "i9 iv9 VImaj7 V7", "sensual", 3 },
            { 'm', "i9 iv9 iih7 V7", "tension", 3 },
            { 'm', "VImaj7 VII i9 i9", "uplifting", 3 },
            // de vez en cuando
            { 'M', "Imaj7 iii7 IVmaj7 V9sus4", "hopeful", 2 },
            { 'M', "vi9 ii9 V7 Imaj7", "twofive", 2 },
            { 'M', "Imaj7 I7 IVmaj7 iv9", "nostalgic", 2 },
            { 'M', "IVmaj7 iv9 iii7 VI7 ii9 V9sus4 Imaj7 Imaj7", "romantic", 2 },
            { 'M', "I V/3 vi9 I/5 IVmaj7 I/3 ii9 V9sus4", "classic", 2 },
            { 'M', "iv9 bVII9 Imaj7 Imaj7", "jazzy", 2 },
            { 'M', "ii9 bII7 Imaj7 Imaj7", "chromatic", 2 },
            { 'M', "Imaj7 ii9 iii7 ii9", "groovy", 2 },
            { 'M', "IVmaj7 iii7 bIIImaj7 ii9", "chromatic", 2 },
            { 'M', "Imaj7 iii7 vi9 IVmaj7", "nostalgic", 2 },
            { 'M', "Imaj7 IVmaj7 iii7 vi9", "smooth", 2 },
            { 'M', "vi9 IVmaj7 Imaj7 V7", "emotional", 2 },
            { 'M', "IVmaj7 I/3 ii9 V9sus4", "hopeful", 2 },
            { 'M', "Imaj7 III7 IVmaj7 iv9", "bittersweet", 2 },
            { 'M', "ii9 iii7 IVmaj7 V9sus4", "uplifting", 2 },
            { 'm', "iv9 VII9 IIImaj7 VImaj7 iih7 V7 i9 i9", "classic", 2 },
            { 'm', "i9 VImaj7 iih7 V7", "sad", 2 },
            { 'm', "i9 v7", "smooth", 2 },
            { 'm', "VImaj7 V7 i9 i9", "romantic", 2 },
            { 'm', "iv9 v7 VImaj7 VII", "hopeful", 2 },
            { 'm', "VImaj7 IIImaj7 VII i9", "nostalgic", 2 },
            { 'm', "i9 IIImaj7 VImaj7 V7", "romantic", 2 },
            { 'm', "iv9 V7 i9 VImaj7", "melancholic", 2 },
            { 'm', "iv9 V7sus4 V7 i9", "tension", 2 },
            { 'm', "i9 iv9 i9 V7", "sad", 2 },
            { 'm', "i9 iv9 VII9 IIImaj7", "jazzy", 2 },
            { 'm', "IIImaj7 VImaj7 iih7 V7", "bittersweet", 2 },
            // poco usadas pero con gusto
            { 'M', "Imaj7 bVII9", "dreamy", 1 },
            { 'M', "IVmaj7 #ivo7 I/5 VI7", "chromatic", 1 },
            { 'm', "i9 IV9 VImaj7 V7", "groovy", 1 },
            { 'm', "i9 iv9 v7 i9", "melancholic", 1 },
            { 'm', "i9 bIImaj7", "mysterious", 1 },
            { 'm', "i9 VImaj7 v7 iv9", "smooth", 1 },
        },
        .grooves = {
            { "X-------X-----x-", "R------R--R---A-" },     // teclado relajado con anticipación
            { "X---------------", "R-------F-----A-" },     // balada sostenida
            { "X--x---x--x-----", "R--R------R---A-" },     // sincopado de los 90
            { "X-----x-X-----x-", "R-----R-R-----7-" },     // medio tiempo moderno
            { "X-------------x-x---------------", "R-------------R-R-------7---A---" },     // dos compases
        },
        .color = 0.55f, .richness = 0.55f, .humanize = 0.35f, .swing = 0.15f,
        .voices = 4, .spread = 1, .center = 60, .bassLow = 31, .change = 1, .rhythm = 2, .sound = 1,
        .bpmLow = 60, .bpmHigh = 100,
    };
    return d;
}
} // namespace hum::data
