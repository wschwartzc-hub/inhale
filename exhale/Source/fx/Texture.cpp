// TEXTURA: aparatos viejos y saturaciones. Todos son de inserción (la salida reemplaza la palabra).
//
// Las saturaciones van sobremuestreadas (x2 o x4) para que no ensucien con aliasing; en BITS el aliasing es
// el efecto y va sin filtro. El ruido (siseo, estática, crujido) sigue a la voz: baja en las partes quietas
// y se apaga en los bordes de la región. El nivel se iguala al de la entrada al final.
#include "ExDsp.h"

namespace exhale::fx::texture
{
using namespace exhale::dsp;

namespace
{
enum { phone, radio, megaphone, tube, fuzz, bits, vinyl, cassette };

using Mono = std::vector<float>;

// ------------------------------------------------------------------------------------------ piezas

// Pasa-altos de un polo para quitar el DC (lo deja la saturación asimétrica)
struct DcBlock
{
    void set (double hz, double sr)   { r = (float) std::exp (-twoPi * hz / sr); }
    float process (float x)           { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    float r = 0.999f, x1 = 0.0f, y1 = 0.0f;
};

// Banda con cortes de 4.º orden (dos SVF por lado). q2 > 1.31 deja una jorobita en cada corte.
struct Band4
{
    void set (double lo, double hi, double sr, double q2 = 1.307)
    {
        h1.set (lo, 0.541, sr); h2.set (lo, q2, sr);
        l1.set (hi, 0.541, sr); l2.set (hi, q2, sr);
    }
    float process (float x)   { return l2.lp (l1.lp (h2.hp (h1.hp (x)))); }
    Svf h1, h2, l1, l2;
};

// Válvula (triodo): el semiciclo positivo satura (tanh con sesgo) y el negativo comprime suave (log) sin
// recortar nunca del todo: con mucha saturación la forma sigue asimétrica (armónicos pares). f(0) = 0, f'(0) = 1.
struct Triode
{
    explicit Triode (float bias) : b (bias), sb (softClip (bias))
    {
        d = (softClip (bias + 1.0e-3f) - softClip (bias - 1.0e-3f)) / 2.0e-3f;
    }
    float operator() (float v) const   { return v >= 0.0f ? (softClip (v + b) - sb) / d : -2.0f * std::log1p (-0.5f * v); }
    float b, sb, d = 1.0f;
};

// Recorte duro con la rodilla redondeada (transistor): satura en ±1
inline float hardClip (float v)
{
    const float v2 = v * v;
    return v / std::sqrt (std::sqrt (1.0f + v2 * v2));
}

// Códec μ-law de 'bits' bits (el del teléfono): el ruido de cuantización sigue a la voz
inline float muLaw (float x, float bits)
{
    constexpr float mu = 255.0f, lmu = 5.5451774f;    // log (1 + mu)
    const float a = juce::jlimit (0.0f, 1.0f, std::abs (x));
    const float y = crushBits (std::log1p (mu * a) / lmu, bits);
    const float r = (std::exp (y * lmu) - 1.0f) / mu;
    return x < 0.0f ? -r : r;
}

float peakOf (const Mono& x)
{
    float p = 0.0f;
    for (auto v : x) p = juce::jmax (p, std::abs (v));
    return juce::jmax (1.0e-6f, p);
}

Mono channelOf (const Buffer& in, int c, float gain)
{
    const int n = in.getNumSamples();
    Mono x ((size_t) n);
    const float* s = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
    for (int i = 0; i < n; ++i) x[(size_t) i] = s[i] * gain;
    return x;
}

// Sobremuestreo: aplica fn (puede tener estado; una muestra por vez) a 'L' veces la frecuencia de muestreo.
// Filtro sinc con ventana Blackman, cortado en el Nyquist original. Sin retardo neto.
template <typename Fn>
void oversample (Mono& x, int L, Fn&& fn)
{
    const int n = (int) x.size();
    const int half = 12 * L, taps = 2 * half + 1, pad = 2 * half / L;
    std::vector<float> h ((size_t) taps);
    double sum = 0.0;
    for (int i = 0; i < taps; ++i)
    {
        const double t = (double) (i - half) / L;
        const double s = i == half ? 1.0 : std::sin (pi * t) / (pi * t);
        const double w = 0.42 - 0.5 * std::cos (twoPi * i / (taps - 1)) + 0.08 * std::cos (2.0 * twoPi * i / (taps - 1));
        h[(size_t) i] = (float) (s * w);
        sum += s * w;
    }
    for (auto& v : h) v = (float) (v / sum);

    const int up = (n + pad) * L;
    std::vector<float> v ((size_t) up);
    for (int m = 0; m < up; ++m)
    {
        int j0 = m - (taps - 1);
        j0 = j0 <= 0 ? 0 : (j0 + L - 1) / L;
        const int j1 = juce::jmin (n - 1, m / L);
        float s = 0.0f;
        for (int j = j0; j <= j1; ++j) s += h[(size_t) (m - j * L)] * x[(size_t) j];
        v[(size_t) m] = fn (s * (float) L);
    }
    for (int i = 0; i < n; ++i)
    {
        const int c = (i + pad) * L;
        const int k0 = juce::jmax (0, c - (up - 1)), k1 = juce::jmin (taps - 1, c);
        float s = 0.0f;
        for (int k = k0; k <= k1; ++k) s += h[(size_t) k] * v[(size_t) (c - k)];
        x[(size_t) i] = s;
    }
}

// Envolvente de la voz (mono), 0..1 respecto de su máximo
Mono follow (const Buffer& in, double sr, double attackMs, double releaseMs)
{
    auto e = monoOf (in);
    EnvFollower f;
    f.set (attackMs, releaseMs, sr);
    float mx = 0.0f;
    for (auto& v : e) { v = f.process (v); mx = juce::jmax (mx, v); }
    if (mx > 1.0e-9f) for (auto& v : e) v /= mx;
    return e;
}

// Cuánto ruido dejar pasar en cada muestra: sigue a la voz (con un piso) y se apaga en los bordes.
// Si la región está en silencio, nada de ruido.
Mono noiseShape (const Buffer& in, double sr, float floor)
{
    auto e = follow (in, sr, 4.0, 160.0);
    const int n = (int) e.size();
    if (peak (in) < 1.0e-5f) return Mono ((size_t) n, 0.0f);
    const int edge = juce::jmax (1, juce::jmin (n / 4, (int) (0.015 * sr)));
    for (int i = 0; i < n; ++i)
    {
        const float d = (float) juce::jmin (i, n - 1 - i) / (float) edge;
        const float ramp = d >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos ((float) pi * d);
        e[(size_t) i] = (floor + (1.0f - floor) * e[(size_t) i]) * ramp;
    }
    return e;
}

// Iguala el RMS de las primeras n muestras al de la entrada (sube como mucho maxDb) y suma trimDb
void matchLevel (Buffer& out, const Buffer& in, float maxDb, float trimDb = 0.0f)
{
    const float a = rms (in), b = rms (out, 0, in.getNumSamples());
    float g = 1.0f;
    if (a > 1.0e-6f && b > 1.0e-6f)
        g = juce::jmin (dbToGain (maxDb), a / b);
    out.applyGain (g * dbToGain (trimDb));
}

// Redondea los picos que pasan de 'ceiling' (contra clics y resonancias); lo de abajo pasa igual
void softLimit (Buffer& b, float ceiling)
{
    if (ceiling <= 1.0e-6f) return;
    const float knee = 0.6f * ceiling, room = ceiling - knee;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float a = std::abs (x[i]);
            if (a > knee) x[i] = std::copysign (knee + room * softClip ((a - knee) / room), x[i]);
        }
    }
}

void finish (Buffer& out, const Buffer& in, float maxDb, float trimDb = 0.0f)
{
    matchLevel (out, in, maxDb, trimDb);
    softLimit (out, 2.0f * peak (in) * dbToGain (juce::jmax (0.0f, trimDb)));
}

// Lectura con retardo variable (bamboleo): el retardo arranca en 0, así no hay salto al principio
Mono readWobbly (const Mono& x, const Mono& delay)
{
    const int n = (int) x.size();
    Mono y ((size_t) n);
    for (int i = 0; i < n; ++i) y[(size_t) i] = readCubic (x.data(), n, i - (double) delay[(size_t) i]);
    return y;
}

// Retardo (en muestras) de un bamboleo senoidal que arranca quieto: dev = desviación máxima de afinación
void addWow (Mono& d, double sr, double hz, double dev)
{
    if (dev <= 0.0) return;
    const double depth = 2.0 * dev * sr / (twoPi * hz);
    for (size_t i = 0; i < d.size(); ++i)
        d[i] += (float) (depth * 0.5 * (1.0 - std::cos (twoPi * hz * (double) i / sr)));
}

// ------------------------------------------------------------------------------------------ efectos

// TELÉFONO: banda 300–3400 Hz, saturación suave, códec μ-law y ruido de línea
Buffer phoneFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float band = ctx.u (0), dirt = ctx.u (1), tone = ctx.u (2), noise = ctx.u (3);
    // BANDA: 300–3400 Hz en el centro; angosta (700–1900) a la izquierda, ancha (130–6500) a la derecha
    const double lo = expMap (1.0 - band, 130.0, 700.0);
    const double hi = juce::jmin (sr * 0.45, expMap (band, 1900.0, 6500.0));

