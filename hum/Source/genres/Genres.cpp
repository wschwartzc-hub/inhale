#include "Genre.h"
#include "data/GenreData.h"
#include <cstring>
#include <set>

namespace hum
{
// ---------------------------------------------------------------------------------------------- carácter
const std::vector<TagInfo>& tagIds()
{
    static const std::vector<TagInfo> t = {
        { "hit",         "LA M\xc3\x81S USADA",   "THE MOST USED" },
        { "classic",     "CL\xc3\x81SICA",        "CLASSIC" },
        { "epic",        "\xc3\x89PICA",          "EPIC" },
        { "dark",        "OSCURA",                "DARK" },
        { "sad",         "TRISTE",                "SAD" },
        { "nostalgic",   "NOST\xc3\x81LGICA",     "NOSTALGIC" },
        { "romantic",    "ROM\xc3\x81NTICA",      "ROMANTIC" },
        { "bright",      "LUMINOSA",              "BRIGHT" },
        { "hopeful",     "ESPERANZADORA",         "HOPEFUL" },
        { "dreamy",      "SO\xc3\x91" "ADORA",    "DREAMY" },
        { "tension",     "CON TENSI\xc3\x93N",    "WITH TENSION" },
        { "sensual",     "SENSUAL",               "SENSUAL" },
        { "groovy",      "CON GROOVE",            "GROOVY" },
        { "emotional",   "EMOTIVA",               "EMOTIONAL" },
        { "uplifting",   "EUF\xc3\x93RICA",       "UPLIFTING" },
        { "mysterious",  "MISTERIOSA",            "MYSTERIOUS" },
        { "smooth",      "SUAVE",                 "SMOOTH" },
        { "spiritual",   "ESPIRITUAL",            "SPIRITUAL" },
        { "aggressive",  "AGRESIVA",              "AGGRESSIVE" },
        { "melancholic", "MELANC\xc3\x93LICA",    "MELANCHOLIC" },
        { "bittersweet", "AGRIDULCE",             "BITTERSWEET" },
        { "cinematic",   "DE PEL\xc3\x8d" "CULA", "CINEMATIC" },
        { "jazzy",       "CON JAZZ",              "JAZZY" },
        { "latin",       "LATINA",                "LATIN" },
        { "andalusian",  "ANDALUZA",              "ANDALUSIAN" },
        { "twofive",     "II - V - I",            "II - V - I" },
        { "fifties",     "DE LOS 50",             "FIFTIES" },
        { "modal",       "MODAL",                 "MODAL" },
        { "chromatic",   "CROM\xc3\x81TICA",      "CHROMATIC" },
        { "triumphant",  "TRIUNFAL",              "TRIUMPHANT" },
    };
    return t;
}

int tagIndex (const juce::String& id)
{
    const auto& t = tagIds();
    for (size_t i = 0; i < t.size(); ++i)
        if (id == t[i].id) return (int) i;
    return -1;
}

// ---------------------------------------------------------------------------------------------- lectura
namespace
{
    using DefFn = const GenreDef& (*)();

    // Orden de la interfaz (rejilla de 5 × 4).
    const std::vector<DefFn>& registry()
    {
        static const std::vector<DefFn> r = {
            data::pop, data::trap, data::rnb, data::neoSoul, data::reggaeton,
            data::dembow, data::afrobeats, data::amapiano, data::house, data::lofi,
            data::gospel, data::drill, data::bachata, data::corridos, data::salsa,
            data::balada, data::edm, data::cine, data::jazz, data::rock,
        };
        return r;
    }

    juce::StringArray tokensOf (const char* s)
    {
        juce::StringArray t;
        t.addTokens (juce::String::fromUTF8 (s != nullptr ? s : ""), " \t\n", "");
        t.removeEmptyStrings();
        return t;
    }

    struct VocabEntry { juce::String token; Roman roman; int weight; };

    // "I:10 V:9" → entradas; los errores se acumulan en errors (si no es nulo).
    std::vector<VocabEntry> parseVocab (const char* text, juce::StringArray* errors, const juce::String& where)
    {
        std::vector<VocabEntry> out;
        for (auto& tok : tokensOf (text))
        {
            const int colon = tok.lastIndexOfChar (':');
            const auto chord = colon < 0 ? tok : tok.substring (0, colon);
            const auto wText = colon < 0 ? juce::String() : tok.substring (colon + 1);
            const int w = wText.getIntValue();
            if (colon < 0 || ! wText.containsOnly ("0123456789") || w < 1 || w > 10)
            {
                if (errors) errors->add (where + ": peso 1..10 en '" + tok + "'");
                continue;
            }
            juce::String why;
            const auto r = parseRoman (chord, &why);
            if (! r)
            {
                if (errors) errors->add (where + ": " + why);
                continue;
            }
            out.push_back ({ chord, *r, w });
        }
        return out;
    }

    bool validSteps (const char* s, const char* allowed, int& steps)
    {
        const juce::String t (s != nullptr ? s : "");
        steps = t.length();
        return (steps == 16 || steps == 32) && t.containsOnly (allowed);
    }

