// ESPACIO: reverbs para la palabra sola. Todos son de envío (solo el efecto).
//
// Cada reverb tiene su motor: una red de 16 retardos con absorción por bandas (sala, hall, catedral, gate y
// shimmer, que sube de afinación dentro de la realimentación), la placa de Dattorro, dos resortes con
// pasa-todo dispersivos (los "chirridos" del muelle) y una convolución con una cola al revés (reversa).
#include "ExDsp.h"

namespace exhale::fx::space
{
using namespace exhale::dsp;

namespace
{
enum { room, hall, plate, spring, cathedral, shimmer, gated, reversed };

// ================================================================================================ comunes
// PREDELAY: curva cuadrática (fino en los valores chicos)
double predelayOf (float u, double maxS)       { return maxS * (double) (u * u); }

// ANCHO: 0 mono .. 1.5 (más ancho que natural); en MONO siempre 0
float widthOf (const Context& ctx, float u)    { return ctx.mono() ? 0.0f : 1.5f * u; }

// Largo útil: hasta que la cola cae ~80 dB, sin pasar de la COLA
int verbLength (const Context& ctx, int n, double seconds)
{
    return juce::jmax (1, juce::jmin (n + ctx.tailSamples(), n + ctx.samples (seconds)));
}

int nearPrime (int x)
{
    auto isPrime = [] (int v)
    {
        if (v < 2) return false;
        for (int d = 2; d * d <= v; ++d)
            if (v % d == 0) return false;
        return true;
    };
    for (int k = 0;; ++k)
    {
        if (isPrime (x + k)) return x + k;
        if (x - k > 1 && isPrime (x - k)) return x - k;
    }
}

// Pasa-altos y pasa-bajos de un buffer completo (0 = sin ese filtro)
void bandLimit (Buffer& b, double sr, double hpHz, double lpHz, double q = 0.707)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        Svf hp, lp;
        hp.set (hpHz > 0 ? hpHz : 20.0, 0.707, sr);
        lp.set (lpHz > 0 ? lpHz : 20000.0, q, sr);
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float y = x[i];
            if (hpHz > 0) y = hp.hp (y);
            if (lpHz > 0) y = lp.lp (y);
            x[i] = y;
        }
    }
}

// Cierre común: recorta a la COLA (con fundido si la corta), ancho, sin NaN y al pico de la voz
Buffer finish (Buffer out, const Buffer& in, const Context& ctx, float width, bool fadeAtCap = true)
{
    const int maxLen = juce::jmax (1, in.getNumSamples() + ctx.tailSamples());
    if (out.getNumSamples() > maxLen) out.setSize (2, maxLen, true, true, true);
    if (fadeAtCap && out.getNumSamples() >= maxLen)
        fadeOut (out, juce::jmin (out.getNumSamples() / 3, ctx.samples (juce::jlimit (0.02, 0.8, 0.25 * ctx.tailSeconds))));
    setWidth (out, width);
    for (int c = 0; c < 2; ++c)
    {
        auto* x = out.getWritePointer (c);
        for (int i = 0; i < out.getNumSamples(); ++i)
            if (! std::isfinite (x[i])) x[i] = 0.0f;
    }
    const float inPk = peak (in), outPk = peak (out);
    if (inPk > 1.0e-6f && outPk > inPk * 1.0e-5f) out.applyGain (inPk / outPk);
    return out;
}

