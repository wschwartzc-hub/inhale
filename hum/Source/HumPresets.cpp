#include "HumPresets.h"
#include "HumParams.h"

namespace hum
{
const std::vector<FactoryPreset>& factoryPresets()
{
    // voces: 0 = 2 … 3 = 5 · disposición: 0 cerrada, 1 abierta, 2 amplia · registro: 2 = 0
    // cambio: 0 = 2 compases, 1 = 1, 2 = 1/2, 3 = 1/4 · ritmo: 0 sostenido, 1 tu voz, 2 género, 3 arpegio, 4 rasgueo, 5 stabs
    // sonido: 0 piano, 1 e. piano, 2 pad, 3 cuerdas, 4 órgano, 5 pluck · perillas 0..10
    static const std::vector<FactoryPreset> list = {
        { "Default",                 "pop",       {} },

        // un preset por género, con sus valores tal cual
        { "Pop",                     "pop",       {} },
        { "Trap",                    "trap",      {} },
        { "R&B",                     "rnb",       {} },
        { "Neo-Soul",                "neosoul",   {} },
        { "Reggaeton",               "reggaeton", {} },
        { "Dembow",                  "dembow",    {} },
        { "Afrobeats",               "afrobeats", {} },
        { "Amapiano",                "amapiano",  {} },
        { "House",                   "house",     {} },
        { "Lo-Fi",                   "lofi",      {} },
        { "Gospel",                  "gospel",    {} },
        { "Drill",                   "drill",     {} },
        { "Bachata",                 "bachata",   {} },
        { "Corridos",                "corridos",  {} },
        { "Salsa",                   "salsa",     {} },
        { "Ballad",                  "balada",    {} },
        { "EDM",                     "edm",       {} },
        { "Film",                    "cine",      {} },
        { "Jazz",                    "jazz",      {} },
        { "Rock",                    "rock",      {} },

        // variaciones
        { "Pop Piano Ballad",        "pop",       { { pid::rhythm, 0 }, { pid::sound, 0 }, { pid::rich, 4.5f }, { pid::spread, 2 }, { pid::voices, 3 } } },
        { "Pop Strum",               "pop",       { { pid::rhythm, 4 }, { pid::sound, 5 }, { pid::voices, 3 } } },
        { "Dark Trap Keys",          "trap",      { { pid::color, 0.8f }, { pid::rich, 2.5f }, { pid::sound, 0 }, { pid::reg, 3 } } },
        { "Trap Pad",                "trap",      { { pid::rhythm, 0 }, { pid::sound, 2 }, { pid::change, 0 }, { pid::spread, 2 } } },
        { "R&B Silk Keys",           "rnb",       { { pid::rich, 7.5f }, { pid::voices, 3 }, { pid::sound, 1 } } },
        { "Neo-Soul Rhodes 9ths",    "neosoul",   { { pid::rich, 9.0f }, { pid::humanize, 6.5f } } },
        { "Reggaeton Romantic",      "reggaeton", { { pid::rich, 5.0f }, { pid::color, 5.5f }, { pid::sound, 1 } } },
        { "Reggaeton Perreo",        "reggaeton", { { pid::color, 3.0f }, { pid::rich, 1.5f }, { pid::rhythm, 5 } } },
        { "Afro Highlife Guitar",    "afrobeats", { { pid::rhythm, 3 }, { pid::color, 8.0f } } },
        { "Amapiano Log Keys",       "amapiano",  { { pid::rich, 8.0f }, { pid::spread, 0 } } },
        { "Deep House Stabs",        "house",     { { pid::rhythm, 5 }, { pid::rich, 7.0f }, { pid::sound, 4 } } },
        { "Lo-Fi Dusty Keys",        "lofi",      { { pid::rich, 8.0f }, { pid::humanize, 7.5f }, { pid::swing, 6.5f } } },
        { "Gospel Organ",            "gospel",    { { pid::rhythm, 0 }, { pid::sound, 4 }, { pid::rich, 8.5f } } },
        { "Sad Drill Strings",       "drill",     { { pid::rhythm, 0 }, { pid::sound, 3 }, { pid::spread, 2 } } },
        { "Bachata Arpeggio",        "bachata",   { { pid::rhythm, 3 }, { pid::sound, 5 } } },
        { "Corrido Tumbado",         "corridos",  { { pid::rich, 5.5f }, { pid::color, 4.0f } } },
        { "Salsa Montuno",           "salsa",     { { pid::sound, 0 }, { pid::rich, 4.5f } } },
        { "Ballad Strings",          "balada",    { { pid::sound, 3 }, { pid::spread, 2 }, { pid::voices, 3 } } },
        { "EDM Supersaw Pad",        "edm",       { { pid::rhythm, 0 }, { pid::sound, 2 }, { pid::spread, 2 } } },
        { "Epic Film Strings",       "cine",      { { pid::sound, 3 }, { pid::change, 0 }, { pid::color, 3.0f } } },
        { "Jazz Comping",            "jazz",      { { pid::rich, 7.5f }, { pid::rhythm, 5 } } },
        { "Rock Power Strum",        "rock",      { { pid::rhythm, 4 }, { pid::voices, 2 } } },
        { "Simple Triads",           "pop",       { { pid::rich, 0.0f }, { pid::voices, 1 }, { pid::spread, 0 }, { pid::rhythm, 0 } } },
        { "Lush Wide Pads",          "cine",      { { pid::rich, 6.5f }, { pid::voices, 3 }, { pid::spread, 2 }, { pid::sound, 2 } } },
    };
    return list;
}
} // namespace hum
