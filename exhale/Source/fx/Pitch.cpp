// TONO: octavas, armonías, formantes, la cinta que se frena o arranca, la caída y el robot. Todos son de
// inserción: la voz procesada reemplaza a la palabra.
//
// La afinación se cambia con un PSOLA propio: una marca en cada pulso de la voz (el pico de energía de cada
// periodo, guiado por detectPitch) y granos de dos periodos que se vuelven a poner más juntos o más
// separados. Con las marcas sobre los pulsos (y no en cualquier punto del periodo, como el psola de ExDsp)
// la octava abajo y los intervalos no enteros (terceras, quintas) quedan limpios. Las consonantes (sin tono)
// no cambian de afinación. Al final la voz procesada sigue la envolvente de la original: mismo volumen.
#include "ExDsp.h"

namespace exhale::fx::pitch
{
using namespace exhale::dsp;

namespace
{
enum { octaveUp, octaveDown, harmony, formantFx, tapeStop, tapeStart, dive, robot };

// razón de afinación según el momento (segundos) y la afinación de la voz en ese grano (Hz)
using RatioFn = std::function<double (double, double)>;
// factor de formantes según el momento (1 = natural, 2 = una octava más arriba: voz más chica)
using FormantFn = std::function<double (double)>;

// ============================================================================================ análisis
struct Marks
{
    std::vector<double> pos;      // una marca por periodo (en muestras); cada 5 ms donde no hay tono
    std::vector<char> voiced;
};

// Rellena huecos cortos, quita saltos de octava sueltos y tramos con tono demasiado cortos
void cleanTrack (PitchTrack& pt)
{
    float* f = pt.f0.data();
    const int F = (int) pt.f0.size();
    for (int i = 1; i < F; ++i)
    {
        if (f[i] > 0.0f || f[i - 1] <= 0.0f) continue;
        int j = i;
        while (j < F && f[j] <= 0.0f) ++j;
        if (j < F && j - i <= 2 && std::abs (std::log2 (f[j] / f[i - 1])) < 0.3f)
            for (int k = i; k < j; ++k)
                f[k] = f[i - 1] + (f[j] - f[i - 1]) * (float) (k - i + 1) / (float) (j - i + 1);
        i = j;
    }
    for (int a = 0; a < F;)
    {
        if (f[a] <= 0.0f) { ++a; continue; }
        int b = a;
        while (b < F && f[b] > 0.0f) ++b;
        if (b - a < 3)
            std::fill (f + a, f + b, 0.0f);
        else
        {
            std::vector<float> v (f + a, f + b);
            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
            const float med = v[v.size() / 2];
            for (int i = a; i < b; ++i)
            {
                const float o = std::log2 (f[i] / med), r = std::round (o);
                if (std::abs (r) > 0.5f && std::abs (o - r) < 0.3f) f[i] /= std::exp2 (r);
            }
        }
        a = b;
    }
}

// Energía suavizada (x² con dos medias móviles centradas de L muestras): un pico en cada pulso de la voz
std::vector<float> energy (const float* x, int n, int L)
{
    std::vector<float> a ((size_t) n), b ((size_t) n);
    std::vector<double> c ((size_t) n + 1, 0.0);
    float* pa = a.data();
    float* pb = b.data();
    double* pc = c.data();
    for (int i = 0; i < n; ++i) pa[i] = x[i] * x[i];
    const int h = L / 2;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < n; ++i) pc[i + 1] = pc[i] + pa[i];
        for (int i = 0; i < n; ++i)
        {
            const int lo = juce::jmax (0, i - h), hi = juce::jmin (n, i - h + L);
            pb[i] = (float) ((pc[hi] - pc[lo]) / L);
        }
        std::swap (pa, pb);
    }
    return std::vector<float> (pa, pa + n);
}

