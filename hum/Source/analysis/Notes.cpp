#include "Notes.h"
#include <array>
#include <cmath>

namespace hum
{
namespace
{
    struct Segment
    {
        int first = 0, last = 0;   // cuadros (incluidos)
        int note = 60;
        int frames() const { return last - first + 1; }
    };

    // Afinación general: media circular de la parte fraccionaria en los cuadros estables. Con half > 0 la altura
    // se promedia en 2·half + 1 cuadros (180 ms = un ciclo de vibrato) para que el vibrato ancho no engañe.
    float globalTuning (const PitchTrack& tr, int half = 9)
    {
        const int n = tr.size();
        std::vector<float> sm ((size_t) n, 0.0f);
        for (int i = half; i + half < n; ++i)
        {
            double sum = 0;
            bool all = true;
            for (int k = i - half; k <= i + half && all; ++k)
            {
                all = tr.voiced (k) && std::abs (tr.midi[(size_t) k] - tr.midi[(size_t) i]) < 1.2f;
                sum += tr.midi[(size_t) k];
            }
            if (all) sm[(size_t) i] = (float) (sum / (2 * half + 1));
        }
        const float maxStep = half > 0 ? 0.04f : 0.08f;
        double s = 0, c = 0;
        int count = 0;
        for (int i = 1; i + 1 < n; ++i)
        {
            const float m = sm[(size_t) i];
            if (m <= 0 || sm[(size_t) i - 1] <= 0 || sm[(size_t) i + 1] <= 0 || tr.prob[(size_t) i] < 0.5f) continue;
            if (std::abs (m - sm[(size_t) i - 1]) > maxStep || std::abs (m - sm[(size_t) i + 1]) > maxStep) continue;
            const double a = juce::MathConstants<double>::twoPi * m;
            s += std::sin (a);
            c += std::cos (a);
            ++count;
        }
        if (count < 20 && half > 0) return globalTuning (tr, 0);           // notas cortas: sin promediar
        if (count < 20 || std::hypot (s, c) < 0.15 * count) return 0.0f;    // poca voz o afinación dispersa
        return (float) (std::atan2 (s, c) / juce::MathConstants<double>::twoPi);
    }
}

Transcription transcribe (const PitchTrack& tr, const NoteOptions& opt)
{
    Transcription out;
    const int n = tr.size();
    if (n == 0) return out;

    const float offset = globalTuning (tr);
    out.tuningCents = offset * 100.0f;
    std::vector<float> p ((size_t) n, 0.0f);
    for (int i = 0; i < n; ++i)
        if (tr.voiced (i)) p[(size_t) i] = tr.midi[(size_t) i] - offset;

    const int minFrames = juce::jmax (2, (int) std::lround (opt.minNote / PitchTrack::hopSec));
    const int scoopFrames = (int) std::lround (opt.maxScoop / PitchTrack::hopSec);
    float peakDb = -120.0f;
    for (int i = 0; i < n; ++i) if (tr.voiced (i)) peakDb = juce::jmax (peakDb, tr.db[(size_t) i]);

    std::vector<Segment> all;

    // ---------------------------------------------------------------- tramos con voz (huecos de hasta 20 ms se unen)
    int i = 0;
    while (i < n)
    {
        if (! tr.voiced (i)) { ++i; continue; }
        int first = i, last = i, gap = 0;
        for (int j = i + 1; j < n; ++j)
        {
            if (tr.voiced (j)) { last = j; gap = 0; }
            else if (++gap > 2) break;
        }
        i = last + 1;
        // los bordes con altura dudosa (la ventana aún no está llena de voz) no cuentan
        while (first < last && tr.prob[(size_t) first] < 0.25f) ++first;
        while (last > first && tr.prob[(size_t) last] < 0.25f) --last;
        if (last - first + 1 < juce::jmax (4, minFrames * 2 / 3)) continue;     // ruido o consonante suelta

        // ------------------------------------------------------------ Viterbi por semitonos con costo de cambio
        float lo = 200, hi = 0;
        for (int t = first; t <= last; ++t)
            if (p[(size_t) t] > 0) { lo = juce::jmin (lo, p[(size_t) t]); hi = juce::jmax (hi, p[(size_t) t]); }
        const int sLo = (int) std::floor (lo) - 1, sHi = (int) std::ceil (hi) + 1, ns = sHi - sLo + 1;
        const int len = last - first + 1;
        std::vector<float> cost ((size_t) ns), nextCost ((size_t) ns);
        std::vector<int> back ((size_t) (len * ns));

        auto local = [&] (int t, int s)
        {
            const float v = p[(size_t) t];
            if (v <= 0) return 0.0f;
            const float d = v - (float) s, w = 0.3f + 0.7f * tr.prob[(size_t) t];
            return w * juce::jmin (d * d, 2.0f);
        };

        for (int s = 0; s < ns; ++s) cost[(size_t) s] = local (first, sLo + s);
        for (int t = 1; t < len; ++t)
        {
            int bestPrev = 0;
            for (int s = 1; s < ns; ++s) if (cost[(size_t) s] < cost[(size_t) bestPrev]) bestPrev = s;
            for (int s = 0; s < ns; ++s)
            {
                const float keep = cost[(size_t) s], change = cost[(size_t) bestPrev] + opt.changePenalty;
                const bool k = keep <= change || bestPrev == s;
                nextCost[(size_t) s] = (k ? keep : change) + local (first + t, sLo + s);
                back[(size_t) (t * ns + s)] = k ? s : bestPrev;
            }
            std::swap (cost, nextCost);
        }
        std::vector<int> path ((size_t) len);
        int s = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin());
        for (int t = len - 1; t >= 0; --t)
        {
            path[(size_t) t] = sLo + s;
            if (t > 0) s = back[(size_t) (t * ns + s)];
        }

        std::vector<Segment> segs;
        for (int t = 0; t < len; ++t)
        {
            if (segs.empty() || segs.back().note != path[(size_t) t]) segs.push_back ({ first + t, first + t, path[(size_t) t] });
            else segs.back().last = first + t;
        }

        // ------------------------------------------------------------ notas demasiado cortas: al vecino más parecido
        auto mergeInto = [&] (size_t from, size_t to)
        {
            segs[to].first = juce::jmin (segs[to].first, segs[from].first);
            segs[to].last = juce::jmax (segs[to].last, segs[from].last);
            segs.erase (segs.begin() + (long) from);
        };
        for (bool changed = true; changed && segs.size() > 1;)
        {
            changed = false;
            size_t shortest = 0;
            for (size_t k = 1; k < segs.size(); ++k) if (segs[k].frames() < segs[shortest].frames()) shortest = k;
            if (segs[shortest].frames() >= minFrames) break;
            const bool hasPrev = shortest > 0, hasNext = shortest + 1 < segs.size();
            size_t target = hasPrev ? shortest - 1 : shortest + 1;
            if (hasPrev && hasNext)
            {
                const int dp = std::abs (segs[shortest - 1].note - segs[shortest].note);
                const int dn = std::abs (segs[shortest + 1].note - segs[shortest].note);
                target = dn < dp || (dn == dp && segs[shortest + 1].frames() > segs[shortest - 1].frames()) ? shortest + 1 : shortest - 1;
            }
            mergeInto (shortest, target);
            changed = true;
        }

        // ------------------------------------------------------------ entradas desde abajo / caídas al final
        auto meanPitch = [&] (int a, int b)
        {
            double sum = 0; int c = 0;
            for (int t = a; t <= b; ++t) if (p[(size_t) t] > 0) { sum += p[(size_t) t]; ++c; }
            return c > 0 ? (float) (sum / c) : 0.0f;
        };
        // un deslizamiento se mueve: hacia el último tercio avanza al menos 0.3 semitonos hacia target
        auto glidesTowards = [&] (const Segment& sg, int target)
        {
            const int q = juce::jmax (2, sg.frames() / 3);
            const float a0 = meanPitch (sg.first, sg.first + q - 1), a1 = meanPitch (sg.last - q + 1, sg.last);
            const float am = meanPitch (sg.first + q, juce::jmax (sg.first + q, sg.last - q));
            if (a0 <= 0 || a1 <= 0) return false;
            const float from = am > 0 ? (target > sg.note ? juce::jmin (a0, am) : juce::jmax (a0, am)) : a0;
            const float dir = target > sg.note ? 1.0f : -1.0f;
            if ((a1 - from) * dir >= 0.3f) return true;
            // o no tiene meseta (pocos cuadros cerca de su nota) y al final va hacia target
            int near = 0;
            for (int t = sg.first; t <= sg.last; ++t) if (std::abs (p[(size_t) t] - (float) sg.note) < 0.2f) ++near;
            return near * 10 < sg.frames() * 6 && am > 0 && (a1 - am) * dir > 0.1f;
        };
        // paso rápido por notas intermedias en un salto ligado: mitad para cada vecina
        for (size_t k = 1; k + 1 < segs.size();)
        {
            auto& prev = segs[k - 1];
            auto& a = segs[k];
            auto& b = segs[k + 1];
            const bool between = (a.note - prev.note) * (b.note - a.note) > 0;
            if (between && a.frames() <= juce::jmax (minFrames, 10) && glidesTowards (a, b.note)
                && prev.last + 1 == a.first && a.last + 1 == b.first)
            {
                const int midFrame = (a.first + a.last) / 2;
                prev.last = midFrame;
                b.first = midFrame + 1;
                segs.erase (segs.begin() + (long) k);
            }
            else
                ++k;
        }

        for (size_t k = 0; k + 1 < segs.size();)
        {
            const auto& a = segs[k];
            const auto& b = segs[k + 1];
            if (a.frames() <= scoopFrames && std::abs (a.note - b.note) <= 3 && b.frames() >= 2 * a.frames() && glidesTowards (a, b.note))
                mergeInto (k, k + 1);
            else
                ++k;
        }
        if (segs.size() > 1)
        {
            const auto& a = segs[segs.size() - 2];
            const auto& b = segs.back();
            // caída al final: se aleja de la nota anterior
            if (b.frames() <= scoopFrames && std::abs (a.note - b.note) <= 3 && a.frames() >= 2 * b.frames()
                && glidesTowards (b, b.note + (b.note - a.note) * 3))
                mergeInto (segs.size() - 1, segs.size() - 2);
        }

        // ------------------------------------------------------------ la misma nota cantada otra vez (bajón de energía)
        if (opt.splitRepeats)
        {
            for (size_t k = 0; k < segs.size(); ++k)
            {
                auto& sg = segs[k];
                for (int t = sg.first + minFrames; t <= sg.last - minFrames; ++t)
                {
                    const float here = tr.db[(size_t) t];
                    float before = -200, after = -200;
                    for (int u = juce::jmax (sg.first, t - 12); u < t; ++u) before = juce::jmax (before, tr.db[(size_t) u]);
                    for (int u = t + 1; u <= juce::jmin (sg.last, t + 10); ++u) after = juce::jmax (after, tr.db[(size_t) u]);
                    bool isMin = here <= tr.db[(size_t) t - 1] && here <= tr.db[(size_t) t + 1];
                    if (isMin && before - here >= 6.0f && after - here >= 6.0f)
                    {
                        Segment second { t + 1, sg.last, sg.note };
                        sg.last = t;
                        segs.insert (segs.begin() + (long) k + 1, second);
                        break;
                    }
                }
            }
        }

        all.insert (all.end(), segs.begin(), segs.end());
    }

