// FILTRO: filtros que se mueven sobre la palabra. Todos son de inserción (la salida reemplaza la palabra).
//
// Todo es SVF (TPT) recalculado en cada muestra: se mueve sin ruido de cremallera y es estable con cualquier
// resonancia. Los barridos van en octavas (parejos al oído). El nivel se compensa al final para que el filtro
// no apague la palabra (en parte: un pasa-bajos casi cerrado igual suena más bajo).
#include "ExDsp.h"

namespace exhale::fx::filter
{
using namespace exhale::dsp;

namespace
{
enum { lowPass, highPass, bandPass, wah, vowel, comb, resonator, dj };

// ------------------------------------------------------------------------------------------ piezas

// RESONANCIA 0..1 → Q (0.55 = sin pico .. qMax)
double resonanceQ (float u, double qMax)   { return 0.55 * std::pow (qMax / 0.55, std::pow ((double) u, 1.4)); }

// Avance del barrido 0..1 a lo largo de la palabra. CURVA: 0 = se mueve al principio, 5 = parejo, 10 = al final
double sweepShape (double t, float curve)  { return std::pow (juce::jlimit (0.0, 1.0, t), std::pow (2.0, (curve - 0.5) * 3.6)); }

double progress (int i, int n)             { return n > 1 ? (double) i / (double) (n - 1) : 0.0; }

double noteHz (double midi)                { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

// Iguala el RMS de las primeras n muestras al de la entrada (sube como mucho maxDb)
void matchLevel (Buffer& out, const Buffer& in, float maxDb)
{
    const float a = rms (in), b = rms (out, 0, in.getNumSamples());
    if (a > 1.0e-6f && b > 1.0e-6f)
        out.applyGain (juce::jmin (dbToGain (maxDb), a / b));
}

// Redondea los picos que pasan de 'ceiling' (las resonancias quedan domadas); lo de abajo pasa igual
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

void finish (Buffer& out, const Buffer& in, float maxDb)
{
    matchLevel (out, in, maxDb);
    softLimit (out, 2.0f * peak (in));
}

// Pasa-bajos o pasa-altos de 4.º orden con resonancia (el segundo SVF lleva la Q)
struct Pole4
{
    void set (double f, double q, double sr)   { a.set (f, 0.541, sr); b.set (f, q, sr); }
    float lp (float x)                         { return b.lp (a.lp (x)); }
    float hp (float x)                         { return b.hp (a.hp (x)); }
    Svf a, b;
};

// ------------------------------------------------------------------------------------------ efectos

// PASABAJOS / PASAALTOS: FRECUENCIA es donde arranca; BARRIDO > 5 abre el filtro a lo largo de la palabra
// (deja pasar cada vez más: el pasa-bajos sube, el pasa-altos baja), < 5 lo cierra; hasta 7 octavas.
Buffer passFx (const Buffer& in, const Context& ctx, bool high)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double l0 = std::log (expMap (ctx.u (0), 20.0, 20000.0));
    const double q = resonanceQ (ctx.u (1), 25.0);
    const double span = (ctx.u (2) - 0.5) * 2.0 * 7.0 * std::log (2.0) * (high ? -1.0 : 1.0);
    const float curve = ctx.u (3);

    auto out = make (n);
    Pole4 f[2];
    for (int i = 0; i < n; ++i)
    {
        const double hz = juce::jlimit (20.0, sr * 0.47, std::exp (l0 + span * sweepShape (progress (i, n), curve)));
        for (int c = 0; c < 2; ++c)
        {
            f[c].set (hz, q, sr);
            const float x = in.getSample (juce::jmin (c, in.getNumChannels() - 1), i);
            out.setSample (c, i, high ? f[c].hp (x) : f[c].lp (x));
        }
    }
    finish (out, in, 6.0f);
    return out;
}

// BANDA: pasa-altos + pasa-bajos de 4.º orden alrededor de FRECUENCIA; ANCHO separa los cortes,
// BARRIDO mueve la banda (±5 octavas al final de la palabra), RESONANCIA levanta los bordes.
Buffer bandFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double l0 = std::log (expMap (ctx.u (0), 80.0, 10000.0));
    const double halfBw = 0.5 * expMap (ctx.u (1), 0.3, 5.0) * std::log (2.0);   // ANCHO: 0.3 .. 5 octavas
    const double span = (ctx.u (2) - 0.5) * 2.0 * 5.0 * std::log (2.0);
    const double q = resonanceQ (ctx.u (3), 12.0);

