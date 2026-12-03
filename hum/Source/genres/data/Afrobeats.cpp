#include "GenreData.h"

// AFROBEATS: afropop luminoso. Bucles mayores con maj7 y add9, ii–V–I, guitarra highlife a contratiempo y bajo
// sincopado; en menor, vamps de m7 (i–iv) y el bucle pop i–VI–III–VII.
namespace hum::data
{
const GenreDef& afrobeats()
{
    static const GenreDef d {
        .id = "afrobeats",
        .es = "AFROBEATS",
        .en = "AFROBEATS",
        .minor = 0.45f,
        .vocabMajor = "I:10 Imaj7:8 Iadd9:6 I69:4 I/3:3 ii:4 ii7:8 ii9:4 iii7:6 IV:9 IVmaj7:9 IVadd9:5 V:9 V7:4 "
                      "Vsus4:4 V7sus4:3 IV/V:3 vi:8 vi7:9 vi9:4 II7:3 III7:3 bVII:3 iv:2",
        .vocabMinor = "i:10 i7:9 i9:5 i11:3 iv:8 iv7:8 iv9:4 v:5 v7:6 VI:8 VImaj7:7 VIadd9:4 III:7 IIImaj7:5 "
                      "VII:8 VIIsus4:3 V:3 V7:3 iih7:3 IV:4 ii7:3",
        .progressions = {
            // las de todas partes
            { 'M', "IVmaj7 V iii7 vi7", "hit", 5 },
            { 'M', "I V vi IV", "hit", 5 },
            { 'M', "I vi IV V", "fifties", 5 },
            // muy comunes
            { 'm', "i7 iv7", "hit", 4 },
            { 'M', "vi IV I V", "emotional", 4 },
            { 'M', "ii7 V Imaj7 vi7", "twofive", 4 },
            { 'm', "i VI III VII", "emotional", 4 },
            { 'M', "Iadd9 IVadd9 vi7 V", "bright", 4 },
            { 'M', "Imaj7 IVmaj7", "groovy", 4 },
            { 'm', "VImaj7 VII i7 i7", "hopeful", 4 },
            { 'M', "IV V I vi", "uplifting", 4 },
            // comunes
            { 'M', "IVmaj7 V vi7 vi7", "emotional", 3 },
            { 'm', "i7 iv7 v7 iv7", "groovy", 3 },
            { 'M', "I IV I V", "classic", 3 },
            { 'M', "I IV V IV", "classic", 3 },
            { 'm', "i VI VII VII", "sad", 3 },
            { 'M', "ii7 V Imaj7 Imaj7", "twofive", 3 },
            { 'm', "i7 VImaj7", "sensual", 3 },
            { 'M', "IVadd9 Iadd9 V vi7", "hopeful", 3 },
            { 'm', "i v VI iv", "melancholic", 3 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "smooth", 3 },
            { 'm', "iv7 v7 i7 i7", "groovy", 3 },
            { 'M', "vi9 ii7 V7 Imaj7", "smooth", 3 },
            { 'm', "i VII VI VII", "melancholic", 3 },
            { 'M', "ii7 iii7 IVmaj7 V", "uplifting", 3 },
            { 'm', "i7 iv7 VII IIImaj7", "romantic", 3 },
            { 'M', "I vi ii V", "fifties", 3 },
            { 'm', "iv7 VII IIImaj7 VImaj7", "smooth", 3 },
            { 'M', "IVmaj7 iii7", "sensual", 3 },
            { 'm', "i7 IV", "modal", 3 },
            { 'M', "ii7 V", "groovy", 3 },
            { 'm', "VI III VII i", "uplifting", 3 },
            { 'M', "vi7 V IVmaj7 V", "bittersweet", 3 },
            { 'M', "IVmaj7 V iii7 vi7 ii7 V Imaj7 Imaj7", "romantic", 3 },
            // ocasionales
            { 'M', "I V IV V", "bright", 2 },
            { 'm', "i7 v7", "dark", 2 },
            { 'M', "I III7 vi IV", "emotional", 2 },
            { 'm', "i9 iv9 VImaj7 v7", "smooth", 2 },
            { 'M', "I II7 IV I", "bright", 2 },
            { 'm', "i7 iv7 VImaj7 V7", "tension", 2 },
            { 'M', "I bVII IV I", "modal", 2 },
            { 'm', "iih7 V7 i7 i7", "twofive", 2 },
            { 'M', "ii7 IV/V Imaj7 vi7", "smooth", 2 },
            { 'm', "i III VII VI", "bittersweet", 2 },
            { 'M', "I I/3 IV V", "classic", 2 },
            { 'm', "i7 v7 VImaj7 VII", "nostalgic", 2 },
            { 'M', "vi7 IVmaj7 ii7 V", "romantic", 2 },
            { 'm', "i7 ii7", "modal", 2 },
            { 'M', "Imaj7 iii7 IVmaj7 V", "dreamy", 2 },
            { 'm', "i VI iv V", "dark", 2 },
            { 'm', "i iv VI VII", "hopeful", 2 },
            { 'm', "i9 VIadd9 VIIsus4 VII", "dreamy", 2 },
            { 'm', "iv7 v7 VImaj7 VII", "uplifting", 2 },
            { 'm', "VImaj7 v7 i7 i7", "sad", 2 },
            // raras pero con gusto
            { 'M', "ii9 V7sus4 I69 I69", "jazzy", 1 },
            { 'M', "IV iv I I", "nostalgic", 1 },
        },
        .grooves = {
            // teclado / guitarra 3-3-4-2 y bajo sincopado (por defecto)
            { "X..x..x...x.x...", "R-.R-.R...F-O.A." },
            // guitarra highlife a semicorcheas, contratiempos
            { "X.xx.x.xX.xx.x.x", "R..R..F.R..O..A." },
            // acorde largo con empuje al final
            { "X-------x-----x-", "R-----R.F-----A." },
            // dos compases, afro-swing
            { "X..x..x...x.x...X..x..x...x.x.x.", "R..R..F...R.O...R..R..F...3.R.A." },
            // stabs de piano afropop
            { "X..x.x..x..x.x..", "R...R-..F...O.A." },
        },
        .color = 0.7f, .richness = 0.4f, .humanize = 0.35f, .swing = 0.1f,
        .voices = 4, .spread = 1, .center = 64, .bassLow = 33, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 95, .bpmHigh = 115,
    };
    return d;
}
} // namespace hum::data