    auto x = monoOf (in);
    const float pk = peakOf (x);
    Svf pre;
    pre.set (lo * 0.6, 0.707, sr);
    Tilt tilt;
    tilt.set (0.2f + 0.6f * tone, sr);
    for (auto& v : x) v = tilt.process (pre.hp (v / pk));

    // SUCIEDAD: saturación y menos bits en el códec
    const float amt = 0.12f + 0.6f * dirt;
    oversample (x, 2, [amt] (float v) { return drive (v, amt); });
    const float nb = 14.0f - 8.5f * dirt;
    for (auto& v : x) v = muLaw (v, nb);

    // RUIDO: siseo de línea y zumbido de 50 Hz (la banda deja pasar sus armónicos)
    if (noise > 0.001f)
    {
        Noise nz (ctx.seed);
        const auto shape = noiseShape (in, sr, 0.3f);
        const float lvl = 0.25f * std::pow (noise, 1.5f);
        double ph = 0.0;
        for (int i = 0; i < n; ++i)
        {
            ph += 50.0 / sr;
            ph -= std::floor (ph);
            const float s = std::sin ((float) twoPi * (float) ph);
            const float hum = 0.6f * softClip (3.0f * s) + 0.6f * (std::abs (s) - 0.6366f);
            x[(size_t) i] += lvl * shape[(size_t) i] * (0.7f * nz.white() + 0.5f * hum);
        }
    }

