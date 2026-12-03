#include "GenreData.h"

// AMAPIANO: acordes de deep house con jazz (m9, maj7/9, ii–V), largos y en menor casi siempre; el bajo es el
// log drum, sincopado y con saltos de octava. Alrededor de 112 BPM.
namespace hum::data
{
const GenreDef& amapiano()
{
    static const GenreDef d {
        .id = "amapiano",
        .es = "AMAPIANO",
        .en = "AMAPIANO",
        .minor = 0.6f,
        .vocabMajor = "Imaj9:9 Imaj7:7 I69:5 ii9:9 ii7:6 ii11:5 iii7:7 IVmaj9:9 IVmaj7:8 IVmaj7#11:3 V:5 V9:5 "
                      "V9sus4:6 V13:5 IV/V:5 vi9:9 vi7:6 vi11:5 III7:4 iv7:3 II9:2 bVIImaj7:2",
        .vocabMinor = "i9:10 i7:6 i11:7 iv9:9 iv7:6 iv11:4 v7:8 VImaj9:8 VImaj7:9 IIImaj7:7 IIImaj9:4 VII:6 "
                      "VIIadd9:4 VII9sus4:3 V7:3 iih7:5 ii7:3 IV9:4 bIImaj7:3",
        .progressions = {
            // las de todas partes
            { 'm', "i9 iv9", "hit", 5 },
            // muy comunes
            { 'm', "VImaj7 v7 i9 i9", "hit", 4 },
            { 'M', "IVmaj9 V iii7 vi9", "hit", 4 },
            { 'm', "iv9 VII IIImaj7 VImaj7", "romantic", 4 },
            { 'M', "ii9 V13 Imaj9 Imaj9", "twofive", 4 },
            { 'm', "i9 VImaj7 iv9 v7", "smooth", 4 },
            { 'm', "iv9 v7", "groovy", 4 },
            // comunes
            { 'm', "i9 VImaj9", "dreamy", 3 },
            { 'M', "Imaj9 vi9 ii9 V9sus4", "smooth", 3 },
            { 'm', "i9 iv9 v7 iv9", "groovy", 3 },
            { 'M', "IVmaj7 iii7 ii9 Imaj9", "smooth", 3 },
            { 'm', "iv9 v7 i9 i9", "emotional", 3 },
            { 'M', "Imaj9 IVmaj9", "dreamy", 3 },
            { 'm', "i9 VII VImaj7 v7", "melancholic", 3 },
            { 'M', "vi9 IVmaj9 Imaj9 V", "emotional", 3 },
            { 'm', "i9 iv9 VII IIImaj7", "romantic", 3 },
            { 'M', "IVmaj9 V vi9 vi9", "uplifting", 3 },
            { 'm', "VImaj7 VII i9 i9", "hopeful", 3 },
            { 'M', "ii9 V13 Imaj9 vi9", "jazzy", 3 },
            { 'm', "i9 IV9", "modal", 3 },
            { 'M', "IVmaj9 iii7 vi9 vi9", "bittersweet", 3 },
            { 'm', "i9 VImaj9 IIImaj7 VII", "emotional", 3 },
            { 'M', "Imaj9 vi9 IVmaj9 V9sus4", "fifties", 3 },
            { 'm', "i9 iv9 VII IIImaj7 VImaj7 iih7 V7 i9", "jazzy", 3 },
            { 'M', "ii9 V9", "groovy", 3 },
            { 'm', "VImaj9 v7", "melancholic", 3 },
            // ocasionales
            { 'm', "i11 i11 VImaj9 v7", "sad", 2 },
            { 'M', "ii11 IV/V Imaj9 vi9", "groovy", 2 },
            { 'm', "iih7 V7 i9 i9", "twofive", 2 },
            { 'M', "vi9 ii9 V9sus4 Imaj9", "jazzy", 2 },
            { 'm', "iv9 IIImaj7 iih7 i9", "smooth", 2 },
            { 'M', "iii7 vi9 ii9 V13", "jazzy", 2 },
            { 'm', "i9 bIImaj7", "mysterious", 2 },
            { 'M', "Imaj7 III7 vi9 vi9", "emotional", 2 },
            { 'm', "iv9 v7 VImaj7 VII", "uplifting", 2 },
            { 'M', "IVmaj9 iv7 Imaj9 Imaj9", "nostalgic", 2 },
            { 'm', "IIImaj7 VImaj7 iv9 v7", "bittersweet", 2 },
            { 'M', "IVmaj9 V9sus4 iii7 vi9 ii9 V13 Imaj9 Imaj9", "romantic", 2 },
            { 'm', "i9 IIImaj7 iv9 VImaj7", "dreamy", 2 },
            { 'M', "vi9 vi9 IVmaj9 V", "melancholic", 2 },
            { 'm', "VImaj7 IIImaj7 VII i9", "uplifting", 2 },
            { 'M', "ii9 iii7 IVmaj9 V9sus4", "hopeful", 2 },
            { 'm', "VImaj9 v7 iv9 i9", "sad", 2 },
            { 'M', "vi9 V IVmaj9 iii7", "melancholic", 2 },
            { 'm', "i9 ii7 IIImaj7 ii7", "modal", 2 },
            { 'M', "Imaj9 iii7 IVmaj9 IV/V", "uplifting", 2 },
            { 'm', "VImaj9 VII9sus4 i9 i9", "spiritual", 2 },
            { 'm', "i9 iv9 VImaj7 V7", "tension", 2 },
            { 'm', "i9 iv9 VIIadd9 VIIadd9", "groovy", 2 },
            { 'm', "i9 v7 iv9 iv9", "dark", 2 },
            { 'm', "VImaj7 iv9 i9 i9", "nostalgic", 2 },
            { 'm', "i9 IIImaj9 VII VImaj9", "bittersweet", 2 },
            { 'm', "iih7 v7 i9 i9", "twofive", 2 },
            // raras pero con gusto
            { 'm', "i9 iih7 IIImaj7 iv9", "hopeful", 1 },
            { 'M', "IVmaj7#11 Imaj9", "spiritual", 1 },
            { 'M', "Imaj9 II9 IVmaj9 Imaj9", "bright", 1 },
            { 'M', "bVIImaj7 IVmaj9 Imaj9 Imaj9", "modal", 1 },
        },
        .grooves = {
            // dos compases: piano largo con re-ataques y log drum (por defecto)
            { "X-----x-----x---X-----x--x--x---", "R..R..O.R.F..R..R..R..O..F..O.A." },
            // acorde sostenido, log drum sincopado
            { "X---------------", "R..O..R...R.F..." },
            // stabs de piano a contratiempo
            { "..x..x..x..x.x..", "R-..R-..O.R..F.." },
            // dos compases, log drum que camina
            { "X-------x-------X-------x---x---", "R.....R..O..R...F.....F..O..A..." },
            // pulso de negra con puntillo, log drum con redobles
            { "X.....x.....x...", "R.ROR..R.F.R..O." },
        },
        .color = 0.45f, .richness = 0.7f, .humanize = 0.3f, .swing = 0.15f,
        .voices = 5, .spread = 1, .center = 60, .bassLow = 29, .change = 1, .rhythm = 2, .sound = 0,
        .bpmLow = 108, .bpmHigh = 116,
    };
    return d;
}
} // namespace hum::data
