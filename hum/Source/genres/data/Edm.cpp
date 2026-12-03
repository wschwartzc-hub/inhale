#include "GenreData.h"

// EDM: big room, progressive y future bass. Bucles de cuatro tríadas (vi–IV–I–V, i–VI–III–VII), sus que
// resuelven, pads de supersaw con sidechain y los maj7/9 del future bass.
namespace hum::data
{
const GenreDef& edm()
{
    static const GenreDef d {
        .id = "edm",
        .es = "EDM",
        .en = "EDM",
        .minor = 0.6f,
        .vocabMajor = "I:10 Iadd9:6 Isus2:4 Imaj7:4 I/3:3 ii:5 iii:4 iii7:3 IV:10 IVadd9:6 IVmaj7:5 V:10 Vsus4:7 "
                      "V/3:4 vi:10 vi7:5 vi9:3 bVI:3 bVII:3 iv:3",
        .vocabMinor = "i:10 isus2:4 i7:4 iv:7 v:5 v7:3 VI:10 VIadd9:5 VImaj7:6 III:9 IIImaj7:4 VII:10 VIIsus4:6 "
                      "V:5 Vsus4:3 bII:2",
        .progressions = {
            // las de todas partes
            { 'm', "i VI III VII", "hit", 5 },
            { 'M', "vi IV I V", "hit", 5 },
            { 'M', "I V vi IV", "hit", 5 },
            // muy comunes
            { 'm', "VI VII i i", "epic", 4 },
            { 'M', "IV V vi vi", "emotional", 4 },
            { 'm', "VI III VII i", "uplifting", 4 },
            { 'M', "IV I V vi", "uplifting", 4 },
            // comunes
            { 'm', "i VII VI VII", "melancholic", 3 },
            { 'M', "I vi IV V", "fifties", 3 },
            { 'm', "i VI VII v", "nostalgic", 3 },
            { 'M', "IVmaj7 V iii7 vi7", "dreamy", 3 },
            { 'm', "i III VII VI", "emotional", 3 },
            { 'M', "I IV vi V", "bright", 3 },
            { 'm', "i VI III V", "tension", 3 },
            { 'M', "vi V IV V", "epic", 3 },
            { 'm', "i VII VI V", "andalusian", 3 },
            { 'm', "iv VI VII i", "triumphant", 3 },
            { 'm', "i VI iv V", "dark", 3 },
            { 'm', "i VI", "dark", 3 },
            { 'm', "i VI VII VII", "sad", 3 },
            // ocasionales
            { 'M', "IVadd9 Vsus4 V vi", "hopeful", 2 },
            { 'm', "i v VI VII", "emotional", 2 },
            { 'M', "I V/3 vi IV", "emotional", 2 },
            { 'm', "i iv VI VII", "hopeful", 2 },
            { 'M', "IV I/3 V vi", "hopeful", 2 },
            { 'm', "VI VII", "tension", 2 },
            { 'M', "Imaj7 IVmaj7", "dreamy", 2 },
            { 'm', "i VI VIIsus4 VII", "tension", 2 },
            { 'M', "IV V I vi", "triumphant", 2 },
            { 'm', "i7 VImaj7 IIImaj7 VIIsus4", "dreamy", 2 },
            { 'M', "bVI bVII I I", "epic", 2 },
            { 'm', "i VI III VII i VI VII V", "epic", 2 },
            { 'M', "IV iv I I", "nostalgic", 2 },
            { 'm', "i III VI VII", "hopeful", 2 },
            { 'M', "I V vi iii IV I IV V", "classic", 2 },
            { 'm', "i VII v VI", "melancholic", 2 },
            { 'M', "I iii vi IV", "romantic", 2 },
            { 'm', "VI III VII v", "nostalgic", 2 },
            { 'M', "IV V I I", "uplifting", 2 },
            { 'm', "i VI VII V", "tension", 2 },
            { 'M', "vi IV I I", "bittersweet", 2 },
            { 'm', "i bII", "aggressive", 2 },
            { 'm', "i VI VII III", "hopeful", 2 },
            { 'm', "VI VII Vsus4 V", "cinematic", 2 },
            { 'm', "VImaj7 VII i7 v7", "dreamy", 2 },
            { 'M', "vi IV I V/3", "melancholic", 2 },
            { 'm', "i i VI VII", "epic", 2 },
            // raras pero con gusto
            { 'M', "I bVII IV I", "modal", 1 },
            { 'M', "ii IV I V", "bright", 1 },
            { 'M', "I iii IV V", "hopeful", 1 },
            { 'M', "IV V vi V", "epic", 1 },
            { 'M', "I IV V V", "bright", 1 },
            { 'm', "iv VII i i", "uplifting", 1 },
            { 'm', "i iv VII III", "romantic", 1 },
            { 'm', "VI VII v i", "emotional", 1 },
            { 'm', "i VII VI VII i VII VI V", "andalusian", 1 },
        },
        .grooves = {
            // pad bombeando con sidechain y bajo a contratiempo (por defecto)
            { "X---x---x---x---", "..R-..R-..R-..R-" },
            // pad sostenido y bajo rodante de progressive
            { "X---------------", ".RRR.RRR.RRR.RRR" },
            // dos compases, chops de future bass
            { "X--x--x-X--x-x--X--x--x-X-x-x-x-", "R-------------A.R-----------O-A." },
            // stabs de big room
            { "X..x..x...x..x..", "R..R..R...R..R.." },
            // gate de trance a semicorcheas
            { "X.xx.xx.x.xx.xx.", ".RO..RO..RO..RO." },
            // dos compases sostenidos (breakdown)
            { "X-------------------------------", "R-------------------------------" },
        },
        .color = 0.6f, .richness = 0.25f, .humanize = 0.05f, .swing = 0.0f,
        .voices = 5, .spread = 2, .center = 62, .bassLow = 33, .change = 1, .rhythm = 2, .sound = 2,
        .bpmLow = 124, .bpmHigh = 150,
    };
    return d;
}
} // namespace hum::data