    auto out = make (n);
    Pole4 hp[2], lp[2];
    for (int i = 0; i < n; ++i)
    {
        const double lc = l0 + span * progress (i, n);
        const double lo = juce::jlimit (20.0, sr * 0.45, std::exp (lc - halfBw));
        const double hi = juce::jlimit (30.0, sr * 0.47, std::exp (lc + halfBw));
        for (int c = 0; c < 2; ++c)
        {
            hp[c].set (lo, q, sr);
            lp[c].set (hi, q, sr);
            const float x = in.getSample (juce::jmin (c, in.getNumChannels() - 1), i);
            out.setSample (c, i, lp[c].lp (hp[c].hp (x)));
        }
    }
    finish (out, in, 12.0f);
    return out;
}

// WAH: un pasa-banda resonante que barre RANGO (1..5 octavas alrededor de 850 Hz).
// VELOCIDAD 0 = sigue la envolvente de la voz (RESPUESTA = sensibilidad y rapidez); 1..10 = pedal al tempo
// (1 compás .. 1/16T) y RESPUESTA endurece el movimiento (de senoidal a casi cuadrado).
Buffer wahFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const float resp = ctx.u (0);
    const double q = expMap (ctx.u (1), 1.2, 16.0);
    const double oct = 1.0 + 4.0 * ctx.u (2);
    const double fLo = 850.0 * std::pow (2.0, -oct * 0.5), fHi = juce::jmin (sr * 0.45, 850.0 * std::pow (2.0, oct * 0.5));
    const int rate = juce::jlimit (0, 10, juce::roundToInt (ctx.k[3]));

    // posición del pedal 0..1 de cada canal
    std::vector<float> pos[2] = { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    if (rate == 0)
    {
        // la envolvente rápida contra su máximo (nivel) y contra una lenta (ataques): cada sílaba abre el pedal
        const auto m = monoOf (in);
        EnvFollower fast, slow;
        fast.set (25.0 - 22.0 * resp, 300.0 - 240.0 * resp, sr);
        slow.set (250.0, 350.0, sr);
        std::vector<float> e ((size_t) n), s ((size_t) n);
        float mx = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            e[(size_t) i] = fast.process (m[(size_t) i]);
            s[(size_t) i] = slow.process (m[(size_t) i]);
            mx = juce::jmax (mx, e[(size_t) i]);
        }
        mx = juce::jmax (mx, 1.0e-9f);
        const float rangeDb = 30.0f - 22.0f * resp, accentDb = 16.0f - 10.0f * resp;   // más sensible = menos dB
        OnePoleLP smooth;
        smooth.set (sr, 25.0);
        for (int i = 0; i < n; ++i)
        {
            const float level = 1.0f + 20.0f * std::log10 (juce::jmax (1.0e-6f, e[(size_t) i] / mx)) / rangeDb;
            const float accent = 0.5f + 20.0f * std::log10 (juce::jmax (1.0e-6f, e[(size_t) i])
                                                            / juce::jmax (1.0e-4f * mx, s[(size_t) i])) / accentDb;
            const float p = juce::jlimit (0.0f, 1.0f, level) * (0.4f + 0.6f * juce::jlimit (0.0f, 1.0f, accent));
            pos[0][(size_t) i] = pos[1][(size_t) i] = smooth.process (p);
        }
    }
    else
    {
        // divisiones de negra: 1 compás, 1/2, 1/4D, 1/4, 1/8D, 1/4T, 1/8, 1/8T, 1/16, 1/16T
        constexpr double beats[] = { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0 };
        const double hz = 1.0 / (beats[rate - 1] * ctx.beatSeconds());
        const double offR = ctx.pingPong() ? 0.5 : 0.12;        // PING-PONG: el pedal va y viene entre L y R
        const float hard = 0.01f + 5.0f * resp;
        const float norm = std::tanh (hard);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const double ph = hz * i / sr + (c == 1 ? offR : 0.0);
                const float s = 0.5f - 0.5f * (float) std::cos (twoPi * ph);   // arranca cerrado
                pos[c][(size_t) i] = 0.5f + 0.5f * std::tanh (hard * (2.0f * s - 1.0f)) / norm;
            }
    }

    auto out = make (n);
    const double lr = std::log (fHi / fLo);
    const float body = 0.7f, peakGain = (float) std::sqrt (q);
    Svf f[2];
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c)
        {
            f[c].set (fLo * std::exp (lr * pos[c][(size_t) i]), q, sr);
            const auto o = f[c].process (in.getSample (juce::jmin (c, in.getNumChannels() - 1), i));
            out.setSample (c, i, o.bp * f[c].k * peakGain + body * o.lp);
        }
    finish (out, in, 9.0f);
    return out;
}

