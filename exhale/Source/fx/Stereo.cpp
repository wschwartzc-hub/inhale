// ESTÉREO: dónde está la palabra. Todos son de inserción: devuelven la voz procesada, del mismo largo.
//
// Las copias desafinadas (DOBLE, MICROSHIFT) leen la región a velocidad constante, centradas en ella: en
// regiones de pocos segundos el corrimiento de tiempo queda en unos ms y no hace falta empalmar granos.
#include "ExDsp.h"

namespace exhale::fx::stereo
{
using namespace exhale::dsp;

namespace
{
enum { wide, doubler, microshift, autopan, orbit, bounce, narrow, distant };

// VELOCIDAD al tempo, de lenta a rápida (en negras): 1/2, 1/4D, 1/4, 1/8D, 1/4T, 1/8, 1/16D, 1/8T, 1/16, 1/16T, 1/32
constexpr double divisions[] = { 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

double divisionSeconds (const Context& ctx, int knob)
{
    return divisions[juce::jlimit (0, 10, juce::roundToInt (ctx.k[(size_t) knob]))] * ctx.beatSeconds();
}

double msToSamples (const Context& ctx, double ms)   { return ms * 0.001 * ctx.sampleRate; }
int msLen (const Context& ctx, double ms)            { return ctx.samples (ms * 0.001); }

// La entrada (siempre 2 canales) con rampas cortas en los bordes: de ahí leen las copias, que no arrancan con clic
Buffer softCopy (const Buffer& in, int ramp)
{
    const int n = in.getNumSamples();
    auto b = padded (in, n);
    ramp = juce::jmin (ramp, n / 4);
    if (ramp > 0) { fadeIn (b, ramp); fadeOut (b, ramp); }
    return b;
}

// Funde los bordes del resultado hacia la voz original (a su mismo nivel): así las copias atrasadas o
// adelantadas no dejan un salto en la primera ni en la última muestra.
void settleEdges (Buffer& y, const Buffer& in, int startLen, int endLen)
{
    const int n = juce::jmin (y.getNumSamples(), in.getNumSamples());
    const float a = rms (in), b = rms (y, 0, n);
    const float g = (a > 1.0e-6f && b > 1.0e-6f) ? juce::jlimit (0.25f, 4.0f, b / a) : 1.0f;
    startLen = juce::jmin (startLen, n / 2);
    endLen = juce::jmin (endLen, n / 2);
    for (int c = 0; c < 2; ++c)
    {
        auto* x = y.getWritePointer (c);
        const float* d = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
        for (int i = 0; i < startLen; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos ((float) pi * (float) i / (float) startLen);
            x[i] = g * d[i] + w * (x[i] - g * d[i]);
        }
        for (int i = 0; i < endLen; ++i)
        {
            const int k = n - 1 - i;
            const float w = 0.5f - 0.5f * std::cos ((float) pi * (float) i / (float) endLen);
            x[k] = g * d[k] + w * (x[k] - g * d[k]);
        }
    }
}

// TONO: inclinación (0.5 = plano)
void tiltBuffer (Buffer& b, float t, double sr)
{
    if (std::abs (t - 0.5f) < 0.01f) return;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        Tilt f;
        f.set (t, sr);
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i) x[i] = f.process (x[i]);
    }
}

// Posición de lectura de una copia desafinada: velocidad constante 'ratio', centrada en la región, atrasada 'delay'
double detunedPos (int i, double ratio, double centre, double delay)
{
    return ((double) i - centre) * ratio + centre - delay;
}

// Paneo de potencia constante de los dos canales de 'b', muestra a muestra
void applyPan (Buffer& b, const std::function<float (int)>& panAt)
{
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        float gL, gR;
        panGains (panAt (i), gL, gR);
        l[i] *= gL;
        r[i] *= gR;
    }
}

