#include "GenreData.h"

// POP: bucles de cuatro acordes, baladas con bajo que baja, iv prestado y dominantes secundarias.
namespace hum::data
{
const GenreDef& pop()
{
    static const GenreDef d {
        .id = "pop",
        .es = "POP",
        .en = "POP",
        .minor = 0.4f,
        .vocabMajor = "I:10 V:10 vi:10 IV:10 ii:6 iii:4 V/3:6 I/3:4 Iadd9:5 IVadd9:4 Vsus4:5 IVmaj7:4 Imaj7:3 "
                      "vi7:4 ii7:4 V7:3 bVII:4 iv:4 bVI:3 II:3 III:3 III7:2 I7:2 bIII:2",
        .vocabMinor = "i:10 VI:10 III:9 VII:9 iv:8 v:5 V:5 V7:3 iih7:3 IV:3 i7:4 VImaj7:4 iadd9:4 VIadd9:3 "
                      "i/VII:3 IV/3:2",
        .progressions = {
            // en todas partes
            { 'M', "I V vi IV", "hit", 5 },
            { 'M', "vi IV I V", "hit", 5 },
            { 'm', "i VI III VII", "hit", 5 },
            // muy comunes
            { 'M', "I vi IV V", "fifties", 4 },
            { 'M', "IV I V vi", "uplifting", 4 },
            { 'M', "I IV vi V", "bright", 4 },
            { 'M', "I V/3 vi IV", "classic", 4 },
            { 'm', "VI VII i i", "epic", 4 },
            { 'm', "i III VII VI", "emotional", 4 },
            // comunes
            { 'M', "I IV V IV", "classic", 3 },
            { 'M', "vi V IV V", "emotional", 3 },
            { 'M', "I V vi iii IV I IV V", "classic", 3 },
            { 'M', "I iii vi IV", "nostalgic", 3 },
            { 'M', "I V vi V", "hopeful", 3 },
            { 'M', "I bVII IV I", "modal", 3 },
            { 'M', "I IV iv I", "bittersweet", 3 },
            { 'M', "I bVI bVII I", "triumphant", 3 },
            { 'M', "I vi ii V", "fifties", 3 },
            { 'M', "I V/3 vi V IV I/3 ii V", "romantic", 3 },
            { 'M', "I IV", "bright", 3 },
            { 'M', "vi IV", "emotional", 3 },
            { 'm', "i VII VI VII", "melancholic", 3 },
            { 'm', "i iv VI VII", "sad", 3 },
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "i VI", "melancholic", 3 },
            { 'm', "i III VI VII", "nostalgic", 3 },
            // de vez en cuando
            { 'M', "IV V iii vi", "emotional", 2 },
            { 'M', "ii iii IV V", "uplifting", 2 },
            { 'M', "IV I/3 V vi", "romantic", 2 },
            { 'M', "IV I Vsus4 V", "hopeful", 2 },
            { 'M', "IVmaj7 Imaj7", "dreamy", 2 },
            { 'M', "I I7 IV iv", "nostalgic", 2 },
            { 'M', "I III vi IV", "emotional", 2 },
            { 'M', "I III7 IV iv", "bittersweet", 2 },
            { 'M', "I iii IV V", "hopeful", 2 },
            { 'M', "I II IV I", "bright", 2 },
            { 'M', "IV iv I I", "nostalgic", 2 },
            { 'M', "ii7 V7 Imaj7 vi7", "twofive", 2 },
            { 'M', "I vi iii IV", "nostalgic", 2 },
            { 'M', "IV V I vi", "hopeful", 2 },
            { 'M', "I IV I V", "classic", 2 },
            { 'M', "I bVII bVI bVII", "epic", 2 },
            { 'm', "i iv VII III VI iih7 V i", "classic", 2 },
            { 'm', "i VI VII V", "tension", 2 },
            { 'm', "i VI iv V", "dark", 2 },
            { 'm', "i v VI VII", "bittersweet", 2 },
            { 'm', "i iv", "sad", 2 },
            { 'm', "i VII", "dark", 2 },
            { 'm', "i IV", "modal", 2 },
            { 'm', "i III iv VI", "romantic", 2 },
            { 'm', "i VII iv VI", "sad", 2 },
            { 'm', "iv VI VII i", "emotional", 2 },
            { 'm', "VI VII i VII", "uplifting", 2 },
            { 'm', "i VII III VI", "hopeful", 2 },
            { 'm', "i7 VImaj7", "dreamy", 2 },
            { 'm', "i i/VII IV/3 VI", "classic", 2 },
            // poco usadas pero con gusto
            { 'M', "I bIII IV I", "modal", 1 },
            { 'm', "i VI III V", "epic", 1 },
            { 'm', "i iv i v", "melancholic", 1 },
        },
        .grooves = {
            { "X--x--x-X--x--x-", "R--R--R-R-----A-" },     // piano pop sincopado 3-3-2
            { "X-------X-------", "R-------R-------" },     // balada en blancas
            { "X-x-x-x-X-x-x-x-", "R-R-R-R-R-R-R-A-" },     // corcheas (pop rock)
            { "X---------------", "R-------F-----A-" },     // pad sostenido
            { "..X-..X-..X-..X-", "R---R---R---R---" },     // dance pop: acordes a contratiempo
        },
        .color = 0.6f, .richness = 0.3f, .humanize = 0.25f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 62, .bassLow = 33, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 80, .bpmHigh = 128,
    };
    return d;
}
} // namespace hum::data