// VOCAL: banco de 4 formantes que imita a-e-i-o-u
struct Vowel { float f[4]; float g[4]; };
constexpr Vowel vowels[5] = {
    { { 800.0f, 1250.0f, 2700.0f, 3600.0f }, { 1.0f, 0.75f, 0.40f, 0.25f } },   // a
    { { 450.0f, 1900.0f, 2600.0f, 3500.0f }, { 1.0f, 0.65f, 0.45f, 0.25f } },   // e
    { { 300.0f, 2300.0f, 3000.0f, 3800.0f }, { 1.0f, 0.55f, 0.45f, 0.25f } },   // i
    { { 500.0f,  880.0f, 2600.0f, 3400.0f }, { 1.0f, 0.80f, 0.30f, 0.20f } },   // o
    { { 330.0f,  750.0f, 2400.0f, 3300.0f }, { 1.0f, 0.65f, 0.25f, 0.15f } },   // u
};

// Formantes en una posición continua (0 = a .. 4 = u, y vuelve a la a)
void vowelAt (double pos, float* f, float* g)
{
    pos = std::fmod (pos, 5.0);
    if (pos < 0.0) pos += 5.0;
    const int a = juce::jlimit (0, 4, (int) pos), b = (a + 1) % 5;
    const float t = (float) (pos - a);
    for (int k = 0; k < 4; ++k)
    {
        f[k] = std::exp (lerp (std::log (vowels[a].f[k]), std::log (vowels[b].f[k]), t));
        g[k] = lerp (vowels[a].g[k], vowels[b].g[k], t);
    }
}

// Blanqueo LPC: le quita a la voz sus propios formantes y deja la "fuente" (pulsos y aire, espectro plano) con
// el mismo volumen; así las vocales del filtro se oyen claras. Cuadros de ~21 ms solapados 3/4 (Hann).
std::vector<float> whiten (const float* x, int n, double sr)
{
    constexpr int order = 24;
    const int N = juce::jmax (64, 2 * (int) std::round (0.0107 * sr)), hop = N / 4;
    std::vector<float> out ((size_t) n, 0.0f), wsum ((size_t) n, 0.0f), frame ((size_t) N), win ((size_t) N);
    for (int j = 0; j < N; ++j) win[(size_t) j] = hann (((float) j + 0.5f) / (float) N);
    auto at = [&] (int i) { return i >= 0 && i < n ? x[i] : 0.0f; };
    std::array<double, order + 1> r {}, a {}, prev {};
    for (int start = -N / 2; start < n; start += hop)
    {
        for (int j = 0; j < N; ++j) frame[(size_t) j] = at (start + j) * win[(size_t) j];
        for (int k = 0; k <= order; ++k)
        {
            double s = 0.0;
            for (int j = k; j < N; ++j) s += (double) frame[(size_t) j] * frame[(size_t) (j - k)];
            r[(size_t) k] = s;
        }
        if (r[0] < 1.0e-12) continue;
        r[0] *= 1.0001;                                  // un poco de ruido blanco: siempre estable
        // Levinson-Durbin
        a.fill (0.0);
        a[0] = 1.0;
        double err = r[0];
        for (int i = 1; i <= order; ++i)
        {
            double acc = r[(size_t) i];
            for (int j = 1; j < i; ++j) acc += a[(size_t) j] * r[(size_t) (i - j)];
            const double kk = -acc / err;
            prev = a;
            for (int j = 1; j < i; ++j) a[(size_t) j] = prev[(size_t) j] + kk * prev[(size_t) (i - j)];
            a[(size_t) i] = kk;
            err *= 1.0 - kk * kk;
            if (err <= r[0] * 1.0e-6) break;
        }
        const float gain = (float) std::sqrt (r[0] / juce::jmax (err, r[0] * 1.0e-4));   // mismo volumen que la voz
        for (int j = 0; j < N; ++j)
        {
            const int s = start + j;
            if (s < 0 || s >= n) continue;
            double e = 0.0;
            for (int k = 0; k <= order; ++k) e += a[(size_t) k] * at (s - k);
            out[(size_t) s] += win[(size_t) j] * (float) e * gain;
            wsum[(size_t) s] += win[(size_t) j];
        }
    }
    // de vuelta una caída suave como la de una garganta (la energía queda donde están los formantes)
    OnePoleLP tilt;
    tilt.set (sr, 800.0);
    for (int i = 0; i < n; ++i)
    {
        const float v = wsum[(size_t) i] > 1.0e-6f ? out[(size_t) i] / wsum[(size_t) i] : 0.0f;
        out[(size_t) i] = tilt.process (v) + 0.2f * v;
    }
    return out;
}