// Pasa-todo de Schroeder sobre un buffer completo (difunde sin colorear)
void allpass (std::vector<float>& x, int delay, float g)
{
    if (delay < 1 || delay >= (int) x.size()) return;
    std::vector<float> w (x.size(), 0.0f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float wd = i >= (size_t) delay ? w[i - (size_t) delay] : 0.0f;
        w[i] = x[i] + g * wd;
        x[i] = wd - g * w[i];
    }
}

// ============================================================================================ ANCHO
// Medio/lados: a los lados se suma una copia retrasada y difusa del centro (en mono se cancela del todo).
Buffer wideFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto x = padded (in, n);
    const float amount = 1.1f * ctx.u (0);
    const double delay = msToSamples (ctx, expMap (ctx.u (1), 1.5, 30.0));
    const float air = dbToGain (-6.0f + 16.0f * ctx.u (2));                      // estante de agudos de los lados
    const double centre = expMap (ctx.u (3), 50.0, 1200.0);                     // debajo de esto, todo al centro

    std::vector<float> mid ((size_t) n), side ((size_t) n), d ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        mid[(size_t) i] = 0.5f * (x.getSample (0, i) + x.getSample (1, i));
        side[(size_t) i] = 0.5f * (x.getSample (0, i) - x.getSample (1, i));
    }
    const auto soft = monoOf (softCopy (in, msLen (ctx, 3.0)));                   // la copia no arranca con clic
    for (int i = 0; i < n; ++i) d[(size_t) i] = readCubic (soft.data(), n, i - delay);
    allpass (d, msLen (ctx, 4.3), 0.5f);
    allpass (d, msLen (ctx, 2.9), 0.45f);

    Svf hpS, hpD;
    hpS.set (centre, 0.7, sr);
    hpD.set (centre, 0.7, sr);
    OnePoleLP lpS, lpD;
    lpS.set (sr, 3500.0);
    lpD.set (sr, 3500.0);
    auto out = make (n);
    for (int i = 0; i < n; ++i)
    {
        float s = hpS.hp (side[(size_t) i]);
        float e = hpD.hp (d[(size_t) i]);
        s += (air - 1.0f) * (s - lpS.process (s));
        e += (air - 1.0f) * (e - lpD.process (e));
        const float sides = s + amount * e;
        out.setSample (0, i, mid[(size_t) i] + sides);
        out.setSample (1, i, mid[(size_t) i] - sides);
    }
    settleEdges (out, in, 0, (int) delay + msLen (ctx, 14.0));
    // compensa a medias: en estéreo sube un poco, en mono baja un poco
    const float a = rms (in), b = rms (out);
    if (a > 1.0e-6f && b > 1.0e-6f) out.applyGain (std::sqrt (a / b));
    return out;
}

// ============================================================================================ DOBLE
// ADT: una segunda toma más tarde, apenas desafinada y que se adelanta y atrasa como un cantante.
Buffer doubleFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto src = monoOf (softCopy (in, msLen (ctx, 3.0)));
    const double ratio = std::pow (2.0, 30.0 * ctx.u (0) / 1200.0);                 // DESAFINE: 0..30 cents
    const double delay = msToSamples (ctx, 15.0 + 25.0 * ctx.u (1));                // RETARDO: 15..40 ms
    const float human = ctx.u (2);
    const double drift = msToSamples (ctx, 5.0 * human);                            // HUMANO: hasta ±5 ms
    const float width = ctx.u (3);
    const double centre = 0.5 * n;

    Lfo d1, d2, lv;
    d1.set (0.55, sr, Lfo::random, 0.0, ctx.seed + 1);
    d2.set (1.7, sr, Lfo::random, 0.0, ctx.seed + 2);
    lv.set (2.1, sr, Lfo::random, 0.0, ctx.seed + 3);
    Tilt tilt;                                                                      // la otra toma, un poco más opaca
    tilt.set (0.43f, sr);
    std::vector<float> dbl ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double d = delay + drift * (0.75 * d1.next() + 0.25 * d2.next());
        const float g = dbToGain (1.5f * human * lv.next());
        dbl[(size_t) i] = g * tilt.process (readCubic (src.data(), n, detunedPos (i, ratio, centre, d)));
    }

    // ANCHO: la voz a un lado y el doble al otro
    float dL, dR, vL, vR;
    panGains (-0.9f * width, dL, dR);
    panGains (0.9f * width, vL, vR);
    auto out = padded (in, n);
    auto* l = out.getWritePointer (0);
    auto* r = out.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        l[i] = l[i] * dL + 0.85f * vL * dbl[(size_t) i];
        r[i] = r[i] * dR + 0.85f * vR * dbl[(size_t) i];
    }
    const double shift = std::abs (ratio - 1.0) * centre;
    settleEdges (out, in, msLen (ctx, 4.0), (int) (delay + drift + shift) + msLen (ctx, 6.0));
    matchRms (out, in);
    return out;
}

