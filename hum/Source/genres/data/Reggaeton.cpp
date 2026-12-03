#include "GenreData.h"

// REGGAETÓN: clásico y moderno. Sobre todo bucles menores de 4 acordes, bucles románticos en mayor y el
// groove del dembow (tresillo 3-3-2); el bajo sigue al dembow.
namespace hum::data
{
const GenreDef& reggaeton()
{
    static const GenreDef d {
        .id = "reggaeton",
        .es = "REGGAET\xc3\x93N",
        .en = "REGGAETON",
        .minor = 0.7f,
        .vocabMajor = "I:10 IV:10 V:9 vi:9 ii:5 iii:4 Imaj7:5 IVmaj7:5 vi7:4 ii7:3 iii7:3 V/3:3 Iadd9:3 Vsus4:3 "
                      "V7:2 III7:2 iv:2 bVII:2",
        .vocabMinor = "i:10 VI:10 III:9 VII:9 iv:8 v:5 V:5 V7:4 i7:6 iv7:5 VImaj7:5 IIImaj7:3 v7:3 VIadd9:2 "
                      "i9:2 iih7:2 bII:3 IV:2 Vsus4:2",
        .progressions = {
            // en todas partes
            { 'm', "i VI III VII", "hit", 5 },
            { 'M', "I V vi IV", "hit", 4 },
            { 'm', "i i VI VII", "classic", 4 },
            { 'm', "VI III VII i", "emotional", 4 },
            { 'm', "i VII VI VII", "classic", 4 },
            // muy comunes
            { 'm', "i iv VI VII", "romantic", 3 },
            { 'm', "i VI iv V", "dark", 3 },
            { 'm', "i iv VII III", "nostalgic", 3 },
            { 'm', "i III VII VI", "emotional", 3 },
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "i VI III V", "tension", 3 },
            { 'm', "i7 iv7", "sensual", 3 },
            { 'm', "i VI", "groovy", 3 },
            { 'm', "i VII", "latin", 3 },
            { 'm', "i7 iv7 VImaj7 V7", "sensual", 3 },
            { 'm', "VI VII i i", "hopeful", 3 },
            { 'm', "i i i VII", "dark", 3 },
            { 'M', "IV I V vi", "romantic", 3 },
            { 'M', "I vi IV V", "fifties", 3 },
            { 'M', "I IV vi V", "hopeful", 3 },
            { 'M', "Imaj7 IVmaj7", "smooth", 3 },
            { 'M', "I V/3 vi IV", "romantic", 3 },
            // comunes
            { 'm', "i VI VII V", "tension", 2 },
            { 'm', "i v VI VII", "melancholic", 2 },
            { 'm', "i v", "melancholic", 2 },
            { 'm', "i bII", "mysterious", 2 },
            { 'm', "i VI i VII", "dark", 2 },
            { 'm', "i III iv VI", "romantic", 2 },
            { 'm', "iv VI VII i", "hopeful", 2 },
            { 'm', "i VI iv VII", "melancholic", 2 },
            { 'm', "i VII iv VI", "bittersweet", 2 },
            { 'm', "VI V i i", "sad", 2 },
            { 'm', "i iv i V7", "tension", 2 },
            { 'm', "i i iv V", "classic", 2 },
            { 'm', "i7 IV", "modal", 2 },
            { 'm', "i VI VII", "classic", 2 },
            { 'm', "i7 v7", "smooth", 2 },
            { 'm', "i7 VImaj7", "dreamy", 2 },
            { 'm', "i v VI III", "melancholic", 2 },
            { 'm', "i VI III VII i VI III V", "epic", 2 },
            { 'm', "i VII VI VII i VII VI V", "cinematic", 2 },
            { 'M', "IV V iii vi", "emotional", 2 },
            { 'M', "I IV V IV", "latin", 2 },
            { 'M', "I iii vi IV", "nostalgic", 2 },
            { 'M', "I III7 vi IV", "emotional", 2 },
            { 'M', "I IV iv I", "bittersweet", 2 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "smooth", 2 },
            { 'M', "I V vi iii IV I IV V", "nostalgic", 2 },
            { 'M', "ii IV I V", "hopeful", 2 },
            { 'M', "I V IV V", "uplifting", 2 },
            { 'M', "IV V I vi", "romantic", 2 },
            { 'M', "I IV", "groovy", 2 },
            // de vez en cuando
            { 'm', "iih7 V7 i i", "twofive", 1 },
            { 'm', "i bII VII i", "mysterious", 1 },
            { 'm', "i iv VI VII i iv V V", "dark", 1 },
            { 'm', "VI VII V i", "tension", 1 },
            { 'M', "I bVII IV I", "modal", 1 },
            { 'M', "ii7 V7 Imaj7 Imaj7", "twofive", 1 },
            { 'M', "I V vi V", "hopeful", 1 },
        },
        .grooves = {
            // dembow: tresillo 3-3-2 en cada medio compás; bajo en 1, 2y, 3 y 4y
            { "X--x--x-X--x--x-", "R-----R-R-----R-" },
            // perreo: stabs cortos sobre el dembow
            { "X..x..x.X..x..x.", "R..R..R.R..R..R." },
            // pad largo y bajo en tresillo
            { "X-------x-------", "R--R--R-R--R--R-" },
            // tresillo de compás entero (pluck moderno)
            { "X-----x-----x---", "R-----R-----R---" },
            // romántico, 2 compases, con nota de paso al final
            { "X-----x-X-----x-X-----x-X---x-x-", "R-----R-F-----F-R-----R-F-----A-" },
        },
        .color = 0.45f, .richness = 0.3f, .humanize = 0.2f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 62, .bassLow = 31, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 85, .bpmHigh = 105,
    };
    return d;
}
} // namespace hum::data