// Anillo de retardo de largo potencia de 2: at (d) = la muestra de hace d (1 = la última)
struct Ring
{
    void prepare (int maxDelay)
    {
        int size = 16;
        while (size < maxDelay + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void push (float x)            { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float at (int d) const         { return buf[(size_t) ((w - d) & mask)]; }
    float atFrac (float d) const
    {
        const float pos = (float) w - d;
        const int i0 = (int) std::floor (pos);
        const float fr = pos - (float) i0, a = buf[(size_t) (i0 & mask)];
        return a + fr * (buf[(size_t) ((i0 + 1) & mask)] - a);
    }
    std::vector<float> buf;
    int mask = 0, w = 0;
};

// Pasa-todo de Schroeder: (z^-D - g) / (1 - g z^-D)
struct Allpass
{
    void prepare (int len, float coeff)    { d = juce::jmax (1, len); ring.prepare (d); g = coeff; }
    float process (float x)
    {
        const float z = ring.at (d);
        const float v = x + g * z;
        ring.push (v);
        return z - g * v;
    }
    Ring ring;
    int d = 1;
    float g = 0.5f;
};

// ================================================================================================ red de 16 retardos
// Mezcla Hadamard, absorción de dos bandas por línea (graves y agudos con su propio RT60), modulación lenta
// y difusores a la entrada. Entrada y salida estéreo.
struct Fdn
{
    static constexpr int N = 16;
    struct Settings
    {
        double rt60 = 2.0;            // segundos (graves y medios)
        double hfRatio = 0.5;         // RT60 de los agudos / rt60
        double crossHz = 3500.0;      // dónde empieza la absorción de agudos
        double minMs = 25.0, maxMs = 95.0;
        double modMs = 0.2, modHz = 0.5;
        float diffusion = 0.65f;      // pasa-todo de la entrada (0..0.8)
        double diffScale = 1.0;       // largo de los difusores
        juce::uint32 seed = 1;
    };

    void prepare (double sampleRate, const Settings& s)
    {
        const double sr = sampleRate;
        juce::Random rng ((juce::int64) s.seed * 7919 + 11);
        double sumLen = 0.0;
        for (int i = 0; i < N; ++i)
        {
            auto& L = lines[(size_t) i];
            // largos en escala logarítmica, con algo de azar y primos: sin modos repetidos
            const double t = (i + 0.15 + 0.7 * rng.nextDouble()) / N;
            const double ms = s.minMs * std::pow (s.maxMs / s.minMs, t);
            L.len = nearPrime (juce::jmax (8, (int) std::lround (ms * 0.001 * sr)));
            L.depth = (float) (s.modMs * 0.001 * sr * (0.6 + 0.8 * rng.nextDouble()));
            L.ring.prepare (L.len + (int) std::ceil (2.0f * L.depth) + 4);
            const double hz = s.modHz * (0.6 + 0.8 * rng.nextDouble()), ph = rng.nextDouble() * twoPi;
            L.c = (float) std::cos (ph);
            L.s = (float) std::sin (ph);
            L.cw = (float) std::cos (twoPi * hz / sr);
            L.sw = (float) std::sin (twoPi * hz / sr);
            const double rt = juce::jmax (0.05, s.rt60);
            L.gDc = (float) std::pow (10.0, -3.0 * L.len / (rt * sr));
            L.gHf = (float) std::pow (10.0, -3.0 * L.len / (rt * juce::jlimit (0.05, 1.0, s.hfRatio) * sr));
            L.lpA = (float) std::exp (-twoPi * juce::jlimit (200.0, sr * 0.45, s.crossHz) / sr);
            L.lp = 0.0f;
            sumLen += L.len;
            // signos de entrada al azar; salidas: dos filas ortogonales de Hadamard
            inSign[(size_t) i] = rng.nextBool() ? 0.5f : -0.5f;
            outL[(size_t) i] = (juce::countNumberOfBits ((juce::uint32) (i & 5)) % 2 == 0) ? 0.25f : -0.25f;
            outR[(size_t) i] = (juce::countNumberOfBits ((juce::uint32) (i & 10)) % 2 == 0) ? 0.25f : -0.25f;
        }

        static const double apMs[4] = { 4.3, 3.1, 11.5, 8.7 };
        const float g = juce::jlimit (0.0f, 0.8f, s.diffusion);
        for (int i = 0; i < 4; ++i)
        {
            const double ms = apMs[i] * s.diffScale;
            diffL[(size_t) i].prepare (nearPrime ((int) std::lround (ms * 0.001 * sr)), g);
            diffR[(size_t) i].prepare (nearPrime ((int) std::lround (ms * 1.13 * 0.001 * sr)), g);
        }

        // energía aproximada de la respuesta a un impulso (para realimentaciones que la rodean)
        const double meanLen = sumLen / N;
        irEnergy = (float) juce::jmax (1.0e-3, (1.0 / 16.0) * 2.0 * (s.rt60 * sr / 13.8) / meanLen);
    }

    void tick (float inL, float inR, float& oL, float& oR)
    {
        if (diffusionOn)
            for (int i = 0; i < 4; ++i)
            {
                inL = diffL[(size_t) i].process (inL);
                inR = diffR[(size_t) i].process (inR);
            }

        float y[N];
        float l = 0.0f, r = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            auto& L = lines[(size_t) i];
            float d = (float) L.len;
            if (L.depth > 0.0f)
            {
                // fasor que gira (seno lento sin llamar a sin)
                const float c = L.c * L.cw - L.s * L.sw, s = L.s * L.cw + L.c * L.sw;
                const float k = 1.5f - 0.5f * (c * c + s * s);
                L.c = c * k;
                L.s = s * k;
                d += L.depth * (1.0f + L.s);
            }
            const float v = L.ring.atFrac (d);
            l += outL[(size_t) i] * v;
            r += outR[(size_t) i] * v;
            // absorción: graves con gDc, agudos con gHf
            L.lp = v + L.lpA * (L.lp - v);
            y[i] = L.gHf * v + (L.gDc - L.gHf) * L.lp;
        }

        // Hadamard 16x16 normalizada
        for (int len = 1; len < N; len <<= 1)
            for (int i = 0; i < N; i += len << 1)
                for (int j = i; j < i + len; ++j)
                {
                    const float a = y[j], b = y[j + len];
                    y[j] = a + b;
                    y[j + len] = a - b;
                }
        for (int i = 0; i < N; ++i)
            lines[(size_t) i].ring.push (0.25f * y[i] + inSign[(size_t) i] * ((i & 1) ? inR : inL));

        oL = l;
        oR = r;
    }

    struct Line
    {
        Ring ring;
        int len = 8;
        float depth = 0.0f, c = 1.0f, s = 0.0f, cw = 1.0f, sw = 0.0f;
        float gDc = 0.5f, gHf = 0.5f, lpA = 0.0f, lp = 0.0f;
    };
    std::array<Line, N> lines;
    std::array<float, N> inSign {}, outL {}, outR {};
    std::array<Allpass, 4> diffL, diffR;
    bool diffusionOn = true;
    float irEnergy = 1.0f;
};

// Reflexiones tempranas: copias de la voz con tiempos crecientes, ganancia que cae y lados alternados
struct Early
{
    void make (int taps, double minS, double maxS, double sr, juce::uint32 seed, float spread)
    {
        d.clear(); gL.clear(); gR.clear();
        juce::Random rng ((juce::int64) seed * 31337 + 5);
        for (int i = 0; i < taps; ++i)
        {
            const double t = (i + 0.2 + 0.6 * rng.nextDouble()) / juce::jmax (1, taps);
            const double s = minS * std::pow (maxS / minS, t);
            d.push_back (juce::jmax (1, (int) std::lround (s * sr)));
            const float g = (0.9f - 0.6f * (float) t) * (rng.nextBool() ? 1.0f : -1.0f);
            const float pan = ((i % 2 == 0) ? -1.0f : 1.0f) * spread * (0.4f + 0.6f * rng.nextFloat());
            float a, b;
            panGains (pan, a, b);
            gL.push_back (g * a * 0.7071f);
            gR.push_back (g * b * 0.7071f);
        }
    }
    int maxDelay() const { int m = 0; for (auto v : d) m = juce::jmax (m, v); return m; }
    std::vector<int> d;
    std::vector<float> gL, gR;
};

struct VerbSpec
{
    Fdn::Settings fdn;
    double predelay = 0.0;               // s
    int erTaps = 0;
    double erMin = 0.003, erMax = 0.03;  // s
    float erLevel = 0.0f, erFeed = 0.5f; // reflexiones a la salida y hacia la cola
    double hpHz = 110.0, lpHz = 16000.0; // filtro de la entrada
};

// Reverb completa: entrada filtrada, predelay, reflexiones y la red. Solo efecto.
Buffer runVerb (const Buffer& in, int outLen, double sr, const VerbSpec& v)
{
    const int n = in.getNumSamples();
    Buffer x (in);
    bandLimit (x, sr, v.hpHz, v.lpHz);

    Early early;
    if (v.erTaps > 0) early.make (v.erTaps, v.erMin, v.erMax, sr, v.fdn.seed, 1.0f);
    const int feedLen = n + early.maxDelay() + 1;
    auto er = make (feedLen);
    for (size_t k = 0; k < early.d.size(); ++k)
    {
        Buffer m (2, n);
        for (int c = 0; c < 2; ++c) m.copyFrom (c, 0, x, c, 0, n);
        addFrom (er, early.d[k], m, 0, n, early.gL[k], early.gR[k]);
    }

    Fdn f;
    f.prepare (sr, v.fdn);
    const int pd = (int) std::lround (v.predelay * sr);
    auto out = make (outLen);
    const float* xl = x.getReadPointer (0);
    const float* xr = x.getReadPointer (1);
    const float* el = er.getReadPointer (0);
    const float* erp = er.getReadPointer (1);
    float* ol = out.getWritePointer (0);
    float* orr = out.getWritePointer (1);
    for (int t = 0; t < outLen; ++t)
    {
        const int s = t - pd;
        float a = 0.0f, b = 0.0f, eL = 0.0f, eR = 0.0f;
        if (s >= 0 && s < feedLen)
        {
            eL = el[s];
            eR = erp[s];
            if (s < n) { a = xl[s]; b = xr[s]; }
        }
        float oL, oR;
        f.tick (a + v.erFeed * eL, b + v.erFeed * eR, oL, oR);
        ol[t] = oL + v.erLevel * eL;
        orr[t] = oR + v.erLevel * eR;
    }
    return out;
}

// TONO de salida: 0 oscuro .. 1 brillante (inclinación suave y techo de agudos)
void toneOut (Buffer& b, double sr, float tone, double lpLo, double lpHi)
{
    bandLimit (b, sr, 0.0, expMap (tone, lpLo, lpHi));
    for (int c = 0; c < 2; ++c)
    {
        Tilt t;
        t.set (0.3f + 0.4f * tone, sr);
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i) x[i] = t.process (x[i]);
    }
}

// ================================================================================================ placa (Dattorro)
struct Plate
{
    void prepare (double sampleRate, double rt60, float bright, juce::uint32 seed)
    {
        sr = sampleRate;
        const double k = sr / 29761.0;
        auto S = [k] (int v) { return juce::jmax (1, (int) std::lround (v * k)); };
        inAp[0].prepare (S (142), 0.75f);
        inAp[1].prepare (S (107), 0.75f);
        inAp[2].prepare (S (379), 0.625f);
        inAp[3].prepare (S (277), 0.625f);

        const double loop = (672 + 4453 + 1800 + 3720 + 908 + 4217 + 2656 + 3163) / 29761.0;
        decay = (float) juce::jlimit (0.05, 0.97, std::pow (10.0, -0.75 * loop / juce::jmax (0.1, rt60)));
        const float dd2 = juce::jlimit (0.25f, 0.5f, decay + 0.15f);

        excursion = (float) (16.0 * k);
        modD[0] = (float) (672 * k);
        modD[1] = (float) (908 * k);
        modAp[0].prepare ((int) std::ceil (modD[0] + excursion) + 2);
        modAp[1].prepare ((int) std::ceil (modD[1] + excursion) + 2);
        d1[0] = S (4453); d1[1] = S (4217);
        d2[0] = S (3720); d2[1] = S (3163);
        a2[0].prepare (S (1800), dd2);
        a2[1].prepare (S (2656), dd2);
        for (int b = 0; b < 2; ++b)
        {
            dl1[b].prepare (d1[b]);
            dl2[b].prepare (d2[b]);
        }
        static const int tapsL[7] = { 266, 2974, 1913, 1996, 1990, 187, 1066 };
        static const int tapsR[7] = { 353, 3627, 1228, 2673, 2111, 335, 121 };
        for (int i = 0; i < 7; ++i) { tl[i] = S (tapsL[i]); tr[i] = S (tapsR[i]); }

        // BRILLO: ancho de banda de la entrada y absorción dentro de la placa
        bw = 1.0f - (float) std::exp (-twoPi * expMap (bright, 2500.0, 17000.0) / sr);
        damp = (float) std::exp (-twoPi * expMap (bright, 2200.0, 13000.0) / sr);
        juce::Random rng ((juce::int64) seed * 977 + 3);
        lfoPh[0] = rng.nextDouble() * twoPi;
        lfoPh[1] = lfoPh[0] + 1.7;
        lfoInc = twoPi * 0.8 / sr;
    }

