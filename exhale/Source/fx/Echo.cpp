// ECO: repeticiones de la palabra. Todos son de envío (solo el efecto).
//
// En vez de simular una línea de retardo, cada repetición es una copia de la región puesta en su momento:
// así los ecos pueden caer en cualquier ritmo (PATRÓN) y cada repetición puede procesarse sobre la anterior
// (cinta cada vez más gastada, filtro que se cierra, bits que se pierden...).
#include "ExDsp.h"

namespace exhale::fx::echo
{
using namespace exhale::dsp;

namespace
{
enum { digital, tape, dub, slap, reverseEcho, pitchEcho, lofi, filtered };

// TIEMPO en LIBRE: divisiones de negra (1/32, 1/16T, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/4D, 1/2)
constexpr double divisions[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0 };

struct Tap { double t; int index; };

// Momentos de las repeticiones (segundos desde el inicio de la región)
std::vector<Tap> tapTimes (const Context& ctx, double maxT, int maxTaps)
{
    std::vector<Tap> v;
    const auto steps = ctx.patternSteps();
    if (steps.empty())
    {
        const double d = juce::jmax (0.01, divisions[juce::jlimit (0, 10, juce::roundToInt (ctx.k[0]))] * ctx.beatSeconds());
        for (int i = 1; i * d <= maxT && (int) v.size() < maxTaps; ++i)
            v.push_back ({ i * d, i - 1 });
        return v;
    }
    // con ritmo: TIEMPO elige la rejilla (mitad, normal o doble)
    const double grid = ctx.k[0] < 3.5f ? 0.5 : ctx.k[0] < 6.5f ? 1.0 : 2.0;
    const double stepS = ctx.stepSeconds() * grid;
    for (int bar = 0; bar < 64; ++bar)
        for (double s : steps)
        {
            const double pos = bar * 16.0 + s;
            if (pos < 0.01) continue;              // el 0 es la palabra misma
            const double t = pos * stepS;
            if (t > maxT || (int) v.size() >= maxTaps) return v;
            v.push_back ({ t, (int) v.size() });
        }
    return v;
}

// Paneo de la repetición i según ESPACIO y ANCHO
void tapGains (const Context& ctx, int i, float width, float& gL, float& gR)
{
    if (ctx.mono()) { gL = gR = 1.0f; return; }
    const float side = (i % 2 == 0) ? -1.0f : 1.0f;
    const float pan = ctx.pingPong() ? side * (0.55f + 0.45f * width) : side * 0.75f * width;
    panGains (pan, gL, gR);
}

// Filtro de tono para una copia completa: pasa-bajos y pasa-altos (0 = sin ese filtro)
void toneFilter (Buffer& b, double sr, double lpHz, double hpHz, double q = 0.707)
{
    for (int c = 0; c < 2; ++c)
    {
        Svf lp, hp;
        lp.set (lpHz > 0 ? lpHz : 20000.0, q, sr);
        hp.set (hpHz > 0 ? hpHz : 20.0, 0.707, sr);
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float y = x[i];
            if (lpHz > 0) y = lp.lp (y);
            if (hpHz > 0) y = hp.hp (y);
            x[i] = y;
        }
    }
}

// TONO 0..1 → pasa-bajos y pasa-altos de cada repetición
void toneOf (float tone, double& lpHz, double& hpHz)
{
    lpHz = expMap (tone, 1600.0, 19000.0);
    hpHz = expMap (tone, 45.0, 1100.0);
}

// Lee la copia con un retardo que oscila (bamboleo y trémolo de la cinta)
void wowFlutter (Buffer& b, double sr, float amount, juce::uint32 seed)
{
    if (amount <= 0.001f) return;
    const int n = b.getNumSamples();
    Buffer src (b);
    Lfo wow, flutter;
    wow.set (0.6 + 0.5 * amount, sr, Lfo::random, 0.0, seed);
    flutter.set (6.5, sr, Lfo::sine, 0.3, seed + 1);
    const double wowDepth = 0.0025 * amount * sr, flutterDepth = 0.00025 * amount * sr;
    for (int i = 0; i < n; ++i)
    {
        const double d = wowDepth * (1.0 + wow.next()) + flutterDepth * (1.0 + flutter.next());
        for (int c = 0; c < 2; ++c)
            b.setSample (c, i, readCubic (src.getReadPointer (c), n, i - d));
    }
}

struct Engine
{
    double feedback = 0.5;                                   // ganancia de cada repetición respecto a la anterior
    float width = 0.6f;
    int maxTaps = 96;
    std::function<void (Buffer&, int)> perRepeat;            // se acumula: cada repetición parte de la anterior
    std::function<void (Buffer&, int)> perTap;               // solo para esa repetición (p. ej. al revés)
    bool saturateFeedback = false;                           // DUB: la realimentación puede pasar de 1
};

Buffer run (const Buffer& in, const Context& ctx, const Engine& e)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const int total = n + ctx.tailSamples();
    auto out = make (total);
    const double maxT = (double) total / sr;
    const auto taps = tapTimes (ctx, maxT, e.maxTaps);
    const float inPeak = juce::jmax (1.0e-6f, peak (in));