    Genre build (const GenreDef& d, int index)
    {
        Genre g;
        g.def = &d;
        g.index = index;

        for (int m = 0; m < 2; ++m)
        {
            const Key key { 0, m == 0 ? Mode::major : Mode::minor };
            for (auto& e : parseVocab (m == 0 ? d.vocabMajor : d.vocabMinor, nullptr, {}))
            {
                const auto c = toChord (e.roman, key);
                if (g.findVocab (m == 1, c) >= 0) continue;
                g.vocab[m].push_back ({ c, e.roman, (float) e.weight / 10.0f });
            }
        }

        for (auto& p : d.progressions)
        {
            Progression pr;
            pr.minor = p.mode == 'm';
            pr.tag = juce::jmax (0, tagIndex (p.tag));
            pr.hits = juce::jlimit (1, 5, p.hits);
            pr.genre = index;
            const Key key { 0, pr.minor ? Mode::minor : Mode::major };
            bool ok = true;
            for (auto& tok : tokensOf (p.chords))
            {
                const auto r = parseRoman (tok);
                if (! r) { ok = false; break; }
                pr.romans.push_back (*r);
                pr.chords.push_back (toChord (*r, key));
            }
            if (! ok || pr.chords.size() < 2) continue;

            // Los acordes de la biblioteca que no estén en el vocabulario entran con poco peso.
            auto& voc = g.vocab[pr.minor ? 1 : 0];
            for (size_t i = 0; i < pr.chords.size(); ++i)
                if (g.findVocab (pr.minor, pr.chords[i]) < 0)
                    voc.push_back ({ pr.chords[i], pr.romans[i], 0.2f, true });
            g.progressions.push_back (std::move (pr));
        }

        for (auto& gr : d.grooves)
        {
            int a = 0, b = 0;
            if (! validSteps (gr.chords, "Xx-.", a) || ! validSteps (gr.bass, "RFO37AN-.", b) || a != b) continue;
            g.grooves.push_back ({ juce::String (gr.chords), juce::String (gr.bass), a });
        }
        if (g.grooves.empty())
            g.grooves.push_back ({ "X---------------", "R---------------", 16 });

        // Transiciones: cuenta los pasos de cada progresión (también del último al primero, porque se repiten),
        // ponderados por lo que se usa en éxitos; luego suaviza hacia el peso del acorde de destino.
        for (int m = 0; m < 2; ++m)
        {
            const auto n = g.vocab[m].size();
            auto& t = g.transition[m];
            t.assign (n, std::vector<float> (n, 0.0f));
            for (auto& p : g.progressions)
            {
                if (p.minor != (m == 1)) continue;
                const float w = 0.5f + 0.25f * (float) p.hits;
                for (size_t i = 0; i < p.chords.size(); ++i)
                {
                    const int a = g.findVocab (p.minor, p.chords[i]);
                    const int b = g.findVocab (p.minor, p.chords[(i + 1) % p.chords.size()]);
                    if (a >= 0 && b >= 0) t[(size_t) a][(size_t) b] += i + 1 < p.chords.size() ? w : 0.5f * w;
                }
            }
            for (size_t a = 0; a < n; ++a)
            {
                float rowSum = 0.0f;
                for (size_t b = 0; b < n; ++b) rowSum += t[a][b];
                // cuanto menos se sabe de un acorde, más pesa el suavizado
                const float alpha = rowSum > 0.0f ? juce::jlimit (0.2f, 1.0f, 0.2f + 1.0f / (1.0f + rowSum)) : 1.0f;
                float wSum = 0.0f;
                for (size_t b = 0; b < n; ++b) wSum += g.vocab[m][b].weight;
                for (size_t b = 0; b < n; ++b)
                {
                    const float learned = rowSum > 0.0f ? t[a][b] / rowSum : 0.0f;
                    const float smooth = wSum > 0.0f ? g.vocab[m][b].weight / wSum : 1.0f / (float) n;
                    t[a][b] = (1.0f - alpha) * learned + alpha * smooth;
                }
            }
        }
        return g;
    }

    const std::vector<Genre>& all()
    {
        static const std::vector<Genre> genres = []
        {
            std::vector<Genre> v;
            const auto& r = registry();
            v.reserve (r.size());
            for (size_t i = 0; i < r.size(); ++i)
                v.push_back (build (r[i](), (int) i));
            return v;
        }();
        return genres;
    }
}

int Genre::findVocab (bool minor, const Chord& c) const
{
    const auto& v = vocab[minor ? 1 : 0];
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i].chord == c) return (int) i;
    return -1;
}

juce::String Genre::name (bool english) const
{
    return juce::String::fromUTF8 (english ? def->en : def->es);
}

int numGenres()                 { return (int) all().size(); }
const Genre& genre (int index)  { return all()[(size_t) juce::jlimit (0, numGenres() - 1, index)]; }

int genreIndex (const juce::String& id)
{
    for (auto& g : all())
        if (id == g.def->id) return g.index;
    return -1;
}

int totalProgressions()
{
    int n = 0;
    for (auto& g : all()) n += (int) g.progressions.size();
    return n;
}