    void tick (float x, float& outL, float& outR)
    {
        bwState += bw * (x - bwState);
        float d = bwState;
        for (auto& a : inAp) d = a.process (d);

        float ends[2];
        for (int b = 0; b < 2; ++b)
        {
            float v = d + decay * lastEnd[1 - b];
            // pasa-todo modulado (difusión de la cola, coeficiente negativo)
            const float md = modD[b] + excursion * (float) std::sin (lfoPh[b]);
            const float z = modAp[b].atFrac (md);
            const float w = v - 0.7f * z;
            modAp[b].push (w);
            v = z + 0.7f * w;
            dl1[b].push (v);
            v = dl1[b].at (d1[b]);
            dampState[b] = v + damp * (dampState[b] - v);
            v = a2[b].process (dampState[b] * decay);
            dl2[b].push (v);
            ends[b] = dl2[b].at (d2[b]);
        }
        lastEnd[0] = ends[0];
        lastEnd[1] = ends[1];
        for (auto& p : lfoPh) { p += lfoInc; if (p > twoPi) p -= twoPi; }

        // salidas de la placa (los puntos de Dattorro)
        outL = 0.6f * (dl1[1].at (tl[0]) + dl1[1].at (tl[1]) - a2[1].ring.at (tl[2]) + dl2[1].at (tl[3])
                       - dl1[0].at (tl[4]) - a2[0].ring.at (tl[5]) - dl2[0].at (tl[6]));
        outR = 0.6f * (dl1[0].at (tr[0]) + dl1[0].at (tr[1]) - a2[0].ring.at (tr[2]) + dl2[0].at (tr[3])
                       - dl1[1].at (tr[4]) - a2[1].ring.at (tr[5]) - dl2[1].at (tr[6]));
    }