// ============================================================================================ MICROSHIFT
// Dos copias apenas desafinadas (una abajo a la izquierda, otra arriba a la derecha) con retardos cortos.
Buffer microshiftFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto src = monoOf (softCopy (in, msLen (ctx, 3.0)));
    const double cents = 5.0 + 15.0 * ctx.u (0);                                    // DESAFINE: ±5..20 cents
    const double delayL = msToSamples (ctx, 2.0 + 18.0 * ctx.u (1)), delayR = delayL * 1.45 + msToSamples (ctx, 0.7);
    const float width = ctx.u (2);
    const double centre = 0.5 * n;
    const double rL = std::pow (2.0, -cents / 1200.0), rR = std::pow (2.0, cents / 1200.0);

    auto wet = make (n);
    float lL, lR, rrL, rrR;
    panGains (-width, lL, lR);
    panGains (width, rrL, rrR);
    for (int i = 0; i < n; ++i)
    {
        const float a = readCubic (src.data(), n, detunedPos (i, rL, centre, delayL));
        const float b = readCubic (src.data(), n, detunedPos (i, rR, centre, delayR));
        wet.setSample (0, i, 0.72f * (lL * a + rrL * b));
        wet.setSample (1, i, 0.72f * (lR * a + rrR * b));
    }
    tiltBuffer (wet, ctx.u (3), sr);                                                // TONO de las copias

    auto out = padded (in, n);
    addFrom (out, 0, wet, 0, n, 1.0f, 1.0f);
    const double shift = std::abs (rR - 1.0) * centre;
    settleEdges (out, in, msLen (ctx, 3.0) + (int) shift, (int) (delayR + shift) + msLen (ctx, 6.0));
    matchRms (out, in);
    return out;
}

// ============================================================================================ AUTOPAN
// VELOCIDAD = lo que tarda en ir de un lado al otro (un paso); un ciclo completo son dos pasos.
Buffer autopanFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double cycle = 2.0 * divisionSeconds (ctx, 0);
    const float depth = ctx.pingPong() ? juce::jmax (0.9f, ctx.u (1)) : ctx.u (1);
    const float hard = ctx.u (2);
    // FORMA: de seno a salto (los saltos nunca duran menos de ~4 ms)
    const double K = juce::jmin (0.4 + 25.0 * hard * hard, cycle / (pi * 0.004));
    const double tk = std::tanh (K);
    // INICIO: 0 izquierda, 5 al centro yendo a la derecha, 10 derecha. Con salto, el cambio cae en el paso.
    const double ph0 = 0.5 * ctx.u (3) - 0.23 * hard;

    auto out = padded (in, n);
    applyPan (out, [&] (int i)
    {
        const double p = ph0 + i / sr / cycle;
        return depth * (float) (-std::tanh (K * std::cos (twoPi * p)) / tk);
    });
    return out;
}

