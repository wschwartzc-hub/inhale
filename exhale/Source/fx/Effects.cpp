#include "Effects.h"
#include "dsp/Patterns.h"

namespace exhale::fx
{
std::vector<double> Context::patternSteps() const
{
    if (pattern <= 0) return {};
    // FRENA: lo contrario de ACELERA de INHALE (allá los golpes se juntan hacia la palabra; acá se separan
    // después de ella)
    if (pattern == 9) return { 0, 1, 2, 3, 4, 6, 8, 12 };
    // los demás ritmos son los de INHALE (mismo orden, sin PROPIO)
    return inhale::patternSteps (juce::jlimit (0, 10, pattern), 0, 0, seed);
}

Buffer process (int family, int effect, const Buffer& in, const Context& ctx)
{
    effect = juce::jlimit (0, 7, effect);
    switch (family)
    {
        case 0:  return echo::process (effect, in, ctx);
        case 1:  return space::process (effect, in, ctx);
        case 2:  return motion::process (effect, in, ctx);
        case 3:  return stereo::process (effect, in, ctx);
        case 4:  return pitch::process (effect, in, ctx);
        case 5:  return texture::process (effect, in, ctx);
        case 6:  return rhythm::process (effect, in, ctx);
        case 7:  return filter::process (effect, in, ctx);
        case 8:  return special::process (effect, in, ctx);
        default: return in;
    }
}

Info info (int family, int effect)
{
    effect = juce::jlimit (0, 7, effect);
    switch (family)
    {
        case 0:  return echo::info (effect);
        case 1:  return space::info (effect);
        case 2:  return motion::info (effect);
        case 3:  return stereo::info (effect);
        case 4:  return pitch::info (effect);
        case 5:  return texture::info (effect);
        case 6:  return rhythm::info (effect);
        case 7:  return filter::info (effect);
        case 8:  return special::info (effect);
        default: return {};
    }
}
} // namespace exhale::fx