// ---------------------------------------------------------------------------------------------- comprobación
juce::StringArray validateGenres()
{
    juce::StringArray errors;
    std::set<juce::String> ids;
    int total = 0;

    for (auto fn : registry())
    {
        const auto& d = fn();
        const juce::String id (d.id != nullptr ? d.id : "");
        auto err = [&] (const juce::String& s) { errors.add (id + ": " + s); };

        if (id.isEmpty() || ! ids.insert (id).second) err ("id vac\xc3\xado o repetido");
        if (d.es == nullptr || d.en == nullptr || juce::String (d.es).isEmpty()) err ("sin nombre");
        if (d.minor < 0.0f || d.minor > 1.0f) err ("minor fuera de 0..1");

        for (int m = 0; m < 2; ++m)
        {
            const auto v = parseVocab (m == 0 ? d.vocabMajor : d.vocabMinor, &errors, id + (m == 0 ? " vocabMajor" : " vocabMinor"));
            if (v.size() < 6) err (juce::String ("vocabulario ") + (m == 0 ? "mayor" : "menor") + " con menos de 6 acordes");
            std::vector<Chord> seen;
            const Key key { 0, m == 0 ? Mode::major : Mode::minor };
            for (auto& e : v)
            {
                const auto c = toChord (e.roman, key);
                if (std::find (seen.begin(), seen.end(), c) != seen.end()) err ("vocabulario con '" + e.token + "' repetido");
                seen.push_back (c);
            }
        }

        std::set<juce::String> progs;
        int perMode[2] = { 0, 0 };
        for (auto& p : d.progressions)
        {
            const juce::String chords (p.chords != nullptr ? p.chords : "");
            const auto where = "'" + chords + "'";
            if (p.mode != 'M' && p.mode != 'm') { err (where + ": modo debe ser 'M' o 'm'"); continue; }
            const auto toks = tokensOf (p.chords);
            if (toks.size() < 2 || toks.size() > 8) err (where + ": entre 2 y 8 acordes");
            for (auto& t : toks)
            {
                juce::String why;
                if (! parseRoman (t, &why)) err (where + ": " + why);
            }
            if (tagIndex (p.tag != nullptr ? p.tag : "") < 0) err (where + ": car\xc3\xa1" "cter '" + juce::String (p.tag) + "' no existe");
            if (p.hits < 1 || p.hits > 5) err (where + ": hits 1..5");
            const auto key = juce::String::charToString ((juce::juce_wchar) p.mode) + " " + toks.joinIntoString (" ");
            if (! progs.insert (key).second) err (where + ": repetida");
            ++perMode[p.mode == 'm' ? 1 : 0];
        }
        total += (int) d.progressions.size();
        if (d.progressions.size() < 50) err ("menos de 50 progresiones (" + juce::String ((int) d.progressions.size()) + ")");
        if (perMode[0] < 10 || perMode[1] < 10) err ("menos de 10 progresiones en mayor o en menor");

        if (d.grooves.size() < 3) err ("menos de 3 ritmos");
        for (auto& gr : d.grooves)
        {
            int a = 0, b = 0;
            if (! validSteps (gr.chords, "Xx-.", a)) err ("ritmo de acordes '" + juce::String (gr.chords) + "': 16 o 32 pasos de X x - .");
            if (! validSteps (gr.bass, "RFO37AN-.", b)) err ("ritmo de bajo '" + juce::String (gr.bass) + "': 16 o 32 pasos de R F O 3 7 A N - .");
            if (a != b) err ("ritmo de acordes y de bajo con distinto largo");
            if (gr.chords != nullptr && gr.chords[0] == '-') err ("ritmo de acordes que empieza con '-'");
            if (gr.bass != nullptr && gr.bass[0] == '-' && std::strchr (gr.bass, 'N') == nullptr)
                err ("ritmo de bajo que empieza con '-' sin una anticipación (N) que ligar");
        }

        auto in = [&] (const char* what, float v, float lo, float hi) { if (v < lo || v > hi) err (juce::String (what) + " fuera de rango"); };
        in ("color", d.color, 0, 1);
        in ("richness", d.richness, 0, 1);
        in ("humanize", d.humanize, 0, 1);
        in ("swing", d.swing, 0, 1);
        in ("voices", (float) d.voices, 2, 5);
        in ("spread", (float) d.spread, 0, 2);
        in ("center", (float) d.center, 48, 76);
        in ("bassLow", (float) d.bassLow, 24, 48);
        in ("change", (float) d.change, 0, 3);
        in ("rhythm", (float) d.rhythm, 0, 5);
        in ("sound", (float) d.sound, 0, 5);
        in ("bpmLow", (float) d.bpmLow, 50, 200);
        in ("bpmHigh", (float) d.bpmHigh, (float) d.bpmLow, 200);
    }

    if (registry().size() != 20) errors.add ("deben ser 20 g\xc3\xa9neros");
    if (total < 1000) errors.add ("la biblioteca tiene " + juce::String (total) + " progresiones (m\xc3\xadnimo 1000)");
    return errors;
}
} // namespace hum