    // la banda del teléfono, con algo de presencia en el medio
    Band4 bp;
    bp.set (lo, hi, sr, 1.6);
    Svf pres;
    pres.set (std::sqrt (lo * hi) * 1.2, 1.4, sr);
    for (auto& v : x)
    {
        const float y = bp.process (v);
        v = y + 0.5f * pres.k * pres.bp (y);
    }
    Buffer out;
    fromMono (out, x);
    finish (out, in, 12.0f);
    return out;
}

// RADIO: AM vieja: banda angosta, parlante con cuerpo, amplificador de válvula y estática
Buffer radioFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float band = ctx.u (0), dirt = ctx.u (1), stat = ctx.u (2), tone = ctx.u (3);
    const double lo = expMap (1.0 - band, 180.0, 900.0);
    const double hi = juce::jmin (sr * 0.45, expMap (band, 1400.0, 5000.0));

    auto x = monoOf (in);
    const float pk = peakOf (x);
    Tilt tilt;
    tilt.set (0.2f + 0.6f * tone, sr);
    for (auto& v : x) v = tilt.process (v / pk);

    // SUCIEDAD: amplificador de válvula viejo
    const float g = dbToGain (-4.0f + 28.0f * dirt);
    const Triode tri (0.3f);
    oversample (x, 2, [g, tri] (float v) { return tri (v * g) / g; });

    // ESTÁTICA: siseo, chasquidos, un silbido de sintonía que deriva y la señal que va y viene
    if (stat > 0.001f)
    {
        Noise nz (ctx.seed + 11);
        juce::Random rng ((juce::int64) ctx.seed * 31 + 5);
        const auto shape = noiseShape (in, sr, 0.35f);
        const float hiss = 0.09f * stat * stat;
        const double rate = (2.0 + 30.0 * stat * stat) / sr;     // chasquidos por muestra
        const float whistle = 0.025f * stat * stat;
        const double wHz = 900.0 + 1700.0 * rng.nextDouble();
        Lfo drift, fade;
        drift.set (0.4, sr, Lfo::random, 0.0, ctx.seed + 3);
        fade.set (0.35, sr, Lfo::random, 0.0, ctx.seed + 4);
        float burst = 0.0f;
        const float burstDecay = (float) std::exp (-1.0 / (0.0015 * sr));
        double wPh = 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (rng.nextDouble() < rate)
            {
                const float r = rng.nextFloat();
                burst = (0.15f + 0.85f * r * r * r) * (0.25f + 0.5f * stat);
            }
            const float crackle = burst * nz.white();
            burst *= burstDecay;
            wPh += wHz * (1.0 + 0.04 * drift.next()) / sr;
            wPh -= std::floor (wPh);
            const float w = whistle * std::sin ((float) twoPi * (float) wPh);
            const float f = 1.0f + 0.22f * stat * fade.next();
            x[(size_t) i] = x[(size_t) i] * f + shape[(size_t) i] * (hiss * nz.white() + crackle + w);
        }
    }

    // la banda de la radio y el parlante (cuerpo alrededor de 1 kHz)
    Band4 bp;
    bp.set (lo, hi, sr, 1.0);
    Svf body;
    body.set (std::sqrt (lo * hi), 1.8, sr);
    for (auto& v : x)
    {
        const float y = bp.process (v);
        v = y + 0.8f * body.k * body.bp (y);
    }
    Buffer out;
    fromMono (out, x);
    finish (out, in, 12.0f);
    return out;
}

