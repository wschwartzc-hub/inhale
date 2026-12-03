// MOVIMIENTO: modulación de la palabra. Todos son de inserción: devuelven la voz procesada, del mismo largo.
//
// La región entra completa, así que las copias moduladas leen la voz directamente (interpolación cúbica) en
// vez de pasar por una línea de retardo: pueden ir atrasadas (chorus, ensamble) o adelantadas (vibrato).
// Los bordes del resultado se funden hacia la voz original, para que la primera y la última muestra no salten.
#include "ExDsp.h"

namespace exhale::fx::motion
{
using namespace exhale::dsp;

namespace
{
enum { chorus, flanger, phaser, vibrato, tremolo, rotary, ensemble, warble };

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

// Camino de lectura para una afinación que cambia (cents por muestra): pos = i + desvío. El desvío empieza en 0
// y se le quita la deriva, para que la afinación media no cambie.
std::vector<double> readPath (const std::vector<float>& cents)
{
    const int n = (int) cents.size();
    std::vector<double> d ((size_t) n, 0.0);
    double acc = 0.0;
    for (int i = 1; i < n; ++i)
    {
        acc += std::pow (2.0, cents[(size_t) i - 1] / 1200.0) - 1.0;
        d[(size_t) i] = acc;
    }
    double num = 0.0, den = 0.0;
    for (int i = 0; i < n; ++i) { num += (double) i * d[(size_t) i]; den += (double) i * i; }
    const double b = den > 0.0 ? num / den : 0.0;
    for (int i = 0; i < n; ++i) d[(size_t) i] += (double) i * (1.0 - b);
    return d;
}

// LFO de forma continua (FORMA): 0 seno, 1/3 triángulo, 2/3 casi cuadrada, 1 azar (cada medio ciclo un pico
// de altura distinta). Fase en ciclos; todas empiezan en 0 y suben.
struct ShapeLfo
{
    ShapeLfo (float morph, double cycles, juce::uint32 seed) : m (juce::jlimit (0.0f, 1.0f, morph))
    {
        juce::Random r ((juce::int64) seed * 7919 + 101);
        const int count = (int) std::ceil (juce::jmax (0.0, cycles) * 2.0) + 4;
        rnd.resize ((size_t) count);
        for (int k = 0; k < count; ++k)
            rnd[(size_t) k] = (k % 2 == 1 ? 1.0f : -1.0f) * (0.3f + 0.7f * r.nextFloat());
        rnd[0] = -rnd[1];
    }

    float at (double p) const
    {
        p = juce::jmax (0.0, p);
        const double f = p - std::floor (p);
        const float s = (float) std::sin (twoPi * f);
        const double f4 = f + 0.25 - std::floor (f + 0.25);
        const float tri = 1.0f - 4.0f * std::abs ((float) f4 - 0.5f);
        const float sq = softClip (s * 6.0f);
        const double q = 2.0 * p + 0.5;
        const int k = juce::jlimit (0, (int) rnd.size() - 2, (int) std::floor (q));
        const float rn = lerp (rnd[(size_t) k], rnd[(size_t) k + 1], 0.5f - 0.5f * std::cos ((float) (pi * (q - std::floor (q)))));
        const float shapes[4] = { s, tri, sq, rn };
        const float x = m * 3.0f;
        const int i = juce::jmin (2, (int) x);
        return lerp (shapes[i], shapes[i + 1], x - (float) i);
    }