    // ---------------------------------------------------------------- notas
    for (auto& sg : all)
    {
        SungNote nt;
        nt.start = juce::jmax (0.0, PitchTrack::timeOf (sg.first) - PitchTrack::hopSec * 0.5);
        nt.end = PitchTrack::timeOf (sg.last) + PitchTrack::hopSec * 0.5;
        nt.midi = sg.note;

        double sum = 0, sum2 = 0, w = 0, pr = 0, db = 0;
        int c = 0;
        for (int t = sg.first; t <= sg.last; ++t)
        {
            if (p[(size_t) t] <= 0) continue;
            const double d = p[(size_t) t] - (double) sg.note, wt = 0.2 + tr.prob[(size_t) t];
            sum += d * wt; sum2 += d * d * wt; w += wt;
            pr += tr.prob[(size_t) t];
            db += tr.db[(size_t) t];
            ++c;
        }
        if (c == 0) continue;
        const double mean = sum / w, sd = std::sqrt (juce::jmax (0.0, sum2 / w - mean * mean));
        nt.cents = (float) (mean * 100.0);
        const float stability = 1.0f - juce::jlimit (0.0f, 1.0f, (float) (sd - 0.15) / 0.5f);
        const float durF = juce::jlimit (0.3f, 1.0f, (float) (nt.length() / 0.15));
        nt.confidence = juce::jlimit (0.0f, 1.0f, (float) (pr / c) * stability * durF * 1.25f);
        const float meanDb = (float) (db / c);
        nt.velocity = juce::jlimit (0.15f, 1.0f, 0.3f + 0.7f * (meanDb - (peakDb - 30.0f)) / 30.0f);
        out.notes.push_back (nt);
    }
    return out;
}

