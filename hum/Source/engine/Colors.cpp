#include "Harmony.h"

// Riqueza y color: cada acorde pertenece a una familia (mayor, dominante, menor…) y cada familia tiene una
// escalera de 4 niveles (tríada, 7ª / add9 / 6ª, 9ª, 11ª / 13ª) con variantes de oscuro a luminoso.
namespace hum
{
namespace
{
    struct Rung
    {
        std::vector<const char*> ids;   // de oscuro a luminoso
        int normal;                     // la variante con COLOR en el medio
    };

    const std::array<Rung, 4>& ladder (Family f)
    {
        static const std::array<Rung, 4> major {{ { { "maj" }, 0 }, { { "maj6", "add9", "maj7" }, 1 },
                                                  { { "six9", "maj9", "maj7s11" }, 1 }, { { "maj13", "maj9s11" }, 0 } }};
        static const std::array<Rung, 4> dominant {{ { { "maj" }, 0 }, { { "dom7" }, 0 },
                                                     { { "dom7b9", "dom7s9", "dom9" }, 2 }, { { "dom7b13", "dom13" }, 1 } }};
        static const std::array<Rung, 4> minor {{ { { "min" }, 0 }, { { "min6", "min7", "madd9" }, 1 },
                                                  { { "min9", "m69" }, 0 }, { { "min11", "min13" }, 0 } }};
        static const std::array<Rung, 4> minMaj {{ { { "min" }, 0 }, { { "minMaj7" }, 0 }, { { "minMaj7" }, 0 }, { { "minMaj7" }, 0 } }};
        static const std::array<Rung, 4> halfDim {{ { { "dim" }, 0 }, { { "m7b5" }, 0 }, { { "m7b5" }, 0 }, { { "m7b5" }, 0 } }};
        static const std::array<Rung, 4> dim7 {{ { { "dim" }, 0 }, { { "dim7" }, 0 }, { { "dim7" }, 0 }, { { "dim7" }, 0 } }};
        static const std::array<Rung, 4> sus {{ { { "sus4", "sus2" }, 0 }, { { "dom7sus4" }, 0 }, { { "dom9sus4" }, 0 }, { { "dom11" }, 0 } }};
        static const std::array<Rung, 4> aug {{ { { "aug" }, 0 }, { { "aug7" }, 0 }, { { "aug7" }, 0 }, { { "aug7" }, 0 } }};
        static const std::array<Rung, 4> power {{ { { "power" }, 0 }, { { "power" }, 0 }, { { "power" }, 0 }, { { "power" }, 0 } }};
        switch (f)
        {
            case Family::major:    return major;
            case Family::dominant: return dominant;
            case Family::minor:    return minor;
            case Family::minMaj:   return minMaj;
            case Family::halfDim:  return halfDim;
            case Family::dim7:     return dim7;
            case Family::sus:      return sus;
            case Family::aug:      return aug;
            case Family::power:    return power;
        }
        return major;
    }

    bool is (const Chord& c, std::initializer_list<const char*> ids)
    {
        const juce::String id (quality (c.quality).id);
        for (auto i : ids) if (id == i) return true;
        return false;
    }

    // Un acorde mayor en el V grado (o un sus sobre el V) funciona como dominante.
    bool onDominant (const Chord& c, Key k) { return pcOf (c.root - k.tonic) == 7; }

