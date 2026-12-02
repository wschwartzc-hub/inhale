#include "Presets.h"
#include "Params.h"

namespace inhale
{
const std::vector<FactoryPreset>& factoryPresets()
{
    // Lo que no aparece en un preset toma su valor por defecto.
    static const std::vector<FactoryPreset> list = {
        { "Default", "El swell clásico: reverb en reversa de 1 compás.",
                     "The classic swell: a 1-bar reverse reverb.", {} },
        { "Big Suck", "Una reverb enorme que se traga la palabra.", "A huge reverb that sucks into the word.",
            { { pid::size, 8.2f }, { pid::tone, 6.0f }, { pid::length, 5 }, { pid::width, 8.5f } } },
        { "Tresillo Ping-Pong", "Ecos en reversa en 3-3-2, de lado a lado.", "Reverse echoes on a 3-3-2, side to side.",
            { { pid::mode, modeEcho }, { pid::pattern, patTresillo }, { pid::space, spacePingPong },
              { pid::size, 4.0f }, { pid::tone, 6.5f }, { pid::width, 9.0f } } },
        { "Dembow Echoes", "Ecos en reversa con el golpe del dembow.", "Reverse echoes on the dembow groove.",
            { { pid::mode, modeEcho }, { pid::pattern, patDembow }, { pid::space, spacePingPong },
              { pid::size, 5.0f }, { pid::tone, 6.0f } } },
        { "Halo", "Shimmer brillante una octava arriba.", "A bright octave-up shimmer.",
            { { pid::mode, modeShimmer }, { pid::size, 7.0f }, { pid::tone, 7.0f }, { pid::width, 9.0f } } },
        { "Old Tape", "Cinta gastada que se tambalea.", "Worn tape that wobbles.",
            { { pid::mode, modeTape }, { pid::rate, 4.0f }, { pid::tone, 4.5f }, { pid::size, 5.5f } } },
        { "Grain Dust", "Granos diminutos que se juntan.", "Tiny grains that gather.",
            { { pid::mode, modeGrain }, { pid::size, 3.0f }, { pid::rate, 6.5f }, { pid::width, 9.0f } } },
        { "Vacuum Inhale", "Una inhalación filtrada de medio compás.", "A filtered half-bar inhale.",
            { { pid::mode, modeVacuum }, { pid::length, 3 }, { pid::size, 5.0f }, { pid::tone, 7.0f } } },
        { "Dub Throw", "Ecos dub con puntillo, oscuros y saturados.", "Dark, saturated dotted dub echoes.",
            { { pid::mode, modeDub }, { pid::pattern, patDotted }, { pid::space, spacePingPong },
              { pid::size, 6.0f }, { pid::tone, 4.5f } } },
        { "Gated Stairs", "La reverb cortada en corcheas.", "The reverb chopped into eighths.",
            { { pid::mode, modeGate }, { pid::pattern, patEven }, { pid::size, 6.0f } } },
        { "Clave Gate", "Gate en clave, de lado a lado.", "A clave gate, side to side.",
            { { pid::mode, modeGate }, { pid::pattern, patClave }, { pid::space, spacePingPong }, { pid::size, 6.5f } } },
        { "Backwards Word", "La palabra al revés justo antes de la palabra.", "The word reversed right before the word.",
            { { pid::mode, modeReverse }, { pid::length, 3 }, { pid::size, 3.0f } } },
        { "Cloud Nine", "Un colchón de 2 compases que se mueve lento.", "A slow-moving 2-bar wash.",
            { { pid::mode, modeCloud }, { pid::length, 5 }, { pid::size, 8.0f }, { pid::rate, 3.0f }, { pid::tone, 5.0f } } },
        { "Rocket Riser", "Afinación y ruido que suben a la palabra.", "Pitch and noise climbing into the word.",
            { { pid::mode, modeRiser }, { pid::rate, 5.0f }, { pid::size, 5.0f } } },
        { "Phone Ghost", "Un swell lo-fi, como por teléfono.", "A lo-fi, phone-like swell.",
            { { pid::mode, modeLofi }, { pid::length, 3 }, { pid::rate, 5.0f } } },
        { "Stutter Roll", "Stutter de la palabra que se acelera, en ping-pong.", "A word stutter that speeds up, ping-pong.",
            { { pid::pattern, patAccel }, { pid::space, spacePingPong }, { pid::stutter, 1 }, { pid::slice, 2 },
              { pid::roll, 7.0f }, { pid::pitch, 3 }, { pid::gate, 6.0f }, { pid::tone, 6.0f }, { pid::width, 8.0f } } },
        { "W-W-Word", "El clásico w-w-w-word: cortes de 1/32 sobre el swell.", "The classic w-w-w-word: 1/32 slices over the swell.",
            { { pid::stutter, 1 }, { pid::slice, 3 }, { pid::roll, 10.0f }, { pid::gate, 7.0f }, { pid::length, 3 } } },
        { "Swell Chop", "El propio swell cortado y repetido.", "The swell itself chopped and repeated.",
            { { pid::mode, modeShimmer }, { pid::pattern, patGallop }, { pid::stutter, 1 }, { pid::source, srcSwell },
              { pid::slice, 2 }, { pid::roll, 4.0f }, { pid::gate, 5.0f } } },
    };
    return list;
}
} // namespace inhale
