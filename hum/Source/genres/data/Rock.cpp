#include "GenreData.h"

// ROCK: quintas (power chords), mixolidio (I-bVII-IV, bVII-IV-I), I-IV-V, blues de 12 compases, riffs en menor
// (i-III-IV, i-bII frigio) y cierres bVI-bVII-I. Corcheas de guitarra y bajo empujando.
namespace hum::data
{
const GenreDef& rock()
{
    static const GenreDef d {
        .id = "rock",
        .es = "ROCK",
        .en = "ROCK",
        .minor = 0.45f,
        .vocabMajor = "I:10 IV:10 V:9 bVII:9 I5:8 IV5:7 V5:7 vi:7 bVII5:6 bVI:5 bIII:5 bIII5:5 bVI5:4 II:4 "
                      "iii:3 Isus4:3 vi5:3",
        .vocabMinor = "i:10 i5:10 VII:9 VI:9 VII5:8 VI5:8 III:7 III5:7 iv:7 iv5:6 V:5 IV:5 v5:4 bII5:4",
        .progressions = {
            // las de siempre
            { 'M', "I bVII IV I", "hit", 5 },
            { 'M', "bVII IV I I", "hit", 5 },
            { 'm', "i VII VI VII", "hit", 5 },
            // muy comunes
            { 'M', "I IV V IV", "classic", 4 },
            { 'M', "I5 bVII5 IV5 I5", "aggressive", 4 },
            { 'M', "I V vi IV", "uplifting", 4 },
            { 'M', "I5 IV5 V5 IV5", "aggressive", 4 },
            { 'M', "I5 I5 I5 I5 IV5 IV5 I5 I5", "groovy", 4 },     // blues de 12, compases 1-8
            { 'M', "V5 IV5 I5 V5", "groovy", 4 },                  // blues de 12, compases 9-12
            { 'M', "I bVII", "modal", 4 },
            { 'm', "i VI III VII", "epic", 4 },
            { 'm', "i5 III5 IV5 IV5", "aggressive", 4 },
            { 'm', "i VII VI V", "andalusian", 4 },
            { 'm', "VI VII i i", "triumphant", 4 },
            // comunes
            { 'M', "I V IV I", "classic", 3 },
            { 'M', "I IV", "groovy", 3 },
            { 'M', "I5 bIII5 IV5 I5", "aggressive", 3 },
            { 'M', "I bVI bVII I", "triumphant", 3 },
            { 'M', "vi IV I V", "emotional", 3 },
            { 'M', "bIII bVII IV I", "epic", 3 },
            { 'M', "I bVII bVI bVII", "epic", 3 },
            { 'M', "I IV I V", "classic", 3 },
            { 'M', "I5 bVI5 bVII5 I5", "aggressive", 3 },
            { 'M', "I5 V5 vi5 IV5", "uplifting", 3 },
            { 'M', "I IV V V", "classic", 3 },
            { 'M', "bVI bVII I I", "triumphant", 3 },
            { 'm', "i5 VII5 VI5 VII5", "aggressive", 3 },
            { 'm', "i5 VII5", "aggressive", 3 },
            { 'm', "i5 bII5", "dark", 3 },                         // frigio
            { 'm', "i IV", "modal", 3 },                           // dórico
            { 'm', "i5 VI5 VII5 i5", "epic", 3 },
            { 'm', "i5 i5 i5 i5 iv5 iv5 i5 i5", "groovy", 3 },     // blues menor, compases 1-8
            { 'm', "v5 iv5 i5 i5", "groovy", 3 },                  // blues menor, compases 9-12
            { 'm', "i VI VII V", "tension", 3 },
            { 'm', "i5 iv5 v5 iv5", "dark", 3 },
            { 'm', "VI5 VII5 i5 i5", "aggressive", 3 },
            { 'm', "i VI VII i", "epic", 3 },
            // de vez en cuando
            { 'M', "I IV vi V", "hopeful", 2 },
            { 'M', "I II IV I", "bright", 2 },
            { 'M', "I Isus4 IV I", "groovy", 2 },
            { 'M', "I iii IV V", "nostalgic", 2 },
            { 'M', "IV I V V", "uplifting", 2 },
            { 'M', "vi V IV V", "bittersweet", 2 },
            { 'M', "I IV bVII IV", "groovy", 2 },
            { 'M', "I bIII bVII IV", "groovy", 2 },
            { 'M', "I vi IV V", "fifties", 2 },
            { 'M', "IV bVII I I", "triumphant", 2 },
            { 'm', "i iv VII III", "melancholic", 2 },
            { 'm', "i III VII VI", "melancholic", 2 },
            { 'm', "i III IV VI", "groovy", 2 },
            { 'm', "i5 VI5 III5 VII5", "epic", 2 },
            { 'm', "i VI iv V", "dark", 2 },
            { 'm', "i III VII IV", "groovy", 2 },
            { 'm', "i iv VI VII", "hopeful", 2 },
            { 'm', "i5 bII5 VII5 i5", "aggressive", 2 },
            { 'M', "I V vi iii IV I IV V", "nostalgic", 1 },
        },
        .grooves = {
            { "X.x.x.x.X.x.x.x.", "R.R.R.R.R.R.R.R." },     // corcheas
            { "X---------------", "R.R.R.R.R.R.R.R." },     // acorde abierto, bajo en corcheas
            { "X---x---X---x---", "R---R---R---R---" },     // negras de estadio
            { "X.xxX.xxX.xxX.xx", "R.RRR.RRR.RRR.RR" },     // galope
            { "X--x--x-X--x--x-", "R..R..R.R..R..R." },     // empuje 3-3-2
            { "X..xX..xX..xX..x", "R.3.F.7.O.7.F.3." },     // boogie de rock and roll
            { "X.x.x.x.X.x.x.x.X.x.x.x.X-----x-", "R.R.R.R.R.R.R.R.R.R.R.R.R-----A-" },   // con remate
        },
        .color = 0.5f, .richness = 0.0f, .humanize = 0.35f, .swing = 0.0f,
        .voices = 3, .spread = 1, .center = 57, .bassLow = 28, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 80, .bpmHigh = 170,
    };
    return d;
}
} // namespace hum::data
