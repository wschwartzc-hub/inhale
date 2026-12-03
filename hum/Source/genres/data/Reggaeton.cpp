#include "GenreData.h"

// REGGAETON: datos provisionales (se completan con el vocabulario, las progresiones y los ritmos del género).
namespace hum::data
{
const GenreDef& reggaeton()
{
    static const GenreDef d {
        .id = "reggaeton",
        .es = "REGGAET\xc3\x93N",
        .en = "REGGAETON",
        .minor = 0.5f,
        .vocabMajor = "I:10 IV:9 V:9 vi:9 ii:6 iii:4",
        .vocabMinor = "i:10 iv:8 v:6 VI:9 III:8 VII:8",
        .progressions = {
            { 'M', "I V vi IV", "hit", 5 },
            { 'm', "i VI III VII", "hit", 5 },
        },
        .grooves = {
            { "X---------------", "R---------------" },
        },
        .color = 0.5f, .richness = 0.4f, .humanize = 0.3f, .swing = 0.0f,
        .voices = 4, .spread = 1, .center = 62, .bassLow = 36, .change = 1, .rhythm = 0, .sound = 0,
        .bpmLow = 80, .bpmHigh = 120,
    };
    return d;
}
} // namespace hum::data