// VOCAL elige la vocal; MOVIMIENTO la hace avanzar al tempo (de 1/4 de vocal a 8 vocales por negra: se queda
// en cada vocal y pasa suave a la siguiente); RESONANCIA = Q de los formantes; ANCHO = L y R en vocales distintas.
// Los formantes se aplican sobre la voz blanqueada: la palabra toma la vocal del filtro.
Buffer vowelFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const std::vector<float> src[2] = { whiten (in.getReadPointer (0), n, sr),
                                        whiten (in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1)), n, sr) };
    const double base = ctx.u (0) * 4.0;
    constexpr double rates[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };
    const double rate = rates[juce::jlimit (0, 8, juce::roundToInt (ctx.u (1) * 8.0f))];
    const double q = expMap (ctx.u (2), 2.5, 22.0);
    const double spread = ctx.u (3);

    auto out = make (n);
    Svf bank[2][4];
    float f[4], g[4];
    constexpr float sign[4] = { 1.0f, -1.0f, 1.0f, -1.0f };   // signos alternados: los formantes vecinos no se cancelan
    for (int i = 0; i < n; ++i)
    {
        const double x = rate * (double) i / sr / ctx.beatSeconds();
        const double fl = std::floor (x), fr = x - fl;
        const double glide = juce::jlimit (0.0, 1.0, (fr - 0.55) / 0.45);
        const double moved = fl + glide * glide * (3.0 - 2.0 * glide);
        for (int c = 0; c < 2; ++c)
        {
            vowelAt (base + moved + (c == 0 ? -spread : spread), f, g);
            const float xin = src[c][(size_t) i];
            float y = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                bank[c][k].set (f[k], q, sr);
                y += sign[k] * g[k] * bank[c][k].k * bank[c][k].bp (xin);
            }
            out.setSample (c, i, y);
        }
    }
    finish (out, in, 24.0f);      // los formantes angostos dejan pasar poco: se compensa más
    return out;
}