// MEGÁFONO: amplificador recortando, bocina con resonancias y rebotes en la calle
Buffer megaphoneFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float drv = ctx.u (0), band = ctx.u (1), tone = ctx.u (2), room = ctx.u (3);

    auto x = monoOf (in);
    const float pk = peakOf (x);
    Svf pre;
    pre.set (280.0, 0.707, sr);
    for (auto& v : x) v = pre.hp (v / pk);

    // SATURACIÓN: recorte duro
    const float g = dbToGain (4.0f + 30.0f * drv);
    oversample (x, 4, [g] (float v) { return hardClip (v * g); });

    // BANDA: la bocina, centrada en 700–2600 Hz, con una segunda resonancia más arriba; TONO abre los agudos
    const double c = expMap (band, 700.0, 2600.0);
    const double lpHz = juce::jmin (sr * 0.45, c * expMap (tone, 1.5, 4.5));
    Band4 horn;
    horn.set (c * 0.42, lpHz, sr, 1.5);
    Svf r1, r2;
    r1.set (c, 3.0, sr);
    r2.set (c * 2.3, 4.0, sr);
    for (auto& v : x)
    {
        const float y = horn.process (v);
        v = y + 1.0f * r1.k * r1.bp (y) + 0.5f * r2.k * r2.bp (y);
    }

    // ESPACIO: rebotes en las paredes y una cola corta (puede pasar del final de la palabra)
    const int tail = room > 0.001f ? juce::jmin (ctx.tailSamples(), ctx.samples (0.15 + 0.85 * room)) : 0;
    const int total = n + tail;
    auto out = make (total);
    for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, 0, x.data(), n);
    if (tail > 0)
    {
        constexpr double tapMs[] = { 19.0, 37.0, 61.0, 89.0, 127.0, 173.0 };
        constexpr float tapG[] = { 0.40f, 0.32f, 0.28f, 0.65f, 0.25f, 0.18f };     // la pared de enfrente (89 ms) es el rebote
        const float wet = 0.8f * room;
        auto refl = make (total);
        for (int t = 0; t < 6; ++t)
        {
            const int d = ctx.samples (tapMs[t] * 0.001);
            float gL, gR;
            panGains (t % 2 == 0 ? -0.6f : 0.6f, gL, gR);
            for (int i = 0; i < n && i + d < total; ++i)
            {
                refl.addSample (0, i + d, x[(size_t) i] * tapG[t] * wet * gL);
                refl.addSample (1, i + d, x[(size_t) i] * tapG[t] * wet * gR);
            }
        }
        // las paredes se comen los agudos
        for (int ch = 0; ch < 2; ++ch)
        {
            Svf lp, hp;
            lp.set (3200.0, 0.707, sr);
            hp.set (250.0, 0.707, sr);
            auto* r = refl.getWritePointer (ch);
            for (int i = 0; i < total; ++i) r[i] = lp.lp (hp.hp (r[i]));
        }
        // cola difusa cortita
        FdnReverb::Settings s;
        s.rt60 = 0.25 + 0.9 * room;
        s.roomScale = 0.45f;
        s.dampHz = 4500.0f;
        s.modulation = 0.1f;
        s.diffusion = 0.6f;
        s.seed = ctx.seed;
        auto rev = reverb (x, total, sr, s);
        const float xr = rms (out, 0, n), rr = rms (rev);
        if (rr > 1.0e-9f) rev.applyGain (0.3f * room * xr / rr);
        for (int ch = 0; ch < 2; ++ch)
        {
            out.addFrom (ch, 0, refl, ch, 0, total);
            out.addFrom (ch, 0, rev, ch, 0, total);
        }
        // que la cola no termine de golpe
        auto tailPart = juce::jmin (tail, ctx.samples (0.05));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* o = out.getWritePointer (ch);
            for (int i = 0; i < tailPart; ++i)
                o[total - 1 - i] *= 0.5f - 0.5f * std::cos ((float) pi * (float) i / (float) tailPart);
        }
    }
    finish (out, in, 12.0f);
    return out;
}

