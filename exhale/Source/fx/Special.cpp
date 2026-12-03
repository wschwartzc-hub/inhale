// Familia special: PROVISIONAL (deja pasar la región).
#include "ExDsp.h"

namespace exhale::fx::special
{
using namespace exhale::dsp;

Info info (int effect)
{
    juce::ignoreUnused (effect);
    return {};
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    juce::ignoreUnused (effect);
    // provisional: la región tal cual (se reemplaza por los efectos de verdad)
    return padded (in, in.getNumSamples() + ctx.samples (0.25));
}
} // namespace exhale::fx::special
