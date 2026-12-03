#include "GenreData.h"

// CINE: música de película y épica. Giros modales (i-VI-III-VII), el heroico I-bVI-bVII, mediantes cromáticas
// (I-bIII, I-III, I-bVI, i-vi menor), color lidio (II mayor), cadencias plagales menores (IV-iv-I), pedales y
// final de Picardía. Cuerdas sostenidas y ostinatos.
namespace hum::data
{
const GenreDef& cine()
{
    static const GenreDef d {
        .id = "cine",
        .es = "CINE",
        .en = "FILM",
        .minor = 0.6f,
        .vocabMajor = "I:10 bVI:9 bVII:9 IV:8 iv:8 V:7 vi:7 III:6 II:6 bIII:6 iii:5 V/3:5 I/5:4 IV/3:4 iv/3:4",
        .vocabMinor = "i:10 VI:10 VII:9 III:8 iv:8 V:6 v:5 IV:5 bII:5 I:5 vi:4 VI/I:4 VII/I:4 iii:3 V/3:3 "
                      "i/VII:3 IV/3:3",
        .progressions = {
            // las de siempre
            { 'm', "i VI III VII", "hit", 5 },
            { 'm', "VI VII i i", "hit", 5 },
            { 'M', "I bVI bVII I", "hit", 5 },                  // heroico
            // muy comunes
            { 'M', "IV iv I I", "cinematic", 4 },               // plagal menor
            { 'M', "bVI bVII I I", "triumphant", 4 },
            { 'M', "I III IV iv", "emotional", 4 },
            { 'm', "i VII VI VII", "epic", 4 },
            { 'm', "i VI VII i", "epic", 4 },
            { 'm', "i VII VI V", "andalusian", 4 },
            { 'm', "i i VI VI", "dark", 4 },
            // comunes
            { 'M', "I II iv I", "dreamy", 3 },                  // lidio y plagal menor
            { 'M', "I II", "modal", 3 },                        // lidio
            { 'M', "I bVII IV I", "epic", 3 },
            { 'M', "I V/3 IV/3 iv/3 I/5 V", "cinematic", 3 },  // bajo cromático que baja
            { 'M', "I V vi IV", "uplifting", 3 },
            { 'M', "vi IV I V", "emotional", 3 },
            { 'M', "I bVI", "cinematic", 3 },                   // mediante cromática
            { 'M', "I bVII bVI bVII", "epic", 3 },
            { 'M', "I iv", "bittersweet", 3 },
            { 'M', "I IV iv I", "nostalgic", 3 },
            { 'M', "I III vi IV", "cinematic", 3 },
            { 'm', "i iv VI V", "dark", 3 },
            { 'm', "i VI iv V", "tension", 3 },
            { 'm', "i vi", "mysterious", 3 },                   // mediante cromática menor
            { 'm', "i bII", "dark", 3 },                        // frigio
            { 'm', "i IV", "modal", 3 },                        // dórico
            { 'm', "VI VII I I", "triumphant", 3 },             // final de Picardía
            { 'm', "i VI/I VII/I i", "tension", 3 },            // pedal de tónica
            { 'm', "i iv i V", "sad", 3 },
            { 'm', "i iv VII III", "melancholic", 3 },
            { 'm', "iv VI VII i", "hopeful", 3 },
            { 'm', "i III VII VI", "melancholic", 3 },
            { 'm', "i VI III V", "cinematic", 3 },
            { 'm', "VI III VII i", "emotional", 3 },
            { 'm', "i VI VII V", "tension", 3 },
            { 'm', "i iv VI VII", "hopeful", 3 },
            { 'm', "i VI VII III", "uplifting", 3 },
            // de vez en cuando
            { 'M', "I bIII IV I", "epic", 2 },
            { 'M', "I III", "chromatic", 2 },
            { 'M', "I bIII", "mysterious", 2 },
            { 'M', "IV V iii vi", "hopeful", 2 },
            { 'M', "bVI bIII bVII IV I", "triumphant", 2 },
            { 'M', "I V vi iii IV I IV V", "nostalgic", 2 },
            { 'M', "IV bVII I I", "triumphant", 2 },
            { 'M', "I bVI iv I", "melancholic", 2 },
            { 'M', "I II IV I", "hopeful", 2 },
            { 'm', "i v VI III", "sad", 2 },
            { 'm', "i iii i vi", "mysterious", 2 },
            { 'm', "i VII VI iv", "sad", 2 },
            { 'm', "i V/3 i/VII IV/3 VI iv V V", "cinematic", 2 },   // lamento
            { 'm', "iv i", "melancholic", 2 },
            { 'm', "i bII VII i", "mysterious", 2 },
            { 'm', "III VII i i", "hopeful", 2 },
            { 'm', "i VI III VII VI VII i i", "epic", 2 },
            { 'm', "VI VII", "epic", 2 },
            { 'm', "i iv v i", "dark", 2 },
            { 'm', "i IV VI VII", "modal", 2 },
            { 'm', "i VII III VI", "melancholic", 2 },
        },
        .grooves = {
            { "X---------------", "R---------------" },     // cuerdas sostenidas
            { "X-------X-------", "R-------R-------" },     // olas de blancas
            { "X..x..x.X..x..x.", "R..R..R.R..R..R." },     // ostinato 3-3-2
            { "X.x.x.x.X.x.x.x.", "R.R.R.R.R.R.R.R." },     // corcheas de acción
            { "XxxxXxxxXxxxXxxx", "R.O.R.O.R.O.R.O." },     // semicorcheas (spiccato)
            { "X---------------X-------X---X-X-", "R---------------R-------R---R-R-" },   // crescendo
        },
        .color = 0.4f, .richness = 0.15f, .humanize = 0.2f, .swing = 0.0f,
        .voices = 5, .spread = 2, .center = 60, .bassLow = 28, .change = 1, .rhythm = 0, .sound = 3,
        .bpmLow = 60, .bpmHigh = 140,
    };
    return d;
}
} // namespace hum::data
