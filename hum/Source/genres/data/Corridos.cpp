#include "GenreData.h"

// CORRIDOS tradicionales y tumbados: I–IV–V7 con sabor de polka y dominantes secundarias (II7, I7, VI7);
// tumbados en menor con séptimas de jazz; requinto arpegiado y tololoche en 1 y 3 (fundamental y quinta).
namespace hum::data
{
const GenreDef& corridos()
{
    static const GenreDef d {
        .id = "corridos",
        .es = "CORRIDOS",
        .en = "CORRIDOS",
        .minor = 0.5f,
        .vocabMajor = "I:10 V7:10 IV:9 V:5 II7:7 I7:6 ii:5 ii7:4 vi:5 vi7:3 VI7:4 iii:3 iii7:2 III7:2 Imaj7:3 "
                      "IVmaj7:3 I6:3 iv:3 #io7:2 #ivo7:2 I/5:2 Vsus4:2",
        .vocabMinor = "i:10 iv:9 V7:10 V:4 VI:8 VII:7 III:6 v:2 i7:6 iv7:5 i9:3 iv9:3 VImaj7:5 IIImaj7:3 VII7:3 "
                      "iih7:5 V7b9:4 I7:4 i/VII:2 Vsus4:2 i6:2",
        .progressions = {
            // en todas partes
            { 'M', "I V7", "hit", 5 },
            { 'm', "i iv V7 i", "hit", 5 },
            { 'M', "I IV V7 I", "hit", 4 },
            { 'M', "I V7 V7 I", "classic", 4 },
            { 'M', "I II7 V7 I", "classic", 4 },
            { 'm', "i V7", "classic", 4 },
            { 'm', "i VII VI V7", "andalusian", 4 },
            // muy comunes
            { 'M', "I I7 IV IV V7 V7 I I", "classic", 3 },
            { 'M', "I IV I V7", "classic", 3 },
            { 'M', "IV V7 I I", "bright", 3 },
            { 'M', "ii V7 I I", "twofive", 3 },
            { 'm', "i iv VII III", "nostalgic", 3 },
            { 'm', "i7 iv7 VImaj7 V7", "jazzy", 3 },
            { 'm', "i iv VII III VI iih7 V7 i", "romantic", 3 },
            { 'm', "i VI III VII", "emotional", 3 },
            { 'm', "iih7 V7 i i", "twofive", 3 },
            { 'm', "i iv i V7", "classic", 3 },
            { 'm', "i VI iv V7", "sad", 3 },
            { 'm', "i7 VImaj7 iih7 V7b9", "melancholic", 3 },
            // comunes
            { 'M', "I VI7 ii V7", "nostalgic", 2 },
            { 'M', "I vi ii V7", "romantic", 2 },
            { 'M', "I I7 IV iv", "bittersweet", 2 },
            { 'M', "I IV V7 IV", "latin", 2 },
            { 'M', "I V vi IV", "hopeful", 2 },
            { 'M', "I #io7 ii7 V7", "chromatic", 2 },
            { 'M', "Imaj7 IVmaj7", "smooth", 2 },
            { 'M', "Imaj7 vi7 ii7 V7", "jazzy", 2 },
            { 'M', "IV I V7 I", "classic", 2 },
            { 'M', "I IV ii V7", "classic", 2 },
            { 'M', "iii VI7 ii V7", "nostalgic", 2 },
            { 'M', "I vi IV V7", "fifties", 2 },
            { 'M', "I V7 IV I", "bright", 2 },
            { 'M', "I VI7 II7 V7", "nostalgic", 2 },
            { 'M', "I I7 IV #ivo7 I/5 V7 I I", "romantic", 2 },
            { 'm', "i I7 iv V7", "tension", 2 },
            { 'm', "i9 iv9", "jazzy", 2 },
            { 'm', "VImaj7 V7 i7 i7", "sad", 2 },
            { 'm', "i III iv V7", "tension", 2 },
            { 'm', "i i/VII VI V7", "melancholic", 2 },
            { 'm', "iv V7 i i", "dark", 2 },
            { 'm', "i VII VI VII", "bittersweet", 2 },
            { 'm', "i VI VII V7", "tension", 2 },
            { 'm', "VI VII i i", "hopeful", 2 },
            { 'm', "i iv VI V7", "dark", 2 },
            { 'm', "iv7 VII7 IIImaj7 VImaj7", "jazzy", 2 },
            { 'm', "VI iih7 V7 i", "romantic", 2 },
            // de vez en cuando
            { 'M', "I iii IV V7", "hopeful", 1 },
            { 'M', "I IV iv I", "bittersweet", 1 },
            { 'M', "IV V7 iii vi", "emotional", 1 },
            { 'M', "I III7 vi IV", "emotional", 1 },
            { 'M', "Imaj7 IVmaj7 iii7 vi7", "dreamy", 1 },
            { 'M', "I Vsus4 V7 I", "tension", 1 },
            { 'm', "i I7 iv iv VII7 III VI V7", "classic", 1 },
            { 'm', "i III VII VI", "emotional", 1 },
            { 'm', "i VI III V7", "emotional", 1 },
            { 'm', "i iv Vsus4 V7", "tension", 1 },
            { 'm', "i v iv V7", "dark", 1 },
        },
        .grooves = {
            // norteño: tololoche en 1 y 3 (fundamental, quinta), bajo sexto en 2 y 4
            { "....X-......x-..", "R---....F---...." },
            // polka rápida: bajo en cada tiempo, acorde a contratiempo
            { "..x...x...x...x.", "R...F...R...F..." },
            // tumbado: rasgueo con remates y bajo sincopado
            { "X..xX.x.X..xX.x.", "R---..F.R---..F." },
            // corrido lento: acorde largo, tololoche en 1 y 3
            { "X-------x-------", "R-------F-------" },
            // 2 compases norteños con nota de paso al final
            { "....X-......x-......X-......x-..", "R---....F---....R---....F-..A-.." },
        },
        .color = 0.5f, .richness = 0.4f, .humanize = 0.35f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 62, .bassLow = 31, .change = 1, .rhythm = 2, .sound = 5,
        .bpmLow = 90, .bpmHigh = 160,
    };
    return d;
}
} // namespace hum::data