    float m;
    std::vector<float> rnd;
};

// Lee los dos canales por el camino dado
Buffer readAlong (const Buffer& src, const std::vector<double>& pos)
{
    const int n = src.getNumSamples();
    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        const float* x = src.getReadPointer (c);
        auto* y = out.getWritePointer (c);
        for (int i = 0; i < n; ++i) y[i] = readCubic (x, n, pos[(size_t) i]);
    }
    return out;
}

int pathEndLen (const Context& ctx, const std::vector<double>& pos)
{
    const int n = (int) pos.size();
    return msLen (ctx, 6.0) + (int) std::ceil (std::abs (pos[(size_t) n - 1] - (n - 1)));
}

// ============================================================================================ CHORUS
Buffer chorusFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto src = monoOf (softCopy (in, msLen (ctx, 3.0)));
    const double rate = expMap (ctx.u (0), 0.1, 6.0);
    const int voices = 1 + juce::roundToInt (ctx.u (2) * 3.0f);
    const float width = ctx.u (3);
    // CANTIDAD: cuánto se mueve el retardo; rápido se limita para que no desafine de más
    const double maxDev = 0.004 + 0.016 * ctx.u (1);
    const double amp = juce::jmin (msToSamples (ctx, 0.25 + 3.5 * std::pow (ctx.u (1), 1.3)), maxDev / (twoPi * rate) * sr);
    const double lrPhase = 0.25 * width;           // izquierda y derecha se mueven desfasadas
    const float gv = 0.8f / std::sqrt ((float) voices);

    auto out = padded (in, n);                     // la voz seca, tal cual
    auto* oL = out.getWritePointer (0);
    auto* oR = out.getWritePointer (1);
    for (int v = 0; v < voices; ++v)
    {
        const double base = msToSamples (ctx, 10.0 + 18.0 * (v + 0.5) / voices) + 1.3 * amp;   // 10..28 ms
        const double ph = (double) v / voices;
        const int slot = v % 2 == 0 ? v / 2 : voices - 1 - v / 2;                               // vecinas a lados opuestos
        const float pos = voices == 1 ? 0.0f : -1.0f + 2.0f * ((float) slot + 0.5f) / (float) voices;
        float gL, gR;
        panGains (pos * width, gL, gR);
        Lfo drift;
        drift.set (0.05 + rate * 0.43, sr, Lfo::random, 0.0, ctx.seed + 13u * (juce::uint32) v);
        OnePoleLP lpL, lpR;
        lpL.set (sr, 9000.0);
        lpR.set (sr, 9000.0);
        const double inc = rate / sr;
        for (int i = 0; i < n; ++i)
        {
            const double p = ph + inc * i;
            const double dr = 0.3 * amp * drift.next();
            const double dL = base + amp * std::sin (twoPi * p) + dr;
            const double dR = base + amp * std::sin (twoPi * (p + lrPhase)) + dr;
            oL[i] += gv * gL * lpL.process (readCubic (src.data(), n, i - dL));
            oR[i] += gv * gR * lpR.process (readCubic (src.data(), n, i - dR));
        }
    }
    settleEdges (out, in, msLen (ctx, 3.0), msLen (ctx, 32.0) + (int) (2.0 * amp));
    matchRms (out, in);
    return out;
}

// ============================================================================================ FLANGER
Buffer flangerFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto dry = padded (in, n);
    const auto src = softCopy (in, msLen (ctx, 2.0));
    const double rate = expMap (ctx.u (0), 0.08, 8.0);
    const double dMin = msToSamples (ctx, 0.3), dMax = msToSamples (ctx, 0.9 + 7.1 * ctx.u (1));
    const float fb = juce::jlimit (-0.88f, 0.88f, (ctx.k[2] - 5.0f) / 5.0f * 0.88f);   // 5 = sin realimentación
    const double spread = 0.5 * ctx.u (3);                                              // desfase del LFO derecho

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        DelayLine dl;
        dl.prepare ((int) dMax + 8);
        const float* x = src.getReadPointer (c);
        const float* d = dry.getReadPointer (c);
        auto* y = out.getWritePointer (c);
        double p = 0.75 + (c == 1 ? spread : 0.0);       // empieza en el retardo mínimo: el barrido baja desde los agudos
        const double inc = rate / sr;
        for (int i = 0; i < n; ++i)
        {
            const double delay = dMin * std::pow (dMax / dMin, 0.5 + 0.5 * std::sin (twoPi * p));
            const float r = dl.read (delay);
            dl.push (x[i] + fb * r);
            y[i] = d[i] + r;
            p += inc;
        }
    }
    settleEdges (out, in, 0, msLen (ctx, 12.0));
    matchRms (out, in);
    return out;
}

