#include "Render.h"
#include "ExParams.h"
#include "fx/ExDsp.h"

namespace exhale
{
bool RegionFx::insert() const   { return isInsert (family, effect); }

bool RegionFx::sameSound (const RegionFx& o) const
{
    return family == o.family && effect == o.effect && k == o.k && tail == o.tail && pattern == o.pattern
        && space == o.space && juce::exactlyEqual (fadeIn, o.fadeIn) && juce::exactlyEqual (fadeOut, o.fadeOut)
        && juce::exactlyEqual (duck, o.duck) && juce::exactlyEqual (mix, o.mix);
}

namespace
{
// Las inserciones pueden alargar la palabra (LENTO, FRENO...): hasta 4 compases, o 3 veces la región.
double insertTailSeconds (const fx::Context& c, int n)
{
    return juce::jlimit (1.0, 20.0, juce::jmax (c.barSeconds() * 4.0, 3.0 * n / c.sampleRate));
}

void sanitize (Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
            x[i] = std::isfinite (x[i]) ? juce::jlimit (-8.0f, 8.0f, x[i]) : 0.0f;
    }
}

// Asegura 2 canales (un efecto mal hecho podría devolver 1)
void ensureStereo (Buffer& b)
{
    if (b.getNumChannels() >= 2) return;
    Buffer s (2, juce::jmax (1, b.getNumSamples()));
    s.clear();
    if (b.getNumChannels() == 1)
    {
        s.copyFrom (0, 0, b, 0, 0, b.getNumSamples());
        s.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
    }
    b = std::move (s);
}

void toMono (Buffer& b)
{
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
        l[i] = r[i] = 0.5f * (l[i] + r[i]);
}

float raisedCos (double t)   { return (float) (0.5 - 0.5 * std::cos (dsp::pi * juce::jlimit (0.0, 1.0, t))); }

// Largo de las rampas de ENTRADA y SALIDA dentro de la región (mínimo 5 ms, juntas no pasan de la región)
void rampLengths (const RegionFx& fx, int n, double sr, int& in, int& out)
{
    const double minLen = 0.005 * sr;
    double a = juce::jmax (minLen, fx.fadeIn / 10.0 * n), b = juce::jmax (minLen, fx.fadeOut / 10.0 * n);
    if (a + b > n)
    {
        const double s = n / (a + b);
        a *= s; b *= s;
    }
    in = juce::jmax (1, (int) a);
    out = juce::jmax (1, (int) b);
}

float mixGain (float k)      { return k <= 0.001f ? 0.0f : dsp::dbToGain ((k - 10.0f) * 3.0f); }

// DUCK: la cola baja mientras suena la voz que sigue (la toma seca después de la región)
void applyDuck (Buffer& wet, const inhale::Take& take, const Region& r, int n, float dryPeak)
{
    const float maxDb = r.fx.duck / 10.0f * 18.0f;
    if (maxDb < 0.1f || wet.getNumSamples() <= n) return;
    dsp::EnvFollower env;
    env.set (4.0, 180.0, take.sampleRate);
    const float ref = juce::jmax (1.0e-4f, 0.3f * dryPeak);
    const auto takeLen = take.length();
    auto* l = wet.getWritePointer (0);
    auto* rr = wet.getWritePointer (1);
    for (int i = n; i < wet.getNumSamples(); ++i)
    {
        const auto t = r.start + i;
        const float x = t < takeLen ? juce::jmax (std::abs (take.audio.getSample (0, (int) t)),
                                                  std::abs (take.audio.getSample (1, (int) t))) : 0.0f;
        const float e = env.process (x);
        const float g = dsp::dbToGain (-maxDb * juce::jmin (1.0f, e / ref));
        l[i] *= g;
        rr[i] *= g;
    }
}

// Corta el silencio del final (todo lo que queda debajo de -60 dB respecto al pico)
void trimTail (Buffer& b, int minLen, double sr)
{
    const float pk = dsp::peak (b);
    if (pk <= 0.0f) { b.setSize (2, juce::jmax (1, minLen), true, true); return; }
    const float th = pk * 0.001f;
    int last = 0;
    for (int c = 0; c < 2; ++c)
    {
        const auto* x = b.getReadPointer (c);
        for (int i = b.getNumSamples() - 1; i > last; --i)
            if (std::abs (x[i]) > th) { last = i; break; }
    }
    const int len = juce::jmax (minLen, juce::jmin (b.getNumSamples(), last + 1 + (int) (0.01 * sr)));
    if (len < b.getNumSamples())
    {
        b.setSize (2, juce::jmax (1, len), true, true);
        dsp::fadeOut (b, juce::jmin (len, (int) (0.01 * sr)));
    }
}
} // namespace

