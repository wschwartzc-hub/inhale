#include "Patterns.h"
#include "../Params.h"
#include <cmath>

namespace inhale
{
std::vector<double> patternSteps (int pattern, juce::uint16 userL, juce::uint16 userR, juce::uint32 seed)
{
    switch (pattern)
    {
        case patEven:     return { 0, 2, 4, 6, 8, 10, 12, 14 };
        case patDotted:   return { 0, 3, 6, 9, 12 };
        case patTriplet:  return { 0, 16.0 / 6, 32.0 / 6, 8, 8 + 16.0 / 6, 8 + 32.0 / 6 };
        case patSwing:    return { 0, 2.667, 4, 6.667, 8, 10.667, 12, 14.667 };
        case patTresillo: return { 0, 3, 6, 8, 11, 14 };
        case patClave:    return { 0, 3, 6, 10, 12 };
        case patDembow:   return { 0, 3, 4, 6, 8, 11, 12, 14 };
        case patGallop:   return { 0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15 };
        case patAccel:    return { 4, 8, 10, 12, 13, 14, 15 };

        case patRandom:
        {
            juce::Random r ((juce::int64) seed * 7919 + 13);
            std::vector<double> v;
            for (int s = 0; s < 16; ++s)
                if (r.nextFloat() < 0.3f + 0.4f * (float) s / 15.0f)
                    v.push_back (s);
            for (int s = 15; (int) v.size() < 4 && s >= 0; s -= 3)      // al menos 4 golpes
                if (std::find (v.begin(), v.end(), (double) s) == v.end())
                    v.push_back (s);
            std::sort (v.begin(), v.end());
            return v;
        }

        case patUser:
        {
            std::vector<double> v;
            for (int s = 0; s < 16; ++s)
                if (((userL | userR) >> s) & 1)
                    v.push_back (s);
            return v;
        }

        default: return {};
    }
}

int rollDivisions (float roll, int fromEnd)
{
    const double levels = (double) juce::jlimit (0.0f, 10.0f, roll) / 10.0 * 3.0 - fromEnd;
    const int p = juce::jlimit (0, 3, (int) std::round (levels));
    return 1 << p;
}

std::vector<Hit> computeHits (const RhythmSettings& rs)
{
    const double len = juce::jmax (1.0, rs.lengthSteps);
    auto bar = patternSteps (rs.pattern, rs.userL, rs.userR, rs.randomSeed);

    if (bar.empty())
    {
        if (! rs.stutter) return {};
        for (int s = 8; s < 16; ++s) bar.push_back (s);     // stutter sin patrón: 1/16 parejo en la segunda mitad
    }

    // El último compás termina en la palabra; los compases anteriores repiten el patrón.
    std::vector<Hit> hits;
    const int bars = (int) std::ceil (len / 16.0 - 1e-9);
    for (int b = bars - 1; b >= 0; --b)
        for (double s : bar)
        {
            const double fromWord = (double) (b + 1) * 16.0 - s;   // dieciseisavos antes de la palabra
            if (fromWord > len + 1e-9 || fromWord <= 1e-9) continue;
            Hit h;
            h.step = len - fromWord;
            const int si = juce::jlimit (0, 15, (int) std::floor (s + 1e-6));
            if (rs.pattern == patUser && rs.space == spacePingPong)
            {
                const bool l = (rs.userL >> si) & 1, r = (rs.userR >> si) & 1;
                h.lane = (l && r) ? -1 : (l ? 0 : 1);
            }
            hits.push_back (h);
        }

    std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.step < b.step; });

    // largo muy corto (ningún paso del patrón cae dentro): un solo golpe al principio
    if (hits.empty())
        hits.push_back (Hit {});

    // ROLL: el stutter subdivide los últimos golpes, un redoble que se acelera hacia la palabra
    if (rs.stutter && ! hits.empty())
    {
        std::vector<Hit> rolled;
        const int n = (int) hits.size();
        for (int i = 0; i < n; ++i)
        {
            const double next = i + 1 < n ? hits[(size_t) i + 1].step : len;
            const double gap = juce::jmax (0.05, next - hits[(size_t) i].step);
            const int div = rollDivisions (rs.roll, n - 1 - i);
            const double sub = juce::jmin (gap, 1.0) / div;
            for (int k = 0; k < div; ++k)
            {
                Hit h = hits[(size_t) i];
                h.step += k * sub;
                h.parent = i;
                h.sub = k;
                h.numSubs = div;
                rolled.push_back (h);
            }
        }
        hits = std::move (rolled);
    }
    else
    {
        for (size_t i = 0; i < hits.size(); ++i) hits[i].parent = (int) i;
    }

    // Ping-pong: alterna izquierda / derecha (salvo en el patrón propio, que trae sus carriles)
    const bool userLanes = rs.pattern == patUser && rs.space == spacePingPong;
    for (size_t i = 0; i < hits.size(); ++i)
    {
        auto& h = hits[i];
        if (rs.space != spacePingPong) h.lane = -1;
        else if (! userLanes) h.lane = (int) (i % 2);
        h.level = (float) juce::jlimit (0.0, 1.0, 0.36 + 0.64 * std::pow ((h.step + 1.0) / (len + 1.0), 1.15));
    }
    return hits;
}

void patternToMasks (const RhythmSettings& rs, juce::uint16& maskL, juce::uint16& maskR)
{
    maskL = maskR = 0;
    if (rs.pattern == patUser) { maskL = rs.userL; maskR = rs.userR; return; }

    const auto bar = patternSteps (rs.pattern, rs.userL, rs.userR, rs.randomSeed);
    for (size_t i = 0; i < bar.size(); ++i)
    {
        const int s = juce::jlimit (0, 15, (int) std::round (bar[i]));
        const auto bit = (juce::uint16) (1u << s);
        if (rs.space == spacePingPong) { if (i % 2 == 0) maskL |= bit; else maskR |= bit; }
        else                           { maskL |= bit; maskR |= bit; }
    }
}
} // namespace inhale
