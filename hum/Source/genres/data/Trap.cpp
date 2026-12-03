#include "GenreData.h"

// TRAP: bucles menores oscuros de 2 a 4 acordes, color frigio (bII) y de menor armónica (V, vii°7),
// 808 largo debajo. En mayor, el trap melódico con séptimas.
namespace hum::data
{
const GenreDef& trap()
{
    static const GenreDef d {
        .id = "trap",
        .es = "TRAP",
        .en = "TRAP",
        .minor = 0.8f,
        .vocabMajor = "I:10 vi:10 IV:9 V:8 iii:5 ii:4 Imaj7:6 IVmaj7:7 iii7:5 vi7:5 ii7:4 V7:3 iv:4 V/3:4",
        .vocabMinor = "i:10 VI:9 iv:8 V:7 VII:7 bII:7 III:6 v:6 i7:5 VImaj7:5 iv7:4 V7:4 iio:4 #viio7:4 "
                      "bIImaj7:3 VImaj7#11:3 i6:3 imaj7:2 iv6:2 #ivo:1",
        .progressions = {
            // en todas partes
            { 'm', "i VI iv V", "hit", 5 },
            { 'm', "i VI", "hit", 5 },
            // muy comunes
            { 'm', "i iv VI V", "dark", 4 },
            { 'm', "i iv", "sad", 4 },
            { 'm', "i VI III VII", "emotional", 4 },
            { 'm', "i bII", "dark", 4 },
            // comunes
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "i iv V V", "tension", 3 },
            { 'm', "i v", "melancholic", 3 },
            { 'm', "VI VII i i", "epic", 3 },
            { 'm', "i i VI V", "aggressive", 3 },
            { 'm', "i bII i V", "mysterious", 3 },
            { 'm', "i V", "tension", 3 },
            { 'm', "i7 VImaj7", "melancholic", 3 },
            { 'm', "i VI VII VII", "triumphant", 3 },
            { 'M', "I V vi IV", "emotional", 3 },
            { 'M', "vi IV I V", "sad", 3 },
            { 'M', "IVmaj7 V iii7 vi", "nostalgic", 3 },
            { 'M', "Imaj7 IVmaj7", "dreamy", 3 },
            // de vez en cuando
            { 'm', "i VII", "dark", 2 },
            { 'm', "i imaj7 i7 i6", "mysterious", 2 },
            { 'm', "i iv iio V", "dark", 2 },
            { 'm', "i #viio7", "tension", 2 },
            { 'm', "i VI bII V", "dark", 2 },
            { 'm', "i bII VI V", "aggressive", 2 },
            { 'm', "i III VII VI", "emotional", 2 },
            { 'm', "i bII i VII", "dark", 2 },
            { 'm', "VI iv i V", "sad", 2 },
            { 'm', "i III iv VI", "melancholic", 2 },
            { 'm', "i7 iv7", "smooth", 2 },
            { 'm', "i iv VII III", "melancholic", 2 },
            { 'm', "i VI VII V", "epic", 2 },
            { 'm', "i III", "sad", 2 },
            { 'm', "i VI iv VII", "sad", 2 },
            { 'm', "i v VI V", "dark", 2 },
            { 'm', "VI V i i", "tension", 2 },
            { 'm', "i VImaj7#11", "dreamy", 2 },
            { 'm', "i iv VI VII", "emotional", 2 },
            { 'm', "i iv i V", "dark", 2 },
            { 'm', "i VI III V", "cinematic", 2 },
            { 'm', "i v VI iv", "melancholic", 2 },
            { 'm', "i VI VII VI", "melancholic", 2 },
            { 'm', "i bIImaj7", "mysterious", 2 },
            { 'M', "I iii vi IV", "bittersweet", 2 },
            { 'M', "IV I V vi", "hopeful", 2 },
            { 'M', "IV iv I vi", "bittersweet", 2 },
            { 'M', "I V/3 vi IV", "emotional", 2 },
            { 'M', "IV V vi vi", "hopeful", 2 },
            { 'M', "vi V IV V", "sad", 2 },
            // poco usadas pero con gusto
            { 'm', "i VII iv V", "tension", 1 },
            { 'm', "i bII iv V", "dark", 1 },
            { 'm', "i bII III bII", "mysterious", 1 },
            { 'm', "i iv6", "mysterious", 1 },
            { 'm', "i VI #ivo V", "dark", 1 },
            { 'm', "i III VI V", "sad", 1 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "dreamy", 1 },
            { 'M', "ii7 V7 Imaj7 vi7", "smooth", 1 },
            { 'M', "I IV vi V", "bright", 1 },
        },
        .grooves = {
            { "X---------------", "R----------R----" },     // 808 largo y un golpe al final
            { "X---------------", "R-----R---R-----" },     // 808 que rebota
            { "X-------x-------", "R-------------O-" },     // subida de octava al final
            { "X-----x-----x---", "R-----R-----R---" },     // 3-3-2 en negras con puntillo
            { "X..x..x.X..x..x.", "R-------R-----R-" },     // campanas pulsadas
            { "X---------------x---------------", "R---------R-----R-------O---R---" },     // dos compases
        },
        .color = 0.2f, .richness = 0.15f, .humanize = 0.1f, .swing = 0.0f,
        .voices = 3, .spread = 1, .center = 64, .bassLow = 26, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 130, .bpmHigh = 160,
    };
    return d;
}
} // namespace hum::data
