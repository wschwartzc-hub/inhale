#include "GenreData.h"

// DEMBOW dominicano: rápido, vamps menores de 2 acordes y stabs repetitivos; poca armonía y mucho ritmo.
namespace hum::data
{
const GenreDef& dembow()
{
    static const GenreDef d {
        .id = "dembow",
        .es = "DEMBOW",
        .en = "DEMBOW",
        .minor = 0.8f,
        .vocabMajor = "I:10 IV:9 V:9 vi:8 ii:4 iii:3 bVII:4 V7:3 Vsus4:3 Imaj7:2 IVmaj7:2 vi7:2 ii7:2 iv:2",
        .vocabMinor = "i:10 VII:9 VI:9 iv:8 v:6 III:6 V:5 bII:5 i7:4 iv7:3 IV:2 VImaj7:2 v7:2 iio:2 Vsus4:2 i5:2",
        .progressions = {
            // en todas partes
            { 'm', "i VII", "hit", 5 },
            { 'm', "i VI", "hit", 4 },
            { 'm', "i iv", "dark", 4 },
            // muy comunes
            { 'm', "i v", "melancholic", 3 },
            { 'm', "i i i VII", "aggressive", 3 },
            { 'm', "i VII VI VII", "classic", 3 },
            { 'm', "i bII", "mysterious", 3 },
            { 'm', "i i VI VII", "classic", 3 },
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "i V", "tension", 3 },
            { 'm', "i VI III VII", "emotional", 3 },
            { 'M', "I IV", "bright", 3 },
            { 'M', "I V", "classic", 3 },
            { 'M', "I V vi IV", "hopeful", 3 },
            // comunes
            { 'm', "i III", "bright", 2 },
            { 'm', "VI VII", "uplifting", 2 },
            { 'm', "i i i iv", "aggressive", 2 },
            { 'm', "i iv VII III", "nostalgic", 2 },
            { 'm', "i VI iv V", "dark", 2 },
            { 'm', "i i VI V", "tension", 2 },
            { 'm', "i iv VI VII", "hopeful", 2 },
            { 'm', "VI III VII i", "emotional", 2 },
            { 'm', "i VI VII", "classic", 2 },
            { 'm', "i iv v", "dark", 2 },
            { 'm', "i bII i VII", "mysterious", 2 },
            { 'm', "i7 iv7", "smooth", 2 },
            { 'm', "i VII VI VI", "melancholic", 2 },
            { 'm', "i III VII VI", "romantic", 2 },
            { 'm', "iv v i i", "dark", 2 },
            { 'm', "i VI i VII", "groovy", 2 },
            { 'm', "i i VII VI", "dark", 2 },
            { 'm', "i iv i V", "tension", 2 },
            { 'm', "VI VII i i", "hopeful", 2 },
            { 'm', "i iv i VII", "groovy", 2 },
            { 'M', "IV V", "uplifting", 2 },
            { 'M', "I IV V IV", "latin", 2 },
            { 'M', "I vi IV V", "fifties", 2 },
            { 'M', "IV I V vi", "romantic", 2 },
            { 'M', "I vi", "bright", 2 },
            { 'M', "I bVII", "modal", 2 },
            { 'M', "I I IV V", "classic", 2 },
            // de vez en cuando
            { 'm', "i IV", "modal", 1 },
            { 'm', "i v VI VII", "melancholic", 1 },
            { 'm', "i VI III V", "tension", 1 },
            { 'm', "i i i V", "tension", 1 },
            { 'm', "i iv v iv", "dark", 1 },
            { 'm', "i iv VI V", "dark", 1 },
            { 'm', "i III VI VII", "hopeful", 1 },
            { 'm', "i VII i v", "melancholic", 1 },
            { 'm', "VI VII V i", "tension", 1 },
            { 'm', "i VII VI VII i VII VI V", "epic", 1 },
            { 'm', "i VI III VII i VI VII VII", "emotional", 1 },
            { 'M', "I bVII IV I", "groovy", 1 },
            { 'M', "I V IV V", "bright", 1 },
            { 'M', "I IV vi V", "hopeful", 1 },
            { 'M', "ii V", "groovy", 1 },
        },
        .grooves = {
            // stabs sobre el dembow; bajo en el mismo patrón
            { "X..x..x.X..x..x.", "R--R--R-R--R--R-" },
            // stabs a contratiempo; bajo en negras con el bombo
            { "..x...x...x...x.", "R...R...R...R..." },
            // 2 compases: dembow y remate en corcheas
            { "X..x..x.X..x..x.X..x..x.X.x.x.x.", "R..R..R.R..R..R.R..R..R.R.O.R.O." },
            // corcheas seguidas (metralleta)
            { "X.x.x.x.X.x.x.x.", "R...R...R...R..." },
            // acorde largo y bajo en tresillo
            { "X-------x-------", "R--R--R-R--R--R-" },
        },
        .color = 0.4f, .richness = 0.1f, .humanize = 0.1f, .swing = 0.0f,
        .voices = 3, .spread = 0, .center = 64, .bassLow = 29, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 115, .bpmHigh = 135,
    };
    return d;
}
} // namespace hum::data
