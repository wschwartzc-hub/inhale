#include "Harmony.h"
#include <cmath>

// Voces: qué notas del acorde se tocan y en qué octava, con el menor movimiento posible de un acorde al otro
// (programación dinámica sobre todas las disposiciones que caben en el registro).
namespace hum
{
namespace
{
    struct Voicing
    {
        std::vector<int> notes;    // de grave a agudo
        float cost = 0;
    };

    // Clases de altura en orden de importancia: 3ª, 7ª / 6ª, tensión de arriba, fundamental, 5ª, resto.
    std::vector<int> priority (const Chord& c)
    {
        const auto& q = quality (c.quality);
        std::vector<std::pair<int, int>> ranked;     // (rango, pc)
        for (int iv : q.iv)
        {
            const int pc = pcOf (c.root + iv);
            int rank;
            switch (roleOf (c, pc))
            {
                case 3: case 2: case 4: rank = 0; break;
                case 7: case 6: rank = 1; break;
                case 13: rank = 2; break;
                case 11: rank = 3; break;
                case 9: rank = 4; break;
                case 0: rank = 5; break;
                case 5: rank = (iv == 6 || iv == 8) ? 1 : 6; break;     // 5ª alterada: importa
                default: rank = 7; break;
            }
            ranked.push_back ({ rank, pc });
        }
        std::stable_sort (ranked.begin(), ranked.end());
        std::vector<int> out;
        for (auto& r : ranked)
            if (std::find (out.begin(), out.end(), r.second) == out.end()) out.push_back (r.second);
        return out;
    }

    // Las n clases de altura que se tocan (con duplicaciones si el acorde tiene menos notas).
    std::vector<int> choosePcs (const Chord& c, int n, int mustHave)
    {
        auto pr = priority (c);
        std::vector<int> pcs;
        if (mustHave >= 0) pcs.push_back (pcOf (mustHave));
        for (int pc : pr)
            if ((int) pcs.size() < n && std::find (pcs.begin(), pcs.end(), pc) == pcs.end()) pcs.push_back (pc);
        // duplicaciones: fundamental, 5ª, 3ª
        const int dbl[] = { c.root, pcOf (c.root + 7), pr.empty() ? c.root : pr[0] };
        for (int k = 0; (int) pcs.size() < n; ++k) pcs.push_back (dbl[k % 3]);
        return pcs;
    }

    void enumerate (const std::vector<int>& pcs, size_t i, int lo, int hi, std::vector<int>& cur, std::vector<std::vector<int>>& out)
    {
        if (out.size() > 4000) return;
        if (i == pcs.size())
        {
            auto v = cur;
            std::sort (v.begin(), v.end());
            if (std::adjacent_find (v.begin(), v.end()) == v.end()) out.push_back (v);
            return;
        }
        for (int m = lo + pcOf (pcs[i] - lo); m <= hi; m += 12)
        {
            cur.push_back (m);
            enumerate (pcs, i + 1, lo, hi, cur, out);
            cur.pop_back();
        }
    }

    bool fitsSpread (const std::vector<int>& v, int spread, bool relaxed)
    {
        const int span = v.back() - v.front();
        int maxGap = 0;
        for (size_t k = 1; k < v.size(); ++k) maxGap = juce::jmax (maxGap, v[k] - v[k - 1]);
        const int n = (int) v.size();
        if (relaxed) return span <= 34;
        switch (spread)
        {
            case 0:  return span <= (n >= 5 ? 15 : 12) && maxGap <= 7;
            case 1:  return span >= (n <= 2 ? 7 : 10) && span <= 22 && maxGap <= 10;
            default: return span >= (n <= 2 ? 12 : 17) && span <= 31 && maxGap <= 14;
        }
    }

    float intrinsic (const std::vector<int>& v, const Chord& c, int centre, const std::vector<int>& sung)
    {
        float cost = 0;
        double mean = 0;
        for (int m : v) mean += m;
        mean /= (double) v.size();
        cost += 0.15f * (float) std::abs (mean - centre);
        const bool b9ok = juce::String (quality (c.quality).id) == "dom7b9";
        for (size_t a = 0; a < v.size(); ++a)
        {
            if (a + 1 < v.size())
            {
                const int gap = v[a + 1] - v[a];
                if (v[a] < 52 && gap < 4) cost += 2.0f;              // barro en el grave
                if (gap == 1) cost += 0.8f;                           // segunda menor pegada
            }
            for (size_t b = a + 1; b < v.size(); ++b)
                if (v[b] - v[a] == 13 && ! b9ok) cost += 1.5f;         // novena menor entre voces
        }
        for (int s : sung)
            if (std::find (v.begin(), v.end(), s) != v.end()) cost -= 0.6f;
        return cost;
    }

