#include "ExDsp.h"

namespace exhale::dsp
{
// ============================================================================================ buffers
Buffer make (int numSamples)
{
    Buffer b (2, juce::jmax (1, numSamples));
    b.clear();
    return b;
}

Buffer padded (const Buffer& in, int total)
{
    auto b = make (total);
    const int n = juce::jmin (total, in.getNumSamples());
    for (int c = 0; c < 2; ++c)
        b.copyFrom (c, 0, in, juce::jmin (c, in.getNumChannels() - 1), 0, n);
    return b;
}

std::vector<float> monoOf (const Buffer& in, int total)
{
    const int n = in.getNumSamples();
    if (total < 0) total = n;
    std::vector<float> m ((size_t) juce::jmax (1, total), 0.0f);
    const float* l = in.getReadPointer (0);
    const float* r = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    for (int i = 0; i < juce::jmin (n, total); ++i) m[(size_t) i] = 0.5f * (l[i] + r[i]);
    return m;
}

void fromMono (Buffer& out, const std::vector<float>& m)
{
    out.setSize (2, juce::jmax (1, (int) m.size()), false, false, true);
    out.clear();
    for (int c = 0; c < 2; ++c)
        out.copyFrom (c, 0, m.data(), (int) m.size());
}

void reverse (Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        std::reverse (x, x + b.getNumSamples());
    }
}

float peak (const Buffer& b)
{
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) p = juce::jmax (p, b.getMagnitude (c, 0, b.getNumSamples()));
    return p;
}

float rms (const Buffer& b, int start, int len)
{
    if (len < 0) len = b.getNumSamples() - start;
    start = juce::jlimit (0, b.getNumSamples(), start);
    len = juce::jlimit (0, b.getNumSamples() - start, len);
    if (len <= 0) return 0.0f;
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        const float* x = b.getReadPointer (c, start);
        for (int i = 0; i < len; ++i) s += (double) x[i] * x[i];
    }
    return (float) std::sqrt (s / ((double) len * b.getNumChannels()));
}

void applyGain (Buffer& b, float g)
{
    b.applyGain (g);
}

void matchRms (Buffer& out, const Buffer& ref, float maxDb)
{
    const float a = rms (ref), b = rms (out);
    if (a < 1.0e-6f || b < 1.0e-6f) return;
    const float maxG = dbToGain (maxDb);
    out.applyGain (juce::jlimit (1.0f / maxG, maxG, a / b));
}

void fadeIn (Buffer& b, int len)
{
    len = juce::jmin (len, b.getNumSamples());
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < len; ++i) x[i] *= 0.5f - 0.5f * std::cos ((float) pi * (float) i / (float) len);
    }
}

void fadeOut (Buffer& b, int len)
{
    const int n = b.getNumSamples();
    len = juce::jmin (len, n);
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < len; ++i) x[n - 1 - i] *= 0.5f - 0.5f * std::cos ((float) pi * (float) i / (float) len);
    }
}

void setWidth (Buffer& b, float width)
{
    if (b.getNumChannels() < 2) return;
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]) * width;
        l[i] = m + s;
        r[i] = m - s;
    }
}

void addFrom (Buffer& dst, int dstStart, const Buffer& src, int srcStart, int count, float gL, float gR)
{
    if (dstStart < 0) { srcStart -= dstStart; count += dstStart; dstStart = 0; }
    count = juce::jmin (count, dst.getNumSamples() - dstStart, src.getNumSamples() - srcStart);
    if (count <= 0 || srcStart < 0) return;
    dst.addFrom (0, dstStart, src, 0, srcStart, count, gL);
    dst.addFrom (1, dstStart, src, juce::jmin (1, src.getNumChannels() - 1), srcStart, count, gR);
}

void saturate (Buffer& b, float amount, float reference)
{
    const float ref = reference > 0.0f ? reference : peak (b);
    if (amount <= 0.001f || ref < 1.0e-6f) return;
    const float g = 1.0f + 8.0f * amount * amount;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i) x[i] = ref * softClip (x[i] / ref * g) / g;
    }
}