// ============================================================================================ ÓRBITA
// Da vueltas alrededor de la cabeza: izquierda, adelante, derecha, atrás. Atrás suena más bajo y oscuro, y la
// oreja del otro lado recibe menos agudos (sombra de la cabeza).
Buffer orbitFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double rate = expMap (ctx.u (0), 0.15, 5.0);
    const float radius = ctx.u (1), dist = ctx.u (2);
    const float panDepth = 0.35f + 0.65f * radius;
    const float backDb = 1.5f + 9.0f * dist;
    const double backLp = expMap (1.0 - dist, 1500.0, 9000.0);
    const double shadowLp = expMap (1.0 - radius, 2500.0, 12000.0);
    const double theta0 = -0.5 * pi;                                                // empieza a la izquierda, va hacia adelante

    auto out = padded (in, n);
    Svf lp[2];
    auto* l = out.getWritePointer (0);
    auto* r = out.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const double th = theta0 + twoPi * rate * i / sr;
        const float x = (float) std::sin (th), q = 0.5f * (1.0f - (float) std::cos (th));   // q: 0 adelante, 1 atrás
        if (i % 16 == 0)
        {
            const double fcBack = 18000.0 * std::pow (backLp / 18000.0, (double) q);
            for (int c = 0; c < 2; ++c)
            {
                const float shadow = juce::jmax (0.0f, c == 0 ? x : -x) * radius;
                lp[c].set (juce::jmin (fcBack, 18000.0 * std::pow (shadowLp / 18000.0, (double) shadow)), 0.6, sr);
            }
        }
        float gL, gR;
        panGains (x * panDepth, gL, gR);
        const float lvl = dbToGain (-backDb * q);
        l[i] = lp[0].lp (l[i]) * gL * lvl;
        r[i] = lp[1].lp (r[i]) * gR * lvl;
    }
    tiltBuffer (out, ctx.u (3), sr);
    matchRms (out, in, 6.0f);
    return out;
}

// ============================================================================================ REBOTE
// Momentos de los saltos (segundos desde el inicio): los pasos del PATRÓN o, en LIBRE, una división pareja.
std::vector<double> jumpTimes (const Context& ctx, double maxT)
{
    std::vector<double> v;
    const auto steps = ctx.patternSteps();
    if (steps.empty())
    {
        constexpr double straight[] = { 0.125, 0.25, 0.5, 1.0, 2.0 };              // PASO: 1/32 .. 1/2
        const double d = straight[juce::jlimit (0, 4, juce::roundToInt (ctx.u (0) * 4.0f))] * ctx.beatSeconds();
        for (int j = 0; j * d < maxT && v.size() < 4096; ++j) v.push_back (j * d);
        return v;
    }
    // con ritmo: PASO elige la rejilla (doble, normal o mitad de velocidad)
    const double grid = ctx.k[0] < 3.5f ? 0.5 : ctx.k[0] < 6.5f ? 1.0 : 2.0;
    const double stepS = ctx.stepSeconds() * grid;
    for (int bar = 0; bar < 4096; ++bar)
        for (double s : steps)
        {
            const double t = (bar * 16.0 + s) * stepS;
            if (t >= maxT || v.size() >= 4096) return v;
            v.push_back (t);
        }
    return v;
}