// ---------------------------------------------------------------------------------------------- tonalidad
namespace
{
    // Perfiles de Krumhansl-Kessler y sus variantes modales.
    std::array<float, 12> profile (Mode m)
    {
        std::array<float, 12> maj { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        std::array<float, 12> min { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        switch (m)
        {
            case Mode::major:      return maj;
            case Mode::minor:      return min;
            case Mode::dorian:     std::swap (min[8], min[9]); return min;     // 6ª mayor
            case Mode::phrygian:   std::swap (min[1], min[2]); return min;     // 2ª menor
            case Mode::mixolydian: std::swap (maj[10], maj[11]); return maj;   // 7ª menor
            case Mode::lydian:     std::swap (maj[5], maj[6]); return maj;     // 4ª aumentada
        }
        return maj;
    }

    float correlation (const std::array<float, 12>& a, const std::array<float, 12>& b)
    {
        float ma = 0, mb = 0;
        for (int i = 0; i < 12; ++i) { ma += a[(size_t) i]; mb += b[(size_t) i]; }
        ma /= 12; mb /= 12;
        float num = 0, da = 0, db = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float x = a[(size_t) i] - ma, y = b[(size_t) i] - mb;
            num += x * y; da += x * x; db += y * y;
        }
        return da > 0 && db > 0 ? num / std::sqrt (da * db) : 0.0f;
    }
}

KeyResult findKey (const std::vector<SungNote>& notes, float minorPrior, bool allowModes)
{
    KeyResult r;
    std::array<float, 12> hist {};
    float total = 0;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& nt = notes[i];
        float w = std::pow ((float) juce::jmin (nt.length(), 2.0), 0.8f) * (0.4f + 0.6f * nt.confidence);
        if (i + 1 == notes.size()) w *= 1.8f;
        if (i == 0) w *= 1.2f;
        hist[(size_t) pcOf (nt.midi)] += w;
        total += w;
    }
    if (total <= 0)
    {
        r.ranking.push_back ({ r.key, 0.0f });
        return r;
    }

