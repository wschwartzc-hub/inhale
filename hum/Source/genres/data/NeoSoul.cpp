#include "GenreData.h"

// NEO-SOUL: extensiones ricas (maj9, m11, 13, 7#9), vamps dóricos, acordes cromáticos de aproximación,
// sustitutos de tritono y comping con swing.
namespace hum::data
{
const GenreDef& neoSoul()
{
    static const GenreDef d {
        .id = "neosoul",
        .es = "NEO-SOUL",
        .en = "NEO-SOUL",
        .minor = 0.5f,
        .vocabMajor = "Imaj9:10 ii9:9 iii7:7 IVmaj9:10 V13:8 vi9:6 vi11:7 VI7#9:6 ii11:5 V9sus4:6 iv9:5 bVII13:4 "
                      "bIIImaj9:4 bII7#11:4 I13:4 II9:4 #ivh7:3 #iio7:3 biii7:3 Imaj7/5:3 Imaj7/3:3 IV/V:4 III7#9:3",
        .vocabMinor = "i11:10 i9:7 IV13:9 iv11:8 iv9:6 v7:5 VImaj9:9 IIImaj9:6 VII13:7 V7#9:8 iih7:7 bII7#11:3 "
                      "bIImaj9:3 #ivo7:3 i7/5:3",
        .progressions = {
            // en todas partes
            { 'm', "i11 IV13", "hit", 5 },
            { 'M', "IVmaj9 iii7 ii9 Imaj9", "hit", 5 },
            { 'M', "ii9 V13 Imaj9 Imaj9", "twofive", 5 },
            // muy comunes
            { 'M', "Imaj9 vi11 ii9 V13", "classic", 4 },
            { 'M', "IVmaj9 iii7 vi9 vi9", "sensual", 4 },
            { 'M', "Imaj9 IVmaj9", "smooth", 4 },
            { 'm', "iih7 V7#9 i11 i11", "twofive", 4 },
            { 'm', "i11 iv11", "smooth", 4 },
            // comunes
            { 'M', "IVmaj9 iii7 bIIImaj9 ii9", "chromatic", 3 },
            { 'M', "ii9 bII7#11 Imaj9 Imaj9", "jazzy", 3 },
            { 'M', "Imaj9 VI7#9 ii9 V13", "jazzy", 3 },
            { 'M', "IVmaj9 iv9 iii7 VI7#9", "bittersweet", 3 },
            { 'M', "iii7 VI7#9 ii9 V13", "groovy", 3 },
            { 'M', "IVmaj9 V13 iii7 vi9", "emotional", 3 },
            { 'M', "iv9 bVII13 Imaj9 Imaj9", "nostalgic", 3 },
            { 'M', "ii9 V13 Imaj9 VI7#9", "twofive", 3 },
            { 'm', "i9 VImaj9", "dreamy", 3 },
            { 'm', "i11 VII13 VImaj9 V7#9", "andalusian", 3 },
            { 'm', "iv11 VII13 IIImaj9 VImaj9", "jazzy", 3 },
            { 'm', "VImaj9 V7#9 i11 i11", "tension", 3 },
            { 'm', "i11 IV13 VImaj9 V7#9", "groovy", 3 },
            { 'm', "i11 iv11 VII13 IIImaj9", "smooth", 3 },
            { 'm', "VImaj9 VII13 i11 i11", "emotional", 3 },
            // de vez en cuando
            { 'M', "ii9 iii7 IVmaj9 V13", "hopeful", 2 },
            { 'M', "IVmaj9 #ivh7 Imaj7/5 VI7#9", "chromatic", 2 },
            { 'M', "ii11 V9sus4", "groovy", 2 },
            { 'M', "Imaj9 I13 IVmaj9 iv9", "spiritual", 2 },
            { 'M', "IVmaj9 iii7 ii9 bII7#11 Imaj9 Imaj9", "chromatic", 2 },
            { 'M', "Imaj9 II9 IVmaj9 Imaj9", "dreamy", 2 },
            { 'M', "ii9 V13 iii7 VI7#9", "twofive", 2 },
            { 'M', "ii9 #iio7 iii7 VI7#9", "chromatic", 2 },
            { 'M', "vi11 ii9 V13 Imaj9", "twofive", 2 },
            { 'M', "IVmaj9 Imaj7/3 ii9 V13", "uplifting", 2 },
            { 'M', "IVmaj9 IV/V Imaj9 vi11", "romantic", 2 },
            { 'M', "iii7 biii7 ii9 V13", "chromatic", 2 },
            { 'm', "i11 VImaj9 IIImaj9 VII13", "nostalgic", 2 },
            { 'm', "i11 iv11 VII13 IIImaj9 VImaj9 iih7 V7#9 i11", "classic", 2 },
            { 'm', "i11 IV13 VII13 IIImaj9", "jazzy", 2 },
            { 'm', "IIImaj9 VImaj9 iih7 V7#9", "bittersweet", 2 },
            { 'm', "i11 VImaj9 iih7 V7#9", "melancholic", 2 },
            { 'm', "i11 iv11 i11 V7#9", "tension", 2 },
            { 'm', "iih7 bII7#11 i11 i11", "chromatic", 2 },
            { 'm', "iv9 VII13 i11 i11", "spiritual", 2 },
            { 'm', "iv11 v7 VImaj9 VII13", "hopeful", 2 },
            { 'm', "VImaj9 v7 iv9 i11", "melancholic", 2 },
            { 'm', "iv11 #ivo7 i7/5 V7#9", "chromatic", 2 },
            { 'm', "i9 iv9 VImaj9 V7#9", "sensual", 2 },
            { 'm', "i11 bIImaj9", "mysterious", 2 },
            { 'm', "i11 v7", "melancholic", 2 },
            { 'm', "i11 IV13 iv11 V7#9", "bittersweet", 2 },
            { 'm', "iv11 V7#9 i11 VImaj9", "romantic", 2 },
            { 'm', "i11 VImaj9 iv11 V7#9", "dark", 2 },
            // poco usadas pero con gusto
            { 'M', "III7#9 VI7#9 II9 V13", "jazzy", 1 },
            { 'M', "Imaj9 vi11 IVmaj9 V9sus4", "fifties", 1 },
            { 'M', "IVmaj9 bVII13 iii7 VI7#9", "jazzy", 1 },
            { 'm', "i11 IV13 VImaj9 VII13", "groovy", 1 },
            { 'm', "VImaj9 IIImaj9 VII13 i11", "nostalgic", 1 },
        },
        .grooves = {
            { "X-----x-----x---", "R------R--R---A-" },     // comping detrás del pulso
            { "X--x-----x--x---", "R--R-----R----A-" },     // empujes sincopados
            { "X---------------", "R-------F-----A-" },     // acorde largo, bajo que camina al siguiente
            { "x-X---x-x-X-----", "R-------R-----A-" },     // golpes a contratiempo
            { "X-------------x-----x-------x---", "R-----R-------A-R---------3---A-" },     // dos compases
        },
        .color = 0.5f, .richness = 0.75f, .humanize = 0.55f, .swing = 0.55f,
        .voices = 5, .spread = 1, .center = 60, .bassLow = 31, .change = 1, .rhythm = 2, .sound = 1,
        .bpmLow = 70, .bpmHigh = 98,
    };
    return d;
}
} // namespace hum::data