Buffer bounceFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double T = n / sr;
    const float width = ctx.u (1), smooth = ctx.u (2), chance = ctx.u (3);
    juce::Random rng ((juce::int64) ctx.seed * 104729 + 7);

    // un lugar por tramo: alterna izquierda/derecha o, con AZAR, salta a un lugar al azar (siempre lejos del anterior)
    std::vector<double> at;
    std::vector<float> pos;
    float cur = -(1.0f - 0.4f * chance * rng.nextFloat());                          // empieza a la izquierda
    pos.push_back (cur);
    for (double t : jumpTimes (ctx, T))
    {
        if (t <= 1.0e-9) continue;                                                  // el 0 es el lugar inicial
        float next = (cur < 0.0f ? 1.0f : -1.0f) * (1.0f - 0.4f * chance * rng.nextFloat());
        if (rng.nextFloat() < chance)
        {
            for (int tries = 0; tries < 16; ++tries)
            {
                const float p = rng.nextFloat() * 2.0f - 1.0f;
                if (std::abs (p - cur) >= 0.8f) { next = p; break; }
            }
        }
        cur = next;
        at.push_back (t);
        pos.push_back (cur);
    }

    // SUAVIDAD: el salto dura de ~4 ms a casi todo el tramo
    auto out = padded (in, n);
    const double soft = std::pow ((double) smooth, 1.5) * 0.95;
    size_t j = 0;                                                                   // saltos que ya empezaron
    applyPan (out, [&] (int i)
    {
        const double t = i / sr;
        while (j < at.size() && t >= at[j]) ++j;
        if (j == 0) return width * pos[0];
        const double start = at[j - 1], interval = (j < at.size() ? at[j] : T) - start;
        const double glide = juce::jmax (0.004, soft * interval);
        const float w = (float) juce::jlimit (0.0, 1.0, (t - start) / glide);
        return width * lerp (pos[j - 1], pos[j], w * w * (3.0f - 2.0f * w));
    });
    return out;
}

// ============================================================================================ ESTRECHO
// Cierra la imagen al centro y, con CANTIDAD, también la banda (la voz se achica: lo que sigue se siente enorme).
Buffer narrowFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float amount = ctx.u (0);
    auto out = padded (in, n);
    setWidth (out, 1.0f - amount);

    const float focus = std::pow (amount, 1.5f);
    if (focus > 0.01f)
    {
        const double hpHz = expMap (focus, 20.0, 190.0), lpHz = expMap (1.0 - focus, 6000.0, 20000.0);
        for (int c = 0; c < 2; ++c)
        {
            Svf hp, lp;
            hp.set (hpHz, 0.7, sr);
            lp.set (lpHz, 0.7, sr);
            auto* y = out.getWritePointer (c);
            for (int i = 0; i < n; ++i) y[i] = lp.lp (hp.hp (y[i]));
        }
    }
    tiltBuffer (out, ctx.u (1), sr);
    matchRms (out, in);
    return out;
}