    int distinct = 0;
    for (float h : hist) if (h > total * 0.03f) ++distinct;

    for (int m = 0; m < numModes; ++m)
    {
        const auto mode = (Mode) m;
        if (! allowModes && mode != Mode::major && mode != Mode::minor) continue;
        const auto prof = profile (mode);
        float bias = mode == Mode::major || mode == Mode::minor ? 0.0f
                   : mode == Mode::dorian || mode == Mode::mixolydian ? -0.04f : -0.07f;
        bias += (minorLike (mode) ? 1.0f : -1.0f) * (minorPrior - 0.5f) * 0.06f;
        for (int tonic = 0; tonic < 12; ++tonic)
        {
            std::array<float, 12> rot {};
            for (int k = 0; k < 12; ++k) rot[(size_t) pcOf (tonic + k)] = prof[(size_t) k];
            r.ranking.push_back ({ { tonic, mode }, correlation (hist, rot) + bias });
        }
    }
    std::sort (r.ranking.begin(), r.ranking.end(), [] (auto& a, auto& b) { return a.score > b.score; });
    r.key = r.ranking[0].key;
    const float gap = r.ranking.size() > 1 ? r.ranking[0].score - r.ranking[1].score : 0.2f;
    r.confidence = juce::jlimit (0.0f, 1.0f, 0.5f * (r.ranking[0].score - 0.2f) / 0.6f + 0.5f * gap / 0.12f);
    if (distinct < 3) r.confidence *= 0.5f;
    return r;
}
} // namespace hum