// ============================================================================================ PHASER
Buffer phaserFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto dry = padded (in, n);
    const int stages = 2 + 2 * juce::roundToInt (ctx.u (3) * 5.0f);                   // 2..12
    const float fb = 0.8f * ctx.u (2);
    const double rate = expMap (ctx.u (0), 0.08, 8.0);
    const double fLo = 160.0, fHi = juce::jmin (sr * 0.4, fLo * std::pow (2.0, 1.5 + 5.0 * ctx.u (1)));

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        float z[12] {};
        float last = 0.0f;
        const float* x = dry.getReadPointer (c);
        auto* y = out.getWritePointer (c);
        double p = 0.75 + 0.06 * c;                      // empieza abajo y sube; la derecha va un poco adelante
        const double inc = rate / sr;
        for (int i = 0; i < n; ++i)
        {
            const double fc = fLo * std::pow (fHi / fLo, 0.5 + 0.5 * std::sin (twoPi * p));
            const float t = (float) std::tan (pi * fc / sr);
            const float a = (t - 1.0f) / (t + 1.0f);
            float s = x[i] + fb * last;
            for (int k = 0; k < stages; ++k)
            {
                const float yk = a * s + z[k];
                z[k] = s - a * yk;
                s = yk;
            }
            last = s;
            y[i] = 0.5f * (x[i] + s);
            p += inc;
        }
    }
    matchRms (out, in);
    return out;
}

// ============================================================================================ VIBRATO
Buffer vibratoFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double rate = expMap (ctx.u (0), 3.0, 12.0);
    const double depth = expMap (ctx.u (1), 8.0, 240.0);                               // cents
    const ShapeLfo lfo (ctx.u (2), rate * n / sr, ctx.seed);
    std::vector<float> cents ((size_t) n);
    for (int i = 0; i < n; ++i) cents[(size_t) i] = (float) (depth * lfo.at (rate * i / sr));
    const auto pos = readPath (cents);

    auto out = readAlong (softCopy (in, msLen (ctx, 2.0)), pos);
    settleEdges (out, in, 0, pathEndLen (ctx, pos));
    tiltBuffer (out, ctx.u (3), sr);
    matchRms (out, in);
    return out;
}

// ============================================================================================ TRÉMOLO
Buffer tremoloFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double period = divisionSeconds (ctx, 0);
    const float depth = ctx.u (1), hard = ctx.u (2);
    // FORMA: de seno a corte cuadrado (los flancos nunca bajan de ~2.5 ms)
    const double K = juce::jmin (0.4 + 30.0 * hard * hard, period / (pi * 0.0025));
    const double tk = std::tanh (K);
    // suave: el pico cae en el paso; duro: el pulso ya está al 90 % en el paso
    const double shift = std::acos (juce::jlimit (-1.0, 1.0, std::atanh (0.8 * tk) / K)) / twoPi * juce::jmin (1.0, 3.0 * hard);
    // ANCHO: la derecha mezcla el pulso con el de contratiempo (en 10, izquierda y derecha se turnan)
    const float alt = ctx.pingPong() ? 1.0f : ctx.u (3);
    auto gain = [&] (double p)
    {
        const float s = (float) (0.5 + 0.5 * std::tanh (K * std::cos (twoPi * p)) / tk);
        return 1.0f - depth * (1.0f - s);
    };

    auto out = padded (in, n);
    auto* l = out.getWritePointer (0);
    auto* r = out.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const double p = i / sr / period - shift;
        const float g = gain (p);
        l[i] *= g;
        r[i] *= lerp (g, gain (p + 0.5), alt);
    }
    matchRms (out, in, 6.0f);
    return out;
}