    Buffer rep (in);
    for (const auto& tap : taps)
    {
        if (tap.index > 0)
        {
            rep.applyGain ((float) e.feedback);
            if (e.saturateFeedback)
            {
                // la realimentación pasa por una saturación: no crece sin fin
                for (int c = 0; c < 2; ++c)
                {
                    auto* x = rep.getWritePointer (c);
                    for (int i = 0; i < rep.getNumSamples(); ++i) x[i] = softClip (x[i] / inPeak) * inPeak;
                }
            }
        }
        if (e.perRepeat) e.perRepeat (rep, tap.index);
        if (peak (rep) < inPeak * 0.001f) break;

        const int start = (int) std::lround (tap.t * sr);
        if (start >= total) break;
        float gL, gR;
        tapGains (ctx, tap.index, e.width, gL, gR);
        if (e.perTap)
        {
            Buffer t (rep);
            e.perTap (t, tap.index);
            addFrom (out, start, t, 0, t.getNumSamples(), gL, gR);
        }
        else
            addFrom (out, start, rep, 0, rep.getNumSamples(), gL, gR);
    }
    return out;
}

double feedbackOf (float u)   { return 0.92 * std::pow (u, 0.8); }
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case digital:     return { { 5.0f, 5.5f, 5.0f, 7.0f }, true };
        case tape:        return { { 7.0f, 6.0f, 5.0f, 4.5f }, true };
        case dub:         return { { 8.0f, 6.5f, 5.0f, 4.0f }, true };
        case slap:        return { { 5.0f, 5.0f, 4.0f, 3.0f }, false };
        case reverseEcho: return { { 8.0f, 4.5f, 5.0f, 7.0f }, true };
        case pitchEcho:   return { { 5.0f, 5.0f, 7.0f, 5.0f }, true };
        case lofi:        return { { 5.0f, 6.0f, 5.0f, 4.0f }, true };
        case filtered:    return { { 5.0f, 6.0f, 3.0f, 6.0f }, true };
        default:          return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    Engine e;
    e.feedback = feedbackOf (ctx.u (1));

    switch (effect)
    {
        case digital:
        {
            double lp, hp;
            toneOf (ctx.u (2), lp, hp);
            e.width = ctx.u (3);
            e.perRepeat = [=] (Buffer& b, int) { toneFilter (b, sr, lp, hp); };
            break;
        }

        case tape:
        {
            const float wear = ctx.u (2);
            double lp, hp;
            toneOf (ctx.u (3), lp, hp);
            lp = juce::jmin (lp, expMap (1.0 - wear, 2200.0, 12000.0));
            const auto seed = ctx.seed;
            const float ref = peak (in);
            e.width = 0.55f;
            e.perRepeat = [=] (Buffer& b, int i)
            {
                wowFlutter (b, sr, 0.25f + 0.75f * wear, seed + (juce::uint32) i * 31);
                saturate (b, 0.2f + 0.6f * wear, ref);
                toneFilter (b, sr, lp, juce::jmax (hp, 120.0));
            };
            break;
        }

        case dub:
        {
            e.feedback = 0.3 + 0.8 * ctx.u (1);        // al máximo pasa de 1: se sostiene con la saturación
            e.saturateFeedback = true;
            const double fc = expMap (ctx.u (2), 300.0, 3500.0);
            const float sat = ctx.u (3), ref = peak (in);
            e.width = 0.7f;
            e.perRepeat = [=] (Buffer& b, int i)
            {
                if (i > 0)
                    for (int c = 0; c < 2; ++c)
                    {
                        Svf bp;
                        bp.set (fc, 0.9, sr);
                        auto* x = b.getWritePointer (c);
                        for (int k = 0; k < b.getNumSamples(); ++k)
                        {
                            const auto o = bp.process (x[k]);
                            x[k] = o.bp + o.lp * 0.3f;      // banda con algo de grave
                        }
                    }
                saturate (b, 0.1f + 0.7f * sat, ref);
            };
            break;
        }

        case slap:
        {
            // un solo rebote: 60..180 ms, el derecho un poco después según ANCHO
            const int n = in.getNumSamples();
            const double t = 0.060 + 0.120 * ctx.u (0);
            const double haas = ctx.mono() ? 0.0 : 0.014 * ctx.u (2);
            double lp, hp;
            toneOf (ctx.u (1), lp, hp);
            Buffer rep (in);
            toneFilter (rep, sr, lp, hp);
            saturate (rep, 0.6f * ctx.u (3));
            auto out = make (n + ctx.samples (t + haas) + 16);
            addFrom (out, ctx.samples (t), rep, 0, n, 1.0f, 0.0f);
            addFrom (out, ctx.samples (t + haas), rep, 0, n, 0.0f, 1.0f);
            return out;
        }

        case reverseEcho:
        {
            double lp, hp;
            toneOf (ctx.u (2), lp, hp);
            e.width = ctx.u (3);
            e.perRepeat = [=] (Buffer& b, int) { toneFilter (b, sr, lp, hp); };
            e.perTap = [] (Buffer& b, int)
            {
                reverse (b);
                fadeIn (b, juce::jmin (b.getNumSamples() / 3, 2400));   // que entre como un swell
                fadeOut (b, juce::jmin (b.getNumSamples() / 8, 240));
            };
            break;
        }

        case pitchEcho:
        {
            // SALTO: semitonos por repetición (−12..+12); cada repetición se calcula desde la original
            const double semis = std::round ((ctx.k[2] - 5.0f) * 2.4f);
            double lp, hp;
            toneOf (ctx.u (3), lp, hp);
            const Buffer original (in);
            e.width = 0.6f;
            e.perRepeat = [=] (Buffer& b, int i)
            {
                const float g = peak (b) / juce::jmax (1.0e-6f, peak (original));
                const double total = juce::jlimit (-36.0, 36.0, semis * (i + 1));
                for (int c = 0; c < 2; ++c)
                    granularShift (original.getReadPointer (c), original.getNumSamples(), b.getWritePointer (c), sr,
                                   [total] (double) { return total; }, 45.0);
                b.applyGain (g);
                toneFilter (b, sr, lp, hp);
            };
            break;
        }

        case lofi:
        {
            const float bitsRate = 0.4f + 2.2f * ctx.u (2), noise = ctx.u (3);
            const auto seed = ctx.seed;
            e.width = 0.6f;
            e.perRepeat = [=] (Buffer& b, int i)
            {
                const float bits = juce::jmax (3.0f, 14.0f - bitsRate * (float) (i + 1));
                const int hold = 1 + (int) std::round ((i + 1) * bitsRate * 0.8f);
                Noise nz (seed + (juce::uint32) i * 977);
                const float nl = 0.04f * noise * peak (b);
                for (int c = 0; c < 2; ++c)
                {
                    auto* x = b.getWritePointer (c);
                    float held = 0.0f;
                    for (int k = 0; k < b.getNumSamples(); ++k)
                    {
                        if (k % hold == 0) held = crushBits (x[k], bits);
                        x[k] = held + nl * nz.pink();
                    }
                }
                toneFilter (b, sr, 9000.0, 150.0);
            };
            break;
        }

        case filtered:
        {
            // BARRIDO: < 5 el filtro se cierra en cada repetición, > 5 se abre. Se aplica a la original.
            const float sweep = ctx.u (2);
            const double q = 0.7 + 7.0 * std::pow (ctx.u (3), 1.5);
            const double octPerRepeat = std::abs (sweep - 0.5f) * 2.0 * 1.1;
            const bool opening = sweep > 0.5f;
            const Buffer original (in);
            e.width = 0.7f;
            e.perRepeat = [=] (Buffer& b, int i)
            {
                const float g = peak (b) / juce::jmax (1.0e-6f, peak (original));
                const double fc = opening ? juce::jmin (16000.0, 250.0 * std::pow (2.0, octPerRepeat * i))
                                          : juce::jmax (120.0, 9000.0 * std::pow (2.0, -octPerRepeat * i));
                b.makeCopyOf (original);
                toneFilter (b, sr, fc, 0.0, q);
                b.applyGain (g / juce::jmax (1.0f, (float) std::sqrt (q) * 0.8f));
            };
            break;
        }

        default:
            return in;
    }
    return run (in, ctx, e);
}
} // namespace exhale::fx::echo
