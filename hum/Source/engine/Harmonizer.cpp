#include "Harmony.h"
#include <cmath>
#include <map>

namespace hum
{
namespace
{
    constexpr float negInf = -1.0e9f;

    Chord transpose (Chord c, int by)
    {
        c.root = pcOf (c.root + by);
        if (c.bass >= 0) c.bass = pcOf (c.bass + by);
        return c;
    }

    double unitBeats (int change, int beatsPerBar)
    {
        static const double f[] = { 2.0, 1.0, 0.5, 0.25 };
        return beatsPerBar * f[juce::jlimit (0, 3, change)];
    }

    double keyOf (double beat) { return std::round (beat * 1000.0) / 1000.0; }

    // Acorde por terceras sobre un grado de la escala (tríada o con 7ª).
    Chord diatonic (Key k, int degree, bool seventh)
    {
        const auto& s = scaleOf (k.mode);
        auto at = [&] (int d) { return s[(size_t) (d % 7)] + (d >= 7 ? 12 : 0); };
        const int r = at (degree), third = at (degree + 2) - r, fifth = at (degree + 4) - r, sev = at (degree + 6) - r;
        const char* id = "maj";
        if (third == 4 && fifth == 7)      id = seventh ? (sev == 11 ? "maj7" : "dom7") : "maj";
        else if (third == 3 && fifth == 7) id = seventh ? (sev == 10 ? "min7" : "minMaj7") : "min";
        else if (third == 3 && fifth == 6) id = seventh ? (sev == 10 ? "m7b5" : "dim7") : "dim";
        else if (third == 4 && fifth == 8) id = seventh ? "aug7" : "aug";
        return { pcOf (k.tonic + r), qualityIndex (id), -1 };
    }