// ============================================================================================ LEJOS
// Se aleja: el directo baja y se oscurece, y suben las primeras reflexiones y una sala corta.
Buffer distantFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float dist = ctx.u (0), tone = ctx.u (1), room = ctx.u (2), width = ctx.u (3);

    // directo: aire que se come los agudos y menos cuerpo (sin efecto de proximidad)
    const double lpHz = expMap (1.0 - dist, 2200.0, 16000.0) * std::pow (2.0, (tone - 0.5) * 2.0);
    const double hpHz = expMap (dist, 40.0, 220.0);
    auto direct = padded (in, n);
    for (int c = 0; c < 2; ++c)
    {
        Svf lp, hp;
        lp.set (lpHz, 0.6, sr);
        hp.set (hpHz, 0.6, sr);
        auto* y = direct.getWritePointer (c);
        for (int i = 0; i < n; ++i) y[i] = hp.hp (lp.lp (y[i]));
    }
    const auto m = monoOf (softCopy (direct, msLen (ctx, 3.0)));                  // las reflexiones no arrancan con clic
    const float mRms = rms (direct);

    // la sala sigue sonando después de la palabra (inserción más larga que la región: el render la suma)
    const int extra = juce::jmin (ctx.tailSamples(), ctx.samples (0.25 + 0.9 * room));
    const int total = n + extra;

    // primeras reflexiones: más tarde cuanto más grande la sala, más fuertes cuanto más lejos
    auto wet = make (total);
    const double scale = 0.7 + 0.9 * room;
    const double tapsL[] = { 7.1, 11.3, 17.9, 23.3, 31.7, 41.9 }, tapsR[] = { 8.3, 13.7, 19.1, 27.1, 35.3, 47.3 };
    for (int c = 0; c < 2; ++c)
    {
        auto* y = wet.getWritePointer (c);
        float g = 0.75f;
        for (int k = 0; k < 6; ++k, g *= 0.8f)
        {
            const int d = msLen (ctx, (c == 0 ? tapsL[k] : tapsR[k]) * scale);
            const float s = (k % 2 == 0 ? 1.0f : 0.85f) * g;
            for (int i = d; i < juce::jmin (total, n + d); ++i) y[i] += s * m[(size_t) (i - d)];
        }
        OnePoleLP lp;
        lp.set (sr, lpHz * 0.7);
        for (int i = 0; i < total; ++i) y[i] = lp.process (y[i]);
    }
    const int win = juce::jmin (total, juce::jmax (n, ctx.samples (0.3)));      // los niveles se miden aquí
    float er = rms (wet, 0, win);
    if (er > 1.0e-6f) wet.applyGain (mRms / er * room * (0.35f + 0.65f * dist) * 0.8f);

    // sala corta
    FdnReverb::Settings s;
    s.rt60 = 0.3 + 0.9 * room;
    s.roomScale = 0.35f + 0.4f * room;
    s.dampHz = (float) juce::jmin (9000.0, lpHz * 0.8);
    s.modulation = 0.15f;
    s.diffusion = 0.8f;
    s.seed = ctx.seed;
    auto tail = reverb (m, total, sr, s);
    const float tr = rms (tail, 0, win);
    if (tr > 1.0e-6f) tail.applyGain (mRms / tr * room * (0.25f + 0.75f * dist));
    addFrom (wet, 0, tail, 0, total, 1.0f, 1.0f);
    setWidth (wet, 1.6f * width);                                                   // ANCHO de la sala
    fadeOut (wet, juce::jmin (extra / 2 + 1, msLen (ctx, 60.0)));                   // el final de la cola, sin corte

    auto out = padded (direct, total);
    out.applyGain (dbToGain (-(2.0f + 10.0f * dist)));
    addFrom (out, 0, wet, 0, total, 1.0f, 1.0f);
    tiltBuffer (out, 0.5f + 0.6f * (tone - 0.5f), sr);

    // nivel (medido en la palabra): más bajo cuanto más lejos (−1 .. −7 dB)
    const float a = rms (in), b = rms (out, 0, n);
    if (a > 1.0e-6f && b > 1.0e-6f) out.applyGain (juce::jlimit (dbToGain (-24.0f), dbToGain (24.0f), a / b));
    out.applyGain (dbToGain (-(1.0f + 6.0f * dist)));
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case wide:       return { { 6.0f, 6.0f, 6.0f, 4.0f }, false };
        case doubler:    return { { 3.0f, 4.0f, 5.0f, 7.0f }, false };
        case microshift: return { { 4.0f, 4.0f, 8.0f, 5.0f }, false };
        case autopan:    return { { 5.0f, 8.0f, 3.0f, 0.0f }, false };
        case orbit:      return { { 6.0f, 7.0f, 5.0f, 5.0f }, false };
        case bounce:     return { { 5.0f, 8.0f, 2.0f, 3.0f }, true };
        case narrow:     return { { 8.0f, 5.0f, 5.0f, 5.0f }, false };
        case distant:    return { { 5.0f, 5.0f, 5.0f, 6.0f }, false };
        default:         return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    switch (effect)
    {
        case wide:       return wideFx (in, ctx);
        case doubler:    return doubleFx (in, ctx);
        case microshift: return microshiftFx (in, ctx);
        case autopan:    return autopanFx (in, ctx);
        case orbit:      return orbitFx (in, ctx);
        case bounce:     return bounceFx (in, ctx);
        case narrow:     return narrowFx (in, ctx);
        case distant:    return distantFx (in, ctx);
        default:         return in;
    }
}
} // namespace exhale::fx::stereo