    Chord withQuality (const Chord& c, const char* id)
    {
        Chord r = c;
        r.quality = qualityIndex (id);
        // si el bajo era la 3ª / 5ª / 7ª y la nueva calidad no la tiene, el bajo vuelve a la fundamental
        if (r.bass >= 0)
        {
            const int role = roleOf (c, c.bass);
            if ((role == 3 || role == 5 || role == 7) && ! r.contains (c.bass)) r.bass = -1;
            if (role == 7 && roleOf (r, c.bass) != 7) r.bass = -1;
        }
        return r;
    }
}

Ladder ladderOf (const Chord& c, Key k)
{
    const juce::String id (quality (c.quality).id);
    auto find = [&] (Family f) -> int
    {
        const auto& l = ladder (f);
        for (int lv = 0; lv < 4; ++lv)
            for (auto q : l[(size_t) lv].ids)
                if (id == q) return lv;
        return -1;
    };

    if (id == "power") return { Family::power, 0 };
    if (id == "aug" || id == "aug7") return { Family::aug, id == "aug" ? 0 : 1 };
    if (id == "dim7") return { Family::dim7, 1 };
    if (id == "m7b5") return { Family::halfDim, 1 };
    if (id == "dim") return { inScale (k, c.root) ? Family::halfDim : Family::dim7, 0 };   // vii° diatónico / #i° de paso
    if (id == "minMaj7") return { Family::minMaj, 1 };
    if (id == "sus2" || id == "sus4" || id == "dom7sus4" || id == "dom9sus4" || id == "dom11")
        return { Family::sus, find (Family::sus) };
    if (int lv = find (Family::dominant); lv >= 1) return { Family::dominant, lv };
    if (int lv = find (Family::minor); lv >= 0) return { Family::minor, lv };
    if (int lv = find (Family::major); lv >= 0)
    {
        // una tríada mayor cuya 7ª en el tono es menor (V, VII del menor, IV dórico) crece como dominante
        const bool dom = lv == 0 && (onDominant (c, k) || (! inScale (k, c.root + 11) && inScale (k, c.root + 10)));
        return { dom ? Family::dominant : Family::major, lv };
    }
    return { Family::major, 0 };
}

std::vector<Chord> variantsAt (const Chord& c, Key k, int level)
{
    const auto lad = ladderOf (c, k);
    std::vector<Chord> out;
    level = juce::jlimit (0, 3, level);
    if (lad.family == Family::power)
    {
        if (level == 0) return { c };
        // el power chord se completa con la 3ª de la escala
        const bool minor3 = inScale (k, c.root + 3) && ! inScale (k, c.root + 4);
        Chord t = withQuality (c, minor3 ? "min" : "maj");
        return variantsAt (t, k, level - 1);
    }
    for (auto id : ladder (lad.family)[(size_t) level].ids)
        out.push_back (withQuality (c, id));
    return out;
}

Chord atLevel (const Chord& c, Key k, int level, float color)
{
    const auto lad = ladderOf (c, k);
    if (lad.family == Family::power && level == 0) return c;
    if (lad.family != Family::power && level == lad.level && std::abs (color - 0.5f) < 0.12f) return c;   // tal cual lo escribe el género

    // las variantes con notas fuera del tono (que no estaban ya en el acorde) se evitan: se baja de nivel
    // hasta encontrar una que quede dentro; los dominantes alterados solo con COLOR oscuro
    auto diatonicOk = [&] (const Chord& v)
    {
        if (lad.family == Family::dominant && color < 0.4f) return true;
        for (int pc : Chord { v.root, v.quality, -1 }.pcs())
            if (! inScale (k, pc) && ! c.contains (pc)) return false;
        return true;
    };
    std::vector<Chord> vars;
    for (int lv = level; lv >= 0 && vars.empty(); --lv)
        for (auto& v : variantsAt (c, k, lv))
            if (diatonicOk (v)) { vars.push_back (v); level = lv; }
    if (vars.empty()) vars = variantsAt (c, k, level);
    if (vars.empty()) return c;
    int normal = 0;
    if (lad.family != Family::power)
        normal = ladder (lad.family)[(size_t) juce::jlimit (0, 3, level)].normal;
    else
        normal = (int) vars.size() / 2;
    // COLOR mueve la variante: por debajo de 0.5 hacia las oscuras, por encima hacia las luminosas
    const int n = (int) vars.size();
    int idx = normal;
    if (color < 0.5f) idx = normal - (int) std::lround ((0.5f - color) * 2.0f * (float) normal);
    else              idx = normal + (int) std::lround ((color - 0.5f) * 2.0f * (float) (n - 1 - normal));
    return vars[(size_t) juce::jlimit (0, n - 1, idx)];
}

int levelFor (int native, float knob, float genreDefault)
{
    genreDefault = juce::jlimit (0.02f, 0.98f, genreDefault);
    float lv;
    if (knob >= genreDefault) lv = (float) native + (3.0f - (float) native) * (knob - genreDefault) / (1.0f - genreDefault);
    else                      lv = (float) native * knob / genreDefault;
    return juce::jlimit (0, 3, (int) std::lround (lv));
}

float brightnessOf (const Chord& c)
{
    return quality (c.quality).brightness;
}

float colorfulness (const Chord& c, Key k)
{
    float v = (float) ladderOf (c, k).level * 0.5f;
    for (int pc : Chord { c.root, c.quality, -1 }.pcs())
        if (! inScale (k, pc)) { v += 0.8f; break; }
    if (! inScale (k, c.root)) v += 0.6f;
    if (c.bass >= 0 && pcOf (c.bass) != c.root) v += 0.4f;
    if (is (c, { "dom7b9", "dom7s9", "dom7b13", "dom7s11", "maj7s11", "maj9s11", "aug", "aug7", "dim7", "minMaj7" })) v += 0.6f;
    return v;
}
} // namespace hum