// TUBO: válvula asimétrica (armónicos pares), cuerpo y redondez; SALIDA recorta o sube alrededor del nivel igualado
Buffer tubeFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float drv = ctx.u (0), tone = ctx.u (1), warm = ctx.u (2);
    const float trimDb = (ctx.u (3) - 0.5f) * 24.0f;
    const float pk = juce::jmax (1.0e-6f, peak (in));
    const float g = dbToGain (-6.0f + 30.0f * drv);
    const Triode tri (0.3f);

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        auto x = channelOf (in, c, 1.0f / pk);
        // CALIDEZ antes: más cuerpo en los graves-medios (y satura más grueso)
        Svf body;
        body.set (190.0, 0.8, sr);
        for (auto& v : x) v += 1.0f * warm * body.k * body.bp (v);
        oversample (x, 4, [g, tri] (float v) { return tri (v * g) / g; });
        // después: sin DC, TONO y el pasa-bajos de CALIDEZ
        DcBlock dc;
        dc.set (20.0, sr);
        Tilt tilt;
        tilt.set (0.25f + 0.5f * tone, sr);
        Svf lp;
        lp.set (juce::jmin (sr * 0.45, expMap (1.0 - warm, 4500.0, 20000.0)), 0.6, sr);
        auto* o = out.getWritePointer (c);
        for (int i = 0; i < n; ++i) o[i] = lp.lp (tilt.process (dc.process (x[(size_t) i])));
    }
    finish (out, in, 12.0f, trimDb);
    return out;
}

