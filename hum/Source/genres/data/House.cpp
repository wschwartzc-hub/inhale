#include "GenreData.h"

// HOUSE: deep / clásico. Vamps de m7 y m9 (i–iv, i–IV dórico), stabs de piano u órgano a contratiempo, 9sus4 y
// el IV/V del house gospel; un cambio cada 1 o 2 compases.
namespace hum::data
{
const GenreDef& house()
{
    static const GenreDef d {
        .id = "house",
        .es = "HOUSE",
        .en = "HOUSE",
        .minor = 0.6f,
        .vocabMajor = "Imaj7:8 Imaj9:8 I:5 ii7:9 ii9:8 ii11:5 iii7:6 IV:5 IVmaj7:8 IVmaj9:7 V:5 V9sus4:8 V9:3 "
                      "IV/V:8 vi:5 vi7:9 vi9:8 II9:2 bVII:3 iv7:2",
        .vocabMinor = "i9:10 i7:9 i11:6 ii7:5 iih7:3 IIImaj7:6 iv9:9 iv7:8 IV9:6 v7:7 VImaj7:8 VImaj9:6 VII:6 "
                      "VIIadd9:4 VII9sus4:5 V7:3 bIImaj7:2",
        .progressions = {
            // las de todas partes
            { 'm', "i9 iv9", "hit", 5 },
            // muy comunes
            { 'm', "i7 IV9", "hit", 4 },
            { 'M', "vi7 IVmaj7 Imaj7 V", "hit", 4 },
            { 'M', "ii7 IV/V", "groovy", 4 },
            // comunes
            { 'm', "i7 v7", "groovy", 3 },
            { 'M', "I V vi IV", "uplifting", 3 },
            { 'm', "i9 VImaj7", "dreamy", 3 },
            { 'M', "Imaj9 IVmaj9", "dreamy", 3 },
            { 'm', "i7 ii7", "modal", 3 },
            { 'M', "ii9 V9sus4 Imaj9 Imaj9", "twofive", 3 },
            { 'm', "iv9 v7 i9 i9", "groovy", 3 },
            { 'M', "IVmaj9 V9sus4 iii7 vi9", "emotional", 3 },
            { 'm', "VImaj7 VII i9 i9", "uplifting", 3 },
            { 'M', "vi9 IVmaj9", "melancholic", 3 },
            { 'm', "i9 VImaj7 IIImaj7 VII", "emotional", 3 },
            { 'M', "Imaj7 vi7 ii7 V9sus4", "smooth", 3 },
            { 'm', "i9 iv9 VII IIImaj7", "romantic", 3 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "smooth", 3 },
            { 'm', "iv7 VII IIImaj7 VImaj7", "classic", 3 },
            { 'm', "i9 VII VImaj7 VII", "melancholic", 3 },
            // ocasionales
            { 'm', "i7 i7 iv7 VII", "groovy", 2 },
            { 'M', "I vi IV V", "fifties", 2 },
            { 'm', "i9 VII9sus4", "tension", 2 },
            { 'M', "IVmaj7 V vi7 vi7", "emotional", 2 },
            { 'm', "VImaj9 VII9sus4 i9 i9", "hopeful", 2 },
            { 'M', "I IV vi V", "bright", 2 },
            { 'm', "i7 VII VImaj7 v7", "sad", 2 },
            { 'M', "iii7 vi9 ii9 V9sus4", "jazzy", 2 },
            { 'm', "iih7 V7 i9 i9", "twofive", 2 },
            { 'M', "ii11 V9 Imaj9 vi9", "twofive", 2 },
            { 'm', "i9 iv9 VImaj7 V7", "tension", 2 },
            { 'M', "Imaj7 iii7 IVmaj7 iv7", "nostalgic", 2 },
            { 'm', "i9 bIImaj7", "dark", 2 },
            { 'M', "IVmaj7 IV/V iii7 vi7", "romantic", 2 },
            { 'm', "i9 v7 VImaj7 iv9", "smooth", 2 },
            { 'M', "ii9 iii7 IVmaj7 V", "hopeful", 2 },
            { 'm', "i9 ii7 IIImaj7 ii7", "modal", 2 },
            { 'M', "I bVII IV I", "modal", 2 },
            { 'm', "i7 iv7 v7 iv7", "groovy", 2 },
            { 'M', "vi7 V IVmaj7 V", "bittersweet", 2 },
            { 'm', "IIImaj7 VImaj7 iv9 v7", "bittersweet", 2 },
            { 'M', "IV I V vi", "uplifting", 2 },
            { 'm', "VImaj7 v7 i9 i9", "sad", 2 },
            { 'M', "Imaj7 IV/V", "groovy", 2 },
            { 'm', "i9 iv9 i9 v7", "groovy", 2 },
            { 'M', "ii7 iii7 IVmaj7 iii7", "sensual", 2 },
            { 'm', "iv9 v7 VImaj7 VII", "uplifting", 2 },
            { 'm', "VImaj9 iv9 i9 i9", "nostalgic", 2 },
            { 'm', "VImaj7 v7 iv7 v7", "melancholic", 2 },
            { 'm', "i9 v7 iv9 iv9", "dark", 2 },
            { 'm', "i9 iv9 VImaj7 VII", "emotional", 2 },
            { 'm', "i9 iv9 VIIadd9 VIIadd9", "smooth", 2 },
            // raras pero con gusto
            { 'M', "Imaj9 II9", "dreamy", 1 },
            { 'M', "IVmaj9 V9sus4 iii7 vi9 ii9 IV/V Imaj9 Imaj9", "spiritual", 1 },
            { 'm', "VImaj7 VII v7 i9", "hopeful", 1 },
            { 'm', "iv9 VImaj7 VII i9", "uplifting", 1 },
        },
        .grooves = {
            // stabs a contratiempo y bajo sincopado (por defecto)
            { "..X-..x-..X-..x-", "R..R..R.R-..O.A." },
            // órgano 3-3-2 y bajo que salta de octava
            { "X..x..x.X..x..x.", "R...O...R...O.A." },
            // piano house con anticipaciones y bajo a contratiempo
            { "X..x..x.x..x..x.", "..R...R...R...R." },
            // pad sostenido de deep house, bajo sincopado
            { "X-------x-------", "R..R..R...R..R.A" },
            // dos compases, empujes de house gospel
            { "X.....x.x.....x.X.....x.x...x.x.", "R.....R.R...O...R.....R.F...O.A." },
        },
        .color = 0.5f, .richness = 0.6f, .humanize = 0.2f, .swing = 0.1f,
        .voices = 4, .spread = 0, .center = 62, .bassLow = 33, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 118, .bpmHigh = 128,
    };
    return d;
}
} // namespace hum::data