// ============================================================================================ ROTATIVO
Buffer rotaryFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double T = n / sr;
    auto m = monoOf (softCopy (in, msLen (ctx, 2.0)));

    // SATURACIÓN: el amplificador del gabinete
    const float drv = ctx.u (3);
    float ref = 0.0f;
    for (auto v : m) ref = juce::jmax (ref, std::abs (v));
    if (drv > 0.01f && ref > 1.0e-6f)
    {
        const float pre = 1.0f + 14.0f * drv * drv, norm = softClip (pre);
        Svf dc;                                                  // la saturación de una onda asimétrica deja continua
        dc.set (25.0, 0.7, sr);
        for (auto& v : m) v = dc.hp (ref * softClip (v / ref * pre) / norm);
    }

    // cruce a 800 Hz (dos biquads de cada lado): graves al tambor, agudos a la bocina
    std::vector<float> lo ((size_t) n), hi ((size_t) n);
    {
        Biquad l1, l2, h1, h2;
        l1.set (Biquad::lowPass, sr, 800.0);
        l2 = l1;
        h1.set (Biquad::highPass, sr, 800.0);
        h2 = h1;
        OnePoleLP cab;
        cab.set (sr, 7500.0);
        for (int i = 0; i < n; ++i)
        {
            const float v = cab.process (m[(size_t) i]);
            lo[(size_t) i] = l2.process (l1.process (v));
            hi[(size_t) i] = h2.process (h1.process (v));
        }
    }

    // DISTANCIA: micrófonos cerca (modulación profunda, muy abierto) o lejos (más suave, con sala)
    const float far = ctx.u (2);
    const float amH = lerp (0.8f, 0.4f, far), amD = lerp (0.4f, 0.18f, far);
    const double dopH = msToSamples (ctx, lerp (0.5f, 0.3f, far)), dopD = msToSamples (ctx, lerp (0.3f, 0.18f, far));
    const double baseH = msToSamples (ctx, 1.2), baseD = msToSamples (ctx, 1.0);
    const double micAngle = pi * lerp (0.5f, 0.3f, far);

    // VELOCIDAD y RAMPA: la bocina llega rápido a su velocidad, el tambor tarda más (inercia)
    const double fast = expMap (ctx.u (0), 0.7, 7.5);                // de coral (lento) a trémolo (rápido)
    const double ramp = juce::jlimit (-1.0, 1.0, (ctx.k[1] - 5.0) / 5.0);
    const double slow = fast * std::pow (5.0, -std::abs (ramp));
    const double from = ramp >= 0.0 ? slow : fast, to = ramp >= 0.0 ? fast : slow;
    const double tauH = juce::jmax (0.05, 0.4 * T), tauD = juce::jmax (0.12, 1.0 * T);

    auto out = make (n);
    double thH = -micAngle, thD = micAngle;              // la bocina empieza apuntando al micrófono izquierdo
    Svf tone[2];
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double hr = to + (from - to) * std::exp (-t / tauH);
        const double dr = 0.86 * (to + (from - to) * std::exp (-t / tauD));
        for (int c = 0; c < 2; ++c)
        {
            const double phi = c == 0 ? -micAngle : micAngle;
            const double rh = std::cos (thH - phi), rd = std::cos (thD - phi);
            if (i % 16 == 0) tone[c].set (2200.0 * std::pow (8.0, 0.5 + 0.5 * rh), 0.6, sr);   // más brillo de frente
            const float hs = tone[c].lp (readCubic (hi.data(), n, i - (baseH - dopH * rh)));
            const float ds = readCubic (lo.data(), n, i - (baseD - dopD * rd));
            out.setSample (c, i, hs * (1.0f - amH * 0.5f * (float) (1.0 - rh)) + ds * (1.0f - amD * 0.5f * (float) (1.0 - rd)));
        }
        thH += twoPi * hr / sr;
        thD -= twoPi * dr / sr;                          // el tambor gira al revés
    }

    // la sala del gabinete cuando los micrófonos se alejan
    if (far > 0.02f)
    {
        const auto mono = monoOf (out);
        const double tapsL[] = { 9.7, 15.1, 22.3, 29.9 }, tapsR[] = { 11.9, 17.3, 25.1, 33.7 };
        const float gains[] = { 0.5f, 0.4f, 0.3f, 0.22f };
        for (int c = 0; c < 2; ++c)
        {
            auto* y = out.getWritePointer (c);
            for (int k = 0; k < 4; ++k)
            {
                const int d = msLen (ctx, c == 0 ? tapsL[k] : tapsR[k]);
                const float g = 0.6f * far * gains[k];
                for (int i = d; i < n; ++i) y[i] += g * mono[(size_t) (i - d)];
            }
        }
    }
    settleEdges (out, in, msLen (ctx, 2.0), msLen (ctx, 6.0 + 30.0 * far));
    matchRms (out, in);
    return out;
}