    double sr = 48000.0;
    Allpass inAp[4], a2[2];
    Ring modAp[2], dl1[2], dl2[2];
    float modD[2] {}, excursion = 0.0f;
    int d1[2] {}, d2[2] {}, tl[7] {}, tr[7] {};
    float decay = 0.5f, bw = 1.0f, bwState = 0.0f, damp = 0.0f, dampState[2] {}, lastEnd[2] {};
    double lfoPh[2] {}, lfoInc = 0.0;
};

// ================================================================================================ muelle
// Un resorte: cadena de pasa-todo estirados (cada uno con z^-K) que retrasa más los agudos que los graves
// hasta fc, y así cada vuelta suena como un chirrido ("boing"); retardo y realimentación con pérdidas.
struct SpringLine
{
    void prepare (double sr, double delayS, int stages, float coeff, double rt60, double fcHz)
    {
        K = juce::jmax (1, (int) std::lround (sr / (2.0 * fcHz)));
        M = juce::jmax (1, stages);
        a = coeff;
        xs.assign ((size_t) (M * K), 0.0f);
        ys.assign ((size_t) (M * K), 0.0f);
        pos = 0;
        D = juce::jmax (8, (int) std::lround (delayS * sr));
        line.prepare (D);
        // retardo medio de la cadena: una muestra por orden (M * K)
        g = (float) std::pow (10.0, -3.0 * (D + M * K) / (juce::jmax (0.1, rt60) * sr));
        lp1.set (fcHz * 0.92, 0.6, sr);
        lp2.set (fcHz * 0.92, 0.9, sr);
        hp.set (90.0, 0.7, sr);
    }

