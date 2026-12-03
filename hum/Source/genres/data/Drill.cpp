#include "GenreData.h"

// DRILL (UK / NY): menor, piano o cuerdas oscuras y escasas, V de menor armónica, bII napolitano y 808 que
// se desliza. En mayor, el drill melódico que gira samples de R&B.
namespace hum::data
{
const GenreDef& drill()
{
    static const GenreDef d {
        .id = "drill",
        .es = "DRILL",
        .en = "DRILL",
        .minor = 0.8f,
        .vocabMajor = "I:10 vi:10 IV:9 V:8 iii:5 ii:3 Imaj7:5 IVmaj7:6 iii7:5 vi7:5 ii7:3 V7:3 iv:3 V/3:3",
        .vocabMinor = "i:10 VI:9 V:9 iv:8 bII:7 VII:6 III:5 v:5 iio:5 V7:5 #viio7:4 i7:3 V7b9:3 #viio:2 "
                      "imaj7:2 i6:2 III+:2",
        .progressions = {
            // en todas partes
            { 'm', "i i VI V", "hit", 5 },
            { 'm', "i VI iv V", "hit", 5 },
            // muy comunes
            { 'm', "i iv V V", "dark", 4 },
            { 'm', "i bII i V", "mysterious", 4 },
            // comunes
            { 'm', "i iv VI V", "aggressive", 3 },
            { 'm', "i bII", "dark", 3 },
            { 'm', "i VI bII V", "dark", 3 },
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "i iio V V", "tension", 3 },
            { 'm', "i V", "tension", 3 },
            { 'm', "i iv", "sad", 3 },
            { 'm', "i VI", "melancholic", 3 },
            { 'm', "i VI III VII", "emotional", 3 },
            // de vez en cuando
            { 'm', "i #viio7", "tension", 2 },
            { 'm', "i v VI V", "dark", 2 },
            { 'm', "i bII VI V", "aggressive", 2 },
            { 'm', "i iv bII V", "dark", 2 },
            { 'm', "i i bII V", "dark", 2 },
            { 'm', "i VI III V", "cinematic", 2 },
            { 'm', "i III VI V", "sad", 2 },
            { 'm', "VI V i i", "tension", 2 },
            { 'm', "i iv iio V", "dark", 2 },
            { 'm', "i VI VII V", "epic", 2 },
            { 'm', "i bII i VII", "dark", 2 },
            { 'm', "i VI iv bII", "aggressive", 2 },
            { 'm', "i v", "melancholic", 2 },
            { 'm', "i VII", "dark", 2 },
            { 'm', "i VI iio V", "tension", 2 },
            { 'm', "iv V i i", "tension", 2 },
            { 'm', "i VI V VI", "dark", 2 },
            { 'm', "i iv V VI", "sad", 2 },
            { 'm', "i III VII VI", "emotional", 2 },
            { 'm', "i iv VI VII", "melancholic", 2 },
            { 'm', "VI VII i i", "epic", 2 },
            { 'm', "i VI i V", "dark", 2 },
            { 'm', "i iv i V7", "dark", 2 },
            { 'm', "i VI V7b9 V7b9", "cinematic", 2 },
            { 'M', "I V vi IV", "emotional", 2 },
            { 'M', "vi IV I V", "sad", 2 },
            { 'M', "IV V iii vi", "emotional", 2 },
            { 'M', "IVmaj7 iii7 vi7 vi7", "melancholic", 2 },
            { 'M', "vi V IV V", "sad", 2 },
            // poco usadas pero con gusto
            { 'm', "i imaj7 i7 i6", "mysterious", 1 },
            { 'm', "i III+ VI V", "mysterious", 1 },
            { 'm', "i VII iv V", "tension", 1 },
            { 'm', "i v iv V", "dark", 1 },
            { 'm', "i III", "sad", 1 },
            { 'm', "i V VI iv", "tension", 1 },
            { 'm', "i #viio i V", "aggressive", 1 },
            { 'm', "i iv v i", "sad", 1 },
            { 'M', "I iii vi IV", "nostalgic", 1 },
            { 'M', "IV I V vi", "hopeful", 1 },
            { 'M', "Imaj7 IVmaj7", "dreamy", 1 },
            { 'M', "IV iv I vi", "bittersweet", 1 },
            { 'M', "I V/3 vi IV", "emotional", 1 },
            { 'M', "IV V vi vi", "hopeful", 1 },
            { 'M', "ii7 V7 Imaj7 vi7", "smooth", 1 },
        },
        .grooves = {
            { "X---------------", "R-----R-----O---" },     // 808 sincopado que sube de octava
            { "X-----x---------", "R---------R---O-" },     // golpe tardío y deslizamiento
            { "X..x......x.....", "R-------R-----F-" },     // piano escaso
            { "X-------x-------", "R-----R-------A-" },     // se desliza hacia el acorde siguiente
            { "X---------------x---------------", "R-----R---O-----R-------R---A---" },     // dos compases
        },
        .color = 0.15f, .richness = 0.1f, .humanize = 0.1f, .swing = 0.0f,
        .voices = 3, .spread = 1, .center = 62, .bassLow = 25, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 136, .bpmHigh = 150,
    };
    return d;
}
} // namespace hum::data