Marks findMarks (const float* x, int n, double sr)
{
    Marks mk;
    if (n <= 0) return mk;
    auto pt = detectPitch (x, n, sr);
    cleanTrack (pt);
    const float med = pt.median();
    const double Tu = sr * 0.005;
    const int L = juce::jmax (2, (int) std::lround ((med > 0.0f ? sr / med : Tu) / 5.0));
    const auto e = energy (x, n, L);
    const float* ep = e.data();

    double last = -1.0, lastT = Tu;
    bool lastV = false;
    for (;;)
    {
        const double probe = last < 0.0 ? 0.0 : last + lastT;
        if (probe >= n) break;
        const float f = pt.at (probe);
        if (f <= 0.0f)
        {
            mk.pos.push_back (probe);
            mk.voiced.push_back (0);
            last = probe; lastT = Tu; lastV = false;
            continue;
        }
        // primera marca de un tramo con tono: el pico del primer periodo; después, cerca de un periodo más
        const double T = juce::jlimit (sr / 1000.0, sr / 50.0, sr / f);
        const double lo = lastV ? last + 0.7 * T : probe;
        const double hi = lastV ? last + 1.3 * T : probe + T;
        const double pred = lastV ? last + T : -1.0;
        const int i0 = juce::jmax (0, (int) std::ceil (lo)), i1 = juce::jmin (n - 1, (int) std::floor (hi));
        if (i0 > i1) break;
        int best = i0;
        double bestV = -1.0;
        for (int i = i0; i <= i1; ++i)
        {
            double v = ep[i];
            if (pred >= 0.0) { const double d = (i - pred) / (0.3 * T); v *= 1.0 - 0.35 * d * d; }
            if (v > bestV) { bestV = v; best = i; }
        }
        double p = best;
        if (best > 0 && best < n - 1)
        {
            const double a = ep[best - 1], b = ep[best], c = ep[best + 1], den = a - 2.0 * b + c;
            if (den < -1.0e-20) p += juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den);
        }
        mk.pos.push_back (p);
        mk.voiced.push_back (1);
        last = p; lastT = T; lastV = true;
    }
    return mk;
}

// ============================================================================================ síntesis
// Vuelve a armar la voz con otra afinación y otros formantes, con la misma duración. Cada grano es la
// voz alrededor de una marca (medio Hann hasta la marca anterior y hasta la siguiente); los granos se ponen
// a un periodo / razón. El formante estira o encoge cada grano.
std::vector<float> resynth (const float* x, int n, const Marks& mk, double sr,
                            const RatioFn& ratioAt, const FormantFn& formantAt)
{
    std::vector<float> out ((size_t) juce::jmax (1, n), 0.0f);
    const int M = (int) mk.pos.size();
    if (M == 0 || n <= 0) return out;
    float* y = out.data();
    const double* pos = mk.pos.data();
    const double Tu = sr * 0.005;
    int k = 0;
    for (double ts = pos[0]; ts < n;)
    {
        while (k + 1 < M && std::abs (pos[k + 1] - ts) <= std::abs (pos[k] - ts)) ++k;
        const double m = pos[k];
        const double Tr = k + 1 < M ? pos[k + 1] - m : (k > 0 ? m - pos[k - 1] : Tu);
        const double Tl = k > 0 ? m - pos[k - 1] : Tr;
        const bool v = mk.voiced[(size_t) k] != 0;
        const double r = v ? juce::jlimit (0.2, 5.0, ratioAt (ts / sr, sr / Tr)) : 1.0;
        const double f = juce::jlimit (0.45, 2.2, formantAt (ts / sr));
        const double hl = Tl / f, hr = Tr / f;
        const float g = (float) (f / r);
        const int o0 = juce::jmax (0, (int) std::ceil (ts - hl)), o1 = juce::jmin (n - 1, (int) std::floor (ts + hr));
        for (int o = o0; o <= o1; ++o)
        {
            const double j = o - ts;
            const double w = 0.5 + 0.5 * std::cos (pi * j / (j < 0.0 ? hl : hr));
            y[o] += g * (float) w * readCubic (x, n, m + j * f);
        }
        ts += v ? Tr / r : Tr;
    }
    return out;
}

