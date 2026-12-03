#include "ExPresets.h"
#include "ExParams.h"

namespace exhale
{
const std::vector<FactoryPreset>& factoryPresets()
{
    // patrón: 1 PAREJO, 2 PUNTILLO, 3 TRESILLO, 5 3-3-2, 6 CLAVE, 7 DEMBOW, 9 FRENA · espacio: 0 MONO, 1 ANCHO, 2 PING-PONG
    // cola: 0 1/2, 1 1, 2 2, 3 4, 4 8 compases
    static const std::vector<FactoryPreset> list = {
        { "Default",          0, 0, {} },
        { "Ping-Pong Throw",  0, 0, { { pid::space, 2 }, { pid::tail, 2 } } },
        { "Dub Siren",        0, 2, { { pid::pattern, 2 }, { pid::space, 2 }, { pid::tail, 3 } } },
        { "Tape Echo",        0, 1, { { pid::tail, 2 } } },
        { "Dembow Delay",     0, 0, { { pid::pattern, 7 }, { pid::space, 2 } } },
        { "Tresillo Repeats", 0, 0, { { pid::pattern, 5 }, { pid::space, 2 } } },
        { "Slapback",         0, 3, { { pid::tail, 0 } } },
        { "Backwards Echo",   0, 4, { { pid::space, 2 } } },
        { "Lo-Fi Echo",       0, 6, { { pid::space, 1 } } },
        { "Room",             1, 0, { { pid::tail, 1 } } },
        { "Hall Throw",       1, 1, { { pid::tail, 3 } } },
        { "Plate",            1, 2, { { pid::tail, 2 } } },
        { "Spring",           1, 3, { { pid::tail, 2 } } },
        { "Cathedral",        1, 4, { { pid::tail, 4 } } },
        { "Shimmer Heaven",   1, 5, { { pid::tail, 4 } } },
        { "80s Gate",         1, 6, { { pid::tail, 1 } } },
        { "Reverse Swell",    1, 7, { { pid::tail, 1 } } },
        { "Wide Chorus",      2, 0, {} },
        { "Jet Flanger",      2, 1, {} },
        { "Tremolo",          2, 4, {} },
        { "Leslie",           2, 5, {} },
        { "Wide Double",      3, 1, {} },
        { "Orbit",            3, 4, {} },
        { "Clave Bounce",     3, 5, { { pid::pattern, 6 } } },
        { "Far Away",         3, 7, {} },
        { "Octave Down",      4, 1, {} },
        { "Harmony",          4, 2, {} },
        { "Tape Stop",        4, 4, {} },
        { "Robot",            4, 7, {} },
        { "Phone",            5, 0, {} },
        { "Megaphone",        5, 2, {} },
        { "Bitcrush",         5, 5, {} },
        { "Old Record",       5, 6, {} },
        { "Stutter",          6, 0, {} },
        { "Trance Gate",      6, 2, { { pid::pattern, 1 } } },
        { "Slow-Mo",          6, 3, {} },
        { "Backwards",        6, 4, {} },
        { "Glitch",           6, 5, {} },
        { "DJ Sweep",         7, 7, {} },
        { "Auto-Wah",         7, 3, {} },
        { "Vowels",           7, 4, {} },
        { "Resonator",        7, 6, {} },
        { "Freeze Pad",       8, 0, { { pid::tail, 3 } } },
        { "Grain Cloud",      8, 1, { { pid::tail, 2 } } },
        { "Infinite",         8, 2, { { pid::tail, 3 } } },
        { "Alien",            8, 3, {} },
        { "Whisper",          8, 4, {} },
        { "Downlifter",       8, 5, { { pid::tail, 2 } } },
        { "Spiral",           8, 6, { { pid::tail, 3 } } },
        { "Ghost",            8, 7, { { pid::tail, 2 } } },
    };
    return list;
}
} // namespace exhale
