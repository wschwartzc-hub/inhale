#include "Blocks.h"

namespace inhale::dsp
{
float readCubic (const float* x, int len, double pos)
{
    if (pos < -1.0 || pos >= (double) len) return 0.0f;
    const int i = (int) std::floor (pos);
    const float t = (float) (pos - i);
    auto at = [&] (int k) { return (k >= 0 && k < len) ? x[k] : 0.0f; };
    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

void Biquad::set (Type t, double sr, double freq, double q)
{
    freq = juce::jlimit (10.0, sr * 0.45, freq);
    const double w = twoPi * freq / sr, cw = std::cos (w), sw = std::sin (w);
    const double alpha = sw / (2.0 * juce::jmax (0.05, q));
    double B0, B1, B2, A0 = 1.0 + alpha, A1 = -2.0 * cw, A2 = 1.0 - alpha;
    switch (t)
    {
        case lowPass:  B0 = (1.0 - cw) * 0.5; B1 = 1.0 - cw;    B2 = B0; break;
        case highPass: B0 = (1.0 + cw) * 0.5; B1 = -(1.0 + cw); B2 = B0; break;
        case bandPass: B0 = alpha;            B1 = 0.0;         B2 = -alpha; break;
        default:       B0 = 1.0;              B1 = 0.0;         B2 = 0.0;    break;
    }
    b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
    a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
}

float FdnReverb::Allpass::process (float x)
{
    const float d = buf[(size_t) pos];
    const float y = d - g * x;
    buf[(size_t) pos] = x + g * y;
    if (++pos >= (int) buf.size()) pos = 0;
    return y;
}

void FdnReverb::prepare (double sampleRate, const Settings& s)
{
    sr = sampleRate;
    static const double baseMs[N] = { 29.7, 37.1, 41.1, 43.7, 53.0, 59.9, 67.7, 73.1 };
    juce::Random rnd ((juce::int64) s.seed * 104729 + 7);
    const double rt = juce::jmax (0.05, s.rt60);

    for (int i = 0; i < N; ++i)
    {
        auto& L = lines[i];
        const double ms = baseMs[i] * juce::jlimit (0.2, 2.5, (double) s.roomScale);
        L.len = juce::jmax (8, (int) std::round (ms * 0.001 * sr));
        L.lfoDepth = (float) (s.modulation * (4.0 + 30.0 * s.modulation) * sr / 48000.0);
        L.buf.assign ((size_t) L.len + (size_t) std::ceil (L.lfoDepth) + 4, 0.0f);
        L.pos = 0;
        L.g = (float) std::pow (10.0, -3.0 * L.len / (rt * sr));
        L.damp = {};
        L.damp.set (sr, s.dampHz);
        L.lfoPhase = rnd.nextDouble() * twoPi;
        L.lfoInc = twoPi * (0.07 + 0.5 * rnd.nextDouble()) / sr;
    }

    static const double apMs[4] = { 4.71, 3.59, 12.73, 9.31 };
    for (int i = 0; i < 4; ++i)
    {
        diff[i].buf.assign ((size_t) juce::jmax (4, (int) std::round (apMs[i] * 0.001 * sr * juce::jlimit (0.5, 1.6, (double) s.roomScale))), 0.0f);
        diff[i].pos = 0;
        diff[i].g = 0.35f + 0.4f * juce::jlimit (0.0f, 1.0f, s.diffusion);
    }
}

void FdnReverb::process (const float* in, int inLen, float* outL, float* outR, int outLen)
{
    static const float signL[N] = { 1, -1, 1, -1, 1, 1, -1, 1 };
    static const float signR[N] = { 1, 1, -1, -1, 1, -1, 1, -1 };
    const float outScale = 0.35f;
    float y[N];

    for (int n = 0; n < outLen; ++n)
    {
        float x = n < inLen ? in[n] : 0.0f;
        for (auto& d : diff) x = d.process (x);

        // leer
        for (int i = 0; i < N; ++i)
        {
            auto& L = lines[i];
            const int size = (int) L.buf.size();
            double read = L.pos - L.len;
            if (L.lfoDepth > 0.0f)
            {
                read -= L.lfoDepth * (0.5 + 0.5 * std::sin (L.lfoPhase));
                L.lfoPhase += L.lfoInc;
                if (L.lfoPhase > twoPi) L.lfoPhase -= twoPi;
            }
            while (read < 0) read += size;
            const int i0 = (int) read;
            const float t = (float) (read - i0);
            const float a = L.buf[(size_t) (i0 % size)], b = L.buf[(size_t) ((i0 + 1) % size)];
            y[i] = L.damp.process (a + (b - a) * t);
        }

        float l = 0, r = 0;
        for (int i = 0; i < N; ++i) { l += y[i] * signL[i]; r += y[i] * signR[i]; }
        outL[n] = l * outScale;
        outR[n] = r * outScale;

        // Hadamard 8x8 (rápida), normalizada
        float h[N];
        for (int i = 0; i < N; ++i) h[i] = y[i];
        for (int len = 1; len < N; len <<= 1)
            for (int i = 0; i < N; i += len << 1)
                for (int j = i; j < i + len; ++j)
                {
                    const float a = h[j], b = h[j + len];
                    h[j] = a + b; h[j + len] = a - b;
                }
        const float norm = 0.35355339f;   // 1/sqrt(8)

        for (int i = 0; i < N; ++i)
        {
            auto& L = lines[i];
            const float inj = x * ((i & 1) ? -0.5f : 0.5f);
            float v = inj + L.g * h[i] * norm;
            if (! std::isfinite (v)) v = 0.0f;
            L.buf[(size_t) L.pos] = v;
            if (++L.pos >= (int) L.buf.size()) L.pos = 0;
        }
    }
}

void pitchShift (const float* in, int len, float* out, double semitones, double sr, double grainMs)
{
    std::fill (out, out + len, 0.0f);
    if (len <= 0) return;
    const double ratio = std::pow (2.0, semitones / 12.0);
    const int G = juce::jmax (16, (int) std::round (grainMs * 0.001 * sr));
    const int hop = juce::jmax (4, G / 4);

    for (int t0 = -G; t0 < len; t0 += hop)
    {
        // cada grano lee alrededor de su propia posición, más rápido o más lento
        const double src0 = (double) t0;
        for (int k = 0; k < G; ++k)
        {
            const int n = t0 + k;
            if (n < 0 || n >= len) continue;
            const float w = hann ((float) k / (float) G);
            const double centre = src0 + (k - G * 0.5) * ratio + G * 0.5;
            out[n] += 0.5f * w * readCubic (in, len, centre);
        }
    }
}

float peakOf (const float* x, int len)
{
    float p = 0.0f;
    for (int i = 0; i < len; ++i) p = juce::jmax (p, std::abs (x[i]));
    return p;
}
} // namespace inhale::dsp