    float tick (float x)
    {
        float v = x + fb;
        float* xp = xs.data() + pos;
        float* yp = ys.data() + pos;
        for (int m = 0; m < M; ++m)
        {
            const size_t o = (size_t) (m * K);
            const float y = a * v + xp[o] - a * yp[o];
            xp[o] = v;
            yp[o] = y;
            v = y;
        }
        if (++pos >= K) pos = 0;
        line.push (v);
        const float out = hp.hp (lp2.lp (lp1.lp (line.at (D))));
        fb = g * out;
        return out;
    }

    int K = 1, M = 1, pos = 0, D = 8;
    float a = 0.6f, g = 0.5f, fb = 0.0f;
    std::vector<float> xs, ys;
    Ring line;
    Svf lp1, lp2, hp;
};

// ================================================================================================ shimmer
// Cambio de afinación continuo (dos lecturas que se cruzan dentro de un retardo), para la realimentación.
struct Shifter
{
    void prepare (double sr, double windowS)
    {
        W = juce::jmax (64.0, windowS * sr);
        line.prepare ((int) W + 8);
        phase = 0.0;
    }
    float process (float x, double ratio)
    {
        line.push (x);
        phase += (1.0 - ratio) / W;
        phase -= std::floor (phase);
        const double p2 = phase + 0.5 - std::floor (phase + 0.5);
        // ventanas seno/coseno: potencia constante (la cola es ruido, no tiene fase común)
        const float w1 = (float) std::sin (pi * phase), w2 = (float) std::sin (pi * p2);
        return w1 * line.read (1.0 + phase * W) + w2 * line.read (1.0 + p2 * W);
    }
    DelayLine line;
    double W = 2048.0, phase = 0.0;
};

// INTERVALO: octava abajo, cuarta, quinta, octava, octava + quinta (juntas), octava y quinta, dos octavas
struct Interval { double a, b; int voices; };
constexpr Interval intervals[] = { { -12, 0, 1 }, { 5, 0, 1 }, { 7, 0, 1 }, { 12, 0, 1 }, { 12, 7, 2 }, { 19, 0, 1 }, { 24, 0, 1 } };

// ================================================================================================ FFT (reversa)
struct Fft
{
    explicit Fft (int order) : size (1 << order)
    {
        rev.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b)
                if (i & (1 << b)) r |= 1 << (order - 1 - b);
            rev[(size_t) i] = r;
        }
        cosT.resize ((size_t) size / 2);
        sinT.resize ((size_t) size / 2);
        for (int k = 0; k < size / 2; ++k)
        {
            cosT[(size_t) k] = (float) std::cos (twoPi * k / size);
            sinT[(size_t) k] = (float) std::sin (twoPi * k / size);
        }
    }

    void run (float* re, float* im, bool inverse) const
    {
        for (int i = 0; i < size; ++i)
        {
            const int j = rev[(size_t) i];
            if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len >> 1, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[(size_t) (j * step)];
                    const float wi = inverse ? sinT[(size_t) (j * step)] : -sinT[(size_t) (j * step)];
                    const int p = i + j, q = p + half;
                    const float xr = re[q] * wr - im[q] * wi, xi = re[q] * wi + im[q] * wr;
                    re[q] = re[p] - xr;
                    im[q] = im[p] - xi;
                    re[p] += xr;
                    im[p] += xi;
                }
        }
        if (inverse)
        {
            const float s = 1.0f / (float) size;
            for (int i = 0; i < size; ++i) { re[i] *= s; im[i] *= s; }
        }
    }

    int size;
    std::vector<int> rev;
    std::vector<float> cosT, sinT;
};