// PEINE: peine con realimentación afinado a NOTA (C2..C6). REPETICIÓN > 5 realimenta en fase (armónicos de la
// nota, metálico), < 5 en contra (armónicos impares: suena una octava abajo, hueco). BARRIDO desliza la
// afinación ±12 semitonos a lo largo de la palabra; ANCHO desafina L y R (hasta ±40 cents).
Buffer combFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double note = 36.0 + juce::roundToInt (ctx.u (0) * 48.0f);
    const float r = (ctx.u (1) - 0.5f) * 2.0f;
    const float fb = (r >= 0.0f ? 0.97f : -0.97f) * std::pow (std::abs (r), 0.6f);
    const float ff = 1.0f - 2.0f * juce::jlimit (0.0f, 1.0f, -fb / 0.15f);     // signo del camino directo
    const float norm = 0.5f * (1.0f - std::abs (fb));
    const double glide = (ctx.u (2) - 0.5) * 24.0;
    const double detune = ctx.u (3) * 0.4;

    // pasa-bajos dentro del lazo (más natural y siempre estable); se descuenta su retardo
    OnePoleLP damp[2];
    damp[0].set (sr, 9000.0);
    damp[1] = damp[0];
    const double lpDelay = damp[0].a / (1.0 - damp[0].a);
    const int maxD = (int) std::ceil (sr / noteHz (note - 12.5)) + 8;

    auto out = make (n);
    for (int c = 0; c < 2; ++c)
    {
        DelayLine v;
        v.prepare (maxD);
        const double off = c == 0 ? -detune : detune;
        auto* o = out.getWritePointer (c);
        const float* x = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
        for (int i = 0; i < n; ++i)
        {
            const double d = juce::jmax (2.0, sr / noteHz (note + glide * progress (i, n) + off) - lpDelay);
            const float vd = v.read (d);
            const float vn = x[i] + fb * damp[c].process (vd);
            v.push (vn);
            o[i] = (vn + ff * vd) * norm;
        }
    }
    finish (out, in, 12.0f);
    return out;
}

// RESONADOR: cuerdas simpáticas (Karplus-Strong) afinadas a un acorde sobre NOTA, excitadas por la voz.
// Cada nota son dos cuerdas apenas desafinadas, una hacia cada lado (ANCHO). DURACIÓN = T60 de 0.15 a 8 s.
// Salida = voz + cuerdas; las cuerdas siguen sonando después de la palabra.
struct Chord { int count; int notes[5]; };
constexpr Chord chords[] = {
    { 1, { 0 } },                    // unísono
    { 2, { 0, 12 } },                // octava
    { 3, { 0, 7, 12 } },             // quinta
    { 4, { 0, 4, 7, 12 } },          // mayor
    { 4, { 0, 3, 7, 12 } },          // menor
    { 4, { 0, 5, 7, 12 } },          // sus4
    { 4, { 0, 2, 7, 12 } },          // sus2
    { 4, { 0, 4, 7, 11 } },          // maj7
    { 4, { 0, 3, 7, 10 } },          // m7
    { 4, { 0, 4, 7, 10 } },          // 7
    { 5, { 0, 4, 7, 11, 14 } },      // maj9
};

Buffer resonatorFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double root = 36.0 + juce::roundToInt (ctx.u (0) * 48.0f);
    const auto& chord = chords[juce::jlimit (0, 10, juce::roundToInt (ctx.k[1]))];
    const double t60 = expMap (ctx.u (2), 0.15, 8.0);
    const float width = ctx.u (3);
    const int tail = juce::jmin (ctx.tailSamples(), ctx.samples (t60 * 0.9));
    const int total = n + tail;

    // excitación: la voz sin graves profundos ni sibilancia
    auto x = monoOf (in, total);
    Svf hp, lp;
    hp.set (90.0, 0.707, sr);
    lp.set (5000.0, 0.707, sr);
    for (auto& v : x) v = lp.lp (hp.hp (v));

    auto ring = make (total);
    constexpr float lossMix = 0.3f;        // pasa-bajos de dos puntos del lazo (los agudos se apagan antes)
    const int strings = chord.count * 2;
    for (int s = 0; s < strings; ++s)
    {
        const int idx = s / 2;
        const double cents = s % 2 == 0 ? -3.0 : 3.0;
        const double period = sr / noteHz (root + chord.notes[idx] + cents / 100.0);
        const double d = juce::jmax (2.0, period - lossMix);
        const float g = (float) std::pow (10.0, -3.0 * period / (sr * t60));
        // cada nota tiene una cuerda de cada lado; las notas más altas van más afuera
        const float spread = 0.45f + 0.55f * (chord.count > 1 ? (float) idx / (float) (chord.count - 1) : 1.0f);
        float gL, gR;
        panGains ((s % 2 == 0 ? -1.0f : 1.0f) * width * spread * 0.9f, gL, gR);
        DelayLine dl;
        dl.prepare ((int) d + 8);
        float prev = 0.0f;
        auto* l = ring.getWritePointer (0);
        auto* r = ring.getWritePointer (1);
        for (int i = 0; i < total; ++i)
        {
            const float back = dl.read (d);
            const float res = g * ((1.0f - lossMix) * back + lossMix * prev);   // lo que vuelve por la cuerda
            prev = back;
            dl.push (x[(size_t) i] + res);
            l[i] += res * gL;                    // solo la resonancia (la voz ya va seca)
            r[i] += res * gR;
        }
    }

    // las cuerdas a un nivel fijo respecto de la voz (medido sobre la palabra)
    const float vr = rms (in), rr = rms (ring, 0, n);
    if (vr > 1.0e-6f && rr > 1.0e-9f) ring.applyGain (juce::jmin (vr / rr, 20.0f));
    auto out = padded (in, total);
    for (int c = 0; c < 2; ++c) out.addFrom (c, 0, ring, c, 0, total);
    // si la COLA corta las cuerdas, que se apaguen suave
    if (tail > 0) fadeOut (out, juce::jmin (tail, ctx.samples (0.25)));
    finish (out, in, 6.0f);
    return out;
}