// 'y' sigue la envolvente de 'ref' (RMS en ventanas de 30 ms), con la ganancia limitada a ±maxDb
void followEnvelope (float* y, const float* ref, int n, double sr, double maxDb = 12.0)
{
    if (n <= 0) return;
    const int W = juce::jmax (8, (int) (sr * 0.03)), hop = juce::jmax (1, W / 4);
    std::vector<double> cy ((size_t) n + 1, 0.0), cr ((size_t) n + 1, 0.0);
    double* py = cy.data();
    double* pr = cr.data();
    for (int i = 0; i < n; ++i)
    {
        py[i + 1] = py[i] + (double) y[i] * y[i];
        pr[i + 1] = pr[i] + (double) ref[i] * ref[i];
    }
    const double eps = 0.03 * std::sqrt (pr[n] / n) + 1.0e-9, maxG = std::pow (10.0, maxDb / 20.0);
    const int frames = n / hop + 2;
    std::vector<float> g ((size_t) frames);
    for (int k = 0; k < frames; ++k)
    {
        const int lo = juce::jlimit (0, n, k * hop - W / 2), hi = juce::jlimit (0, n, k * hop + W / 2);
        const double len = juce::jmax (1, hi - lo);
        const double ry = std::sqrt ((py[hi] - py[lo]) / len), rr = std::sqrt ((pr[hi] - pr[lo]) / len);
        g[(size_t) k] = (float) juce::jlimit (1.0 / maxG, maxG, (rr + eps) / (ry + eps));
    }
    for (int i = 0; i < n; ++i)
    {
        const int k = i / hop;
        y[i] *= lerp (g[(size_t) k], g[(size_t) k + 1], (float) (i - k * hop) / (float) hop);
    }
}

// La voz con otra afinación: cada canal con su razón y sus formantes (para abrir el estéreo)
Buffer shiftVoice (const Buffer& in, const Marks& mk, double sr, const RatioFn& ratioL, const RatioFn& ratioR,
                   const FormantFn& formantL, const FormantFn& formantR)
{
    const int n = in.getNumSamples();
    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        const float* x = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
        auto y = resynth (x, n, mk, sr, c == 0 ? ratioL : ratioR, c == 0 ? formantL : formantR);
        followEnvelope (y.data(), x, n, sr);
        out.copyFrom (c, 0, y.data(), n);
    }
    return out;
}

Buffer shiftVoice (const Buffer& in, const Marks& mk, double sr, const RatioFn& ratio, const FormantFn& formant)
{
    return shiftVoice (in, mk, sr, ratio, ratio, formant, formant);
}

Marks marksOf (const Buffer& in, double sr)
{
    const auto m = monoOf (in);
    return findMarks (m.data(), in.getNumSamples(), sr);
}

// Cuánto tono hay en cada muestra (0 consonantes y silencio, 1 vocal), suavizado unos 10 ms
std::vector<float> voicing (const Marks& mk, int n, double sr)
{
    std::vector<float> v ((size_t) juce::jmax (1, n), 0.0f);
    float* p = v.data();
    const int M = (int) mk.pos.size();
    for (int k = 0; k < M; ++k)
    {
        if (mk.voiced[(size_t) k] == 0) continue;
        const int a = juce::jlimit (0, n, (int) mk.pos[(size_t) k]);
        const int b = juce::jlimit (0, n, k + 1 < M ? (int) mk.pos[(size_t) k + 1] : n);
        std::fill (p + a, p + b, 1.0f);
    }
    OnePoleLP sm;
    sm.set (sr, 25.0);
    for (int i = 0; i < n; ++i) p[i] = sm.process (p[i]);
    for (int i = n - 1; i >= 0; --i) p[i] = sm.process (p[i]);
    return v;
}

// ============================================================================================ utilidades
// TONO: inclinación (0.5 = plano), sin cambiar mucho el volumen
void tone (Buffer& b, float t, double sr)
{
    if (std::abs (t - 0.5f) < 0.02f) return;
    const Buffer before (b);
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        Tilt tl;
        tl.set (t, sr);
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i) x[i] = tl.process (x[i]);
    }
    matchRms (b, before, 6.0f);
}

// Dónde suena la palabra: primera y última muestra por encima de -40 dB del pico
void activeSpan (const Buffer& in, int& on, int& off)
{
    const int n = in.getNumSamples();
    const auto m = monoOf (in);
    float pk = 0.0f;
    for (auto v : m) pk = juce::jmax (pk, std::abs (v));
    on = 0; off = n;
    if (pk <= 1.0e-6f) return;
    const float th = pk * 0.01f;
    while (on < n - 1 && std::abs (m[(size_t) on]) < th) ++on;
    while (off > on + 1 && std::abs (m[(size_t) off - 1]) < th) --off;
}