// ============================================================================================ ENSAMBLE
Buffer ensembleFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const auto src = monoOf (softCopy (in, msLen (ctx, 3.0)));
    const int voices = 3 + juce::roundToInt (ctx.u (2) * 5.0f);                        // 3..8
    const double rate = expMap (ctx.u (0), 0.15, 5.0);
    const double spread = 3.0 + 22.0 * ctx.u (1);                                       // ± cents de las voces
    const double amp = juce::jmin (msToSamples (ctx, 0.3 + 2.2 * ctx.u (1)), 0.012 / (twoPi * rate) * sr);
    const double fastRate = 5.5 + rate, fastAmp = msToSamples (ctx, 0.05 + 0.08 * ctx.u (1));   // brillo
    const float width = ctx.u (3);
    const double centre = 0.5 * n;
    juce::Random rng ((juce::int64) ctx.seed * 3571 + 11);

    // cada voz desafinada lee a velocidad constante (sin empalmes) con un retardo que además ondula; con ANCHO,
    // su copia izquierda y la derecha ondulan a contrafase y van abiertas
    auto wet = make (n);
    const float gv = 1.1f / std::sqrt ((float) voices);
    const double lrPhase = 0.5 * width, lrDelay = msToSamples (ctx, 1.3 * width);
    for (int v = 0; v < voices; ++v)
    {
        const double s = -1.0 + 2.0 * v / (voices - 1);
        const double ratio = std::pow (2.0, spread * s * (0.85 + 0.3 * rng.nextFloat()) / 1200.0);
        const double gold = v * 0.618034 - std::floor (v * 0.618034);
        const double base = msToSamples (ctx, 8.0 + 9.0 * gold) + amp + fastAmp + 1.0;
        const double ph = (double) v / voices, phFast = gold;
        const int slot = v % 2 == 0 ? v / 2 : voices - 1 - v / 2;                       // agudas y graves a los dos lados
        float gL, gR;
        panGains (width * (-1.0f + 2.0f * (float) slot / (float) (voices - 1)), gL, gR);
        auto* oL = wet.getWritePointer (0);
        auto* oR = wet.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double fastMod = fastAmp * std::sin (twoPi * (fastRate * t + phFast));
            const double dL = base + amp * std::sin (twoPi * (rate * t + ph)) + fastMod;
            const double dR = base + lrDelay + amp * std::sin (twoPi * (rate * t + ph + lrPhase)) + fastMod * (1.0 - 2.0 * width);
            const double p = ((double) i - centre) * ratio + centre;
            oL[i] += gv * gL * readCubic (src.data(), n, p - dL);
            oR[i] += gv * gR * readCubic (src.data(), n, p - dR);
        }
    }
    for (int c = 0; c < 2; ++c)
    {
        OnePoleLP lp;
        lp.set (sr, 8500.0);
        auto* y = wet.getWritePointer (c);
        for (int i = 0; i < n; ++i) y[i] = lp.process (y[i]);
    }

    auto out = padded (in, n);
    out.applyGain (0.55f);
    addFrom (out, 0, wet, 0, n, 1.0f, 1.0f);
    const double maxShift = std::abs (std::pow (2.0, spread * 1.15 / 1200.0) - 1.0) * centre;
    settleEdges (out, in, msLen (ctx, 4.0) + (int) maxShift, msLen (ctx, 22.0) + (int) (maxShift + amp));
    matchRms (out, in);
    return out;
}