// FUZZ: mucha ganancia contra un recorte duro asimétrico, tono de "muff", gate y octava arriba
Buffer fuzzFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float drv = ctx.u (0), tone = ctx.u (1), gate = ctx.u (2), oct = ctx.u (3);
    const float pk = juce::jmax (1.0e-6f, peak (in));
    const float g = dbToGain (16.0f + 30.0f * drv);

    // GATE: se cierra cuando la voz (antes del fuzz) cae bajo el umbral, con histéresis y espera
    Mono gg ((size_t) n, 1.0f);
    if (gate > 0.001f)
    {
        const auto m = monoOf (in);
        EnvFollower env;
        env.set (1.0, 25.0, sr);
        const float open = pk * dbToGain (-66.0f + 46.0f * gate), close = open * 0.5f;
        const int hold = ctx.samples (0.015);
        const float att = (float) std::exp (-1.0 / (0.0006 * sr)), rel = (float) std::exp (-1.0 / (0.012 * sr));
        bool isOpen = false;
        int held = 0;
        float gs = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float e = env.process (m[(size_t) i]);
            if (e > open) { isOpen = true; held = hold; }
            else if (e < close && --held <= 0) isOpen = false;
            const float target = isOpen ? 1.0f : 0.0f;
            const float k = target > gs ? att : rel;
            gs = target + (gs - target) * k;
            gg[(size_t) i] = gs;
        }
    }

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        auto x = channelOf (in, c, 1.0f / pk);
        // antes: sin graves que embarren y con los medios de la voz al frente
        Svf hp, mid;
        hp.set (110.0, 0.707, sr);
        mid.set (900.0, 0.9, sr);
        for (auto& v : x) { v = hp.hp (v); v += 0.5f * mid.k * mid.bp (v); }
        // OCTAVA: rectificador de onda completa (una octava arriba) mezclado antes del recorte
        DcBlock dcOct;
        dcOct.set (30.0, sr * 4.0);
        oversample (x, 4, [g, oct, &dcOct] (float v)
        {
            const float r = dcOct.process (std::abs (v)) * 1.4f;
            const float w = ((1.0f - oct) * v + oct * r) * g;
            return w > 0.0f ? hardClip (w) : 0.8f * hardClip (w * 1.25f);
        });
        // TONO: graves (oscuro) ↔ agudos (brillante), con el hueco en los medios del "muff"
        DcBlock dc;
        dc.set (15.0, sr);
        Svf lo, hi, top;
        lo.set (800.0, 0.6, sr);
        hi.set (1100.0, 0.6, sr);
        top.set (juce::jmin (sr * 0.45, expMap (tone, 3500.0, 11000.0)), 0.707, sr);
        auto* o = out.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float v = dc.process (x[(size_t) i]);
            const float t = (1.0f - tone) * lo.lp (v) + tone * hi.hp (v);
            o[i] = top.lp (t) * gg[(size_t) i];
        }
    }
    finish (out, in, 12.0f);
    return out;
}

// BITS: menos bits y menos muestras por segundo (sin filtro: el aliasing es el sonido)
Buffer bitsFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float nb = 16.0f - 14.0f * ctx.u (0);                 // BITS: 16 → 2
    const double hz = expMap (1.0 - ctx.u (1), 1000.0, sr);      // MUESTREO: el original → 1 kHz
    const float tone = ctx.u (2), noise = ctx.u (3);
    const float pk = juce::jmax (1.0e-6f, peak (in));
    const auto shape = noiseShape (in, sr, 0.3f);
    const float nl = 0.06f * std::pow (noise, 1.5f);

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        Noise nz (ctx.seed + (juce::uint32) c * 101);
        const auto x = channelOf (in, c, 1.0f / pk);
        auto* o = out.getWritePointer (c);
        double ph = 1.0;
        float held = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            // RUIDO: entra antes de la cuantización, así sale granulado como el resto
            const float v = x[(size_t) i] + nl * shape[(size_t) i] * nz.white();
            ph += hz / sr;
            if (ph >= 1.0)
            {
                ph -= std::floor (ph);
                held = crushBits (v, nb);
            }
            o[i] = held;
        }
        // TONO: 5 = crudo; a la izquierda pasa-bajos, a la derecha pasa-altos
        Svf a, b;
        const bool dark = tone < 0.5f;
        const double f = dark ? expMap (tone * 2.0, 1500.0, 22000.0) : expMap ((tone - 0.5) * 2.0, 15.0, 700.0);
        a.set (f, 0.541, sr);
        b.set (f, 1.307, sr);
        if (std::abs (tone - 0.5f) > 0.01f)
            for (int i = 0; i < n; ++i) o[i] = dark ? b.lp (a.lp (o[i])) : b.hp (a.hp (o[i]));
        // sin DC (con pocos bits la cuantización puede dejar un escalón)
        DcBlock dc;
        dc.set (10.0, sr);
        for (int i = 0; i < n; ++i) o[i] = dc.process (o[i]);
    }
    finish (out, in, 12.0f);
    return out;
}

