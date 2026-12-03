#include "GenreData.h"

// LO-FI: hip-hop con jazz. maj7 y m9 en e. piano, ii–V–I, dominantes secundarias, el iv7 prestado, bajadas
// cromáticas y swing perezoso.
namespace hum::data
{
const GenreDef& lofi()
{
    static const GenreDef d {
        .id = "lofi",
        .es = "LO-FI",
        .en = "LO-FI",
        .minor = 0.5f,
        .vocabMajor = "Imaj7:9 Imaj9:9 I69:5 I7:4 ii7:8 ii9:9 iii7:7 IVmaj7:10 IVmaj9:7 iv7:6 V7:6 V13:6 "
                      "V9sus4:5 vi7:8 vi9:7 II7:4 III7:6 VI7:5 bVII9:4 bII7:3 #io7:3 #ivh7:3 biii7:2 "
                      "bIIImaj7:2 bVImaj7:2",
        .vocabMinor = "i9:10 i7:8 i11:5 i7/7:3 i:3 imaj7:2 i6:2 iv9:8 iv7:8 v7:6 V7:5 V7b9:7 VImaj7:9 VImaj9:6 "
                      "IIImaj7:7 VII:5 VII7:5 iih7:8 IV9:4 bIImaj7:4",
        .progressions = {
            // las de todas partes
            { 'M', "IVmaj7 V7 iii7 vi7", "hit", 5 },
            { 'M', "ii9 V13 Imaj9 Imaj9", "twofive", 5 },
            // muy comunes
            { 'M', "IVmaj7 III7 vi7 vi7", "hit", 4 },
            { 'm', "i9 iv9", "hit", 4 },
            { 'M', "Imaj7 vi7 ii7 V7", "jazzy", 4 },
            { 'm', "iih7 V7b9 i9 i9", "twofive", 4 },
            { 'M', "IVmaj7 iv7 iii7 vi7", "nostalgic", 4 },
            { 'M', "IVmaj7 iii7 ii7 Imaj7", "smooth", 4 },
            // comunes
            { 'm', "i9 VImaj7 iih7 V7b9", "jazzy", 3 },
            { 'M', "Imaj9 IVmaj9", "dreamy", 3 },
            { 'm', "iv7 VII7 IIImaj7 VImaj7 iih7 V7b9 i9 i9", "classic", 3 },
            { 'M', "iii7 VI7 ii7 V7", "jazzy", 3 },
            { 'm', "i9 VImaj7", "dreamy", 3 },
            { 'M', "Imaj7 VI7 ii7 V7", "classic", 3 },
            { 'm', "VImaj7 v7 i9 i9", "melancholic", 3 },
            { 'M', "IVmaj7 iv7 Imaj7 Imaj7", "bittersweet", 3 },
            { 'm', "VImaj7 iih7 V7b9 i9", "sad", 3 },
            { 'M', "Imaj7 I7 IVmaj7 iv7", "nostalgic", 3 },
            { 'm', "i7 iv7 VII7 IIImaj7", "romantic", 3 },
            { 'M', "iv7 bVII9 Imaj7 Imaj7", "jazzy", 3 },
            { 'm', "i9 IV9", "modal", 3 },
            { 'M', "ii7 bII7 Imaj7 Imaj7", "chromatic", 3 },
            { 'M', "ii7 V7 iii7 VI7", "romantic", 3 },
            { 'M', "vi9 ii9 V13 Imaj9", "smooth", 3 },
            { 'M', "ii7 V7 Imaj7 IVmaj7", "twofive", 3 },
            // ocasionales
            { 'm', "iv7 VII7 IIImaj7 VImaj7", "smooth", 2 },
            { 'M', "IVmaj7 iii7 bIIImaj7 ii7", "chromatic", 2 },
            { 'm', "i9 VII VImaj7 V7", "andalusian", 2 },
            { 'M', "Imaj7 #io7 ii7 V7", "chromatic", 2 },
            { 'm', "i imaj7 i7 i6", "chromatic", 2 },
            { 'M', "IVmaj7 #ivh7 iii7 VI7 ii7 V7 Imaj7 Imaj7", "jazzy", 2 },
            { 'm', "i9 bIImaj7", "mysterious", 2 },
            { 'M', "ii9 V9sus4", "groovy", 2 },
            { 'm', "IIImaj7 VImaj7 iih7 V7", "bittersweet", 2 },
            { 'M', "IVmaj7 III7 vi7 I7", "melancholic", 2 },
            { 'm', "i9 iv9 VImaj7 V7b9", "tension", 2 },
            { 'M', "Imaj9 iii7 IVmaj9 iv7", "nostalgic", 2 },
            { 'm', "VImaj9 v7", "melancholic", 2 },
            { 'M', "ii9 iii7 IVmaj7 V9sus4", "hopeful", 2 },
            { 'm', "i9 VImaj7 IIImaj7 VII", "emotional", 2 },
            { 'M', "Imaj7 II7 IVmaj7 Imaj7", "bright", 2 },
            { 'm', "iv9 IIImaj7 iih7 i9", "smooth", 2 },
            { 'M', "Imaj9 vi9 IVmaj9 V13", "fifties", 2 },
            { 'm', "iv9 v7 i9 i9", "groovy", 2 },
            { 'M', "IVmaj7 V7 iii7 VI7 ii7 V7 Imaj7 Imaj7", "romantic", 2 },
            { 'm', "i7 v7 iv7 iv7", "sad", 2 },
            { 'M', "Imaj9 IVmaj9 iii7 vi7", "bittersweet", 2 },
            { 'm', "i9 i7/7 VImaj7 V7", "nostalgic", 2 },
            { 'M', "iii7 biii7 ii7 bII7 Imaj7 Imaj7", "chromatic", 2 },
            { 'm', "VImaj7 V7 i9 i9", "sad", 2 },
            { 'm', "i9 iv9 iih7 V7b9", "twofive", 2 },
            // raras pero con gusto
            { 'M', "bVImaj7 bVII9 Imaj9 Imaj9", "dreamy", 1 },
            { 'm', "i9 iv9 bIImaj7 V7", "dark", 1 },
            { 'm', "iih7 V7b9", "tension", 1 },
            { 'm', "i9 IIImaj7 iv9 V7b9", "bittersweet", 1 },
            { 'm', "VImaj9 VII i9 i9", "hopeful", 1 },
        },
        .grooves = {
            // teclas perezosas con anticipación (por defecto)
            { "X------.x-----x-", "R-----.R--F---A." },
            // comping de boom bap
            { "X--x-----x--x---", "R--.R-..F-.R..A." },
            // acorde entero, el bajo pasa por la quinta y la séptima
            { "X---------------", "R-------F---7-A." },
            // dos compases
            { "X-------x--x----X-------x-----x-", "R-----R-F-----A.R-----R-O---3-A." },
            // e. piano con notas fantasma
            { "X--.x..x-.x...x.", "R...R..F..R...A." },
        },
        .color = 0.4f, .richness = 0.65f, .humanize = 0.6f, .swing = 0.55f,
        .voices = 4, .spread = 1, .center = 60, .bassLow = 33, .change = 1, .rhythm = 2, .sound = 1,
        .bpmLow = 70, .bpmHigh = 92,
    };
    return d;
}
} // namespace hum::data