// Convolución de una señal mono con dos respuestas (izquierda y derecha) en una sola pasada compleja
Buffer convolveStereo (const std::vector<float>& x, const Buffer& ir, int outLen)
{
    const int nx = (int) x.size(), nh = ir.getNumSamples();
    int order = 1;
    while ((1 << order) < nx + nh) ++order;
    Fft fft (order);
    const int size = fft.size;
    std::vector<float> xr ((size_t) size, 0.0f), xi ((size_t) size, 0.0f), hr ((size_t) size, 0.0f), hi ((size_t) size, 0.0f);
    std::copy (x.begin(), x.end(), xr.begin());
    std::copy (ir.getReadPointer (0), ir.getReadPointer (0) + nh, hr.begin());
    std::copy (ir.getReadPointer (1), ir.getReadPointer (1) + nh, hi.begin());
    fft.run (xr.data(), xi.data(), false);
    fft.run (hr.data(), hi.data(), false);
    // X real por (HL + i HR): la parte real sale izquierda y la imaginaria derecha
    for (size_t k = 0; k < (size_t) size; ++k)
    {
        const float ar = xr[k], ai = xi[k], br = hr[k], bi = hi[k];
        xr[k] = ar * br - ai * bi;
        xi[k] = ar * bi + ai * br;
    }
    fft.run (xr.data(), xi.data(), true);
    auto out = make (outLen);
    const int m = juce::jmin (outLen, size);
    std::copy (xr.begin(), xr.begin() + m, out.getWritePointer (0));
    std::copy (xi.begin(), xi.begin() + m, out.getWritePointer (1));
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case room:      return { { 5.0f, 2.0f, 5.0f, 6.0f }, false };
        case hall:      return { { 5.0f, 3.5f, 5.0f, 7.0f }, false };
        case plate:     return { { 5.0f, 2.5f, 6.0f, 7.0f }, false };
        case spring:    return { { 5.0f, 5.0f, 5.0f, 5.0f }, false };
        case cathedral: return { { 5.0f, 4.0f, 4.0f, 4.0f }, false };
        case shimmer:   return { { 6.0f, 5.0f, 6.0f, 7.0f }, false };
        case gated:     return { { 6.0f, 4.5f, 6.0f, 6.0f }, false };
        case reversed:  return { { 5.0f, 3.0f, 5.0f, 6.0f }, false };
        default:        return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const juce::uint32 seed = ctx.seed;

    switch (effect)
    {
        case room:
        {
            // TAMAÑO: cuarto de 0.3 a 1.4 s, líneas y reflexiones más cortas o más largas
            const float size = ctx.u (0), tone = ctx.u (2);
            VerbSpec v;
            v.fdn.rt60 = expMap (size, 0.3, 1.4);
            const double scale = 0.45 + 0.9 * size;
            v.fdn.minMs = 7.0 * scale;
            v.fdn.maxMs = 34.0 * scale;
            v.fdn.hfRatio = 0.3 + 0.5 * tone;
            v.fdn.crossHz = expMap (tone, 2000.0, 6000.0);
            v.fdn.modMs = 0.06;
            v.fdn.modHz = 0.7;
            v.fdn.diffusion = 0.6f;
            v.fdn.diffScale = 0.5 + 0.5 * size;
            v.fdn.seed = seed;
            v.erTaps = 14;
            v.erMin = 0.0015;
            v.erMax = 0.008 + 0.03 * size;
            v.erLevel = 0.6f;
            v.erFeed = 0.6f;
            v.predelay = predelayOf (ctx.u (1), 0.1);            // 0..100 ms
            v.hpHz = 120.0;
            auto out = runVerb (in, verbLength (ctx, n, v.predelay + v.fdn.rt60 * 1.3 + 0.05), sr, v);
            toneOut (out, sr, tone, 3500.0, 18000.0);
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
        }

        case hall:
        {
            // DURACIÓN: RT60 de 0.8 a 7 s
            const float tone = ctx.u (2);
            VerbSpec v;
            v.fdn.rt60 = expMap (ctx.u (0), 0.8, 7.0);
            v.fdn.minMs = 30.0;
            v.fdn.maxMs = 105.0;
            v.fdn.hfRatio = 0.3 + 0.45 * tone;
            v.fdn.crossHz = expMap (tone, 1800.0, 5000.0);
            v.fdn.modMs = 0.3;
            v.fdn.modHz = 0.5;
            v.fdn.diffusion = 0.72f;
            v.fdn.diffScale = 1.2;
            v.fdn.seed = seed;
            v.erTaps = 10;
            v.erMin = 0.008;
            v.erMax = 0.07;
            v.erLevel = 0.25f;
            v.erFeed = 0.5f;
            v.predelay = predelayOf (ctx.u (1), 0.2);            // 0..200 ms
            v.hpHz = 140.0;
            auto out = runVerb (in, verbLength (ctx, n, v.predelay + v.fdn.rt60 * 1.3 + 0.1), sr, v);
            toneOut (out, sr, tone, 3000.0, 16000.0);
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
        }

        case plate:
        {
            // DURACIÓN 0.5..5 s; BRILLO abre la entrada y quita absorción a la placa
            const double rt = expMap (ctx.u (0), 0.5, 5.0);
            const float bright = ctx.u (2);
            const int pd = ctx.samples (predelayOf (ctx.u (1), 0.2));
            Buffer x (in);
            bandLimit (x, sr, 160.0, 0.0);
            const auto m = monoOf (x);
            const int outLen = verbLength (ctx, n, pd / sr + rt * 1.3 + 0.05);
            Plate p;
            p.prepare (sr, rt, bright, seed);
            auto out = make (outLen);
            for (int t = 0; t < outLen; ++t)
            {
                const int s = t - pd;
                float l, r;
                p.tick (s >= 0 && s < n ? m[(size_t) s] : 0.0f, l, r);
                out.setSample (0, t, l);
                out.setSample (1, t, r);
            }
            // brillo de placa: un poco de aire arriba
            for (int c = 0; c < 2; ++c)
            {
                Tilt tl;
                tl.set (0.45f + 0.25f * bright, sr);
                auto* y = out.getWritePointer (c);
                for (int i = 0; i < outLen; ++i) y[i] = tl.process (y[i]);
            }
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
        }

        case spring:
        {
            // DURACIÓN 0.8..5 s; REBOTE = cuánto dispersa cada vuelta (chirridos más largos y marcados)
            const double rt = expMap (ctx.u (0), 0.8, 5.0);
            const float boing = ctx.u (1), tone = ctx.u (2);
            const double fc = expMap (tone, 3000.0, 5500.0);
            const double kRef = sr / (2.0 * 4000.0), k = juce::jmax (1.0, std::round (sr / (2.0 * fc)));
            const int stages = (int) std::lround ((12.0 + 110.0 * boing) * kRef / k);
            const float coeff = 0.4f + 0.35f * boing;
            Buffer x (in);
            bandLimit (x, sr, 120.0, 6000.0);
            const auto m = monoOf (x);
            const int outLen = verbLength (ctx, n, rt * 1.3 + 0.1);
            SpringLine a, b;
            a.prepare (sr, 0.031, stages, coeff, rt, fc);
            b.prepare (sr, 0.039, (int) std::lround (stages * 1.17), coeff * 0.96f, rt, fc * 0.93);
            auto out = make (outLen);
            for (int t = 0; t < outLen; ++t)
            {
                const float s = t < n ? m[(size_t) t] : 0.0f;
                const float ya = a.tick (s), yb = b.tick (s);
                out.setSample (0, t, ya + 0.35f * yb);
                out.setSample (1, t, yb + 0.35f * ya);
            }
            toneOut (out, sr, tone, 2200.0, 7000.0);
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
        }

        case cathedral:
        {
            // DURACIÓN 3..14 s; MOVIMIENTO = modulación de la cola (de quieta a coro lento)
            const float tone = ctx.u (2), motion = ctx.u (3);
            VerbSpec v;
            v.fdn.rt60 = expMap (ctx.u (0), 3.0, 14.0);
            v.fdn.minMs = 55.0;
            v.fdn.maxMs = 190.0;
            v.fdn.hfRatio = 0.22 + 0.4 * tone;
            v.fdn.crossHz = expMap (tone, 1200.0, 4000.0);
            v.fdn.modMs = 0.05 + 2.2 * motion * motion;
            v.fdn.modHz = 0.12 + 0.6 * motion;
            v.fdn.diffusion = 0.75f;
            v.fdn.diffScale = 1.8;
            v.fdn.seed = seed;
            v.erTaps = 12;
            v.erMin = 0.02;
            v.erMax = 0.16;
            v.erLevel = 0.2f;
            v.erFeed = 0.7f;
            v.predelay = predelayOf (ctx.u (1), 0.25);           // 0..250 ms
            v.hpHz = 150.0;
            auto out = runVerb (in, verbLength (ctx, n, v.predelay + v.fdn.rt60 * 1.3 + 0.1), sr, v);
            toneOut (out, sr, tone, 2500.0, 14000.0);
            return finish (out, in, ctx, widthOf (ctx, 0.7f));
        }

        case shimmer:
        {
            // la cola pasa por un cambio de afinación y vuelve a entrar: cada vuelta sube el INTERVALO
            const float tone = ctx.u (2);
            const auto& iv = intervals[juce::jlimit (0, 6, juce::roundToInt (ctx.u (1) * 6.0f))];
            const double r1 = std::pow (2.0, iv.a / 12.0), r2 = std::pow (2.0, iv.b / 12.0);
            Fdn::Settings s;
            s.rt60 = expMap (ctx.u (0), 1.5, 10.0);
            s.minMs = 30.0;
            s.maxMs = 110.0;
            s.hfRatio = 0.6;
            s.crossHz = 4500.0;
            s.modMs = 0.35;
            s.modHz = 0.4;
            s.diffusion = 0.7f;
            s.diffScale = 1.2;
            s.seed = seed;
            Fdn f;
            f.prepare (sr, s);
            const float loopGain = 0.7f / std::sqrt (f.irEnergy);
            Buffer x (in);
            bandLimit (x, sr, 150.0, 0.0);
            const int pd = ctx.samples (0.02);
            const int outLen = verbLength (ctx, n, pd / sr + s.rt60 * 1.5 + 0.2);
            Shifter shA[2], shB[2];
            Svf hp[2], lp[2];
            for (int c = 0; c < 2; ++c)
            {
                shA[c].prepare (sr, 0.075 + 0.01 * c);
                shB[c].prepare (sr, 0.09 - 0.01 * c);
                hp[c].set (280.0, 0.7, sr);
                lp[c].set (expMap (tone, 2500.0, 12000.0), 0.7, sr);
            }
            const float ref = 2.0f * juce::jmax (1.0e-4f, peak (in));
            auto out = make (outLen);
            float fb[2] = { 0.0f, 0.0f };
            for (int t = 0; t < outLen; ++t)
            {
                const int si = t - pd;
                const float a = si >= 0 && si < n ? x.getSample (0, si) : 0.0f;
                const float b = si >= 0 && si < n ? x.getSample (1, si) : 0.0f;
                float o[2];
                f.tick (a + fb[0], b + fb[1], o[0], o[1]);
                for (int c = 0; c < 2; ++c)
                {
                    out.setSample (c, t, o[c]);
                    float y = shA[c].process (o[c], r1);
                    if (iv.voices > 1) y = 0.7071f * (y + shB[c].process (o[c], r2));
                    y = lp[c].lp (hp[c].hp (y)) * loopGain;
                    fb[c] = ref * softClip (y / ref);               // la realimentación nunca se dispara
                }
            }
            toneOut (out, sr, tone, 4000.0, 18000.0);
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
        }

        case gated:
        {
            // reverb grande y densa; la puerta sigue a la voz y la corta CORTE después de que termina
            const float size = ctx.u (0), tone = ctx.u (2);
            const double hold = expMap (ctx.u (1), 0.05, 0.9);
            VerbSpec v;
            v.fdn.rt60 = expMap (size, 1.2, 4.0);
            v.fdn.minMs = 10.0 + 12.0 * size;
            v.fdn.maxMs = 30.0 + 50.0 * size;
            v.fdn.hfRatio = 0.45 + 0.45 * tone;
            v.fdn.crossHz = expMap (tone, 2500.0, 7000.0);
            v.fdn.modMs = 0.1;
            v.fdn.modHz = 0.6;
            v.fdn.diffusion = 0.78f;
            v.fdn.diffScale = 0.6 + 0.6 * size;
            v.fdn.seed = seed;
            v.erTaps = 18;
            v.erMin = 0.002;
            v.erMax = 0.012 + 0.04 * size;
            v.erLevel = 0.5f;
            v.erFeed = 0.8f;
            v.hpHz = 150.0;
            const int outLen = verbLength (ctx, n, hold + 0.05);
            auto out = runVerb (in, outLen, sr, v);
            toneOut (out, sr, tone, 3500.0, 18000.0);

            // llave de la puerta: la envolvente de la voz
            const auto m = monoOf (in);
            EnvFollower env;
            env.set (0.5, 25.0, sr);
            std::vector<float> key ((size_t) n);
            float kmax = 0.0f;
            for (int i = 0; i < n; ++i) { key[(size_t) i] = env.process (m[(size_t) i]); kmax = juce::jmax (kmax, key[(size_t) i]); }
            const float thr = 0.1f * kmax;
            const int holdS = ctx.samples (hold);
            const float att = 1.0f - std::exp (-1.0f / (float) juce::jmax (1, ctx.samples (0.001)));
            const float rel = 1.0f - std::exp (-1.0f / (float) juce::jmax (1, ctx.samples (0.006)));
            // mientras está abierta, compensa la caída: la cola queda plana hasta el corte (el sonido de los 80)
            const double comp = 0.85 * 6.91 / (v.fdn.rt60 * sr);
            int left = 0, since = 0;
            float g = 0.0f;
            for (int t = 0; t < outLen; ++t)
            {
                const bool above = kmax > 0.0f && t < n && key[(size_t) t] > thr;
                if (above) { left = holdS; since = 0; }
                else if (left > 0) { --left; ++since; }
                const float target = (above || left > 0) ? 1.0f : 0.0f;
                g += (target > g ? att : rel) * (target - g);
                const float c = (float) juce::jmin (4.0, std::exp (comp * since));
                for (int ch = 0; ch < 2; ++ch) out.setSample (ch, t, out.getSample (ch, t) * g * c);
            }
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)), false);
        }

        case reversed:
        {
            // respuesta al revés: ruido que crece durante DURACIÓN (CURVA da la forma) y se corta de golpe
            const double maxT = juce::jmax (0.05, ctx.tailSeconds);
            const double T = juce::jmin (expMap (ctx.u (0), 0.3, 4.0), maxT);
            const float tone = ctx.u (2);
            const double p = expMap (1.0 - ctx.u (1), 0.45, 6.0);     // 0 = crece tarde (exponencial), 10 = enseguida
            const int L = juce::jmax (16, ctx.samples (T));
            auto ir = make (L);
            const double topHz = expMap (tone, 3500.0, 15000.0);
            for (int c = 0; c < 2; ++c)
            {
                Noise nz (seed * 2u + (juce::uint32) c + 101u);
                Svf lp, hp;
                hp.set (180.0, 0.7, sr);
                auto* h = ir.getWritePointer (c);
                for (int i = 0; i < L; ++i)
                {
                    const double u = (double) i / L;
                    // los agudos llegan al final (como una cola al revés)
                    if ((i & 31) == 0) lp.set (expMap (std::pow (u, 0.7), 900.0, topHz), 0.6, sr);
                    h[i] = (float) std::pow (u, p) * hp.hp (lp.lp (nz.white()));
                }
            }
            fadeOut (ir, juce::jmin (L / 4, ctx.samples (0.006)));    // el corte, sin clic
            Buffer x (in);
            bandLimit (x, sr, 120.0, 0.0);
            auto out = convolveStereo (monoOf (x), ir, juce::jmin (n + ctx.tailSamples(), n + L));
            toneOut (out, sr, tone, 4000.0, 18000.0);
            return finish (out, in, ctx, widthOf (ctx, ctx.u (3)), false);
        }

        default:
            return padded (in, n);
    }
}
} // namespace exhale::fx::space