// ============================================================================================ BAMBOLEO
Buffer warbleFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double rate = expMap (ctx.u (0), 0.3, 6.0);
    const double depth = expMap (ctx.u (1), 5.0, 140.0);                               // cents
    const float z = ctx.u (2);                                                         // AZAR: parte al azar

    // afinación: bamboleo periódico (empieza bajando, como un disco que frena) + vaivén al azar + aleteo
    Lfo r1, r2, fl;
    r1.set (rate * 0.9, sr, Lfo::random, 0.0, ctx.seed);
    r2.set (rate * 2.3, sr, Lfo::random, 0.0, ctx.seed + 5);
    fl.set (8.5, sr, Lfo::random, 0.0, ctx.seed + 9);
    std::vector<float> cents ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double per = -std::sin (twoPi * rate * i / sr);
        const double rnd = 1.4 * (0.7 * r1.next() + 0.3 * r2.next());
        cents[(size_t) i] = (float) (depth * ((1.0 - z) * per + z * rnd + 0.08 * fl.next()));
    }
    const auto pos = readPath (cents);
    auto out = readAlong (softCopy (in, msLen (ctx, 2.0)), pos);
    settleEdges (out, in, 0, pathEndLen (ctx, pos));

    // TONO: abajo oscuro, angosto y algo saturado (lo-fi); arriba limpio
    const float tone = ctx.u (3);
    saturate (out, 0.5f * (1.0f - tone) * (1.0f - tone));
    const double lpHz = expMap (tone, 1800.0, 20000.0), hpHz = expMap (1.0 - tone, 25.0, 280.0);
    for (int c = 0; c < 2; ++c)
    {
        Svf lp1, lp2, hp;
        lp1.set (lpHz, 0.6, sr);
        lp2.set (lpHz, 0.6, sr);
        hp.set (hpHz, 0.7, sr);
        auto* y = out.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float v = y[i];
            if (lpHz < 16000.0) v = lp2.lp (lp1.lp (v));
            if (hpHz > 30.0) v = hp.hp (v);
            y[i] = v;
        }
    }
    matchRms (out, in);
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case chorus:   return { { 5.5f, 5.0f, 6.0f, 7.0f }, false };
        case flanger:  return { { 4.5f, 6.0f, 7.5f, 4.0f }, false };
        case phaser:   return { { 5.0f, 6.0f, 5.0f, 4.0f }, false };
        case vibrato:  return { { 5.0f, 5.0f, 0.0f, 5.0f }, false };
        case tremolo:  return { { 8.0f, 8.0f, 4.0f, 3.0f }, false };
        case rotary:   return { { 9.0f, 7.5f, 4.0f, 3.0f }, false };
        case ensemble: return { { 5.0f, 5.0f, 6.0f, 8.0f }, false };
        case warble:   return { { 6.0f, 5.0f, 4.0f, 4.0f }, false };
        default:       return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    switch (effect)
    {
        case chorus:   return chorusFx (in, ctx);
        case flanger:  return flangerFx (in, ctx);
        case phaser:   return phaserFx (in, ctx);
        case vibrato:  return vibratoFx (in, ctx);
        case tremolo:  return tremoloFx (in, ctx);
        case rotary:   return rotaryFx (in, ctx);
        case ensemble: return ensembleFx (in, ctx);
        case warble:   return warbleFx (in, ctx);
        default:       return in;
    }
}
} // namespace exhale::fx::motion