// VINILO: banda gastada, surco que satura, crujido y bamboleo del disco descentrado
Buffer vinylFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float wear = ctx.u (0), crackle = ctx.u (1), wow = ctx.u (2), tone = ctx.u (3);
    const float pk = juce::jmax (1.0e-6f, peak (in));
    juce::Random rng ((juce::int64) ctx.seed * 7 + 1);

    // BAMBOLEO: el disco descentrado (33⅓ rpm = 0.55 Hz) y un alabeo más rápido
    Mono delay ((size_t) n, 0.0f);
    const double dev = 0.016 * std::pow ((double) wow, 1.5);
    addWow (delay, sr, 0.555, dev);
    addWow (delay, sr, 1.6 + 0.8 * rng.nextDouble(), dev * 0.6);

    // CRUJIDO: polvo (tics cortitos), algún pop grave y el ruido de la superficie
    auto dust = make (n);
    {
        Noise nz (ctx.seed + 17);
        const double tickRate = (4.0 * crackle + 80.0 * crackle * crackle) / sr, popRate = 2.2 * crackle * crackle / sr;
        const float tickLvl = 0.8f + 0.8f * crackle, popLvl = 0.8f + 0.6f * crackle;
        const float surf = 0.03f * crackle + 0.015f * wear;
        const float tickDecay = (float) std::exp (-1.0 / (0.00012 * sr));
        float tick[2] = { 0.0f, 0.0f };
        Svf tickHp[2], pop[2], surfBp[2];
        for (int c = 0; c < 2; ++c)
        {
            tickHp[c].set (900.0, 0.707, sr);
            pop[c].set (250.0 + 350.0 * rng.nextDouble(), 2.0, sr);
            surfBp[c].set (1500.0, 0.5, sr);
        }
        for (int i = 0; i < n; ++i)
        {
            float popIn = 0.0f;
            if (rng.nextDouble() < tickRate)
            {
                const float r = rng.nextFloat();
                const float a = (0.2f + 0.8f * r * r * r) * tickLvl * (rng.nextBool() ? 1.0f : -1.0f);
                const float side = rng.nextFloat();
                if (side < 0.7f) tick[0] = a;
                if (side > 0.3f) tick[1] = a;
            }
            if (rng.nextDouble() < popRate) popIn = (0.4f + 0.6f * rng.nextFloat()) * popLvl;
            for (int c = 0; c < 2; ++c)
            {
                const float t = tick[c] * nz.white();
                tick[c] *= tickDecay;
                const float p = pop[c].bp (popIn * 6.0f) + popIn;
                const float s = surf * surfBp[c].bp (nz.pink() * 3.0f);
                dust.setSample (c, i, tickHp[c].hp (t) + p + s);
            }
        }
        const auto shape = noiseShape (in, sr, 0.4f);
        for (int c = 0; c < 2; ++c)
        {
            auto* d = dust.getWritePointer (c);
            for (int i = 0; i < n; ++i) d[i] *= shape[(size_t) i];
        }
    }

    // DESGASTE: menos graves y menos agudos, y el surco que se satura
    const double hpHz = expMap (wear, 25.0, 220.0);
    const double lpHz = juce::jmin (sr * 0.45, expMap (1.0 - wear, 3500.0, 18000.0));
    const float sat = 0.1f + 0.35f * wear;
    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        auto x = readWobbly (channelOf (in, c, 1.0f / pk), delay);
        const float* d = dust.getReadPointer (c);
        Svf hp, lp1, lp2;
        hp.set (hpHz, 0.707, sr);
        lp1.set (lpHz, 0.541, sr);
        lp2.set (lpHz, 1.307, sr);
        Tilt tilt;
        tilt.set (0.2f + 0.6f * tone, sr);
        auto* o = out.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float v = drive (x[(size_t) i], sat) + d[i];
            o[i] = tilt.process (lp2.lp (lp1.lp (hp.hp (v))));
        }
    }
    // los discos viejos son casi mono
    setWidth (out, 1.0f - 0.6f * wear);
    finish (out, in, 12.0f);
    return out;
}

