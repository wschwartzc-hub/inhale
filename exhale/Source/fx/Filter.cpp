// Familia filter: PROVISIONAL (deja pasar la región).
#include "ExDsp.h"

namespace exhale::fx::filter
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
    juce::ignoreUnused (ctx);
    return in;   // provisional
}
} // namespace exhale::fx::filter