// ============================================================================================ retardo
float DelayLine::read (double d) const
{
    const int size = (int) buf.size();
    d = juce::jlimit (1.0, (double) size - 3.0, d);
    double pos = (double) w - d;
    while (pos < 0.0) pos += size;
    const int i = (int) pos;
    const float t = (float) (pos - i);
    auto at = [&] (int k) { k %= size; if (k < 0) k += size; return buf[(size_t) k]; };
    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

// ============================================================================================ LFO
void Lfo::set (double hz, double sampleRate, Shape s, double phase0, juce::uint32 seed)
{
    sr = sampleRate;
    inc = hz / sr;
    shape = s;
    phase = phase0 - std::floor (phase0);
    rng.setSeed ((juce::int64) seed * 7919 + 3);
    rndA = rng.nextFloat() * 2.0f - 1.0f;
    rndB = rng.nextFloat() * 2.0f - 1.0f;
}

float Lfo::next()
{
    float y = 0.0f;
    const float p = (float) phase;
    switch (shape)
    {
        case sine:     y = std::sin ((float) twoPi * p); break;
        case triangle: y = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
        case square:   y = softClip (std::sin ((float) twoPi * p) * 6.0f); break;
        case saw:      y = 2.0f * p - 1.0f; break;
        case random:   y = lerp (rndA, rndB, 0.5f - 0.5f * std::cos ((float) pi * p)); break;
    }
    phase += inc;
    if (phase >= 1.0)
    {
        phase -= std::floor (phase);
        rndA = rndB;
        rndB = rng.nextFloat() * 2.0f - 1.0f;
    }
    return y;
}

// ============================================================================================ filtros
void Svf::set (double freq, double q, double sampleRate)
{
    freq = juce::jlimit (8.0, sampleRate * 0.49, freq);
    g = (float) std::tan (pi * freq / sampleRate);
    k = (float) (1.0 / juce::jmax (0.05, q));
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

Svf::Out Svf::process (float x)
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return { v2, v1, x - k * v1 - v2 };
}

void Tilt::set (float t, double sampleRate)
{
    lp.set (sampleRate, 900.0);
    t = juce::jlimit (0.0f, 1.0f, t);
    if (t < 0.5f) { highGain = std::pow (t / 0.5f, 1.6f); lowGain = 1.0f + (0.5f - t) * 0.6f; }
    else          { highGain = 1.0f + (t - 0.5f) * 3.0f;  lowGain = 1.0f - (t - 0.5f) * 1.2f; }
}

float Tilt::process (float x)
{
    const float lo = lp.process (x);
    return lo * lowGain + (x - lo) * highGain;
}

// ============================================================================================ dinámica y ruido
void EnvFollower::set (double attackMs, double releaseMs, double sr)
{
    a = (float) std::exp (-1.0 / juce::jmax (1.0, attackMs * 0.001 * sr));
    r = (float) std::exp (-1.0 / juce::jmax (1.0, releaseMs * 0.001 * sr));
}

float EnvFollower::process (float x)
{
    x = std::abs (x);
    y = x > y ? a * y + (1.0f - a) * x : r * y + (1.0f - r) * x;
    return y;
}

float Noise::pink()
{
    const float w = white();
    b0 = 0.99886f * b0 + w * 0.0555179f;
    b1 = 0.99332f * b1 + w * 0.0750759f;
    b2 = 0.96900f * b2 + w * 0.1538520f;
    b3 = 0.86650f * b3 + w * 0.3104856f;
    b4 = 0.55000f * b4 + w * 0.5329522f;
    b5 = -0.7616f * b5 - w * 0.0168980f;
    const float y = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
    b6 = w * 0.115926f;
    return y * 0.11f;
}

// ============================================================================================ afinación
float PitchTrack::at (double sample) const
{
    if (f0.empty() || hop <= 0) return 0.0f;
    const double p = sample / hop;
    const int i = juce::jlimit (0, (int) f0.size() - 1, (int) std::floor (p));
    const int j = juce::jmin ((int) f0.size() - 1, i + 1);
    const float a = f0[(size_t) i], b = f0[(size_t) j];
    if (a > 0.0f && b > 0.0f) return lerp (a, b, (float) (p - i));
    return (p - i) < 0.5 ? a : b;
}

float PitchTrack::median() const
{
    std::vector<float> v;
    for (auto f : f0) if (f > 0.0f) v.push_back (f);
    if (v.empty()) return 0.0f;
    std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

PitchTrack detectPitch (const float* x, int n, double sr, float minHz, float maxHz)
{
    PitchTrack pt;
    const int dec = juce::jmax (1, (int) std::round (sr / 16000.0));
    const double sr2 = sr / dec;
    const int hop2 = juce::jmax (1, (int) std::round (0.005 * sr2));
    pt.hop = hop2 * dec;

    // a 16 kHz (con filtro antes de diezmar)
    Biquad lp1, lp2;
    lp1.set (Biquad::lowPass, sr, juce::jmin (sr2 * 0.42, 6500.0), 0.707);
    lp2 = lp1;
    const int m = juce::jmax (1, n / dec);
    std::vector<float> d ((size_t) m, 0.0f);
    for (int i = 0, j = 0; i < n && j < m; ++i)
    {
        const float y = lp2.process (lp1.process (x[i]));
        if (i % dec == 0) d[(size_t) j++] = y;
    }

    const int tauMin = juce::jmax (2, (int) std::floor (sr2 / maxHz));
    const int tauMax = juce::jmax (tauMin + 2, (int) std::ceil (sr2 / minHz));
    const int W = tauMax;
    float gmax = 0.0f;
    for (auto v : d) gmax = juce::jmax (gmax, std::abs (v));
    auto at = [&] (int k) { return k >= 0 && k < m ? d[(size_t) k] : 0.0f; };

    const int frames = m / hop2 + 1;
    pt.f0.assign ((size_t) frames, 0.0f);
    std::vector<double> diff ((size_t) tauMax + 2, 0.0), cm ((size_t) tauMax + 2, 1.0);
    for (int f = 0; f < frames; ++f)
    {
        const int start = f * hop2 - W / 2;
        double e = 0.0;
        for (int j = 0; j < W; ++j) { const double v = at (start + j); e += v * v; }
        if (gmax <= 0.0f || std::sqrt (e / W) < gmax * 0.03) continue;

        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0.0;
            for (int j = 0; j < W; ++j) { const double dd = at (start + j) - at (start + j + tau); s += dd * dd; }
            diff[(size_t) tau] = s;
            running += s;
            cm[(size_t) tau] = running > 1.0e-12 ? s * tau / running : 1.0;
        }
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (cm[(size_t) tau] < 0.15)
            {
                while (tau + 1 < tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        if (best < 0)
        {
            double mn = 1.0;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cm[(size_t) tau] < mn) { mn = cm[(size_t) tau]; best = tau; }
            if (mn > 0.35) best = -1;
        }
        if (best < 0) continue;
        double t = best;
        if (best > tauMin && best < tauMax - 1)
        {
            const double a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1];
            const double den = a - 2.0 * b + c;
            if (std::abs (den) > 1.0e-12) t = best + 0.5 * (a - c) / den;
        }
        pt.f0[(size_t) f] = (float) (sr2 / t);
    }

    // mediana de 3 (quita saltos de octava sueltos) y cuadros con tono aislados
    auto f0 = pt.f0;
    for (int f = 1; f + 1 < frames; ++f)
    {
        float a = pt.f0[(size_t) f - 1], b = pt.f0[(size_t) f], c = pt.f0[(size_t) f + 1];
        if (b > 0.0f && a <= 0.0f && c <= 0.0f) { f0[(size_t) f] = 0.0f; continue; }
        if (a > 0.0f && b > 0.0f && c > 0.0f)
            f0[(size_t) f] = juce::jmax (juce::jmin (a, b), juce::jmin (juce::jmax (a, b), c));
    }
    pt.f0 = f0;
    return pt;
}

void psola (const float* in, int n, float* out, double sr, const PitchTrack& track,
            const std::function<double (double)>& ratioAt, double formant)
{
    std::fill (out, out + n, 0.0f);
    if (n <= 0) return;
    formant = juce::jlimit (0.5, 2.0, formant);

    // marcas de análisis: un periodo de la voz entre cada una (6 ms donde no hay tono)
    std::vector<double> marks;
    std::vector<float> periods;
    std::vector<char> voiced;
    const double unvoicedT = sr * 0.006;
    for (double t = 0.0; t < n;)
    {
        const float f = track.at (t);
        const double T = f > 0.0f ? juce::jlimit (sr / 1000.0, sr / 50.0, sr / f) : unvoicedT;
        marks.push_back (t);
        periods.push_back ((float) T);
        voiced.push_back (f > 0.0f ? 1 : 0);
        t += T;
    }

    size_t ai = 0;
    for (double ts = 0.0; ts < n;)
    {
        while (ai + 1 < marks.size() && std::abs (marks[ai + 1] - ts) <= std::abs (marks[ai] - ts)) ++ai;
        const double ta = marks[ai], T = periods[ai];
        const double r = voiced[ai] ? juce::jlimit (0.25, 4.0, ratioAt (ts / sr)) : 1.0;
        const double halfOut = T / formant;
        const float g = (float) juce::jlimit (0.25, 4.0, formant / r);
        const int c = (int) std::lround (ts);
        const int j0 = (int) std::ceil (-halfOut), j1 = (int) std::floor (halfOut);
        for (int j = j0; j <= j1; ++j)
        {
            const int o = c + j;
            if (o < 0 || o >= n) continue;
            const float w = hann ((float) ((j + halfOut) / (2.0 * halfOut)));
            out[o] += g * w * readCubic (in, n, ta + j * formant);
        }
        ts += T / r;
    }
}

void granularShift (const float* in, int n, float* out, double sr,
                    const std::function<double (double)>& semisAt, double grainMs)
{
    std::fill (out, out + n, 0.0f);
    if (n <= 0) return;
    const int G = juce::jmax (16, (int) std::round (grainMs * 0.001 * sr));
    const int hop = juce::jmax (4, G / 4);
    for (int t0 = -G; t0 < n; t0 += hop)
    {
        const double ratio = std::pow (2.0, semisAt (juce::jmax (0, t0 + G / 2) / sr) / 12.0);
        for (int k = 0; k < G; ++k)
        {
            const int o = t0 + k;
            if (o < 0 || o >= n) continue;
            const float w = hann ((float) k / (float) G);
            const double centre = (double) t0 + (k - G * 0.5) * ratio + G * 0.5;
            out[o] += 0.5f * w * readCubic (in, n, centre);
        }
    }
}

std::vector<float> varispeed (const float* in, int n, double sr, const std::function<double (double)>& speedAt,
                              int maxOut, double startPos)
{
    std::vector<float> out;
    out.reserve ((size_t) juce::jmax (0, maxOut));
    double pos = startPos;
    for (int i = 0; i < maxOut; ++i)
    {
        if (pos < 0.0 || pos >= (double) n) break;
        out.push_back (readCubic (in, n, pos));
        pos += speedAt (i / sr);
    }
    return out;
}

// ============================================================================================ desplazamiento de frecuencia
float FreqShifter::Chain::process (float x)
{
    for (int i = 0; i < 4; ++i)
    {
        const float y = c[i] * (x + y2[i]) - x2[i];
        x2[i] = x1[i]; x1[i] = x;
        y2[i] = y1[i]; y1[i] = y;
        x = y;
    }
    return x;
}

float FreqShifter::process (float x, double shiftHz, double sr)
{
    const float re = aDelay;
    aDelay = a.process (x);
    const float im = b.process (x);
    phase += shiftHz / sr;
    phase -= std::floor (phase);
    const float ph = (float) (twoPi * phase);
    return re * std::cos (ph) + im * std::sin (ph);   // la cadena b adelanta 90°: así sube con shiftHz > 0
}

// ============================================================================================ reverb
Buffer reverb (const std::vector<float>& monoIn, int outLen, double sr, const FdnReverb::Settings& s)
{
    FdnReverb r;
    r.prepare (sr, s);
    auto out = make (outLen);
    r.process (monoIn.data(), (int) monoIn.size(), out.getWritePointer (0), out.getWritePointer (1), out.getNumSamples());
    return out;
}
} // namespace exhale::dsp