    // Movimiento de la fundamental sin datos del género: la caída de 5ª es la más fuerte.
    float genericTransition (const Chord& a, const Chord& b)
    {
        if (a == b) return 0.12f;
        switch (pcOf (b.root - a.root))
        {
            case 0:  return 0.07f;
            case 5:  return 0.24f;
            case 7:  return 0.12f;
            case 2: case 10: return 0.11f;
            case 3: case 4: case 8: case 9: return 0.09f;
            case 1: case 11: return 0.05f;
            default: return 0.03f;
        }
    }

    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    // Pesos del motor (afinados con HumEngineCheck --bench: 6 melodías × 20 géneros). Lo que cantas manda; el género
    // decide entre los acordes que encajan; quedarse en el mismo acorde resta; terminar en casa suma.
    struct TW { float fit = 9.0f, prior = 1.0f, trans = 0.8f, floor = 0.03f, clash = 0.8f, home = 2.0f; };
    const TW& tw()
    {
        static const TW w;
        return w;
    }
}

// ---------------------------------------------------------------------------------------------- entrada
void Harmonizer::setNotes (std::vector<SungNote> n, const Grid& g)
{
    std::sort (n.begin(), n.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    notes = std::move (n);
    grd = g;
}

void Harmonizer::setSettings (const Settings& s)
{
    if (s.genre != set.genre) { pickedAt.clear(); style.reset(); }
    if (s.change != set.change || s.mode != set.mode) pickedAt.clear();
    set = s;
}

double Harmonizer::firstBeat() const { return slots.empty() ? grd.startBeat : slots.front().start; }
double Harmonizer::lastBeat() const  { return slots.empty() ? grd.startBeat : slots.back().end; }

// ---------------------------------------------------------------------------------------------- tonalidad
void Harmonizer::pickKey()
{
    const auto& g = genre (set.genre);
    detected = findKey (notes, g.def->minor, true);
    if (set.fixedKey) curKey = *set.fixedKey;
    else if (! notes.empty()) curKey = detected.key;
    else curKey = g.def->minor > 0.5f ? Key { 9, Mode::minor } : Key { 0, Mode::major };
}

// ---------------------------------------------------------------------------------------------- tramos
void Harmonizer::buildSlots()
{
    slots.clear();
    if (notes.empty()) return;

    const double bar = grd.beatsPerBar;
    struct N { int midi; double s, e; float conf; int layer; };
    std::vector<N> ns;
    for (auto& n : notes)
        ns.push_back ({ n.midi, grd.beatOf (n.start), grd.beatOf (n.end), n.confidence, n.layer });

    auto addNote = [&] (Slot& sl, const N& n, float extra)
    {
        const double a = juce::jmax (sl.start, n.s), b = juce::jmin (sl.end, n.e);
        if (b <= a) return;
        // la cola de una nota que se pasa un poco del tramo (cantar un pelín largo) no cuenta
        if (n.s < sl.start - 1.0e-6 && b - a < juce::jmin (0.3, 0.35 * (n.e - n.s))) return;
        float w = (float) juce::jmin (2.0, b - a);
        if (std::abs (n.s - sl.start) < 0.26) w *= 1.6f;                       // en el primer tiempo del tramo
        else if (n.s < sl.start) w *= 1.3f;                                      // viene sonando desde antes
        else if (std::abs (std::fmod (n.s, bar * 0.5)) < 0.13) w *= 1.25f;       // tiempo fuerte
        if (n.e - n.s < 0.2) w *= 0.5f;                                          // adorno
        w *= (0.5f + 0.5f * n.conf) * extra;
        sl.notes.push_back ({ n.midi, n.s, n.e, w, n.layer, false });
        sl.evidence += w;
    };

    if (set.mode == SingMode::chord)
    {
        // Cada tarareo es un acorde (los muy cortos se suman al anterior).
        for (size_t i = 0; i < ns.size(); ++i)
        {
            const double q0 = std::round (ns[i].s * 2.0) / 2.0;
            if (! slots.empty() && (ns[i].e - ns[i].s < 0.5 || q0 <= slots.back().start))
            {
                addNote (slots.back(), ns[i], 0.5f);
                continue;
            }
            Slot sl;
            sl.start = q0;
            sl.end = juce::jmax (q0 + 1.0, std::ceil (ns[i].e));
            if (! slots.empty() && slots.back().end > sl.start) slots.back().end = sl.start;
            slots.push_back (sl);
            addNote (slots.back(), ns[i], 1.0f);
        }
        for (size_t i = 0; i + 1 < slots.size(); ++i)                   // suena hasta el siguiente (si no está lejos)
            if (slots[i + 1].start - slots[i].end < bar * 2) slots[i].end = slots[i + 1].start;
    }
    else
    {
        const double unit = unitBeats (set.change, grd.beatsPerBar);
        double first = ns.front().s, last = 0;
        for (auto& n : ns) last = juce::jmax (last, n.e);
        double start = std::floor (first / bar + 1e-6) * bar;
        while (start + unit <= first) start += unit;
        // anacrusa: si en el primer tramo solo hay notas en su último cuarto, empieza en el siguiente
        if (first > start + unit * 0.75 && first + 1e-6 < start + unit) start += unit;
        // el final: lo que se pasa del último compás por poco (cantar un pelín largo) no abre otro tramo
        double lastStart = first;
        for (auto& n : ns) lastStart = juce::jmax (lastStart, n.s);
        {
            const double cut = start + std::floor ((last - start) / unit + 1e-6) * unit;   // tramo donde cae el final
            if (cut > lastStart + 1e-6 && last - cut < juce::jmin (0.3, unit * 0.1)) last = cut;
        }
        for (double t = start; t < last - 1e-6; t += unit)
            slots.push_back ({ t, t + unit, {}, -1, 0.0f });
        if (slots.empty()) slots.push_back ({ start, start + unit, {}, -1, 0.0f });
        for (auto& n : ns)
        {
            if (n.e <= slots.front().start) { addNote (slots.front(), { n.midi, slots.front().start, slots.front().start + (n.e - n.s), n.conf, n.layer }, 0.3f); continue; }
            for (auto& sl : slots) addNote (sl, n, 1.0f);
        }
        while (slots.size() > 1 && slots.back().evidence <= 0.0f) slots.pop_back();
    }

    // La nota que manda en cada tramo
    if (set.mode == SingMode::top || set.mode == SingMode::bass || set.mode == SingMode::chord)
        for (auto& sl : slots)
        {
            if (sl.notes.empty()) continue;
            auto best = std::max_element (sl.notes.begin(), sl.notes.end(), [] (auto& a, auto& b) { return a.weight < b.weight; });
            best->anchor = true;
            sl.anchor = best->midi;
        }
}

// ---------------------------------------------------------------------------------------------- encaje
float Harmonizer::fitOf (const Chord& c, const Slot& sl) const
{
    if (sl.notes.empty() || sl.evidence <= 0) return 0.5f;
    double sum = 0, wsum = 0;
    for (auto& n : sl.notes)
    {
        const int pc = pcOf (n.midi);
        const double d = juce::jlimit (0.0, 2.0, n.end - n.start);     // cuánto dura la nota (las cortas son de paso)
        const bool inKey = inScale (curKey, pc);
        double v;
        switch (noteFitIn (c, pc))
        {
            case NoteFit::chordTone:
                switch (roleOf (c, pc))
                {
                    case 0: case 3: case 5: v = 1.0; break;
                    case 7: v = 0.95; break;
                    case 6: case 2: case 4: v = 0.9; break;
                    case 9: v = 0.88; break;
                    default: v = 0.82; break;
                }
                break;
            case NoteFit::tension: v = 0.78 - 0.08 * d; break;
            case NoteFit::passing: v = (inKey ? 0.5 : 0.25) - 0.35 * d; break;
            case NoteFit::avoid:
            default:               v = (inKey ? 0.2 : 0.05) - 0.6 * d; break;
        }
        double w = n.weight;
        if (n.anchor) w *= 2.0;
        sum += w * v;
        wsum += w;
    }
    return (float) juce::jlimit (-1.0, 1.0, sum / wsum);
}

// Riqueza, color y la nota del tramo.
Chord Harmonizer::finish (const Chord& raw, const Slot& sl, int native) const
{
    const auto* def = genre (set.genre).def;
    const int level = levelFor (native, set.richness, def->richness);
    Chord c = atLevel (raw, curKey, level, juce::jlimit (0.0f, 1.0f, 0.5f + (set.color - def->color)));

    // la nota principal del tramo: si es una tensión que el acorde puede tener, se la pone (tu nota es la 9ª)
    if (! sl.notes.empty() && set.richness >= 0.15f)
    {
        const SlotNote* main = &sl.notes.front();
        for (auto& n : sl.notes) if (n.anchor || (! main->anchor && n.weight > main->weight)) main = &n;
        const int pc = pcOf (main->midi);
        if (! c.contains (pc))
        {
            for (int lv = level; lv <= juce::jmin (3, level + 1); ++lv)
            {
                bool done = false;
                for (auto& v : variantsAt (raw, curKey, lv))
                    if (v.contains (pc)) { c = v; done = true; break; }
                if (done) break;
            }
        }
    }

    // BAJO: tu nota va abajo (inversión) si está en el acorde
    if (set.mode == SingMode::bass && sl.anchor >= 0)
    {
        const int pc = pcOf (sl.anchor);
        if (c.contains (pc)) c.bass = pc == c.root ? -1 : pc;
    }
    return c;
}

std::vector<Harmonizer::Candidate> Harmonizer::candidatesFor (int si) const
{
    const auto& g = genre (set.genre);
    const auto& sl = slots[(size_t) si];
    const bool minor = minorLike (curKey.mode);
    const int t = curKey.tonic;
    std::vector<std::pair<Candidate, int>> raw;     // candidato crudo + nivel nativo

    auto add = [&] (Chord c, float prior, int vocab)
    {
        for (auto& r : raw)
            if (r.first.chord == c) { if (prior > r.first.prior) { r.first.prior = prior; r.first.vocab = vocab; } return; }
        raw.push_back ({ { c, prior, vocab, 0.5f, 0.0f }, ladderOf (c, curKey).level });
    };

    const auto& voc = g.vocab[minor ? 1 : 0];
    for (size_t i = 0; i < voc.size(); ++i)
        add (transpose (voc[i].chord, t), voc[i].fromLibrary ? 0.22f : voc[i].weight, (int) i);

    // la escala del tono (con su modo): tríadas y cuatriadas
    for (int d = 0; d < 7; ++d)
    {
        add (diatonic (curKey, d, false), 0.3f, -1);
        add (diatonic (curKey, d, true), 0.22f, -1);
    }

    // prestados y dominantes secundarias (material de color y atrevido)
    auto Q = [] (const char* id) { return qualityIndex (id); };
    if (! minor)
    {
        for (auto [off, id] : std::initializer_list<std::pair<int, const char*>> {
                 { 5, "min" }, { 8, "maj" }, { 10, "maj" }, { 3, "maj" }, { 2, "m7b5" }, { 1, "maj" } })
            add ({ pcOf (t + off), Q (id), -1 }, 0.14f, -1);
        for (int off : { 2, 4, 9, 0, 11 })
            add ({ pcOf (t + off), Q ("dom7"), -1 }, 0.12f, -1);
    }
    else
    {
        add ({ pcOf (t + 7), Q ("maj"), -1 }, 0.3f, -1);       // V del menor armónico
        add ({ pcOf (t + 7), Q ("dom7"), -1 }, 0.25f, -1);
        add ({ pcOf (t + 5), Q ("maj"), -1 }, 0.15f, -1);       // IV dórico
        add ({ pcOf (t + 1), Q ("maj"), -1 }, 0.1f, -1);        // bII napolitano
        add ({ pcOf (t + 0), Q ("maj"), -1 }, 0.08f, -1);       // I (picarda)
        add ({ pcOf (t + 2), Q ("dom7"), -1 }, 0.08f, -1);
        add ({ pcOf (t + 3), Q ("dom7"), -1 }, 0.08f, -1);      // V/VI
        add ({ pcOf (t + 11), Q ("dim7"), -1 }, 0.1f, -1);
    }

    // rescate: notas fuertes fuera del tono
    for (auto& n : sl.notes)
    {
        const int pc = pcOf (n.midi);
        if (n.weight < sl.evidence * 0.25f || inScale (curKey, pc)) continue;
        for (int off : { 0, 3, 4, 7, 8, 9 })
        {
            const int root = pcOf (pc - off);
            if (off == 0 || off == 4 || off == 7) add ({ root, Q ("maj"), -1 }, 0.06f, -1);
            if (off == 0 || off == 3 || off == 7) add ({ root, Q ("min"), -1 }, 0.06f, -1);
        }
    }

    std::vector<Candidate> out;
    for (auto& [c, native] : raw)
    {
        Candidate f = c;
        f.chord = finish (c.chord, sl, native);
        bool dup = false;
        for (auto& o : out)
            if (o.chord == f.chord) { if (f.prior > o.prior) { o.prior = f.prior; o.vocab = f.vocab; } dup = true; break; }
        if (! dup) out.push_back (f);
    }
    return out;
}

float Harmonizer::transition (const Candidate& a, const Candidate& b) const
{
    const auto& g = genre (set.genre);
    const int m = minorLike (curKey.mode) ? 1 : 0;
    float p;
    if (a.vocab >= 0 && b.vocab >= 0 && (size_t) a.vocab < g.transition[m].size())
        p = g.transition[m][(size_t) a.vocab][(size_t) b.vocab];
    else
        p = genericTransition (a.chord, b.chord) * (a.vocab >= 0 || b.vocab >= 0 ? 0.8f : 0.6f);
    float v = tw().trans * std::log (juce::jmax (p, tw().floor) + 1.0e-4f);
    if (a.chord.root == b.chord.root) v -= tw().clash * (a.chord == b.chord ? 1.0f : 0.6f);   // quedarse quieto aburre
    return v;
}

// ---------------------------------------------------------------------------------------------- solución
void Harmonizer::solve()
{
    pickKey();
    buildSlots();
    const int n = (int) slots.size();
    picks.assign ((size_t) n, std::nullopt);
    locks.assign ((size_t) n, std::nullopt);
    for (int i = 0; i < n; ++i)
    {
        const double k = keyOf (slots[(size_t) i].start);
        if (auto it = lockedAt.find (k); it != lockedAt.end()) locks[(size_t) i] = it->second;
        if (auto it = pickedAt.find (k); it != pickedAt.end()) picks[(size_t) i] = it->second;
    }

    const auto* def = genre (set.genre).def;
    cands.assign ((size_t) n, {});
    for (int i = 0; i < n; ++i)
    {
        auto& cs = cands[(size_t) i];
        cs = candidatesFor (i);
        const auto& sl = slots[(size_t) i];
        // lo elegido o fijado entra aunque no esté entre los candidatos
        for (auto fixed : { locks[(size_t) i], picks[(size_t) i] })
        {
            if (! fixed) continue;
            bool found = false;
            for (auto& c : cs) if (c.chord == *fixed) found = true;
            if (! found)
            {
                int vocab = -1;
                const auto& voc = genre (set.genre).vocab[minorLike (curKey.mode) ? 1 : 0];
                for (size_t v = 0; v < voc.size(); ++v)
                {
                    const auto vc = transpose (voc[v].chord, curKey.tonic);
                    if (vc.root == fixed->root && quality (vc.quality).minor3 == quality (fixed->quality).minor3) { vocab = (int) v; break; }
                }
                cs.push_back ({ *fixed, 0.2f, vocab, 0.5f, 0.0f });
            }
        }
        for (auto& c : cs)
        {
            c.fit = fitOf (c.chord, sl);
            float local = sl.evidence > 0 ? tw().fit * c.fit : 0.0f;
            local += tw().prior * std::log (c.prior);
            local += 2.0f * (set.color - def->color) * (brightnessOf (c.chord) - 0.5f);
            if (sl.anchor >= 0 && ! c.chord.contains (sl.anchor)) local -= 3.0f;
            if (set.mode == SingMode::bass && sl.anchor >= 0 && c.chord.bassPc() == pcOf (sl.anchor)) local += 0.6f;
            if (set.mode == SingMode::layers)
            {
                // cada capa debería estar en el acorde
                std::array<float, 4> layerW {}, layerIn {};
                for (auto& nt : sl.notes)
                {
                    const int L = juce::jlimit (0, 3, nt.layer);
                    layerW[(size_t) L] += nt.weight;
                    if (c.chord.contains (nt.midi)) layerIn[(size_t) L] += nt.weight;
                }
                for (int L = 0; L < 4; ++L)
                    if (layerW[(size_t) L] > 0) local += 1.5f * (layerIn[(size_t) L] / layerW[(size_t) L] - 0.7f);
            }
            if (style)
            {
                local -= 0.5f * std::abs ((float) ladderOf (c.chord, curKey).level - (float) style->level);
                local -= 0.3f * std::abs (colorfulness (c.chord, curKey) - style->colorful);
                local -= 0.8f * std::abs (brightnessOf (c.chord) - style->bright);
            }
            // empezar y terminar en casa (más si la melodía termina en la tónica)
            const bool tonic = c.chord.root == curKey.tonic && quality (c.chord.quality).minor3 == minorLike (curKey.mode);
            bool endsHome = false;
            if (i == n - 1 && ! sl.notes.empty())
            {
                const auto* lastNote = &sl.notes.front();
                for (auto& nt : sl.notes) if (nt.start >= lastNote->start) lastNote = &nt;
                endsHome = pcOf (lastNote->midi) == curKey.tonic;
            }
            if (i == 0 && tonic) local += 0.9f;
            if (i == n - 1 && n > 1 && tonic) local += endsHome ? tw().home : 0.3f;
            if (i == n - 1 && n > 1 && c.chord.root == pcOf (curKey.tonic + 7)) local += 0.15f;
            c.local = local;
        }
    }
    viterbi();
    rankLibrary();
    voice();
}

void Harmonizer::viterbi()
{
    const int n = (int) slots.size();
    chosenChords.assign ((size_t) n, Chord {});
    options.assign ((size_t) n, {});
    if (n == 0) return;

    auto allowed = [&] (int i, const Candidate& c)
    {
        if (locks[(size_t) i]) return c.chord == *locks[(size_t) i];
        if (picks[(size_t) i]) return c.chord == *picks[(size_t) i];
        return true;
    };

    std::vector<std::vector<float>> alpha ((size_t) n);
    std::vector<std::vector<int>> back ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const auto& cs = cands[(size_t) i];
        alpha[(size_t) i].assign (cs.size(), negInf);
        back[(size_t) i].assign (cs.size(), -1);
        for (size_t c = 0; c < cs.size(); ++c)
        {
            if (! allowed (i, cs[c])) continue;
            if (i == 0) { alpha[0][c] = cs[c].local; continue; }
            const auto& prev = cands[(size_t) i - 1];
            for (size_t p = 0; p < prev.size(); ++p)
            {
                if (alpha[(size_t) i - 1][p] <= negInf * 0.5f) continue;
                const float v = alpha[(size_t) i - 1][p] + transition (prev[p], cs[c]) + cs[c].local;
                if (v > alpha[(size_t) i][c]) { alpha[(size_t) i][c] = v; back[(size_t) i][c] = (int) p; }
            }
        }
    }
    std::vector<int> path ((size_t) n);
    path[(size_t) n - 1] = (int) (std::max_element (alpha.back().begin(), alpha.back().end()) - alpha.back().begin());
    for (int i = n - 1; i > 0; --i)
        path[(size_t) i - 1] = juce::jmax (0, back[(size_t) i][(size_t) path[(size_t) i]]);
    for (int i = 0; i < n; ++i)
        chosenChords[(size_t) i] = cands[(size_t) i][(size_t) path[(size_t) i]].chord;

    // 3 opciones por tramo, con los vecinos como quedaron
    for (int i = 0; i < n; ++i)
    {
        const auto& cs = cands[(size_t) i];
        std::vector<std::pair<float, int>> ranked;
        for (size_t c = 0; c < cs.size(); ++c)
        {
            float s = cs[c].local;
            if (i > 0) s += transition (cands[(size_t) i - 1][(size_t) path[(size_t) i - 1]], cs[c]);
            if (i + 1 < n) s += transition (cs[c], cands[(size_t) i + 1][(size_t) path[(size_t) i + 1]]);
            ranked.push_back ({ s, (int) c });
        }
        std::sort (ranked.begin(), ranked.end(), [] (auto& a, auto& b) { return a.first > b.first; });
        const auto& sl = slots[(size_t) i];
        const bool sung = sl.evidence > 0;
        auto okFit = [&] (const Candidate& c, float min) { return ! sung || c.fit >= min; };

        const int safe = ranked[0].second;
        int color = -1, bold = -1;
        const float safeColor = colorfulness (cs[(size_t) safe].chord, curKey);
        // con color: primero otro acorde (otra fundamental); si no hay, el mismo con más color
        for (int pass = 0; pass < 2 && color < 0; ++pass)
            for (auto& [s, c] : ranked)
            {
                if (c == safe || s < ranked[0].first - 8.0f || ! okFit (cs[(size_t) c], 0.45f)) continue;
                const auto& ch = cs[(size_t) c].chord;
                const bool otherRoot = ch.root != cs[(size_t) safe].chord.root;
                if (pass == 0 ? otherRoot
                              : (colorfulness (ch, curKey) > safeColor + 0.2f
                                 || std::abs (brightnessOf (ch) - brightnessOf (cs[(size_t) safe].chord)) > 0.15f))
                { color = c; break; }
            }
        float bestBold = negInf;
        for (auto& [s, c] : ranked)
        {
            if (c == safe || c == color || ! okFit (cs[(size_t) c], 0.4f)) continue;
            const auto& cand = cs[(size_t) c];
            const float boldness = colorfulness (cand.chord, curKey) + (cand.prior < 0.2f ? 1.0f : 0.0f);
            const float v = s + 1.5f * boldness;
            if (v > bestBold) { bestBold = v; bold = c; }
        }
        // si faltan, los siguientes mejores
        for (auto& [s, c] : ranked)
        {
            if (color < 0 && c != safe && c != bold) color = c;
            else if (bold < 0 && c != safe && c != color) bold = c;
        }
        const int picked[3] = { safe, color < 0 ? safe : color, bold < 0 ? (color < 0 ? safe : color) : bold };
        for (int k = 0; k < 3; ++k)
        {
            auto& o = options[(size_t) i][(size_t) k];
            const auto& c = cs[(size_t) picked[k]];
            o.chord = c.chord;
            o.fit = c.fit;
            o.percent = sung ? juce::roundToInt (100.0f * juce::jlimit (0.0f, 1.0f, 0.15f + 0.85f * c.fit)) : 0;
            o.kind = (OptionKind) k;
        }
    }
}

// ---------------------------------------------------------------------------------------------- biblioteca
void Harmonizer::rankLibrary()
{
    lib.clear();
    const auto& g = genre (set.genre);
    const bool minor = minorLike (curKey.mode);
    const int n = (int) slots.size();

    auto score = [&] (LibraryMatch& m, const std::vector<Chord>& rel)
    {
        double sum = 0, w = 0;
        for (int i = 0; i < n; ++i)
        {
            const auto& sl = slots[(size_t) i];
            const auto& raw = transpose (rel[(size_t) i % rel.size()], curKey.tonic);
            const auto c = finish (raw, sl, ladderOf (raw, curKey).level);
            if (i < (int) rel.size() || m.chords.size() < rel.size()) m.chords.push_back (c);
            if (sl.evidence > 0) { sum += sl.evidence * fitOf (c, sl); w += sl.evidence; }
        }
        for (size_t k = m.chords.size(); k < rel.size(); ++k)
            m.chords.push_back (finish (transpose (rel[k], curKey.tonic), Slot {}, ladderOf (transpose (rel[k], curKey.tonic), curKey).level));
        const float fit = w > 0 ? (float) (sum / w) : 0.5f;
        m.percent = juce::roundToInt (100.0f * juce::jlimit (0.0f, 1.0f, 0.15f + 0.85f * fit));
    };

    for (auto& p : g.progressions)
    {
        if (p.minor != minor) continue;
        LibraryMatch m;
        m.progression = &p;
        m.hits = p.hits;
        m.tag = p.tag;
        m.minor = p.minor;
        score (m, p.chords);
        lib.push_back (std::move (m));
    }
    for (size_t f = 0; f < favourites.size(); ++f)
    {
        if (favourites[f].minor != minor || favourites[f].chords.empty()) continue;
        LibraryMatch m;
        m.favourite = (int) f;
        m.minor = minor;
        m.hits = 0;
        score (m, favourites[f].chords);
        lib.push_back (std::move (m));
    }
    std::stable_sort (lib.begin(), lib.end(), [] (auto& a, auto& b)
    {
        return a.percent != b.percent ? a.percent > b.percent : a.hits > b.hits;
    });
}

int Harmonizer::libraryFits() const
{
    int c = 0;
    for (auto& m : lib) if (m.percent >= 70) ++c;
    return c;
}

// ---------------------------------------------------------------------------------------------- acciones
void Harmonizer::choose (int i, const Chord& c)
{
    if (i < 0 || i >= numSlots()) return;
    pickedAt[keyOf (slots[(size_t) i].start)] = c;
    if (auto it = lockedAt.find (keyOf (slots[(size_t) i].start)); it != lockedAt.end()) it->second = c;
}

void Harmonizer::lock (int i, bool on)
{
    if (i < 0 || i >= numSlots()) return;
    const double k = keyOf (slots[(size_t) i].start);
    if (on) lockedAt[k] = chosenChords[(size_t) i];
    else lockedAt.erase (k);
}

void Harmonizer::clearChoices() { pickedAt.clear(); }

void Harmonizer::applyLibrary (int index)
{
    if (index < 0 || index >= (int) lib.size()) return;
    const auto& m = lib[(size_t) index];
    for (int i = 0; i < numSlots(); ++i)
    {
        if (locks[(size_t) i]) continue;
        const auto& rel = m.progression != nullptr ? m.progression->chords : favourites[(size_t) m.favourite].chords;
        const auto raw = transpose (rel[(size_t) i % rel.size()], curKey.tonic);
        pickedAt[keyOf (slots[(size_t) i].start)] = finish (raw, slots[(size_t) i], ladderOf (raw, curKey).level);
    }
}

void Harmonizer::moreLikeThis (int i)
{
    if (i < 0 || i >= numSlots()) return;
    const auto& c = chosenChords[(size_t) i];
    style = Style { ladderOf (c, curKey).level, colorfulness (c, curKey), brightnessOf (c) };
}

bool Harmonizer::surprise (int i, juce::Random& rnd)
{
    if (i < 0 || i >= numSlots() || cands[(size_t) i].size() < 2) return false;
    const auto& cs = cands[(size_t) i];
    float bestFit = 0;
    for (auto& c : cs) bestFit = juce::jmax (bestFit, c.fit);
    std::vector<std::pair<float, const Candidate*>> pool;
    for (auto& c : cs)
    {
        if (c.chord == chosenChords[(size_t) i]) continue;
        if (slots[(size_t) i].evidence > 0 && c.fit < 0.5f * bestFit) continue;
        pool.push_back ({ c.local, &c });
    }
    if (pool.empty()) return false;
    std::sort (pool.begin(), pool.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    pool.resize (juce::jmin ((size_t) 8, pool.size()));
    choose (i, pool[(size_t) rnd.nextInt ((int) pool.size())].second->chord);
    return true;
}

Favourite Harmonizer::favouriteFromCurrent() const
{
    Favourite f;
    f.minor = minorLike (curKey.mode);
    f.genre = set.genre;
    for (auto& c : chosenChords)
    {
        const auto rel = transpose (c, -curKey.tonic);
        if (f.chords.empty() || ! (f.chords.back() == rel) || f.chords.size() % 2 == 1) f.chords.push_back (rel);
        if (f.chords.size() >= 8) break;
    }
    return f;
}

// ---------------------------------------------------------------------------------------------- explicación
juce::String Harmonizer::explain (int i, bool en) const
{
    if (i < 0 || i >= numSlots()) return {};
    const auto& c = chosenChords[(size_t) i];
    const auto& sl = slots[(size_t) i];
    const bool flats = flatsFor (curKey);
    juce::StringArray parts;

    const SlotNote* main = nullptr;
    for (auto& n : sl.notes) if (main == nullptr || n.anchor || (! main->anchor && n.weight > main->weight)) main = &n;
    const auto sym = chordSymbolIn (c, curKey);
    if (main != nullptr)
    {
        const auto nn = noteName (main->midi, en, flatsForPc (curKey, main->midi));
        const int role = roleOf (c, main->midi);
        if (role >= 0) parts.add (en ? "YOUR " + nn + " IS THE " + roleName (role, true) + " OF " + sym
                                     : "TU " + nn + U (" ES LA ") + roleName (role, false) + " DE " + sym);
        else parts.add (en ? "YOUR " + nn + " PASSES OVER " + sym : "TU " + nn + " PASA SOBRE " + sym);
    }
    else parts.add (en ? "NO VOICE HERE: " + sym + " KEEPS THE FLOW" : U ("SIN VOZ AQUÍ: ") + sym + " SIGUE EL CAMINO");

    if (i > 0)
    {
        const auto& p = chosenChords[(size_t) i - 1];
        const auto ps = chordSymbolIn (p, curKey);
        juce::ignoreUnused (flats);
        if (p == c) parts.add (en ? "HOLDS" : "SE MANTIENE");
        else switch (pcOf (c.root - p.root))
        {
            case 0:  parts.add (en ? "SAME ROOT, NEW COLOR" : "MISMA FUNDAMENTAL, OTRO COLOR"); break;
            case 5:  parts.add (en ? "FALLS A 5TH FROM " + ps + ": THE STRONGEST MOVE" : U ("CAE UNA 5ª DESDE ") + ps + U (": EL ENLACE MÁS FUERTE")); break;
            case 7:  parts.add (en ? "RISES A 5TH FROM " + ps : U ("SUBE UNA 5ª DESDE ") + ps); break;
            case 1: case 2: case 10: case 11:
                     parts.add (en ? "STEPS FROM " + ps : "PASO POR GRADO DESDE " + ps); break;
            case 6:  parts.add (en ? "TRITONE LEAP FROM " + ps : "SALTO DE TRITONO DESDE " + ps); break;
            default: parts.add (en ? "SHARES NOTES WITH " + ps : "COMPARTE NOTAS CON " + ps); break;
        }
    }

    // función fuera del tono
    const auto lad = ladderOf (c, curKey);
    bool outside = false;
    for (int pc : Chord { c.root, c.quality, -1 }.pcs()) if (! inScale (curKey, pc)) outside = true;
    if (outside)
    {
        if (lad.family == Family::dominant && pcOf (c.root - curKey.tonic) != 7 && inScale (curKey, c.root + 5))
            parts.add (en ? "SECONDARY DOMINANT" : "DOMINANTE SECUNDARIA");
        else if (inScale ({ curKey.tonic, minorLike (curKey.mode) ? Mode::major : Mode::minor }, c.root))
            parts.add (en ? (minorLike (curKey.mode) ? "BORROWED FROM MAJOR" : "BORROWED FROM MINOR")
                          : (minorLike (curKey.mode) ? "PRESTADO DEL MAYOR" : "PRESTADO DEL MENOR"));
        else parts.add (en ? "OUTSIDE THE KEY" : "FUERA DEL TONO");
    }
    return parts.joinIntoString (U (" \xc2\xb7 "));
}
} // namespace hum
