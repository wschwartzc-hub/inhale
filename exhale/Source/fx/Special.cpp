// ESPECIAL: efectos de firma. Todos son de envío (solo el efecto).
//
// CONGELAR y SUSURRO trabajan en el espectro (FFT por cuadros): el congelado sostiene las frecuencias del
// último instante de la palabra con su fase avanzando (un pad), el susurro reemplaza la voz por ruido con su
// misma envolvente espectral. NUBE y BAJADA son granos leídos de la palabra; INFINITO y ESPIRAL son
// realimentaciones de verdad (con saturación o desplazamiento de frecuencia dentro del lazo).
#include "ExDsp.h"

namespace exhale::fx::special
{
using namespace exhale::dsp;

namespace
{
enum { freezeFx, cloud, infinite, alien, whisper, downlifter, spiral, ghost };

// ================================================================================================ comunes
float widthOf (const Context& ctx, float u)    { return ctx.mono() ? 0.0f : 1.5f * u; }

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

// TONO de salida: 0 oscuro .. 1 brillante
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

// Cierre común: recorta a la COLA (con fundido si la corta), ancho, sin NaN y al pico de la voz
Buffer finish (Buffer out, const Buffer& in, const Context& ctx, float width, double capFadeS = -1.0)
{
    const int maxLen = juce::jmax (1, in.getNumSamples() + ctx.tailSamples());
    if (out.getNumSamples() > maxLen) out.setSize (2, maxLen, true, true, true);
    if (out.getNumSamples() >= maxLen)
    {
        const double f = capFadeS > 0.0 ? capFadeS : juce::jlimit (0.02, 0.8, 0.25 * ctx.tailSeconds);
        fadeOut (out, juce::jmin (out.getNumSamples() / 3, ctx.samples (f)));
    }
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
    std::vector<float> buf;
    int mask = 0, w = 0;
};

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

// ------------------------------------------------------------------------------------------------ FFT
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

// Orden de FFT para una ventana de unos 'seconds'
int orderFor (double seconds, double sr)
{
    return juce::jlimit (6, 15, (int) std::lround (std::log2 (juce::jmax (64.0, seconds * sr))));
}

// Cuadro de análisis con ventana de Hann centrado en 'centre' (fuera de la señal = silencio)
void analyse (const Fft& fft, const std::vector<float>& x, int centre, std::vector<float>& re, std::vector<float>& im)
{
    const int N = fft.size, n = (int) x.size();
    for (int j = 0; j < N; ++j)
    {
        const int s = centre - N / 2 + j;
        re[(size_t) j] = (s >= 0 && s < n) ? x[(size_t) s] * hann ((float) j / (float) N) : 0.0f;
        im[(size_t) j] = 0.0f;
    }
    fft.run (re.data(), im.data(), false);
}

// Síntesis de un cuadro estéreo: dos espectros (magnitud y fase por bin, 0..N/2) en una sola FFT inversa
// compleja; se suma con ventana de Hann a 'out' (superposición de 4: 1/1.5).
void synthStereo (const Fft& fft, const std::vector<float>& amp, const std::vector<double>& phL, const std::vector<double>& phR,
                  std::vector<float>& re, std::vector<float>& im, Buffer& out, int centre)
{
    const int N = fft.size, half = N / 2;
    for (int b = 0; b <= half; ++b)
    {
        const float a = amp[(size_t) b];
        float lr = a * (float) std::cos (phL[(size_t) b]), li = a * (float) std::sin (phL[(size_t) b]);
        float rr = a * (float) std::cos (phR[(size_t) b]), ri = a * (float) std::sin (phR[(size_t) b]);
        if (b == 0 || b == half) { li = 0.0f; ri = 0.0f; }
        // Y = L + iR; Y[N-b] = conj(L) + i conj(R)
        re[(size_t) b] = lr - ri;
        im[(size_t) b] = li + rr;
        if (b > 0 && b < half)
        {
            re[(size_t) (N - b)] = lr + ri;
            im[(size_t) (N - b)] = rr - li;
        }
    }
    fft.run (re.data(), im.data(), true);
    const int total = out.getNumSamples();
    float* l = out.getWritePointer (0);
    float* r = out.getWritePointer (1);
    for (int j = 0; j < N; ++j)
    {
        const int o = centre - N / 2 + j;
        if (o < 0 || o >= total) continue;
        const float w = hann ((float) j / (float) N) / 1.5f;
        l[o] += w * re[(size_t) j];
        r[o] += w * im[(size_t) j];
    }
}

double wrapPhase (double p)
{
    return p - twoPi * std::floor ((p + pi) / twoPi);
}

// Granos de lectura libre: posición en la fuente (muestras) y semitonos según la muestra de salida.
// Hann con superposición de 4 (la suma da 2: por eso 0.5).
std::vector<float> grainRead (const std::vector<float>& src, int outLen, double sr,
                              const std::function<double (int)>& posAt, const std::function<double (int)>& semisAt,
                              double grainS, double jitterS, juce::uint32 seed)
{
    std::vector<float> out ((size_t) juce::jmax (1, outLen), 0.0f);
    const int n = (int) src.size();
    const int G = juce::jmax (16, (int) std::lround (grainS * sr));
    const int hop = juce::jmax (4, G / 4);
    juce::Random rng ((juce::int64) seed * 4099 + 7);
    for (int t0 = -G; t0 < outLen; t0 += hop)
    {
        const int c = juce::jlimit (0, juce::jmax (0, outLen - 1), t0 + G / 2);
        const double ratio = std::pow (2.0, semisAt (c) / 12.0);
        const double p = posAt (c) + (rng.nextDouble() - 0.5) * 2.0 * jitterS * sr;
        for (int k = 0; k < G; ++k)
        {
            const int o = t0 + k;
            if (o < 0 || o >= outLen) continue;
            out[(size_t) o] += 0.5f * hann ((float) k / (float) G) * readCubic (src.data(), n, p + (k - G * 0.5) * ratio);
        }
    }
    return out;
}

// Nivel RMS de un vector
float rmsOf (const std::vector<float>& v)
{
    double s = 0.0;
    for (auto x : v) s += (double) x * x;
    return v.empty() ? 0.0f : (float) std::sqrt (s / (double) v.size());
}

// Divisiones de negra (como ECO): 1/32 .. 1/2
constexpr double divisions[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0 };

// ================================================================================================ efectos
// CONGELAR: espectro del último instante con su fase avanzando (pad), bandas que respiran y fundido
Buffer freezeWord (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const auto m = monoOf (in);

    // lo último que suena de la palabra (tramos de 10 ms a -12 dB del máximo)
    const int fr = juce::jmax (1, ctx.samples (0.01));
    std::vector<float> e;
    float maxE = 0.0f;
    for (int i = 0; i < n; i += fr)
    {
        double s = 0.0;
        const int end = juce::jmin (n, i + fr);
        for (int j = i; j < end; ++j) s += (double) m[(size_t) j] * m[(size_t) j];
        e.push_back ((float) std::sqrt (s / juce::jmax (1, end - i)));
        maxE = juce::jmax (maxE, e.back());
    }
    if (maxE < 1.0e-7f) return make (n);
    int last = 0;
    for (size_t i = 0; i < e.size(); ++i)
        if (e[i] >= 0.25f * maxE) last = (int) i;
    const int tLast = juce::jmin (n, (last + 1) * fr);

    Fft fft (orderFor (0.085, sr));
    const int N = fft.size, H = N / 4, half = N / 2;
    // ventana que termina justo antes del final (sin la caída de la palabra)
    const int c = tLast - N / 2 - H / 2;
    std::vector<float> r0 ((size_t) N), i0 ((size_t) N), r1 ((size_t) N), i1 ((size_t) N);
    analyse (fft, m, c - H, r0, i0);
    analyse (fft, m, c, r1, i1);

    std::vector<float> mag ((size_t) half + 1);
    std::vector<double> ph ((size_t) half + 1), om ((size_t) half + 1);
    for (int b = 0; b <= half; ++b)
    {
        const size_t k = (size_t) b;
        mag[k] = 0.5f * (std::hypot (r0[k], i0[k]) + std::hypot (r1[k], i1[k]));
        const double p0 = std::atan2 ((double) i0[k], (double) r0[k]), p1 = std::atan2 ((double) i1[k], (double) r1[k]);
        const double expected = twoPi * b * H / N;
        om[k] = (expected + wrapPhase (p1 - p0 - expected)) / H;    // frecuencia instantánea (rad/muestra)
        ph[k] = p1;
    }

    // cada bin sigue al pico de su zona: los bins de un mismo parcial avanzan juntos (no laten entre sí)
    std::vector<int> owner ((size_t) half + 1);
    {
        std::vector<int> peaks;
        for (int b = 1; b < half; ++b)
            if (mag[(size_t) b] > mag[(size_t) b - 1] && mag[(size_t) b] >= mag[(size_t) b + 1]) peaks.push_back (b);
        for (int b = 0; b <= half; ++b) owner[(size_t) b] = b;
        int start = 0;
        for (size_t p = 0; p < peaks.size(); ++p)
        {
            int end = half;
            if (p + 1 < peaks.size())
            {
                end = peaks[p];
                for (int b = peaks[p]; b <= peaks[p + 1]; ++b)
                    if (mag[(size_t) b] < mag[(size_t) end]) end = b;
            }
            for (int b = start; b <= end; ++b) owner[(size_t) b] = peaks[p];
            start = end + 1;
        }
    }

    // DURACIÓN: 0.6..12 s desde el congelado; se sostiene un 35 % y se apaga suave
    const double L = expMap (ctx.u (0), 0.6, 12.0);
    const float motion = ctx.u (2), width = ctx.mono() ? 0.0f : ctx.u (3);
    const int total = juce::jmax (1, juce::jmin (n + ctx.tailSamples(), c + ctx.samples (L) + half));
    auto out = make (total);

    // MOVIMIENTO: bandas que respiran (LFO lento por banda) y fase que deriva
    constexpr int bands = 24;
    std::vector<int> bandOf ((size_t) half + 1);
    for (int b = 0; b <= half; ++b)
    {
        const double f = juce::jmax (80.0, b * sr / N);
        bandOf[(size_t) b] = juce::jlimit (0, bands - 1, (int) (std::log2 (f / 80.0) / std::log2 (16000.0 / 80.0) * bands));
    }
    juce::Random rng ((juce::int64) ctx.seed * 6151 + 3);
    std::array<Lfo, bands> lfo;
    std::array<double, bands> jit {}, offR {};
    const double frameRate = sr / H;
    for (int k = 0; k < bands; ++k)
    {
        lfo[(size_t) k].set (0.12 + 0.5 * rng.nextDouble(), frameRate, Lfo::random, rng.nextDouble(), ctx.seed + (juce::uint32) k * 13u);
        offR[(size_t) k] = (rng.nextDouble() - 0.5) * twoPi * width;
    }

    std::vector<float> amp ((size_t) half + 1), re ((size_t) N), im ((size_t) N);
    std::vector<double> run (ph), pl ((size_t) half + 1), pr ((size_t) half + 1);
    for (int k = 0;; ++k)
    {
        const int centre = c + k * H;
        if (centre - half >= total) break;
        const double t = (double) (k * H) / sr;
        if (t > L) break;
        // envolvente: entra en 80 ms (se cruza con la palabra), se sostiene y se apaga
        double g = std::sin (0.5 * pi * juce::jmin (1.0, t / 0.08));
        const double rel0 = 0.35 * L;
        if (t > rel0) g *= std::pow (std::cos (0.5 * pi * juce::jmin (1.0, (t - rel0) / (L - rel0))), 2.0);
        std::array<float, bands> bg {};
        for (int bd = 0; bd < bands; ++bd)
        {
            bg[(size_t) bd] = juce::jmax (0.05f, 1.0f + 0.85f * motion * lfo[(size_t) bd].next());
            jit[(size_t) bd] += (rng.nextDouble() - 0.5) * 0.9 * motion;
        }
        for (int b = 0; b <= half; ++b)
        {
            // cada bin avanza a la frecuencia de su pico; la deriva y el desfase de la derecha van por banda
            const size_t q = (size_t) b, pk = (size_t) owner[q], bd = (size_t) bandOf[pk];
            amp[q] = mag[q] * (float) g * bg[bd];
            pl[q] = run[q] + jit[bd];
            pr[q] = pl[q] + offR[bd];
            run[q] = wrapPhase (run[q] + om[pk] * H);
        }
        synthStereo (fft, amp, pl, pr, re, im, out, centre);
    }
    toneOut (out, sr, ctx.u (1), 2500.0, 16000.0);
    bandLimit (out, sr, 90.0, 0.0);
    return finish (out, in, ctx, ctx.mono() ? 0.0f : 1.0f + 0.3f * ctx.u (3));
}

// NUBE: granos de la palabra repartidos en el tiempo (la nube sigue a la palabra y se deshace después)
Buffer cloudOf (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const auto m = monoOf (in);
    const double dens = expMap (ctx.u (0), 4.0, 250.0);         // granos por segundo
    const double grainS = expMap (ctx.u (1), 0.015, 0.35);
    const float s = (ctx.u (2) - 0.5f) * 2.0f;                  // AFINACIÓN: <0 hacia abajo, >0 hacia arriba
    const float spread = ctx.mono() ? 0.0f : juce::jmin (1.0f, 1.4f * ctx.u (3));
    const int G = juce::jmax (16, ctx.samples (grainS));
    const double wordS = n / sr, after = 2.0;
    const int cloudLen = n + ctx.samples (after);
    const int total = juce::jmax (1, juce::jmin (n + ctx.tailSamples(), cloudLen + G));
    auto out = make (total);
    float* l = out.getWritePointer (0);
    float* r = out.getWritePointer (1);
    const float amp = 1.0f / std::sqrt ((float) juce::jmax (1.0, dens * grainS));
    juce::Random rng ((juce::int64) ctx.seed * 7877 + 1);

    // dónde suena la palabra: los granos salen de los tramos con nivel (los silencios no cuentan)
    const int fr = juce::jmax (1, ctx.samples (0.005));
    std::vector<double> cum (1, 0.0);
    std::vector<float> lev;
    float maxL = 0.0f;
    for (int i = 0; i < n; i += fr)
    {
        float p = 0.0f;
        for (int j = i; j < juce::jmin (n, i + fr); ++j) p = juce::jmax (p, std::abs (m[(size_t) j]));
        lev.push_back (p);
        maxL = juce::jmax (maxL, p);
    }
    if (maxL < 1.0e-7f) return make (n);
    for (auto p : lev) cum.push_back (cum.back() + (p > 0.2f * maxL ? 1.0 : 0.0));
    auto sourceAt = [&] (double q)                        // q 0..1 → muestra de la palabra
    {
        const double target = juce::jlimit (0.0, 1.0, q) * cum.back();
        const auto it = std::lower_bound (cum.begin() + 1, cum.end(), target);
        const int f = juce::jlimit (0, (int) lev.size() - 1, (int) (it - cum.begin()) - 1);
        return juce::jmin ((double) n - 1.0, (f + rng.nextDouble()) * fr);
    };

    double t = 0.0;
    for (int guard = 0; guard < 20000; ++guard)
    {
        t += -std::log (1.0 - 0.999 * rng.nextDouble()) / dens;
        const int centreOut = (int) std::lround (t * sr);
        if (centreOut - G / 2 >= cloudLen) break;
        // después de la palabra la nube se deshace: menos granos y más suaves
        const double envD = t < wordS ? 1.0 : std::exp (-(t - wordS) / (after * 0.4));
        if (rng.nextDouble() > std::sqrt (envD)) continue;
        const float ga = amp * (float) std::sqrt (envD);
        // recorre la palabra más lento que el tiempo real, con dispersión (sin llegar al borde del final)
        const double q = 0.06 + 0.88 * juce::jmin (1.0, t / (wordS + after * 0.5)) + (rng.nextDouble() - 0.5) * 0.2;
        double src = sourceAt (q);
        double semis = (rng.nextDouble() - 0.5) * 2.0 * (0.08 + 0.3 * std::abs (s));
        if (rng.nextFloat() < std::abs (s))
        {
            static const double up[] = { 12.0, 7.0, 12.0, 19.0, 24.0 };
            const int choices = std::abs (s) > 0.8f ? 5 : std::abs (s) > 0.5f ? 4 : 2;
            semis += (s > 0.0f ? 1.0 : -1.0) * up[rng.nextInt (choices)];
        }
        const double ratio = std::pow (2.0, semis / 12.0);
        // el grano entero lee dentro de la palabra (si cabe)
        const double reach = 0.5 * G * ratio;
        if (n > 2.0 * reach) src = juce::jlimit (reach, n - reach, src);
        // paneo: casi todos los granos hacia los lados (una nube ancha de verdad)
        float gL, gR;
        panGains ((rng.nextBool() ? 1.0f : -1.0f) * spread * (0.4f + 0.6f * std::sqrt (rng.nextFloat())), gL, gR);
        const int t0 = centreOut - G / 2;
        for (int k = 0; k < G; ++k)
        {
            const int o = t0 + k;
            if (o < 0 || o >= total) continue;
            const float v = ga * hann ((float) k / (float) G) * readCubic (m.data(), n, src + (k - G * 0.5) * ratio);
            l[o] += v * gL;
            r[o] += v * gR;
        }
    }
    bandLimit (out, sr, 80.0, 0.0);
    return finish (out, in, ctx, 1.0f);
}

// INFINITO: retardo con realimentación mayor que 1 y saturación dentro del lazo: crece hasta el final
Buffer infiniteEcho (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const int total = juce::jmax (1, n + ctx.tailSamples());
    const int D = juce::jmax (8, ctx.samples (juce::jmax (0.02, divisions[juce::jlimit (0, 10, juce::roundToInt (ctx.k[0]))] * ctx.beatSeconds())));
    const float grow = ctx.u (1), tone = ctx.u (2), width = ctx.u (3);
    const float g = 1.06f + 0.45f * grow;                     // ganancia de cada vuelta (antes de saturar)
    const float inGain = 0.2f - 0.1f * grow;                  // empieza bajo: crece hasta el techo de la saturación
    const float drive = 1.0f + 1.5f * grow;
    const float ref = juce::jmax (1.0e-4f, peak (in));
    const int haas = ctx.pingPong() || ctx.mono() ? 0 : ctx.samples (0.012 * width);

    Ring line[2];
    Svf hp[2], lp[2];
    Allpass ap[2][2];
    for (int c = 0; c < 2; ++c)
    {
        line[c].prepare (D + haas + 4);
        hp[c].set (140.0, 0.7, sr);
        lp[c].set (expMap (tone, 1500.0, 12000.0), 0.7, sr);
        ap[c][0].prepare (ctx.samples (0.0051 + 0.0007 * c), 0.3f);
        ap[c][1].prepare (ctx.samples (0.0077 - 0.0009 * c), 0.3f);
    }
    auto out = make (total);
    const float* xl = in.getReadPointer (0);
    const float* xr = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    for (int t = 0; t < total; ++t)
    {
        const float a = t < n ? xl[t] : 0.0f, b = t < n ? xr[t] : 0.0f;
        float d[2] = { line[0].at (D), line[1].at (D + haas) };
        out.setSample (0, t, d[0]);
        out.setSample (1, t, ctx.mono() ? d[0] : d[1]);
        float f[2];
        for (int c = 0; c < 2; ++c)
            f[c] = ap[c][1].process (ap[c][0].process (lp[c].lp (hp[c].hp (d[c])))) * g;
        float s[2];
        if (ctx.pingPong())      { s[0] = inGain * 0.5f * (a + b) + f[1]; s[1] = f[0]; }
        else if (ctx.mono())     { s[0] = inGain * 0.5f * (a + b) + f[0]; s[1] = 0.0f; }
        else                     { s[0] = inGain * a + f[0]; s[1] = inGain * b + f[1]; }
        for (int c = 0; c < 2; ++c)
            line[c].push (ref * softClip (s[c] / ref * drive) / drive);
    }
    bandLimit (out, sr, 0.0, 0.0);
    return finish (out, in, ctx, ctx.mono() ? 0.0f : 0.5f + 0.8f * width, juce::jmin (0.15, 0.25 * ctx.tailSeconds));
}

// ALIEN: modulación en anillo (portadora que se mueve) y un peine corto que la hace metálica
Buffer alienVoice (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const double fc = expMap (ctx.u (0), 25.0, 1600.0);
    const float motion = ctx.u (1), width = ctx.mono() ? 0.0f : ctx.u (3);
    const int total = juce::jmax (1, juce::jmin (n + ctx.tailSamples(), n + ctx.samples (0.3)));
    Lfo sine, wander;
    sine.set (0.25 + 3.5 * motion, sr, Lfo::sine, 0.0, ctx.seed);
    wander.set (0.7 + 2.0 * motion, sr, Lfo::random, 0.0, ctx.seed + 5);
    const double depth = 1.0 * motion;                       // octavas de movimiento de la portadora
    const double detune = 1.0 + 0.035 * width;
    const int comb = juce::jmax (8, ctx.samples (fc >= 120.0 ? 1.0 / fc : 1.0 / 233.0));
    Ring cb[2];
    cb[0].prepare (comb + 4);
    cb[1].prepare (comb + 4);
    auto out = make (total);
    double phL = 0.0, phR = 0.25 * width;
    const float* xl = in.getReadPointer (0);
    const float* xr = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    for (int t = 0; t < total; ++t)
    {
        const double f = fc * std::pow (2.0, depth * (0.75 * sine.next() + 0.25 * wander.next()));
        phL += f / sr;
        phR += f * detune / sr;
        phL -= std::floor (phL);
        phR -= std::floor (phR);
        const float a = t < n ? xl[t] : 0.0f, b = t < n ? xr[t] : 0.0f;
        const float y[2] = { a * (float) std::sin (twoPi * phL), b * (float) std::sin (twoPi * phR) };
        for (int c = 0; c < 2; ++c)
        {
            const float z = y[c] + 0.55f * cb[c].at (comb);
            cb[c].push (z);
            out.setSample (c, t, 0.75f * y[c] + 0.45f * z);
        }
    }
    bandLimit (out, sr, 90.0, 0.0);
    toneOut (out, sr, ctx.u (2), 2500.0, 16000.0);
    return finish (out, in, ctx, ctx.mono() ? 0.0f : 1.0f);
}

// SUSURRO: ruido con la envolvente espectral de la voz (sin armónicos), aire arriba y una sala opcional
Buffer whisperOf (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    const float amount = ctx.u (0), room = ctx.u (2), width = ctx.mono() ? 0.0f : ctx.u (3);
    const auto m = monoOf (in);
    Fft fft (orderFor (0.021, sr));
    const int N = fft.size, H = N / 4, half = N / 2;
    // CANTIDAD: cuánto se borran los armónicos, cuánto aire y cuánto se arrastra el soplo después
    const double smearS = 0.012 + 0.22 * std::pow (amount, 1.5);
    const int kb = 1 + (int) std::lround (5.0 * amount);
    const int whisperLen = n + ctx.samples (smearS * 4.0) + N;
    const float rel = (float) std::exp (-(double) H / (smearS * sr));
    std::vector<float> shape ((size_t) half + 1);
    for (int b = 0; b <= half; ++b)
    {
        const double f = b * sr / N;
        const double low = f < 350.0 ? std::pow (f / 350.0, 2.0) : 1.0;
        const double air = 1.0 + (0.6 + 1.6 * amount) * juce::jlimit (0.0, 1.0, (f - 2500.0) / 5000.0);
        shape[(size_t) b] = (float) (low * air);
    }
    auto dry = make (whisperLen);
    std::vector<float> re ((size_t) N), im ((size_t) N), P ((size_t) half + 1), S ((size_t) half + 1, 0.0f), amp ((size_t) half + 1);
    std::vector<double> cum ((size_t) half + 2), phL ((size_t) half + 1), phR ((size_t) half + 1);
    juce::Random rng ((juce::int64) ctx.seed * 3571 + 9);
    for (int k = 0;; ++k)
    {
        const int centre = k * H;
        if (centre - half >= whisperLen) break;
        analyse (fft, m, centre, re, im);
        cum[0] = 0.0;
        for (int b = 0; b <= half; ++b)
        {
            P[(size_t) b] = re[(size_t) b] * re[(size_t) b] + im[(size_t) b] * im[(size_t) b];
            cum[(size_t) b + 1] = cum[(size_t) b] + P[(size_t) b];
        }
        for (int b = 0; b <= half; ++b)
        {
            // envolvente suavizada en frecuencia (sin el peine de armónicos) y arrastrada en el tiempo
            const int lo = juce::jmax (0, b - kb), hi = juce::jmin (half, b + kb);
            const float ps = (float) ((cum[(size_t) hi + 1] - cum[(size_t) lo]) / (hi - lo + 1));
            S[(size_t) b] = juce::jmax (ps, rel * S[(size_t) b]);
            amp[(size_t) b] = std::sqrt (S[(size_t) b]) * shape[(size_t) b];
            phL[(size_t) b] = rng.nextDouble() * twoPi;
            phR[(size_t) b] = phL[(size_t) b] + (rng.nextDouble() - 0.5) * twoPi * width;
        }
        synthStereo (fft, amp, phL, phR, re, im, dry, centre);
    }
    bandLimit (dry, sr, 220.0, 0.0);

    // ESPACIO: sala corta y aireada mezclada con el susurro
    Buffer out = dry;
    if (room > 0.01f)
    {
        FdnReverb::Settings s;
        s.rt60 = 0.5 + 1.4 * room;
        s.roomScale = 0.5f + 0.6f * room;
        s.dampHz = 7000.0f;
        s.modulation = 0.3f;
        s.diffusion = 0.85f;
        s.seed = ctx.seed;
        const int len = juce::jmin (n + ctx.tailSamples(), whisperLen + ctx.samples (s.rt60 * 1.3));
        auto wet = reverb (monoOf (dry), len, sr, s);
        const float gw = room * 0.9f * rms (dry) / juce::jmax (1.0e-9f, rms (wet, 0, whisperLen));
        out = padded (dry, len);
        out.applyGain (1.0f - 0.45f * room);
        addFrom (out, 0, wet, 0, len, gw, gw);
    }
    toneOut (out, sr, ctx.u (1), 3000.0, 18000.0);
    return finish (out, in, ctx, widthOf (ctx, 0.4f + 0.6f * ctx.u (3)));
}

// BAJADA: la palabra estirada cae de tono, el filtro se cierra, se apaga y se va a la sala
Buffer downlift (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    static const double beats[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 16.0 };
    const double T = beats[juce::jlimit (0, 10, juce::roundToInt (ctx.k[0]))] * ctx.beatSeconds();
    const int maxLen = n + ctx.tailSamples();
    const int Df = juce::jmax (16, juce::jmin (juce::jmax (n, ctx.samples (T)), maxLen - ctx.samples (0.05)));
    const double semis = 3.0 + 45.0 * ctx.u (1);                  // SEMITONOS: 3..48
    const double fEnd = expMap (1.0 - ctx.u (2), 220.0, 16000.0);
    const float room = ctx.u (3);

    auto m = monoOf (in);
    // posición en la palabra: empieza a velocidad normal y frena hasta llegar al final justo en Df
    std::function<double (int)> posAt;
    if (Df > n)
    {
        double lo = 1.0e-3 * Df, hi = 1.0e4 * Df;
        for (int it = 0; it < 80; ++it)
        {
            const double mid = std::sqrt (lo * hi);
            (mid * (1.0 - std::exp (-Df / mid)) < n ? lo : hi) = mid;
        }
        const double tau = lo;
        posAt = [tau] (int t) { return tau * (1.0 - std::exp (-t / tau)); };
    }
    else
    {
        const double k = (double) n / Df;
        posAt = [k] (int t) { return t * k; };
    }
    const double D = Df;
    auto semisAt = [semis, D] (int t) { return -semis * std::pow (juce::jlimit (0.0, 1.0, t / D), 1.3); };
    auto drop = grainRead (m, Df, sr, posAt, semisAt, 0.075, 0.004, ctx.seed);

    // filtro que se cierra y volumen que se apaga
    Svf lp;
    for (int t = 0; t < Df; ++t)
    {
        const double x = (double) t / Df;
        if ((t & 31) == 0) lp.set (18000.0 * std::pow (fEnd / 18000.0, std::pow (x, 0.8)), 0.9, sr);
        const double a = std::cos (0.5 * pi * std::pow (x, 1.5));
        drop[(size_t) t] = lp.lp (drop[(size_t) t]) * (float) a;
    }

    // ESPACIO: lo que cae se manda cada vez más a una sala oscura (se aleja)
    const double rt = 1.0 + 3.0 * room;
    const int total = juce::jmin (maxLen, Df + ctx.samples (rt * 1.2));
    auto out = make (total);
    std::vector<float> send ((size_t) Df);
    for (int t = 0; t < Df; ++t)
    {
        const float x = (float) t / (float) Df;
        send[(size_t) t] = drop[(size_t) t] * (0.25f + 0.75f * x);
        const float d = drop[(size_t) t] * (1.0f - 0.55f * room * x);
        out.setSample (0, t, d);
        out.setSample (1, t, d);
    }
    if (room > 0.01f)
    {
        FdnReverb::Settings s;
        s.rt60 = rt;
        s.roomScale = 1.3f;
        s.dampHz = 3500.0f;
        s.modulation = 0.35f;
        s.diffusion = 0.8f;
        s.seed = ctx.seed;
        auto wet = reverb (send, total, sr, s);
        const float gw = (0.4f + 1.2f * room) * rmsOf (drop) / juce::jmax (1.0e-9f, rms (wet, 0, Df));
        addFrom (out, 0, wet, 0, total, gw, gw);
    }
    bandLimit (out, sr, 60.0, 0.0);
    return finish (out, in, ctx, ctx.mono() ? 0.0f : 1.0f);
}

// ESPIRAL: retardo con desplazamiento de frecuencia en la realimentación: cada repetición sube (o baja)
Buffer spiralEcho (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    static const double divs[] = { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    const int D = juce::jmax (8, ctx.samples (divs[juce::jlimit (0, 6, juce::roundToInt (ctx.u (0) * 6.0f))] * ctx.beatSeconds()));
    const float s = (ctx.u (1) - 0.5f) * 2.0f;                         // DIRECCIÓN: <0 baja, >0 sube
    const double shift = (s >= 0.0f ? 1.0 : -1.0) * 150.0 * std::pow (std::abs (s), 1.3);   // Hz por vuelta
    const float fb = 0.35f + 0.62f * ctx.u (2);
    const float width = ctx.u (3);
    const int repeats = (int) std::ceil (-4.0 / std::log10 (fb)) + 2;
    const int total = juce::jmax (1, juce::jmin (n + ctx.tailSamples(), n + D * repeats));
    const int dR = ctx.pingPong() || ctx.mono() ? D : D + ctx.samples (0.009 * width);
    const float ref = 4.0f * juce::jmax (1.0e-4f, peak (in));      // solo seguridad: no colorea

    Ring line[2];
    FreqShifter fs[2];
    Svf hp[2], lp[2];
    for (int c = 0; c < 2; ++c)
    {
        line[c].prepare (juce::jmax (D, dR) + 4);
        hp[c].set (160.0, 0.6, sr);
        lp[c].set (7500.0, 0.6, sr);
    }
    const double shiftR = ctx.pingPong() ? shift : shift * (1.0 + 0.12 * width);
    auto out = make (total);
    const float* xl = in.getReadPointer (0);
    const float* xr = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    for (int t = 0; t < total; ++t)
    {
        const float a = t < n ? xl[t] : 0.0f, b = t < n ? xr[t] : 0.0f;
        const float d[2] = { line[0].at (D), line[1].at (dR) };
        out.setSample (0, t, d[0]);
        out.setSample (1, t, ctx.mono() ? d[0] : d[1]);
        // ojo: FreqShifter baja la frecuencia con valores positivos (por eso el signo)
        float f[2];
        f[0] = lp[0].lp (hp[0].hp (fs[0].process (d[0], -shift, sr))) * fb;
        f[1] = lp[1].lp (hp[1].hp (fs[1].process (d[1], -shiftR, sr))) * fb;
        float in0, in1;
        if (ctx.pingPong())      { in0 = 0.5f * (a + b) + f[1]; in1 = f[0]; }
        else if (ctx.mono())     { in0 = 0.5f * (a + b) + f[0]; in1 = 0.0f; }
        else                     { in0 = a + f[0]; in1 = b + f[1]; }
        line[0].push (ref * softClip (in0 / ref));
        line[1].push (ref * softClip (in1 / ref));
    }
    return finish (out, in, ctx, ctx.mono() ? 0.0f : 0.4f + 0.9f * width);
}

// FANTASMA: la palabra afinada vuelve después, precedida por su reverb al revés (que crece hacia ella)
// y seguida por una cola oscura y lejana
Buffer ghostEcho (const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate;
    const int n = in.getNumSamples();
    static const double steps[] = { -24.0, -12.0, -7.0, -5.0, 0.0, 5.0, 7.0, 12.0, 24.0 };
    const double semis = steps[juce::jlimit (0, 8, juce::roundToInt (ctx.u (1) * 8.0f))];
    const double rt = expMap (ctx.u (0), 1.0, 8.0);
    const float tone = ctx.u (2);
    const int maxLen = n + ctx.tailSamples();

    Buffer x (in);
    bandLimit (x, sr, 180.0, 0.0);
    auto m = monoOf (x);
    std::vector<float> pitched ((size_t) n);
    if (std::abs (semis) > 0.01)
        granularShift (m.data(), n, pitched.data(), sr, [semis] (double) { return semis; }, 70.0);
    else
        pitched = m;

    // la palabra fantasma llega en la siguiente negra después de la palabra (sin pasar de la COLA)
    const double beat = ctx.beatSeconds();
    double tgS = std::ceil ((n / sr + 0.08) / beat) * beat;
    tgS = juce::jmin (tgS, n / sr + 0.6 * ctx.tailSeconds);
    const int tg = ctx.samples (tgS);
    const int Ls = juce::jmax (1, juce::jmin (tg, ctx.samples (rt * 0.7)));

    FdnReverb::Settings s;
    s.rt60 = rt;
    s.roomScale = 1.5f;
    s.dampHz = (float) expMap (tone, 1500.0, 9000.0);
    s.modulation = 0.5f;
    s.diffusion = 0.85f;
    s.seed = ctx.seed;

    // reverb al revés: se invierte la palabra, se le pone reverb y se vuelve a invertir
    std::vector<float> rev (pitched.rbegin(), pitched.rend());
    auto swell = reverb (rev, n + Ls, sr, s);
    reverse (swell);

    // cola hacia adelante de la palabra fantasma
    const int total = juce::jmax (1, juce::jmin (maxLen, tg + n + ctx.samples (rt * 1.2)));
    s.seed = ctx.seed + 17;
    auto tail = reverb (pitched, juce::jmax (1, total - tg), sr, s);

    auto out = make (total);
    const float ref = juce::jmax (1.0e-9f, rmsOf (pitched));
    const float gs = 1.1f * ref / juce::jmax (1.0e-9f, rms (swell, 0, Ls));
    const float gt = 0.7f * ref / juce::jmax (1.0e-9f, rms (tail, 0, juce::jmin (tail.getNumSamples(), n)));
    // la subida empieza en tg - Ls (si eso cae antes de 0, se recorta con un fundido)
    Buffer sw (swell);
    const int cut = juce::jmax (0, Ls - tg);
    if (cut > 0)
    {
        Buffer tmp (2, sw.getNumSamples() - cut);
        for (int c = 0; c < 2; ++c) tmp.copyFrom (c, 0, sw, c, cut, tmp.getNumSamples());
        fadeIn (tmp, ctx.samples (0.05));
        sw = tmp;
    }
    addFrom (out, juce::jmax (0, tg - Ls), sw, 0, sw.getNumSamples(), gs, gs);
    addFrom (out, tg, tail, 0, tail.getNumSamples(), gt, gt);
    Buffer word (2, n);
    for (int c = 0; c < 2; ++c) word.copyFrom (c, 0, pitched.data(), n);
    addFrom (out, tg, word, 0, n, 0.35f, 0.35f);                 // la voz misma, baja: lejana

    toneOut (out, sr, tone, 1800.0, 9000.0);
    bandLimit (out, sr, 200.0, 0.0);
    return finish (out, in, ctx, widthOf (ctx, ctx.u (3)));
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case freezeFx:   return { { 5.0f, 5.0f, 4.0f, 7.0f }, false };
        case cloud:      return { { 7.0f, 5.0f, 6.0f, 7.0f }, false };
        case infinite:   return { { 5.0f, 4.0f, 5.0f, 6.0f }, false };
        case alien:      return { { 5.0f, 3.0f, 5.0f, 5.0f }, false };
        case whisper:    return { { 6.0f, 6.0f, 4.0f, 6.0f }, false };
        case downlifter: return { { 5.0f, 5.0f, 6.0f, 5.0f }, false };
        case spiral:     return { { 4.0f, 7.5f, 6.5f, 7.0f }, false };
        case ghost:      return { { 5.0f, 9.0f, 4.0f, 7.0f }, false };
        default:         return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    switch (effect)
    {
        case freezeFx:   return freezeWord (in, ctx);
        case cloud:      return cloudOf (in, ctx);
        case infinite:   return infiniteEcho (in, ctx);
        case alien:      return alienVoice (in, ctx);
        case whisper:    return whisperOf (in, ctx);
        case downlifter: return downlift (in, ctx);
        case spiral:     return spiralEcho (in, ctx);
        case ghost:      return ghostEcho (in, ctx);
        default:         return padded (in, in.getNumSamples());
    }
}
} // namespace exhale::fx::special