    float moveCost (const std::vector<int>& a, const std::vector<int>& b)
    {
        float c = 0;
        const size_t n = juce::jmin (a.size(), b.size());
        for (size_t k = 0; k < n; ++k)
            c += 0.35f * (float) std::abs (a[a.size() - n + k] - b[b.size() - n + k]);
        if (std::abs (a.back() - b.back()) > 7) c += 1.0f;           // la voz de arriba no salta mucho
        return c;
    }
}

void Harmonizer::voice()
{
    const int n = numSlots();
    voicings.assign ((size_t) n, {});
    basses.assign ((size_t) n, 36);
    if (n == 0) return;

    const auto* def = genre (set.genre).def;
    const int centre = juce::jlimit (40, 88, def->center + 12 * set.octave);
    const int nv = juce::jlimit (2, 5, set.voices);
    const int range[3][2] = { { 12, 14 }, { 15, 17 }, { 19, 22 } };
    const int sp = juce::jlimit (0, 2, set.spread);
    const int lo = centre - range[sp][0], hi = centre + range[sp][1];

    std::vector<std::vector<Voicing>> all ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const auto& c = chosenChords[(size_t) i];
        const auto& sl = slots[(size_t) i];
        int top = -1;
        if (set.mode == SingMode::top && sl.anchor >= 0)
        {
            top = sl.anchor + 12 * set.octave;
            while (top > hi + 5) top -= 12;
            while (top < lo + 7) top += 12;
            if (! c.contains (top)) top = -1;
        }
        std::vector<int> sung;
        if (set.mode == SingMode::layers)
            for (auto& nt : sl.notes) if (c.contains (nt.midi)) sung.push_back (nt.midi);

        const auto pcs = choosePcs (c, nv, top);
        std::vector<std::vector<int>> raw;
        std::vector<int> cur;
        enumerate (pcs, 0, lo, juce::jmax (hi, top), cur, raw);

        auto& vs = all[(size_t) i];
        for (int pass = 0; pass < 2 && vs.empty(); ++pass)
            for (auto& v : raw)
            {
                if (top >= 0 && v.back() != top) continue;
                if (! fitsSpread (v, sp, pass == 1)) continue;
                vs.push_back ({ v, intrinsic (v, c, centre, sung) });
            }
        if (vs.empty())
        {
            // último recurso: acorde cerrado sobre el centro
            std::vector<int> v;
            for (int pc : pcs) v.push_back (centre - 6 + pcOf (pc - (centre - 6)));
            std::sort (v.begin(), v.end());
            v.erase (std::unique (v.begin(), v.end()), v.end());
            vs.push_back ({ v, 0.0f });
        }
        std::sort (vs.begin(), vs.end(), [] (auto& a, auto& b) { return a.cost < b.cost; });
        if (vs.size() > 48) vs.resize (48);

        // bajo: la nota del bajo (o la fundamental) en el registro del género
        const int bpc = c.bassPc();
        basses[(size_t) i] = def->bassLow + pcOf (bpc - def->bassLow);
    }

    // camino de menor movimiento
    std::vector<std::vector<float>> acc ((size_t) n);
    std::vector<std::vector<int>> from ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const auto& vs = all[(size_t) i];
        acc[(size_t) i].assign (vs.size(), 1e9f);
        from[(size_t) i].assign (vs.size(), 0);
        for (size_t k = 0; k < vs.size(); ++k)
        {
            if (i == 0) { acc[0][k] = vs[k].cost; continue; }
            const auto& pv = all[(size_t) i - 1];
            for (size_t p = 0; p < pv.size(); ++p)
            {
                const float v = acc[(size_t) i - 1][p] + moveCost (pv[p].notes, vs[k].notes) + vs[k].cost;
                if (v < acc[(size_t) i][k]) { acc[(size_t) i][k] = v; from[(size_t) i][k] = (int) p; }
            }
        }
    }
    int k = (int) (std::min_element (acc.back().begin(), acc.back().end()) - acc.back().begin());
    for (int i = n - 1; i >= 0; --i)
    {
        voicings[(size_t) i] = all[(size_t) i][(size_t) k].notes;
        if (i > 0) k = from[(size_t) i][(size_t) k];
    }
}
} // namespace hum
