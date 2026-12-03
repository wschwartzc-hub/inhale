#include "GenreData.h"

// BACHATA tradicional y urbana: i–iv–V7 en menor (V7 de la menor armónica), I–IV–V7 en mayor, giros de
// bolero con dominantes secundarias, guitarra arpegiada y bajo sincopado.
namespace hum::data
{
const GenreDef& bachata()
{
    static const GenreDef d {
        .id = "bachata",
        .es = "BACHATA",
        .en = "BACHATA",
        .minor = 0.5f,
        .vocabMajor = "I:10 IV:9 V7:9 V:7 vi:8 ii:6 ii7:5 iii:4 iii7:3 Imaj7:5 IVmaj7:4 vi7:4 Iadd9:4 I7:4 II7:4 "
                      "VI7:3 III7:3 iv:3 V/3:3 Vsus4:3 #io7:2",
        .vocabMinor = "i:10 iv:9 V7:9 V:5 VI:8 VII:8 III:7 v:3 i7:5 iv7:5 VImaj7:5 IIImaj7:3 iih7:5 I7:4 III7:2 "
                      "VII7:3 i/VII:3 Vsus4:3 bII:2 I:1 V7b9:2 #viio7:2",
        .progressions = {
            // en todas partes
            { 'm', "i iv V7 i", "hit", 5 },
            { 'M', "I IV V7 I", "hit", 4 },
            { 'M', "I V vi IV", "hit", 4 },
            { 'm', "i VII VI V7", "andalusian", 4 },
            { 'm', "i VI III VII", "emotional", 4 },
            { 'm', "i iv VII III", "romantic", 4 },
            { 'M', "I V7", "classic", 4 },
            { 'm', "i V7", "classic", 4 },
            // muy comunes
            { 'M', "I vi IV V7", "fifties", 3 },
            { 'M', "I I IV V7", "classic", 3 },
            { 'M', "I IV I V7", "classic", 3 },
            { 'M', "I vi ii V7", "romantic", 3 },
            { 'M', "ii7 V7 I I", "twofive", 3 },
            { 'M', "I VI7 ii V7", "nostalgic", 3 },
            { 'M', "Imaj7 IVmaj7", "dreamy", 3 },
            { 'M', "I I7 IV iv", "romantic", 3 },
            { 'm', "i iv VII III VI iih7 V7 i", "nostalgic", 3 },
            { 'm', "i VI iv V7", "sad", 3 },
            { 'm', "i iv i V7", "classic", 3 },
            { 'm', "iih7 V7 i i", "twofive", 3 },
            { 'm', "i I7 iv V7", "emotional", 3 },
            { 'm', "i7 iv7 VImaj7 V7", "sensual", 3 },
            // comunes
            { 'M', "I V/3 vi IV", "romantic", 2 },
            { 'M', "IV I V vi", "emotional", 2 },
            { 'M', "IV V7 iii vi", "emotional", 2 },
            { 'M', "I II7 V7 I", "bright", 2 },
            { 'M', "I iii IV V7", "hopeful", 2 },
            { 'M', "I IV ii V7", "classic", 2 },
            { 'M', "I vi iii IV", "nostalgic", 2 },
            { 'M', "IV V7 I vi", "romantic", 2 },
            { 'M', "I IV vi V", "hopeful", 2 },
            { 'M', "I I7 IV iv I VI7 ii7 V7", "romantic", 2 },
            { 'M', "iii7 VI7 ii7 V7", "jazzy", 2 },
            { 'M', "I IV Vsus4 V7", "tension", 2 },
            { 'M', "I V vi iii IV I IV V7", "nostalgic", 2 },
            { 'M', "I IV", "groovy", 2 },
            { 'M', "ii7 V7 Imaj7 vi7", "smooth", 2 },
            { 'M', "I III7 vi IV", "emotional", 2 },
            { 'm', "i VII VI VII", "melancholic", 2 },
            { 'm', "i iv VI V7", "melancholic", 2 },
            { 'm', "VI VII i i", "hopeful", 2 },
            { 'm', "i VI VII V7", "tension", 2 },
            { 'm', "VI V7 i i", "sad", 2 },
            { 'm', "i i/VII VI V7", "melancholic", 2 },
            { 'm', "i iv Vsus4 V7", "tension", 2 },
            { 'm', "i III VII VI", "emotional", 2 },
            { 'm', "i VI III V7", "emotional", 2 },
            { 'm', "i7 iv7", "sensual", 2 },
            { 'm', "VI iih7 V7 i", "romantic", 2 },
            { 'm', "i III iv V7", "tension", 2 },
            { 'm', "i VII III VI", "nostalgic", 2 },
            // de vez en cuando
            { 'M', "I #io7 ii7 V7", "chromatic", 1 },
            { 'M', "IV iv I I", "bittersweet", 1 },
            { 'M', "I III7 IV iv", "emotional", 1 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "smooth", 1 },
            { 'm', "i v iv V7", "dark", 1 },
            { 'm', "iv III bII I", "andalusian", 1 },
            { 'm', "i III7 VI V7", "nostalgic", 1 },
            { 'm', "i v VI VII", "melancholic", 1 },
            { 'm', "iv V7 i VI", "romantic", 1 },
            { 'm', "i v VI III", "melancholic", 1 },
        },
        .grooves = {
            // derecho: guitarra en corcheas con remate; bajo sincopado (1, 2y, 3, 4y)
            { "X.x.x.x.X.x.x.xx", "R-----F-R-----F-" },
            // majao: más empuje, bajo en tresillo
            { "X.xx.x.xX.xx.x.x", "R--R--F-R--R--F-" },
            // romántica: acorde largo
            { "X-------x-------", "R-----F-R-------" },
            // 2 compases con nota de paso hacia el acorde siguiente
            { "X.x.x.x.X.x.x.x.X.x.x.x.X.x.x.xx", "R-----F-R-----F-R-----F-R---3-A-" },
        },
        .color = 0.5f, .richness = 0.35f, .humanize = 0.35f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 64, .bassLow = 33, .change = 1, .rhythm = 3, .sound = 5,
        .bpmLow = 110, .bpmHigh = 150,
    };
    return d;
}
} // namespace hum::data