fx::Context makeContext (const Region& r, double sampleRate, double bpm)
{
    fx::Context c;
    c.sampleRate = sampleRate;
    c.bpm = juce::jlimit (20.0, 400.0, bpm);
    c.k = r.fx.k;
    c.pattern = juce::jlimit (0, numPatterns - 1, r.fx.pattern);
    c.space = juce::jlimit (0, numSpaces - 1, r.fx.space);
    c.seed = r.seed;
    c.tailSeconds = tailBars (r.fx.tail) * c.barSeconds();
    if (r.fx.insert())
        c.tailSeconds = insertTailSeconds (c, (int) juce::jmax ((juce::int64) 1, r.length()));
    return c;
}

RegionRender renderRegion (const inhale::Take& take, const Region& r, double bpm)
{
    RegionRender out;
    const double sr = take.sampleRate;
    out.sampleRate = sr;
    out.start = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, take.length() - 1), r.start);
    const int n = (int) juce::jlimit ((juce::int64) 1, juce::jmax ((juce::int64) 1, take.length() - out.start), r.length());
    out.length = n;
    out.insert = r.fx.insert();

    Buffer in (2, n);
    for (int c = 0; c < 2; ++c)
        in.copyFrom (c, 0, take.audio, juce::jmin (c, take.audio.getNumChannels() - 1), (int) out.start, n);
    const float dryPeak = dsp::peak (in);
    const auto ctx = makeContext (r, sr, bpm);
    const int cap = n + ctx.tailSamples();

    int rampIn = 1, rampOut = 1;
    rampLengths (r.fx, n, sr, rampIn, rampOut);

    if (! out.insert)
    {
        // ---- ENVÍO: la región con sus rampas entra al efecto; sale solo el efecto
        Buffer x (in);
        for (int i = 0; i < n; ++i)
        {
            const float g = raisedCos ((i + 0.5) / rampIn) * raisedCos ((n - i - 0.5) / rampOut);
            x.setSample (0, i, x.getSample (0, i) * g);
            x.setSample (1, i, x.getSample (1, i) * g);
        }
        Buffer wet = fx::process (r.fx.family, r.fx.effect, x, ctx);
        ensureStereo (wet);
        sanitize (wet);
        if (wet.getNumSamples() >= cap)
        {
            // la COLA corta: se apaga en el último tramo para que no sea un golpe
            wet.setSize (2, cap, true, true);
            const int fade = juce::jmin (cap, juce::jmax (ctx.samples (0.03), (int) (0.15 * ctx.tailSamples())));
            dsp::fadeOut (wet, fade);
        }
        if (ctx.mono()) toMono (wet);

        const float wetPeak = dsp::peak (wet);
        if (wetPeak > 1.0e-7f && dryPeak > 1.0e-7f)
            dsp::applyGain (wet, dryPeak / wetPeak * mixGain (r.fx.mix));
        else
            wet.clear();
        applyDuck (wet, take, r, n, dryPeak);
        trimTail (wet, 1, sr);
        out.add = std::move (wet);
        return out;
    }

    // ---- INSERCIÓN: la voz procesada reemplaza a la región (fundido con el seco en los bordes)
    Buffer p = fx::process (r.fx.family, r.fx.effect, in, ctx);
    ensureStereo (p);
    sanitize (p);
    if (p.getNumSamples() > cap) p.setSize (2, cap, true, true);
    const bool extends = p.getNumSamples() > n + (int) (0.002 * sr);
    if (! extends || p.getNumSamples() < n) p.setSize (2, n, true, true);   // más corta: silencio al final
    if (ctx.mono()) toMono (p);

    const float w = juce::jlimit (0.0f, 1.0f, r.fx.mix / 10.0f);
    const int minRamp = juce::jmax (1, (int) (0.005 * sr));
    out.dryGain.resize ((size_t) n);
    const int L = p.getNumSamples();
    auto* pl = p.getWritePointer (0);
    auto* pr = p.getWritePointer (1);
    for (int i = 0; i < L; ++i)
    {
        float g;
        if (i < n)
        {
            const float rin = raisedCos ((i + 0.5) / rampIn);
            const float rout = raisedCos ((n - i - 0.5) / rampOut);
            // si el efecto alarga la palabra, sigue sonando después de la región y el seco vuelve rápido
            const float routDry = extends ? raisedCos ((n - i - 0.5) / minRamp) : rout;
            out.dryGain[(size_t) i] = 1.0f - w * rin * routDry;
            g = w * rin * (extends ? 1.0f : rout);
        }
        else
        {
            g = w;
        }
        pl[i] *= g;
        pr[i] *= g;
    }
    if (extends)
    {
        dsp::fadeOut (p, juce::jmin (L - n, (int) (0.01 * sr)));
        trimTail (p, n, sr);
    }
    out.add = std::move (p);
    return out;
}

Buffer composeTrack (const inhale::Take& take, const std::vector<RegionRenderPtr>& renders)
{
    juce::int64 len = take.length();
    for (auto& r : renders)
        if (r != nullptr) len = juce::jmax (len, r->start + r->add.getNumSamples());
    return composeRange (take, renders, 0, (int) len);
}

