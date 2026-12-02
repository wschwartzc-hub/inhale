#include "SwellRenderer.h"
#include "Blocks.h"
#include <cmath>

namespace inhale
{
using namespace dsp;

RhythmSettings SwellSettings::rhythm() const
{
    RhythmSettings r;
    r.pattern = pattern;
    r.space = space;
    r.userL = userL;
    r.userR = userR;
    r.randomSeed = randomSeed;
    r.lengthSteps = lengthSteps();
    r.stutter = stutter;
    r.roll = roll;
    return r;
}

namespace
{
using Buf = std::vector<float>;

struct Ctx
{
    const SwellSettings& s;
    double sr;
    int L;                 // muestras del swell
    double stepS;          // muestras por 1/16
    Buf word;              // palabra en mono (con un pequeño fundido al final)
    Buf rev;               // palabra al revés
    Buf longWord;          // desde el inicio de la palabra, más largo (para el stutter)
    float sizeN, toneN, rateN, widthN;
    double toneLP, dampHz;
};

void normalise (Buf& l, Buf& r, float target = 1.0f)
{
    const float p = juce::jmax (peakOf (l.data(), (int) l.size()), peakOf (r.data(), (int) r.size()));
    if (p < 1.0e-9f) return;
    const float g = target / p;
    for (auto& v : l) v *= g;
    for (auto& v : r) v *= g;
}

// La técnica clásica: palabra al revés → reverb → al revés otra vez.
void reverseReverb (const Ctx& c, const Buf& input, const FdnReverb::Settings& st, Buf& outL, Buf& outR)
{
    const int total = (int) input.size() + c.L;
    Buf yL ((size_t) total), yR ((size_t) total);
    FdnReverb fdn;
    fdn.prepare (c.sr, st);
    fdn.process (input.data(), (int) input.size(), yL.data(), yR.data(), total);
    outL.assign ((size_t) c.L, 0.0f);
    outR.assign ((size_t) c.L, 0.0f);
    for (int m = 0; m < c.L; ++m)
    {
        outL[(size_t) m] = yL[(size_t) (total - 1 - m)];
        outR[(size_t) m] = yR[(size_t) (total - 1 - m)];
    }
}

FdnReverb::Settings verb (const Ctx& c, double rtFactorLo, double rtFactorHi, float roomLo, float roomHi,
                          float mod = 0.15f, float diffusion = 0.7f, float dampMul = 1.0f)
{
    FdnReverb::Settings st;
    const double lenSec = c.L / c.sr;
    st.rt60 = juce::jmax (0.35, lenSec * (rtFactorLo + (rtFactorHi - rtFactorLo) * c.sizeN));
    st.roomScale = lerp (roomLo, roomHi, c.sizeN);
    st.dampHz = (float) juce::jlimit (800.0, c.sr * 0.45, c.dampHz * dampMul);
    st.modulation = mod;
    st.diffusion = diffusion;
    st.seed = (juce::uint32) (c.s.mode * 31 + 7);
    return st;
}

// Golpes regulares hacia atrás desde la palabra (para ECO / DUB / GATE en SUAVE)
std::vector<Hit> regularHits (const Ctx& c, double fb)
{
    std::vector<Hit> hits;
    const double divSteps = rateDivisionBeats (c.s.rate) * 4.0;
    const double len = c.s.lengthSteps();
    for (int j = 1; j < 256; ++j)
    {
        const double st = len - j * divSteps;
        if (st < -1e-9) break;
        Hit h;
        h.step = st;
        h.level = (float) std::pow (fb, j - 1);
        h.lane = c.s.space == spacePingPong ? (j % 2) : -1;
        hits.push_back (h);
    }
    if (hits.empty())                         // la división es más larga que el swell: un golpe al principio
    {
        Hit h;
        h.lane = -1;
        hits.push_back (h);
    }
    std::reverse (hits.begin(), hits.end());
    for (size_t i = 0; i < hits.size(); ++i) hits[i].parent = (int) i;
    return hits;
}

void laneGains (int lane, float& gl, float& gr)
{
    gl = gr = 1.0f;
    if (lane == 0) gr = 0.1f;
    if (lane == 1) gl = 0.1f;
}

// ECO y DUB: copias de la palabra antes de la palabra, cada vez más fuertes
void echoHits (const Ctx& c, const std::vector<Hit>& hits, bool dub, Buf& outL, Buf& outR)
{
    outL.assign ((size_t) c.L, 0.0f);
    outR.assign ((size_t) c.L, 0.0f);
    const int wl = (int) c.word.size();
    for (size_t i = 0; i < hits.size(); ++i)
    {
        const auto& h = hits[i];
        const int t = (int) std::round (h.step * c.stepS);
        if (t >= c.L) continue;
        const int next = i + 1 < hits.size() ? (int) std::round (hits[i + 1].step * c.stepS) : c.L;
        const int copyLen = juce::jmin (wl, juce::jmax (next - t, (int) (0.05 * c.sr)) + (int) (0.02 * c.sr), c.L - t);
        if (copyLen <= 8) continue;

        const float u = (float) t / (float) c.L;
        Biquad lp, bp;
        float drive = 1.0f;
        if (dub)
        {
            lp.set (Biquad::lowPass, c.sr, lerp (1100.0f, (float) juce::jmin (c.toneLP, 5200.0), std::pow (u, 0.8f)), 0.8);
            bp.set (Biquad::highPass, c.sr, lerp (420.0f, 160.0f, u), 0.7);
            drive = lerp (2.6f, 1.4f, u);
        }
        else
        {
            lp.set (Biquad::lowPass, c.sr, lerp (900.0f, (float) juce::jmin (c.toneLP, c.sr * 0.45), std::pow (u, 0.6f)), 0.7);
            bp.set (Biquad::highPass, c.sr, 60.0, 0.7);
        }

        float gl, gr;
        laneGains (h.lane, gl, gr);
        const int fade = juce::jmax (16, copyLen / 6);
        for (int k = 0; k < copyLen; ++k)
        {
            float v = c.word[(size_t) k];
            v = bp.process (lp.process (v));
            if (dub) v = std::tanh (drive * v) / std::tanh (drive);
            const float env = k > copyLen - fade ? (float) (copyLen - k) / (float) fade : 1.0f;
            v *= env * h.level;
            outL[(size_t) (t + k)] += v * gl;
            outR[(size_t) (t + k)] += v * gr;
        }
    }
}

// Aplana la envolvente de la cama para que los golpes tempranos también se oigan
void flatten (const Ctx& c, Buf& l, Buf& r)
{
    const int win = juce::jmax (32, (int) (0.02 * c.sr));
    Buf env ((size_t) c.L);
    double acc = 0;
    for (int m = 0; m < c.L; ++m)
    {
        const double v = 0.5 * ((double) l[(size_t) m] * l[(size_t) m] + (double) r[(size_t) m] * r[(size_t) m]);
        acc += v;
        if (m >= win) acc -= 0.5 * ((double) l[(size_t) (m - win)] * l[(size_t) (m - win)] + (double) r[(size_t) (m - win)] * r[(size_t) (m - win)]);
        env[(size_t) m] = (float) std::sqrt (juce::jmax (0.0, acc) / win);
    }
    float mx = 0;
    for (auto e : env) mx = juce::jmax (mx, e);
    if (mx <= 0) return;
    for (int m = 0; m < c.L; ++m)
    {
        // la envolvente está retrasada media ventana; usamos la de un poco más adelante
        const float e = env[(size_t) juce::jmin (c.L - 1, m + win / 2)];
        const float g = juce::jmin (16.0f, mx / juce::jmax (e, mx * 0.0625f));
        l[(size_t) m] *= g;
        r[(size_t) m] *= g;
    }
}

// Corta la cama siguiendo el ritmo: cada golpe es una pequeña aspiración (o un gate cuadrado)
void gateToHits (const Ctx& c, const std::vector<Hit>& hits, bool square, Buf& l, Buf& r)
{
    flatten (c, l, r);
    Buf gl ((size_t) c.L), gr ((size_t) c.L);
    for (int m = 0; m < c.L; ++m)
    {
        const float u = (float) m / (float) c.L;
        gl[(size_t) m] = gr[(size_t) m] = square ? 0.0f : 0.02f + 0.1f * std::pow (u, 2.2f);
    }
    const int att = juce::jmax (8, (int) (0.003 * c.sr));
    for (size_t i = 0; i < hits.size(); ++i)
    {
        const auto& h = hits[i];
        const double t = h.step * c.stepS;
        const double next = i + 1 < hits.size() ? hits[i + 1].step * c.stepS : (double) c.L;
        const bool last = i + 1 == hits.size();
        // el último gate queda abierto hasta la palabra
        const double len = square ? (last ? (double) c.L - t : (next - t) * 0.62)
                                  : juce::jmin (next - t, 2.8 * c.stepS) * 0.9;
        if (len < 8) continue;
        float al, ar;
        laneGains (h.lane, al, ar);
        const int a = (int) t, b = juce::jmin (c.L, (int) (t + len));
        for (int m = juce::jmax (0, a); m < b; ++m)
        {
            const float v = (float) ((m - t) / len);
            float e;
            if (square) e = juce::jmin (1.0f, (float) (m - a) / att) * juce::jmin (1.0f, (float) (b - m) / att);
            else        e = std::pow (v, 1.5f) * (v > 0.95f ? (1.0f - v) / 0.05f : 1.0f);
            e *= h.level;
            gl[(size_t) m] = juce::jmax (gl[(size_t) m], e * al);
            gr[(size_t) m] = juce::jmax (gr[(size_t) m], e * ar);
        }
    }
    for (int m = 0; m < c.L; ++m) { l[(size_t) m] *= gl[(size_t) m]; r[(size_t) m] *= gr[(size_t) m]; }
}

void applyWidth (const Ctx& c, Buf& l, Buf& r)
{
    if (c.s.space == spaceMono)
    {
        for (int m = 0; m < c.L; ++m) l[(size_t) m] = r[(size_t) m] = 0.5f * (l[(size_t) m] + r[(size_t) m]);
        return;
    }
    const float w = c.widthN * 1.5f;
    for (int m = 0; m < c.L; ++m)
    {
        const float mid = 0.5f * (l[(size_t) m] + r[(size_t) m]), side = 0.5f * (l[(size_t) m] - r[(size_t) m]) * w;
        l[(size_t) m] = mid + side;
        r[(size_t) m] = mid - side;
    }
}

// Ping-pong en un swell continuo: un paneo que va y viene cada corchea, alineado a la palabra
void autoPan (const Ctx& c, Buf& l, Buf& r)
{
    const double eighth = 2.0 * c.stepS;
    for (int m = 0; m < c.L; ++m)
    {
        const double p = 0.85 * std::sin (juce::MathConstants<double>::pi * (c.L - m) / eighth);
        const double ang = (p + 1.0) * juce::MathConstants<double>::pi * 0.25;
        const float mono = 0.5f * (l[(size_t) m] + r[(size_t) m]);
        l[(size_t) m] = mono * (float) (std::cos (ang) * 1.41421356);
        r[(size_t) m] = mono * (float) (std::sin (ang) * 1.41421356);
    }
}

// ----------------------------------------------------------------------------------- modos
void modeGrainBed (const Ctx& c, Buf& l, Buf& r)
{
    l.assign ((size_t) c.L, 0.0f);
    r.assign ((size_t) c.L, 0.0f);
    juce::Random rnd ((juce::int64) c.s.randomSeed * 31 + 977);
    const int G = juce::jmax (64, (int) (lerp (0.025f, 0.22f, c.sizeN) * c.sr));
    const double density = lerp (14.0f, 120.0f, c.rateN);          // granos por segundo al final
    const int wl = (int) c.word.size();
    double t = 0;
    while (t < c.L)
    {
        const float u = (float) (t / c.L);
        const double gap = c.sr / (density * (0.06 + 0.94 * std::pow (u, 1.6))) * (0.5 + rnd.nextDouble());
        const int start = (int) t;
        t += juce::jmax (8.0, gap);

        const int len = juce::jmin (G, c.L - start);
        if (len < 16) continue;
        const double srcPos = rnd.nextDouble() * juce::jmax (1, wl - G);
        const bool backwards = rnd.nextFloat() < 0.5f;
        double semis = (rnd.nextFloat() - 0.5f) * 0.6f;
        if (rnd.nextFloat() < 0.12f * u) semis += 12.0;
        const double speed = std::pow (2.0, semis / 12.0) * (backwards ? -1.0 : 1.0);
        const float pan = (rnd.nextFloat() * 2.0f - 1.0f) * c.widthN;
        const float amp = (0.15f + 0.85f * std::pow (u, 1.8f)) * (0.6f + 0.4f * rnd.nextFloat());
        const float gL = std::sqrt (0.5f * (1.0f - pan)), gR = std::sqrt (0.5f * (1.0f + pan));
        for (int k = 0; k < len; ++k)
        {
            const double pos = backwards ? srcPos + G + k * speed : srcPos + k * speed;
            const float v = readCubic (c.word.data(), wl, pos) * hann ((float) k / (float) G) * amp;
            l[(size_t) (start + k)] += v * gL;
            r[(size_t) (start + k)] += v * gR;
        }
    }
    // un poco de reverb en reversa para que los granos se peguen
    Buf wl2, wr2;
    reverseReverb (c, c.rev, verb (c, 0.5, 0.9, 0.5f, 0.9f), wl2, wr2);
    normalise (l, r);
    normalise (wl2, wr2, 0.55f);
    for (int m = 0; m < c.L; ++m) { l[(size_t) m] += wl2[(size_t) m]; r[(size_t) m] += wr2[(size_t) m]; }
}

void wowFlutter (const Ctx& c, Buf& x)
{
    const Buf src = x;
    const double depth = lerp (0.6f, 7.0f, c.rateN) * 0.001 * c.sr;
    const double speed = lerp (0.35f, 1.4f, c.rateN);
    const double flDepth = 0.00015 * c.sr;
    for (int m = 0; m < c.L; ++m)
    {
        const double tsec = m / c.sr;
        const double d = depth * (0.5 + 0.5 * std::sin (twoPi * speed * tsec))
                       + flDepth * (0.5 + 0.5 * std::sin (twoPi * 6.3 * tsec + 1.0)) + 2.0;
        x[(size_t) m] = readCubic (src.data(), c.L, m - d);
    }
}

void sweepFilter (const Ctx& c, Buf& x, Biquad::Type type, double f0, double f1, double curve, double q)
{
    Biquad bq;
    for (int m = 0; m < c.L; ++m)
    {
        if ((m & 31) == 0)
        {
            const double u = std::pow ((double) m / c.L, curve);
            bq.set (type, c.sr, f0 * std::pow (f1 / f0, u), q);
        }
        x[(size_t) m] = bq.process (x[(size_t) m]);
    }
}

void riserPitch (const Ctx& c, Buf& x)
{
    const Buf src = x;
    const double range = lerp (0.0f, 24.0f, c.rateN);
    double pos = c.L - 1;
    for (int m = c.L - 1; m >= 0; --m)
    {
        x[(size_t) m] = readCubic (src.data(), c.L, pos);
        const double u = (double) m / c.L;
        const double semis = -range * std::pow (1.0 - u, 1.3);
        pos -= std::pow (2.0, semis / 12.0);
    }
}

void noiseRiser (const Ctx& c, Buf& l, Buf& r, float level)
{
    juce::Random rnd (4242);
    Buf nl ((size_t) c.L), nr ((size_t) c.L);
    for (int m = 0; m < c.L; ++m) { nl[(size_t) m] = rnd.nextFloat() * 2 - 1; nr[(size_t) m] = rnd.nextFloat() * 2 - 1; }
    sweepFilter (c, nl, Biquad::bandPass, 300.0, 9000.0, 1.5, 1.2);
    sweepFilter (c, nr, Biquad::bandPass, 320.0, 9500.0, 1.5, 1.2);
    normalise (nl, nr);
    for (int m = 0; m < c.L; ++m)
    {
        const float e = level * std::pow ((float) m / c.L, 2.2f);
        l[(size_t) m] += nl[(size_t) m] * e;
        r[(size_t) m] += nr[(size_t) m] * e;
    }
}

void lofi (const Ctx& c, Buf& x)
{
    Biquad hp, lp;
    hp.set (Biquad::highPass, c.sr, 380.0, 0.8);
    lp.set (Biquad::lowPass, c.sr, 3600.0, 0.8);
    const float bits = lerp (12.0f, 3.5f, c.rateN);
    const float q = 2.0f / std::pow (2.0f, bits);
    const int hold = 1 + juce::roundToInt (c.rateN * 9.0f);
    float held = 0;
    for (int m = 0; m < c.L; ++m)
    {
        float v = lp.process (hp.process (x[(size_t) m]));
        if (m % hold == 0) held = v;
        v = std::round (held / q) * q;
        x[(size_t) m] = std::tanh (1.5f * v);
    }
}

// --------------------------------------------------------------------------------- stutter
void stutter (const Ctx& c, const Buf& bedL, const Buf& bedR, std::vector<Hit>& hitsOut, Buf& sl, Buf& sr)
{
    sl.assign ((size_t) c.L, 0.0f);
    sr.assign ((size_t) c.L, 0.0f);
    auto hits = computeHits (c.s.rhythm());
    hitsOut = hits;
    if (hits.empty()) return;

    const double sliceLen = sliceBeats (c.s.slice) * 60.0 / c.s.bpm * c.sr;
    const float gateFrac = lerp (0.15f, 1.0f, c.s.gate / 10.0f);
    const int att = juce::jmax (8, (int) (0.001 * c.sr));
    const int lw = (int) c.longWord.size();
    const float wordPk = juce::jmax (1.0e-6f, peakOf (c.longWord.data(), lw));
    const float bedPk = juce::jmax (1.0e-6f, juce::jmax (peakOf (bedL.data(), c.L), peakOf (bedR.data(), c.L)));

    for (size_t i = 0; i < hits.size(); ++i)
    {
        const auto& h = hits[i];
        const int t = (int) std::round (h.step * c.stepS);
        if (t >= c.L) continue;
        const int next = i + 1 < hits.size() ? (int) std::round (hits[i + 1].step * c.stepS) : c.L;
        const int playLen = juce::jmin ((int) (juce::jmin (sliceLen, (double) (next - t)) * gateFrac), c.L - t);
        if (playLen < 16) continue;

        // de dónde sale el corte de SWELL: el inicio del golpe padre (las subdivisiones lo repiten)
        int parentStart = t;
        for (size_t k = 0; k < hits.size(); ++k)
            if (hits[k].parent == h.parent) { parentStart = (int) std::round (hits[k].step * c.stepS); break; }

        const float u = (float) t / (float) c.L;
        const double speed = std::pow (2.0, c.s.pitch * (1.0 - u) / 12.0);   // llega afinado a la palabra
        const float lvl = 0.3f + 0.7f * std::pow (u, 1.3f);
        float gl, gr;
        laneGains (h.lane, gl, gr);
        const int rel = juce::jmax (att, juce::jmin ((int) (0.004 * c.sr), playLen / 4));

        for (int k = 0; k < playLen; ++k)
        {
            const float env = juce::jmin (1.0f, (float) k / att) * juce::jmin (1.0f, (float) (playLen - k) / rel) * lvl;
            const double pos = k * speed;
            float vl = 0, vr = 0;
            if (c.s.source != srcSwell)
            {
                const float w = readCubic (c.longWord.data(), lw, pos) / wordPk;
                const float mixW = c.s.source == srcBoth ? 0.6f : 1.0f;
                vl += w * mixW; vr += w * mixW;
            }
            if (c.s.source != srcWord)
            {
                const double p = parentStart + pos;
                const float mixS = c.s.source == srcBoth ? 0.6f : 1.0f;
                vl += readCubic (bedL.data(), c.L, p) / bedPk * mixS;
                vr += readCubic (bedR.data(), c.L, p) / bedPk * mixS;
            }
            sl[(size_t) (t + k)] += vl * env * gl;
            sr[(size_t) (t + k)] += vr * env * gr;
        }
    }
}
} // namespace

// =============================================================================================
Swell renderSwell (const Take& take, int wi, const SwellSettings& s)
{
    Swell out;
    out.sampleRate = take.sampleRate;
    out.wordIndex = wi;
    if (wi < 0 || wi >= (int) take.words.size() || take.length() < 16) return out;

    const double sr = take.sampleRate;
    const int L = juce::jmax (64, (int) std::round (s.lengthSeconds() * sr));
    const juce::int64 onset = take.words[(size_t) wi].start;
    const juce::int64 wend = take.wordEnd (wi);
    out.onset = onset;
    out.stepSamples = s.stepSeconds() * sr;

    Ctx c { s, sr, L, out.stepSamples, {}, {}, {}, s.size / 10.0f, s.tone / 10.0f, s.rate / 10.0f, s.width / 10.0f, 0, 0 };
    c.toneLP = juce::jmin (1200.0 * std::pow (2.0, c.toneN * 6.2), sr * 0.45);
    c.dampHz = 1500.0 * std::pow (2.0, c.toneN * 3.6);

    // palabra en mono
    auto mono = [&] (juce::int64 i)
    {
        if (i < 0 || i >= take.length()) return 0.0f;
        return 0.5f * (take.audio.getSample (0, (int) i) + take.audio.getSample (1, (int) i));
    };
    const int wl = (int) juce::jmax ((juce::int64) 32, wend - onset);
    c.word.resize ((size_t) wl);
    for (int i = 0; i < wl; ++i) c.word[(size_t) i] = mono (onset + i);
    const int fo = juce::jmin (wl / 3, (int) (0.008 * sr));
    for (int i = 0; i < fo; ++i) c.word[(size_t) (wl - 1 - i)] *= (float) i / (float) fo;
    c.rev.assign (c.word.rbegin(), c.word.rend());

    const int longLen = juce::jmax (wl, (int) (juce::jmin (1.2, sliceBeats (0) * 60.0 / s.bpm) * sr) + 16);
    c.longWord.resize ((size_t) longLen);
    for (int i = 0; i < longLen; ++i) c.longWord[(size_t) i] = mono (onset + i);

    const float wordPeak = juce::jmax (0.02f, peakOf (c.word.data(), wl));

    // golpes del patrón (sin el ROLL del stutter)
    auto rs = s.rhythm();
    rs.stutter = false;
    const auto patternHits = computeHits (rs);
    out.hits = patternHits;

    Buf l, r;
    bool hitBased = false;

    switch (s.mode)
    {
        case modeEcho:
        case modeDub:
        {
            hitBased = true;
            const bool dub = s.mode == modeDub;
            const double fb = lerp (0.45f, 0.88f, c.sizeN);
            auto hits = patternHits.empty() ? regularHits (c, fb) : patternHits;
            out.hits = hits;
            echoHits (c, hits, dub, l, r);
            normalise (l, r);
            if (dub)
            {
                // resorte: reverb corta y oscura sobre los ecos
                Buf m ((size_t) L);
                for (int i = 0; i < L; ++i) m[(size_t) i] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
                FdnReverb::Settings st;
                st.rt60 = 1.4; st.roomScale = 0.45f; st.dampHz = 2600.0f; st.modulation = 0.3f; st.diffusion = 0.85f; st.seed = 9;
                FdnReverb fdn;
                fdn.prepare (sr, st);
                Buf vl ((size_t) L), vr ((size_t) L);
                fdn.process (m.data(), L, vl.data(), vr.data(), L);
                normalise (vl, vr, 0.45f);
                for (int i = 0; i < L; ++i) { l[(size_t) i] += vl[(size_t) i]; r[(size_t) i] += vr[(size_t) i]; }
            }
            else
            {
                Buf vl, vr;
                reverseReverb (c, c.rev, verb (c, 0.4, 0.8, 0.5f, 0.8f), vl, vr);
                normalise (vl, vr, 0.12f + 0.3f * c.sizeN);
                for (int i = 0; i < L; ++i) { l[(size_t) i] += vl[(size_t) i]; r[(size_t) i] += vr[(size_t) i]; }
            }
            applyWidth (c, l, r);
            break;
        }

        case modeShimmer:
        {
            Buf oct ((size_t) wl);
            pitchShift (c.rev.data(), wl, oct.data(), 12.0, sr);
            Buf in ((size_t) wl);
            for (int i = 0; i < wl; ++i) in[(size_t) i] = 0.45f * c.rev[(size_t) i] + 1.0f * oct[(size_t) i];
            reverseReverb (c, in, verb (c, 0.7, 2.0, 0.9f, 1.5f, 0.55f, 0.8f, 1.4f), l, r);
            break;
        }

        case modeTape:
            reverseReverb (c, c.rev, verb (c, 0.4, 1.3, 0.5f, 1.1f), l, r);
            wowFlutter (c, l);
            wowFlutter (c, r);
            normalise (l, r);
            for (int i = 0; i < L; ++i)
            {
                l[(size_t) i] = std::tanh (1.8f * l[(size_t) i]) / std::tanh (1.8f);
                r[(size_t) i] = std::tanh (1.8f * r[(size_t) i]) / std::tanh (1.8f);
            }
            sweepFilter (c, l, Biquad::lowPass, 9000.0, 9000.0, 1.0, 0.7);
            sweepFilter (c, r, Biquad::lowPass, 9000.0, 9000.0, 1.0, 0.7);
            break;

        case modeGrain:
            modeGrainBed (c, l, r);
            break;

        case modeVacuum:
        {
            reverseReverb (c, c.rev, verb (c, 0.35, 1.0, 0.4f, 0.9f, 0.1f, 0.8f), l, r);
            const double top = juce::jmin (c.toneLP, sr * 0.45);
            for (auto* ch : { &l, &r })
            {
                sweepFilter (c, *ch, Biquad::lowPass, 160.0, top, 1.6, 0.9);
                sweepFilter (c, *ch, Biquad::highPass, 700.0, 40.0, 1.0, 0.7);
                for (int i = 0; i < L; ++i) (*ch)[(size_t) i] *= std::pow ((float) i / L, 1.8f);
            }
            break;
        }

        case modeGate:
            reverseReverb (c, c.rev, verb (c, 0.6, 1.6, 0.6f, 1.2f), l, r);
            break;

        case modeReverse:
        {
            reverseReverb (c, c.rev, verb (c, 0.3, 1.2, 0.5f, 1.1f), l, r);
            normalise (l, r, 0.15f + 0.45f * c.sizeN);
            const int n = juce::jmin (L, wl);
            const int fadeIn = juce::jmax (16, n / 12);
            Buf rv ((size_t) L, 0.0f);
            for (int k = 0; k < n; ++k) rv[(size_t) (L - 1 - k)] = c.word[(size_t) k];
            for (int k = 0; k < fadeIn; ++k) rv[(size_t) (L - n + k)] *= (float) k / (float) fadeIn;
            const float pk = juce::jmax (1.0e-6f, peakOf (rv.data(), L));
            for (int i = 0; i < L; ++i) { l[(size_t) i] += rv[(size_t) i] / pk; r[(size_t) i] += rv[(size_t) i] / pk; }
            break;
        }

        case modeCloud:
        {
            // la palabra se embarra con ecos muy cercanos antes de entrar a una reverb enorme
            juce::Random rnd (1234);
            const int smear = (int) (0.12 * sr);
            Buf in ((size_t) (wl + smear), 0.0f);
            for (int j = 0; j < 8; ++j)
            {
                const int d = rnd.nextInt (smear);
                const float g = 0.4f + 0.6f * rnd.nextFloat();
                for (int i = 0; i < wl; ++i) in[(size_t) (i + d)] += c.rev[(size_t) i] * g * 0.3f;
            }
            reverseReverb (c, in, verb (c, 1.0, 2.6, 1.0f, 1.7f, lerp (0.4f, 1.0f, c.rateN), 0.9f, 0.75f), l, r);
            break;
        }

        case modeRiser:
            reverseReverb (c, c.rev, verb (c, 0.5, 1.5, 0.6f, 1.2f), l, r);
            riserPitch (c, l);
            riserPitch (c, r);
            normalise (l, r);
            noiseRiser (c, l, r, 0.3f);
            break;

        case modeLofi:
            reverseReverb (c, c.rev, verb (c, 0.5, 1.4, 0.5f, 1.1f), l, r);
            normalise (l, r);
            lofi (c, l);
            lofi (c, r);
            break;

        case modeClassic:
        default:
            reverseReverb (c, c.rev, verb (c, 0.45, 1.7, 0.5f, 1.4f), l, r);
            break;
    }

    if (! hitBased)
    {
        normalise (l, r);
        applyWidth (c, l, r);
        if (s.mode == modeGate)
        {
            auto hits = patternHits.empty() ? regularHits (c, 1.0) : patternHits;
            if (patternHits.empty())
                for (size_t i = 0; i < hits.size(); ++i)
                    hits[i].level = (float) (0.36 + 0.64 * std::pow ((hits[i].step + 1.0) / (s.lengthSteps() + 1.0), 1.15));
            out.hits = hits;
            gateToHits (c, hits, true, l, r);
        }
        else if (! patternHits.empty())
        {
            gateToHits (c, patternHits, false, l, r);
        }
        else if (s.space == spacePingPong)
        {
            autoPan (c, l, r);
        }
    }
    normalise (l, r);

    // stutter: cortes de la palabra (o del swell) que se repiten y se aceleran hacia la palabra
    if (s.stutter)
    {
        Buf sl, sr2;
        std::vector<Hit> sh;
        stutter (c, l, r, sh, sl, sr2);
        if (! sh.empty())
        {
            out.hits = sh;
            normalise (sl, sr2);
            const float duck = s.source == srcSwell ? 0.25f : 0.45f;
            for (int i = 0; i < L; ++i)
            {
                l[(size_t) i] = l[(size_t) i] * duck + sl[(size_t) i];
                r[(size_t) i] = r[(size_t) i] * duck + sr2[(size_t) i];
            }
        }
    }

    // color final (TONE) y limpieza
    {
        Biquad lpL, lpR, hpL, hpR;
        const bool useLp = c.toneLP < sr * 0.44;
        lpL.set (Biquad::lowPass, sr, c.toneLP, 0.6);  lpR = lpL;
        hpL.set (Biquad::highPass, sr, 40.0, 0.7);     hpR = hpL;
        for (int i = 0; i < L; ++i)
        {
            float a = hpL.process (l[(size_t) i]), b = hpR.process (r[(size_t) i]);
            if (useLp) { a = lpL.process (a); b = lpR.process (b); }
            l[(size_t) i] = a; r[(size_t) i] = b;
        }
    }

    // fundidos: entra desde el silencio y se corta limpio justo donde empieza la palabra
    const int fadeIn = juce::jmin (L / 4, (int) (0.01 * sr));
    const int fadeOut = juce::jmin (L / 8, (int) (0.0015 * sr));
    for (int i = 0; i < fadeIn; ++i)  { const float g = (float) i / fadeIn;  l[(size_t) i] *= g; r[(size_t) i] *= g; }
    for (int i = 0; i < fadeOut; ++i) { const float g = (float) i / fadeOut; l[(size_t) (L - 1 - i)] *= g; r[(size_t) (L - 1 - i)] *= g; }

    // mismo pico que la palabra (un poco más bajo)
    normalise (l, r, 0.89f * wordPeak);
    for (int i = 0; i < L; ++i)
    {
        if (! std::isfinite (l[(size_t) i])) l[(size_t) i] = 0.0f;
        if (! std::isfinite (r[(size_t) i])) r[(size_t) i] = 0.0f;
        l[(size_t) i] = juce::jlimit (-1.0f, 1.0f, l[(size_t) i]);
        r[(size_t) i] = juce::jlimit (-1.0f, 1.0f, r[(size_t) i]);
    }

    out.audio.setSize (2, L);
    out.audio.copyFrom (0, 0, l.data(), L);
    out.audio.copyFrom (1, 0, r.data(), L);
    return out;
}
} // namespace inhale