// DJ: una perilla. FILTRO < 5 pasa-bajos (más cerrado a la izquierda, hasta 70 Hz), 5 = plano,
// > 5 pasa-altos (hasta 8 kHz). BARRIDO: el filtro viaja desde plano (al principio) hasta la posición elegida.
Buffer djFx (const Buffer& in, const Context& ctx)
{
    const int n = in.getNumSamples();
    const double sr = ctx.sampleRate;
    const double set = ctx.u (0), sweep = ctx.u (2);
    const double q = resonanceQ (ctx.u (1), 14.0);

    auto out = make (n);
    Pole4 lp[2], hp[2];
    for (int i = 0; i < n; ++i)
    {
        const double p = set + (0.5 - set) * sweep * (1.0 - progress (i, n));
        const double d = p - 0.5;
        const double active = juce::jmin (1.0, std::abs (d) * 8.0);     // la resonancia aparece al salir del centro
        const double qa = 0.707 + (q - 0.707) * active;
        const double lpHz = d < 0.0 ? expMap (p * 2.0, 70.0, 22000.0) : 22000.0;
        const double hpHz = d > 0.0 ? expMap (d * 2.0, 12.0, 8000.0) : 12.0;
        for (int c = 0; c < 2; ++c)
        {
            lp[c].set (juce::jmin (lpHz, sr * 0.47), d < 0.0 ? qa : 0.707, sr);
            hp[c].set (hpHz, d > 0.0 ? qa : 0.707, sr);
            const float x = in.getSample (juce::jmin (c, in.getNumChannels() - 1), i);
            const float y = hp[c].hp (lp[c].lp (x));
            out.setSample (c, i, std::abs (d) < 0.02 ? lerp (x, y, (float) std::abs (d) / 0.02f) : y);   // 5 = plano de verdad
        }
    }
    finish (out, in, 6.0f);
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case lowPass:   return { { 3.5f, 4.5f, 8.5f, 5.0f }, false };
        case highPass:  return { { 6.5f, 4.0f, 8.0f, 6.5f }, false };
        case bandPass:  return { { 5.0f, 3.5f, 6.5f, 4.0f }, false };
        case wah:       return { { 6.0f, 6.0f, 5.0f, 0.0f }, false };
        case vowel:     return { { 0.0f, 5.0f, 5.0f, 3.0f }, false };
        case comb:      return { { 5.0f, 8.5f, 5.0f, 4.0f }, false };
        case resonator: return { { 5.0f, 4.0f, 7.0f, 6.0f }, false };
        case dj:        return { { 2.0f, 4.5f, 6.0f, 5.0f }, false };
        default:        return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    switch (effect)
    {
        case lowPass:   return passFx (in, ctx, false);
        case highPass:  return passFx (in, ctx, true);
        case bandPass:  return bandFx (in, ctx);
        case wah:       return wahFx (in, ctx);
        case vowel:     return vowelFx (in, ctx);
        case comb:      return combFx (in, ctx);
        case resonator: return resonatorFx (in, ctx);
        case dj:        return djFx (in, ctx);
        default:        return in;
    }
}
} // namespace exhale::fx::filter