Buffer composeRange (const inhale::Take& take, const std::vector<RegionRenderPtr>& renders, juce::int64 from, int length)
{
    Buffer out (2, juce::jmax (1, length));
    out.clear();
    const juce::int64 to = from + out.getNumSamples();

    // la voz seca
    const juce::int64 d0 = juce::jmax (from, (juce::int64) 0), d1 = juce::jmin (to, take.length());
    if (d1 > d0)
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, (int) (d0 - from), take.audio, juce::jmin (c, take.audio.getNumChannels() - 1), (int) d0, (int) (d1 - d0));

    // primero se apaga el seco de las inserciones, después se suma todo
    for (auto& r : renders)
        if (r != nullptr && r->insert)
        {
            const juce::int64 a = juce::jmax (from, r->start), b = juce::jmin (to, r->start + (juce::int64) r->dryGain.size());
            for (int c = 0; c < 2; ++c)
                for (auto t = a; t < b; ++t)
                    out.getWritePointer (c)[t - from] *= r->dryGain[(size_t) (t - r->start)];
        }
    for (auto& r : renders)
        if (r != nullptr)
        {
            const juce::int64 a = juce::jmax (from, r->start), b = juce::jmin (to, r->start + r->add.getNumSamples());
            if (b > a) dsp::addFrom (out, (int) (a - from), r->add, (int) (a - r->start), (int) (b - a), 1.0f, 1.0f);
        }
    return out;
}

Buffer wrapTrack (const Buffer& linear, int takeLength)
{
    takeLength = juce::jmax (1, juce::jmin (takeLength, linear.getNumSamples()));
    Buffer out (2, takeLength);
    for (int c = 0; c < 2; ++c)
        out.copyFrom (c, 0, linear, c, 0, takeLength);
    for (int pos = takeLength; pos < linear.getNumSamples(); pos += takeLength)
    {
        const int cnt = juce::jmin (takeLength, linear.getNumSamples() - pos);
        dsp::addFrom (out, 0, linear, pos, cnt, 1.0f, 1.0f);
    }
    return out;
}

Buffer regionFile (const inhale::Take& take, const RegionRender& r, bool withVoice)
{
    if (! r.insert && ! withVoice)
    {
        Buffer b (r.add);
        if (b.getNumSamples() == 0) { b.setSize (2, 1); b.clear(); }
        return b;
    }
    const int n = juce::jmin (r.length, (int) (take.length() - r.start));
    Buffer out (2, juce::jmax (1, juce::jmax (n, r.add.getNumSamples())));
    out.clear();
    for (int c = 0; c < 2; ++c)
    {
        const auto* d = take.audio.getReadPointer (juce::jmin (c, take.audio.getNumChannels() - 1), (int) r.start);
        auto* x = out.getWritePointer (c);
        for (int i = 0; i < n; ++i)
            x[i] = d[i] * (r.insert && i < (int) r.dryGain.size() ? r.dryGain[(size_t) i] : 1.0f);
    }
    dsp::addFrom (out, 0, r.add, 0, r.add.getNumSamples(), 1.0f, 1.0f);
    return out;
}

void safetyLimit (Buffer& b, double sampleRate, float ceiling)
{
    const int n = b.getNumSamples();
    if (n == 0 || dsp::peak (b) <= ceiling) return;

    const int la = juce::jmax (1, (int) (0.0015 * sampleRate));
    std::vector<float> g ((size_t) n, 1.0f);
    // la ganancia necesaria se adelanta 'la' muestras (mínimo en la ventana)
    for (int i = 0; i < n; ++i)
    {
        const float pk = juce::jmax (std::abs (b.getSample (0, i)), std::abs (b.getSample (1, i)));
        if (pk <= ceiling) continue;
        const float need = ceiling / pk;
        for (int j = juce::jmax (0, i - la); j <= i; ++j)
            g[(size_t) j] = juce::jmin (g[(size_t) j], need);
    }
    // vuelve despacio (80 ms)
    const float rel = 1.0f - std::exp (-1.0f / (float) (0.08 * sampleRate));
    float cur = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        cur = juce::jmin (g[(size_t) i], cur + (1.0f - cur) * rel);
        g[(size_t) i] = cur;
    }
    // suavizado: promedio de las últimas 'la' muestras (sigue por debajo de lo necesario en cada pico)
    std::vector<float> s ((size_t) n);
    double acc = 0.0;
    for (int i = 0; i < n; ++i)
    {
        acc += g[(size_t) i];
        if (i >= la) acc -= g[(size_t) (i - la)];
        s[(size_t) i] = (float) (acc / juce::jmin (i + 1, la));
    }
    for (int c = 0; c < 2; ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < n; ++i) x[i] *= s[(size_t) i];
    }
}
} // namespace exhale