// Curva con CURVA: 5 = lineal, menos = rápido al principio, más = rápido al final (p 0..1)
double curveExp (float knob)    { return std::exp2 (((double) knob - 5.0) / 2.5); }

// Cinta a velocidad variable: speedAt (muestra de salida) -> velocidad 0..1. Se apaga por debajo del 12 %
// de velocidad (sin clic al parar o al arrancar) y termina al salirse de la palabra.
Buffer tape (const Buffer& in, int maxOut, const std::function<double (int)>& speedAt)
{
    const int n = in.getNumSamples();
    auto out = make (maxOut);
    const float* a = in.getReadPointer (0);
    const float* b = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    float* l = out.getWritePointer (0);
    float* r = out.getWritePointer (1);
    double pos = 0.0;
    int len = 0;
    for (int i = 0; i < maxOut && pos < n; ++i)
    {
        const double s = juce::jlimit (0.0, 1.0, speedAt (i));
        const float g = (float) juce::jmin (1.0, s / 0.12);
        l[i] = g * readCubic (a, n, pos);
        r[i] = g * readCubic (b, n, pos);
        pos += s;
        len = i + 1;
    }
    out.setSize (2, juce::jmax (1, len), true, true, true);
    return out;
}

// TIEMPO de FRENO y ARRANQUE, en negras: 1/16, 1/8, 1/8 con puntillo, 1/4, 1/4 con puntillo, 1/2,
// 1/2 con puntillo, 1 compás, 1 compás y medio, 2 compases
constexpr double tapeBeats[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0 };
double tapeSeconds (const Context& ctx, float knob)
{
    return tapeBeats[juce::jlimit (0, 9, (int) std::lround (knob / 10.0f * 9.0f))] * ctx.beatSeconds();
}

// ARMONÍA: voces de cada INTERVALO, en orden (VOCES toma las primeras)
constexpr int chords[5][4] = {
    { 3, 7, -12, 12 },      // 3ª menor (con VOCES: acorde menor, octava abajo y arriba)
    { 4, 7, -12, 12 },      // 3ª mayor (acorde mayor)
    { 5, 12, -7, 17 },      // 4ª
    { 7, 12, -12, -5 },     // 5ª (quinta de potencia)
    { 12, -12, 7, 19 },     // octava
};

// ROBOT: escalas (un bit por semitono desde la tónica)
constexpr juce::uint16 scaleOf (std::initializer_list<int> notes)
{
    juce::uint16 m = 0;
    for (int s : notes) m = (juce::uint16) (m | (1u << s));
    return m;
}
constexpr juce::uint16 scales[] = {
    scaleOf ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }),   // cromática
    scaleOf ({ 0, 2, 4, 5, 7, 9, 11 }),                   // mayor
    scaleOf ({ 0, 2, 3, 5, 7, 8, 10 }),                   // menor
    scaleOf ({ 0, 2, 3, 5, 7, 8, 11 }),                   // menor armónica
    scaleOf ({ 0, 2, 4, 7, 9 }),                          // pentatónica mayor
    scaleOf ({ 0, 3, 5, 7, 10 }),                         // pentatónica menor
    scaleOf ({ 0, 3, 5, 6, 7, 10 }),                      // blues
    scaleOf ({ 0, 7 }),                                   // tónica y quinta
};

// Afinador duro: lleva cada grano a la nota de la escala más cercana. tau = tiempo de corrección.
struct Tuner
{
    juce::uint16 scale = 0xfff;
    int key = 0;
    double tau = 0.0;
    double held = -1000.0, corr = 0.0, lastT = -1.0;

    bool allowed (int note) const   { return ((scale >> (((note - key) % 12 + 12) % 12)) & 1) != 0; }

    double nearest (double m) const
    {
        double best = std::round (m), bd = 1.0e9;
        for (int k = (int) std::floor (m) - 7; k <= (int) std::floor (m) + 8; ++k)
            if (allowed (k) && std::abs (k - m) < bd) { bd = std::abs (k - m); best = k; }
        return best;
    }