// CASETE: cinta que comprime (los agudos primero), oscura, con cortes, bamboleo y siseo
Buffer cassetteFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float wear = ctx.u (0), wow = ctx.u (1), drv = ctx.u (2), hiss = ctx.u (3);
    const float pk = juce::jmax (1.0e-6f, peak (in));
    juce::Random rng ((juce::int64) ctx.seed * 13 + 7);

    // BAMBOLEO: wow lento y flutter rápido del cabrestante
    Mono delay ((size_t) n, 0.0f);
    addWow (delay, sr, 0.6 + 0.5 * rng.nextDouble(), 0.009 * std::pow ((double) wow, 1.5));
    addWow (delay, sr, 6.5 + 2.0 * rng.nextDouble(), 0.0022 * wow);

    // DESGASTE: cortes (la cinta se despega del cabezal): baja el nivel y se van los agudos
    Mono drop ((size_t) n, 0.0f);
    if (wear > 0.05f)
    {
        const double perSecond = 0.4 + 2.5 * wear * wear;
        for (double t = -std::log (1.0 - rng.nextDouble() * 0.999) / perSecond; t * sr < n;
             t += -std::log (1.0 - rng.nextDouble() * 0.999) / perSecond)
        {
            const int len = juce::jmax (8, ctx.samples (0.025 + 0.085 * rng.nextDouble()));
            const float depth = (0.3f + 0.5f * rng.nextFloat()) * wear;
            const int start = (int) (t * sr) - len / 2;
            for (int k = 0; k < len; ++k)
                if (start + k >= 0 && start + k < n)
                    drop[(size_t) (start + k)] = juce::jmin (0.9f, drop[(size_t) (start + k)] + depth * hann ((float) k / (float) len));
        }
    }

    const float g = dbToGain (-4.0f + 20.0f * drv);
    const double lpHz = juce::jmin (sr * 0.45, expMap (1.0 - wear, 2600.0, 16000.0));
    const float hissLvl = 0.003f * hiss + 0.08f * hiss * hiss;
    const auto shape = noiseShape (in, sr, 0.45f);
    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        auto x = readWobbly (channelOf (in, c, 1.0f / pk), delay);
        // SATURACIÓN: pre-énfasis, cinta, de-énfasis (los agudos se aplastan antes que el resto)
        OnePoleLP pre;
        pre.set (sr, 2500.0);
        for (auto& v : x) { const float l = pre.process (v); v = v + (v - l); }
        const float sb = softClip (0.05f);
        oversample (x, 2, [g, sb] (float v) { return (softClip (v * g + 0.05f) - sb) / g; });
        OnePoleLP de;
        de.set (sr, 2500.0);
        // SISEO: ruido brillante sobre la cinta (pasa por la misma reproducción)
        Noise nz (ctx.seed + 29 + (juce::uint32) c * 53);
        Svf hissHp;
        hissHp.set (1200.0, 0.707, sr);
        DcBlock dc;
        dc.set (12.0, sr);
        Svf hp, lp1, lp2, bump, dropLp;
        hp.set (35.0, 0.707, sr);
        lp1.set (lpHz, 0.541, sr);
        lp2.set (lpHz, 1.0, sr);
        bump.set (85.0, 1.2, sr);
        dropLp.set (1200.0, 0.707, sr);
        auto* o = out.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float l = de.process (x[(size_t) i]);
            float v = dc.process (l + (x[(size_t) i] - l) * 0.5f);
            v += hissLvl * shape[(size_t) i] * hissHp.hp (nz.white());
            v = lp2.lp (lp1.lp (hp.hp (v)));
            v += 0.5f * wear * bump.k * bump.bp (v);              // el "head bump" en los graves
            const float dd = drop[(size_t) i];
            const float dl = dropLp.lp (v);
            o[i] = (v + (dl - v) * dd) * (1.0f - 0.6f * dd);
        }
    }
    finish (out, in, 12.0f);
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case phone:     return { { 5.0f, 4.0f, 5.0f, 3.0f }, false };
        case radio:     return { { 5.0f, 4.0f, 4.0f, 5.0f }, false };
        case megaphone: return { { 6.0f, 5.0f, 5.0f, 4.0f }, false };
        case tube:      return { { 4.0f, 5.0f, 5.5f, 5.0f }, false };
        case fuzz:      return { { 6.0f, 5.0f, 3.0f, 2.0f }, false };
        case bits:      return { { 6.0f, 5.5f, 5.0f, 2.0f }, false };
        case vinyl:     return { { 5.0f, 4.0f, 3.5f, 5.0f }, false };
        case cassette:  return { { 5.0f, 4.0f, 5.0f, 3.0f }, false };
        default:        return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    switch (effect)
    {
        case phone:     return phoneFx (in, ctx);
        case radio:     return radioFx (in, ctx);
        case megaphone: return megaphoneFx (in, ctx);
        case tube:      return tubeFx (in, ctx);
        case fuzz:      return fuzzFx (in, ctx);
        case bits:      return bitsFx (in, ctx);
        case vinyl:     return vinylFx (in, ctx);
        case cassette:  return cassetteFx (in, ctx);
        default:        return in;
    }
}
} // namespace exhale::fx::texture
