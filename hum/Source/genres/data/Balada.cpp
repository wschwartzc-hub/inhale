#include "GenreData.h"

// BALADA: balada pop latina / española. I-V/3-vi-IV, bajos que bajan con inversiones, el iv prestado, dominantes
// secundarias (I7, II7, III7) que suenan a cambio de tono, cadencias con sus4 y cierres bVI-bVII-I. Piano sostenido.
namespace hum::data
{
const GenreDef& balada()
{
    static const GenreDef d {
        .id = "balada",
        .es = "BALADA",
        .en = "BALLAD",
        .minor = 0.35f,
        .vocabMajor = "Iadd9:10 V/3:9 vi7:9 IVmaj7:9 V:8 ii7:7 I/5:6 I/3:6 iii7:6 Vsus4:6 iv:6 V7:5 III7:5 "
                      "vi7/7:5 IV/V:5 I7:4 II7:4 II/3:4 III/3:4 v/3:3 VI7:3 bVI:3 bVII:3",
        .vocabMinor = "i:10 VImaj7:9 III:8 VII:8 iv:8 V:7 V7:6 i/VII:6 iih7:5 V/3:5 v:4 IV/3:4 III/3:4 "
                      "Vsus4:4 I7:3",
        .progressions = {
            // las de siempre
            { 'M', "Iadd9 V/3 vi7 IVmaj7", "hit", 5 },
            { 'M', "Iadd9 V/3 vi7 vi7/7 IVmaj7 I/3 ii7 V", "classic", 5 },    // el bajo baja por grados
            { 'm', "i VImaj7 III VII", "hit", 5 },
            // muy comunes
            { 'M', "vi7 IVmaj7 Iadd9 V", "emotional", 4 },
            { 'M', "Iadd9 vi7 IVmaj7 V", "fifties", 4 },
            { 'M', "IVmaj7 iv Iadd9 Iadd9", "bittersweet", 4 },
            { 'M', "Iadd9 I7 IVmaj7 iv", "romantic", 4 },
            { 'M', "Iadd9 III7 vi7 IVmaj7", "romantic", 4 },
            { 'M', "Iadd9 III/3 vi7 vi7/7 IVmaj7 iv Iadd9 Iadd9", "emotional", 4 },
            { 'm', "i iv VII III", "classic", 4 },
            { 'm', "i VII VImaj7 V", "andalusian", 4 },
            { 'm', "i V/3 i/VII IV/3 VImaj7 III/3 iv V", "sad", 4 },          // lamento
            { 'm', "VImaj7 VII i i", "emotional", 4 },
            { 'm', "i i/VII VImaj7 V", "melancholic", 4 },
            // comunes
            { 'M', "IVmaj7 V iii7 vi7", "bittersweet", 3 },
            { 'M', "Iadd9 V/3 vi7 iii7 IVmaj7 I/3 IVmaj7 V", "nostalgic", 3 },
            { 'M', "ii7 V7 Iadd9 vi7", "twofive", 3 },
            { 'M', "IVmaj7 Vsus4 V Iadd9", "hopeful", 3 },
            { 'M', "Iadd9 III/3 vi7 I/5 IVmaj7 I/3 ii7 V", "classic", 3 },
            { 'M', "Iadd9 V/3 v/3 VI7 ii7 iv I/5 V", "chromatic", 3 },
            { 'M', "IVmaj7 II/3 Vsus4 V", "uplifting", 3 },
            { 'M', "Iadd9 II7 IVmaj7 Iadd9", "hopeful", 3 },
            { 'M', "bVI bVII Iadd9 Iadd9", "triumphant", 3 },
            { 'M', "Iadd9 iii7 IVmaj7 V", "bright", 3 },
            { 'M', "IVmaj7 I/3 ii7 V", "romantic", 3 },
            { 'M', "vi7 vi7/7 IVmaj7 V", "melancholic", 3 },
            { 'M', "Iadd9 vi7 ii7 V7", "classic", 3 },
            { 'M', "Iadd9 V/3 vi7 V", "sad", 3 },
            { 'M', "IVmaj7 V7 III7 vi7", "emotional", 3 },
            { 'M', "vi7 IVmaj7 Iadd9 V/3", "sad", 3 },
            { 'M', "Iadd9 IVmaj7 vi7 V", "hopeful", 3 },
            { 'M', "IVmaj7 V Iadd9 vi7", "romantic", 3 },
            { 'm', "iv VII III VImaj7 iih7 V7 i i", "classic", 3 },
            { 'm', "i iv V7 i", "dark", 3 },
            { 'm', "iih7 V7 i i", "twofive", 3 },
            { 'm', "i III VII VImaj7", "melancholic", 3 },
            { 'm', "i VImaj7 iv V", "emotional", 3 },
            { 'm', "i iv VImaj7 V", "bittersweet", 3 },
            { 'm', "i I7 iv V7", "romantic", 3 },
            { 'm', "i iv Vsus4 V", "tension", 3 },
            { 'm', "VImaj7 VII V/3 i", "hopeful", 3 },
            { 'm', "i VImaj7 III V/3", "sad", 3 },
            { 'm', "i VImaj7 VII V", "tension", 3 },
            // de vez en cuando
            { 'M', "vi7 II7 Vsus4 V", "tension", 2 },
            { 'M', "Iadd9 I/3 IVmaj7 V", "uplifting", 2 },
            { 'M', "Iadd9 V/3 IVmaj7 iv", "nostalgic", 2 },
            { 'M', "ii7 V7 iii7 vi7", "smooth", 2 },
            { 'M', "III7 vi7 II7 V7", "latin", 2 },                          // aire de bolero
            { 'M', "IVmaj7 IV/V Iadd9 vi7", "smooth", 2 },
            { 'M', "vi7 IVmaj7 ii7 V", "melancholic", 2 },
            { 'M', "ii7 iii7 IVmaj7 V", "uplifting", 2 },
            { 'M', "IVmaj7 Iadd9 Vsus4 V", "hopeful", 2 },
            { 'M', "Iadd9 III7 IVmaj7 iv", "emotional", 2 },
            { 'm', "VImaj7 iv V7 i", "sad", 2 },
            { 'm', "III VII VImaj7 V", "melancholic", 2 },
            { 'm', "i III iv V7", "romantic", 2 },
            { 'm', "i v VImaj7 VII", "nostalgic", 2 },
            { 'M', "Iadd9 bVII IVmaj7 Iadd9", "bright", 1 },
        },
        .grooves = {
            { "X---------------", "R---------------" },     // piano sostenido
            { "X-------x-------", "R-------F-------" },     // blancas
            { "X-x-x-x-X-x-x-x-", "R-------R---F---" },     // corcheas de piano
            { "X..x.x..X..x.x..", "R-----F-F-------" },     // bolero
            { "X---x---X---x---", "R---R---R---R---" },     // negras: el estribillo que crece
            { "X---------------X-------X-------", "R---------------R-------F-------" },
        },
        .color = 0.55f, .richness = 0.35f, .humanize = 0.3f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 62, .bassLow = 33, .change = 1, .rhythm = 0, .sound = 0,
        .bpmLow = 60, .bpmHigh = 95,
    };
    return d;
}
} // namespace hum::data