    double operator() (double t, double f0)
    {
        const double m = 69.0 + 12.0 * std::log2 (juce::jmax (20.0, f0) / 440.0);
        const double target = nearest (m);
        // histéresis: solo cambia de nota cuando la nueva está claramente más cerca (sin trinos en la frontera)
        if (held < -100.0 || ! allowed ((int) held) || std::abs (m - target) + 0.2 < std::abs (m - held))
            held = target;
        const double want = held - m;
        if (tau <= 0.0 || lastT < 0.0 || t - lastT > 0.05) corr = want;
        else
        {
            const double a = std::exp (-(t - lastT) / tau);
            corr = a * corr + (1.0 - a) * want;
        }
        lastT = t;
        return std::exp2 (corr / 12.0);
    }
};

double formantOf (float knob)   { return std::exp2 (((double) knob - 5.0) / 5.0); }   // ±12 semitonos
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case octaveUp:   return { { 5.0f, 6.0f, 5.5f, 6.0f }, false };
        case octaveDown: return { { 5.0f, 4.5f, 4.5f, 4.0f }, false };
        case harmony:    return { { 2.5f, 3.5f, 6.0f, 4.5f }, false };
        case formantFx:  return { { 2.5f, 5.0f, 4.0f, 5.0f }, false };
        case tapeStop:   return { { 3.5f, 5.0f, 4.0f, 5.0f }, false };
        case tapeStart:  return { { 3.5f, 5.0f, 5.0f, 5.0f }, false };
        case dive:       return { { 5.0f, 6.5f, 5.5f, 5.0f }, false };
        case robot:      return { { 0.0f, 0.0f, 1.5f, 5.0f }, false };
        default:         return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();

    switch (effect)
    {
        case octaveUp:
        case octaveDown:
        {
            // FINO ±50 cents; FORMANTE 5 = natural (más = ardilla, menos = monstruo); ANCHO: L y R desafinados
            const double base = (effect == octaveUp ? 2.0 : 0.5) * std::exp2 ((ctx.k[0] - 5.0) * 10.0 / 1200.0);
            const double spread = std::exp2 (7.0 * ctx.u (3) / 1200.0);
            const double f = formantOf (ctx.k[1]);
            const auto mk = marksOf (in, sr);
            auto out = shiftVoice (in, mk, sr,
                                   [=] (double, double) { return base / spread; },
                                   [=] (double, double) { return base * spread; },
                                   [=] (double) { return f; }, [=] (double) { return f; });
            tone (out, ctx.u (2), sr);
            return out;
        }

        case harmony:
        {
            // La voz original al centro y las armonías alrededor (ANCHO las abre y las desafina un poco
            // entre L y R, y las atrasa unos ms como cantantes distintos). TONO solo en las armonías.
            const int interval = juce::jlimit (0, 4, (int) std::lround (ctx.u (0) * 4.0f));
            const int voices = 1 + juce::jlimit (0, 3, (int) std::lround (ctx.u (1) * 3.0f));
            const float w = ctx.u (2);
            const auto mk = marksOf (in, sr);
            const auto vmask = voicing (mk, n, sr);
            Buffer out (in);
            constexpr float pans[] = { -0.65f, 0.65f, 0.0f, 0.0f };
            constexpr double delaysMs[] = { 0.0, 6.0, 3.0, 9.0 };
            const float level = std::sqrt (0.7f / (float) voices);
            for (int v = 0; v < voices; ++v)
            {
                const double ratio = std::exp2 (chords[interval][v] / 12.0);
                const double cents = std::exp2 ((4.0 + 2.0 * v) * w / 1200.0);
                auto h = shiftVoice (in, mk, sr,
                                     [=] (double, double) { return ratio / cents; },
                                     [=] (double, double) { return ratio * cents; },
                                     [] (double) { return 1.0; }, [] (double) { return 1.0; });
                tone (h, ctx.u (3), sr);
                for (int c = 0; c < 2; ++c)          // las armonías no repiten las consonantes
                {
                    auto* x = h.getWritePointer (c);
                    for (int i = 0; i < n; ++i) x[i] *= 0.1f + 0.9f * vmask[(size_t) i];
                }
                float gL, gR;
                panGains (voices == 1 ? 0.0f : pans[v] * w, gL, gR);
                const int d = ctx.samples (delaysMs[v] * 0.001 * w);
                addFrom (out, d, h, 0, n - d, gL * level, gR * level);
            }
            matchRms (out, in, 6.0f);
            return out;
        }

        case formantFx:
        {
            // FORMANTE ±12 semitonos con la misma nota; ANCHO: L y R con formantes un poco distintos
            const double s = (ctx.k[0] - 5.0) * 2.4, d = 1.5 * ctx.u (2);
            const double fL = std::exp2 ((s - d) / 12.0), fR = std::exp2 ((s + d) / 12.0);
            const auto mk = marksOf (in, sr);
            auto out = shiftVoice (in, mk, sr, [] (double, double) { return 1.0; }, [] (double, double) { return 1.0; },
                                   [=] (double) { return fL; }, [=] (double) { return fR; });
            tone (out, ctx.u (1), sr);
            return out;
        }

        case tapeStop:
        {
            // La cinta suena normal hasta INICIO y frena hasta cero en TIEMPO; después, silencio
            int on, off;
            activeSpan (in, on, off);
            const int start = on + (int) (0.9f * ctx.u (2) * (float) (off - on));
            const int maxLen = n + ctx.tailSamples();
            const double D = juce::jlimit (1.0, (double) juce::jmax (1, maxLen - start), tapeSeconds (ctx, ctx.k[0]) * sr);
            const double gamma = curveExp (ctx.k[1]);
            auto out = tape (in, start + (int) D, [=] (int i)
            {
                return i < start ? 1.0 : std::pow (juce::jmax (0.0, 1.0 - (i - start) / D), gamma);
            });
            fadeOut (out, juce::jmin (out.getNumSamples() / 4, ctx.samples (0.004)));
            tone (out, ctx.u (3), sr);
            return out;
        }

        case tapeStart:
        {
            // Arranca desde cero hasta la velocidad normal en TIEMPO: la palabra se alarga lo que tardó
            const double gamma = curveExp (ctx.k[1]);
            const double maxD = ctx.tailSamples() * (gamma + 1.0) / gamma;
            const double D = juce::jlimit (1.0, juce::jmax (1.0, maxD), tapeSeconds (ctx, ctx.k[0]) * sr);
            auto out = tape (in, n + ctx.tailSamples(), [=] (int i)
            {
                return i >= D ? 1.0 : std::pow (i / D, gamma);
            });
            if (out.getNumSamples() > n) fadeOut (out, juce::jmin (out.getNumSamples() / 4, ctx.samples (0.004)));
            tone (out, ctx.u (2), sr);
            return out;
        }

        case dive:
        {
            // Desde INICIO hasta el final de la palabra el tono cae SEMITONOS (1..24) con la forma de CURVA.
            // Los formantes acompañan a medias: la voz se oscurece y se agranda mientras cae.
            int on, off;
            activeSpan (in, on, off);
            const double semis = juce::jmax (1.0, std::round (2.4 * ctx.k[0]));
            const double gamma = curveExp (ctx.k[1]);
            const double startS = (on + 0.9 * ctx.u (2) * (off - on)) / sr;
            const double endS = juce::jmax (startS + 0.01, off / sr);
            auto ratio = [=] (double t)
            {
                if (t <= startS) return 1.0;
                const double p = juce::jmin (1.0, (t - startS) / (endS - startS));
                return std::exp2 (-semis * std::pow (p, gamma) / 12.0);
            };
            const auto mk = marksOf (in, sr);
            auto out = shiftVoice (in, mk, sr, [=] (double t, double) { return ratio (t); },
                                   [=] (double t) { return std::sqrt (ratio (t)); });
            tone (out, ctx.u (3), sr);
            return out;
        }

        case robot:
        {
            // VELOCIDAD: 0 = salto instantáneo de nota (robot), 10 = corrección suave (250 ms)
            Tuner tuner;
            tuner.tau = 0.25 * ctx.u (0) * ctx.u (0);
            tuner.key = juce::jlimit (0, 11, (int) std::lround (ctx.u (1) * 11.0f));
            tuner.scale = scales[juce::jlimit (0, 7, (int) std::lround (ctx.u (2) * 7.0f))];
            const double f = formantOf (ctx.k[3]);
            const auto mk = marksOf (in, sr);
            // cada canal con su propio afinador (guardan estado)
            RatioFn tl = tuner, tr = tuner;
            return shiftVoice (in, mk, sr, tl, tr, [=] (double) { return f; }, [=] (double) { return f; });
        }

        default:
            return in;
    }
}
} // namespace exhale::fx::pitch
