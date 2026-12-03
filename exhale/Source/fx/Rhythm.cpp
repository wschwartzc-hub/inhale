// RITMO: cortes, repeticiones y glitches al tempo. Todos son de inserción.
//
// La palabra empieza en el tiempo 0 de la rejilla (negra = ctx.beatSeconds()). Casi todo se arma con
// "pedazos": un trozo de la palabra leído desde un punto y a una velocidad (negativa = al revés), puesto en
// un momento de la salida con rampas cortas de coseno. Dos pedazos seguidos se cruzan en esas rampas: los
// cortes no hacen clic. En PING-PONG los pedazos alternan izquierda y derecha.
#include "ExDsp.h"

namespace exhale::fx::rhythm
{
using namespace exhale::dsp;

namespace
{
enum { stutter, repeatFx, trance, slowMo, reverseFx, glitch, scratch, chop };

// Divisiones en negras para cada perilla
constexpr double stutterDivs[] = { 1.0 / 16, 0.125, 1.0 / 6, 0.25, 1.0 / 3, 0.5, 1.0 };   // 1/64 .. 1/4
constexpr double repeatDivs[]  = { 0.125, 1.0 / 6, 0.25, 1.0 / 3, 0.5, 1.0, 2.0 };          // 1/32 .. 1/2
constexpr double stepDivs[]    = { 0.125, 1.0 / 6, 0.25, 1.0 / 3, 0.5, 1.0 };               // 1/32 .. 1/4
constexpr double glitchDivs[]  = { 1.0 / 16, 0.125, 0.25, 0.5, 1.0 };                       // 1/64 .. 1/4
constexpr int repeatCounts[]   = { 1, 2, 3, 4, 6, 8, 12, 16 };
constexpr double stretches[]   = { 1.25, 4.0 / 3.0, 1.5, 1.75, 2.0, 2.5, 3.0, 3.5, 4.0 };
constexpr double movesPerBeat[] = { 1, 2, 3, 4, 6, 8 };

template <typename T, size_t N>
T pick (const T (&table)[N], float knob)
{
    return table[(size_t) juce::jlimit (0, (int) N - 1, (int) std::lround (knob / 10.0f * (float) (N - 1)))];
}

// ============================================================================================ pedazos
struct Piece
{
    double at = 0.0;          // inicio en la salida (muestras)
    double len = 0.0;         // duración en la salida (muestras)
    double src = 0.0;         // posición de lectura al inicio
    double speed = 1.0;       // velocidad de lectura (negativa = al revés)
    double accel = 0.0;       // cambio de velocidad por muestra (frenos)
    float gL = 1.0f, gR = 1.0f;
    double fadeIn = 0.0, fadeOut = 0.0;
};

void place (Buffer& out, const Buffer& in, const Piece& p)
{
    const int n = in.getNumSamples(), N = out.getNumSamples();
    const float* a = in.getReadPointer (0);
    const float* b = in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1));
    float* l = out.getWritePointer (0);
    float* r = out.getWritePointer (1);
    const int o0 = juce::jmax (0, (int) std::ceil (p.at)), o1 = juce::jmin (N, (int) std::ceil (p.at + p.len));
    for (int o = o0; o < o1; ++o)
    {
        const double i = o - p.at, rem = p.len - i;
        double g = 1.0;
        if (i < p.fadeIn)  g *= 0.5 - 0.5 * std::cos (pi * i / p.fadeIn);
        if (rem < p.fadeOut) g *= 0.5 - 0.5 * std::cos (pi * rem / p.fadeOut);
        const double pos = p.src + i * p.speed + 0.5 * p.accel * i * i;
        l[o] += (float) g * p.gL * readCubic (a, n, pos);
        r[o] += (float) g * p.gR * readCubic (b, n, pos);
    }
}

// Un pedazo que ocupa [t0, t1) de la salida (muestras) leyendo desde src. Se alarga xf/2 a cada lado para
// cruzarse con los vecinos (el borde izquierdo no, si empieza en 0).
Piece slot (double t0, double t1, double src, double speed, double xf, float gL = 1.0f, float gR = 1.0f)
{
    Piece p;
    const double left = t0 <= 0.0 ? 0.0 : xf * 0.5;
    p.at = t0 - left;
    p.len = juce::jmax (0.0, t1 - t0) + left + xf * 0.5;
    p.src = src - left * speed;
    p.speed = speed;
    p.fadeIn = left > 0.0 ? xf : 0.0;
    p.fadeOut = xf;
    p.gL = gL;
    p.gR = gR;
    return p;
}

// Ganancias del pedazo i: en PING-PONG alterna izquierda y derecha; si no, se mueve 'amount' (0 = centro)
void sideGains (const Context& ctx, int i, float amount, float& gL, float& gR)
{
    const float side = (i % 2 == 0) ? -1.0f : 1.0f;
    panGains (ctx.pingPong() ? side * 0.85f : side * amount, gL, gR);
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

// Golpes del PATRÓN en segundos desde la palabra (el primer golpe cae en 0), hasta 'dur'. Vacío = LIBRE.
std::vector<double> patternTimes (const Context& ctx, double unit, double dur)
{
    std::vector<double> t;
    const auto steps = ctx.patternSteps();
    if (steps.empty()) return t;
    const double first = steps.front();
    for (int bar = 0; bar < 4096; ++bar)
        for (double s : steps)
        {
            const double v = (bar * 16.0 + s - first) * unit;
            if (v >= dur) return t;
            t.push_back (v);
        }
    return t;
}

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

// ANCHO sin problemas en mono: a los lados va el centro retrasado 11 ms y sin graves (L+R no cambia)
void widen (Buffer& b, float w, double sr)
{
    if (w <= 0.001f) return;
    const int n = b.getNumSamples(), d = juce::jmax (1, (int) (0.011 * sr));
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    std::vector<float> mid ((size_t) n);
    for (int i = 0; i < n; ++i) mid[(size_t) i] = 0.5f * (l[i] + r[i]);
    Svf hp;
    hp.set (300.0, 0.7, sr);
    const float g = 0.45f * w;
    for (int i = 0; i < n; ++i)
    {
        const float s = g * hp.hp (i >= d ? mid[(size_t) (i - d)] : 0.0f);
        l[i] += s;
        r[i] -= s;
    }
}

void endFade (Buffer& b, double sr)   { fadeOut (b, juce::jmin (b.getNumSamples() / 4, (int) (0.004 * sr))); }

// ============================================================================================ estirar
// Mapa de tiempo del estiramiento: los ataques (consonantes como t, k, p) suenan a velocidad normal, sin
// repetirse; el resto se estira más para que el total sea n * stretch. Puntos (entrada, salida) en muestras.
std::vector<std::pair<double, double>> timeMap (const float* x, int n, double stretch, int grain, double sr)
{
    const int F = juce::jmax (1, (int) (0.005 * sr)), frames = n / F;
    std::vector<double> e ((size_t) juce::jmax (1, frames), 0.0);
    double peakE = 0.0;
    for (int f = 0; f < frames; ++f)
    {
        double s = 0.0;
        for (int i = 0; i < F; ++i) s += (double) x[f * F + i] * x[f * F + i];
        e[(size_t) f] = s / F;
        peakE = juce::jmax (peakE, e[(size_t) f]);
    }
    // ataque: sube más de 9 dB sobre los 20 ms anteriores y no es silencio
    std::vector<std::pair<double, double>> rigid;
    for (int f = 0; f < frames; ++f)
    {
        double before = 0.0;
        for (int b = juce::jmax (0, f - 4); b < f; ++b) before = juce::jmax (before, e[(size_t) b]);
        if (e[(size_t) f] < peakE * 3.0e-4 || e[(size_t) f] < 8.0 * before) continue;
        const double a = juce::jmax (0.0, (double) f * F - grain), b = juce::jmin ((double) n, (double) f * F + 0.025 * sr);
        if (! rigid.empty() && a <= rigid.back().second) rigid.back().second = b;
        else rigid.push_back ({ a, b });
    }
    double R = 0.0;
    for (auto& r : rigid) R += r.second - r.first;
    std::vector<std::pair<double, double>> map { { 0.0, 0.0 } };
    if (R > 0.6 * n) rigid.clear();
    const double elastic = rigid.empty() ? stretch : (stretch * n - R) / juce::jmax (1.0, n - R);
    for (auto& r : rigid)
    {
        const auto last = map.back();
        map.push_back ({ r.first, last.second + (r.first - last.first) * elastic });
        map.push_back ({ r.second, map.back().second + (r.second - r.first) });
    }
    const auto last = map.back();
    map.push_back ({ (double) n, last.second + (n - last.first) * elastic });
    return map;
}

// WSOLA: granos de N muestras (Hann, a medio grano) leídos según el mapa de tiempo; cada grano se corre hasta
// ±12 ms para que siga la forma de onda del anterior (sin fase rota ni doble tono).
Buffer wsola (const Buffer& in, double stretch, int N, double sr, int outLen)
{
    const int n = in.getNumSamples();
    const auto mono = monoOf (in);
    const float* x = mono.data();
    const int Hs = juce::jmax (2, N / 2);
    N = Hs * 2;
    const auto map = timeMap (x, n, stretch, N, sr);
    auto inputAt = [&map, stretch] (double o)    // muestra de entrada que corresponde a la salida o
    {
        for (size_t i = 1; i < map.size(); ++i)
            if (o <= map[i].second || i + 1 == map.size())
            {
                const auto& p = map[i - 1];
                const auto& q = map[i];
                return p.first + (o - p.second) * (q.first - p.first) / juce::jmax (1.0e-9, q.second - p.second);
            }
        return o / stretch;
    };
    const int tol = juce::jmax (1, juce::jmin (Hs / 2, (int) (0.012 * sr)));
    std::vector<float> win ((size_t) N);
    for (int j = 0; j < N; ++j) win[(size_t) j] = 0.5f - 0.5f * std::cos ((float) twoPi * (float) j / (float) N);
    auto at = [&] (int i) { return i >= 0 && i < n ? x[i] : 0.0f; };
    auto energyAt = [&] (int start)
    {
        double e = 0.0;
        for (int j = 0; j < Hs; j += 2) e += (double) at (start + j) * at (start + j);
        return e / (Hs / 2 + 1);
    };
    double total = 0.0;
    for (int i = 0; i < n; ++i) total += (double) x[i] * x[i];
    const double quiet = 1.0e-5 * total / n + 1.0e-14;    // -50 dB del promedio

    auto out = make (outLen);
    std::vector<float> wsum ((size_t) juce::jmax (1, outLen), 0.0f);
    int prev = 0;
    for (int k = 0; k * Hs < outLen; ++k)
    {
        int pos = juce::jmax (0, (int) std::lround (inputAt ((double) k * Hs)));
        if (k > 0 && energyAt (prev + Hs) > quiet)    // si lo que sigue es silencio, no hay forma que seguir
        {
            const int natural = prev + Hs, nominal = pos;
            auto score = [&] (int cand, int stride)
            {
                double c = 0.0, e = 1.0e-9;
                for (int j = 0; j < Hs; j += stride)
                {
                    const float v = at (cand + j);
                    c += (double) at (natural + j) * v;
                    e += (double) v * v;
                }
                return c / std::sqrt (e);
            };
            double bestS = -1.0e30;
            for (int d = -tol; d <= tol; d += 2)
            {
                const int cand = juce::jmax (0, nominal + d);
                const double s = score (cand, 2);
                if (s > bestS) { bestS = s; pos = cand; }
            }
            const int coarse = pos;
            bestS = -1.0e30;
            for (int d = -2; d <= 2; ++d)
            {
                const int cand = juce::jmax (0, coarse + d);
                const double s = score (cand, 1);
                if (s > bestS) { bestS = s; pos = cand; }
            }
        }
        const int o = k * Hs;
        for (int c = 0; c < 2; ++c)
        {
            const float* src = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
            float* y = out.getWritePointer (c);
            for (int j = 0; j < N && o + j < outLen; ++j)
                if (pos + j < n) y[o + j] += win[(size_t) j] * src[pos + j];
        }
        for (int j = 0; j < N && o + j < outLen; ++j) wsum[(size_t) (o + j)] += win[(size_t) j];
        prev = pos;
    }
    for (int c = 0; c < 2; ++c)
    {
        float* y = out.getWritePointer (c);
        for (int i = 0; i < outLen; ++i) y[i] = wsum[(size_t) i] > 1.0e-3f ? y[i] / wsum[(size_t) i] : 0.0f;
    }
    return out;
}
} // namespace

Info info (int effect)
{
    switch (effect)
    {
        case stutter:   return { { 5.0f, 5.0f, 5.0f, 7.0f }, false };
        case repeatFx:  return { { 3.5f, 4.5f, 5.0f, 5.0f }, false };
        case trance:    return { { 4.0f, 7.0f, 10.0f, 3.0f }, true };
        case slowMo:    return { { 5.0f, 5.0f, 5.0f, 3.0f }, false };
        case reverseFx: return { { 4.0f, 5.0f, 3.0f, 5.0f }, false };
        case glitch:    return { { 6.0f, 5.0f, 4.0f, 2.5f }, true };
        case scratch:   return { { 5.0f, 6.0f, 3.0f, 5.0f }, false };
        case chop:      return { { 4.0f, 3.5f, 2.0f, 3.0f }, true };
        default:        return {};
    }
}

Buffer process (int effect, const Buffer& in, const Context& ctx)
{
    const double sr = ctx.sampleRate, beat = ctx.beatSeconds() * sr;   // negra en muestras
    const int n = in.getNumSamples();
    const double xf = 0.003 * sr;                                       // cruce de los cortes

    switch (effect)
    {
        case stutter:
        {
            // El comienzo de la palabra se repite antes de la palabra entera ("th-th-th-this"). El redoble dura
            // 4 cortes: con REDOBLE, la mitad a CORTE, después cortes de la mitad, de un cuarto... (se acelera).
            const double s = pick (stutterDivs, ctx.k[0]) * beat;
            const int stages = juce::jlimit (0, 3, (int) std::lround (ctx.u (1) * 3.0f));
            std::vector<double> sizes;
            for (int j = 0; j <= stages; ++j)
                for (int c = 0; c < (j < stages ? 2 : 4); ++c)
                    sizes.push_back (s / std::exp2 (j));
            int on, off;
            activeSpan (in, on, off);
            const double pre = juce::jmax (0.0, on - 0.005 * sr);      // cada golpe empieza justo antes del ataque
            double roll = 0.0;
            for (auto v : sizes) roll += v;
            // si no entra en la COLA, se quitan golpes del principio (los demás siguen en la rejilla)
            while (! sizes.empty() && roll - pre > ctx.tailSamples()) { roll -= sizes.front(); sizes.erase (sizes.begin()); }

            const double wordAt = juce::jmax (0.0, roll - pre), wordSrc = juce::jmax (0.0, pre - roll);
            auto out = make ((int) std::ceil (wordAt + n - wordSrc));
            const int N = (int) sizes.size();
            const double total = (ctx.k[2] - 5.0) / 5.0 * 12.0;        // AFINACIÓN: el primer golpe, ±12 st
            const double gate = 0.15 + 0.85 * ctx.u (3);
            double t = 0.0;
            for (int i = 0; i < N; ++i)
            {
                const double len = sizes[(size_t) i] * gate;
                Piece p;
                p.at = t;
                p.len = len;
                p.src = pre;
                p.speed = std::exp2 (-total * (N - i) / N / 12.0);    // los golpes llegan a la nota de la palabra
                p.fadeIn = juce::jmin (0.001 * sr, len * 0.2);
                p.fadeOut = juce::jmin (0.004 * sr, len * 0.3);
                const float level = 0.7f + 0.3f * (float) (i + 1) / (float) N;   // crece como un redoble
                sideGains (ctx, i, 0.2f, p.gL, p.gR);
                p.gL *= level;
                p.gR *= level;
                place (out, in, p);
                t += sizes[(size_t) i];
            }
            Piece w;
            w.at = wordAt;
            w.len = n - wordSrc;
            w.src = wordSrc;
            w.fadeIn = N > 0 ? juce::jmin (0.001 * sr, w.len * 0.2) : 0.0;
            place (out, in, w);
            if (out.getNumSamples() > n) endFade (out, sr);
            return out;
        }

        case repeatFx:
        {
            // Beat repeat: el último pedazo de CORTE de la rejilla que suena fuerte (el final de la vocal, no la
            // consonante que cierra) se repite VECES al tempo en cuanto termina la palabra, cada vez más bajo
            // (FUNDIDO) y con AFINACIÓN semitonos más por repetición (como un sampler).
            const double s = pick (repeatDivs, ctx.k[0]) * beat;
            int times = pick (repeatCounts, ctx.k[1]);
            const double fadeDb = 30.0 * ctx.u (2);
            const double step = std::round ((ctx.k[3] - 5.0) * 0.6);
            int on, off;
            activeSpan (in, on, off);
            const int cells = juce::jmax (1, (int) std::ceil (off / s));
            std::vector<float> level ((size_t) cells);
            float loudest = 0.0f;
            for (int c = 0; c < cells; ++c)
            {
                const int a = (int) (c * s);
                level[(size_t) c] = rms (in, a, juce::jmin (n, (int) ((c + 1) * s)) - a);
                loudest = juce::jmax (loudest, level[(size_t) c]);
            }
            int chosen = cells - 1;
            while (chosen > 0 && level[(size_t) chosen] < 0.5f * loudest) --chosen;
            const double from = chosen * s;
            // la primera repetición cae en la rejilla, al terminar la palabra
            const double first = juce::jmax (from + s, std::ceil ((off - 0.25 * s) / s) * s);
            const double maxLen = n + ctx.tailSamples();
            times = juce::jmin (times, (int) std::floor ((maxLen - first) / s));
            if (times < 1) return in;
            auto out = make ((int) std::ceil (juce::jmin (maxLen, first + s * times + xf * 0.5)));
            place (out, in, slot (0.0, first, 0.0, 1.0, xf));
            for (int i = 1; i <= times; ++i)
            {
                const double speed = std::exp2 (juce::jlimit (-24.0, 24.0, step * i) / 12.0);
                const double len = juce::jmin (s, s / speed);
                float gL, gR;
                sideGains (ctx, i, 0.35f, gL, gR);
                const float g = dbToGain ((float) (-fadeDb * i / times));
                const double t0 = first + (i - 1) * s;
                place (out, in, slot (t0, t0 + len, from, speed, xf, gL * g, gR * g));
            }
            endFade (out, sr);
            return out;
        }

        case trance:
        {
            // Compuerta de volumen: con PATRÓN abre en sus golpes (PASO = cuánto dura cada nota); si no, en
            // pasos parejos de PASO. FORMA: suave (cada paso es una curva) a duro (cortes secos de 2-3 ms).
            const double stepLen = pick (stepDivs, ctx.k[0]) * beat;
            auto hits = patternTimes (ctx, ctx.stepSeconds() * sr, n);
            const bool straight = hits.empty();
            if (straight) for (double t = 0.0; t < n; t += stepLen) hits.push_back (t);
            const double hard = ctx.u (1), depth = ctx.u (2);
            const float floorGain = (float) ((1.0 - depth) * (1.0 - depth));
            const float w = ctx.pingPong() ? 0.6f + 0.4f * ctx.u (3) : ctx.u (3);
            std::vector<float> envL ((size_t) n, 0.0f), envR ((size_t) n, 0.0f);
            const double barLen = 16.0 * ctx.stepSeconds() * sr;
            for (size_t i = 0; i < hits.size(); ++i)
            {
                const double h = hits[i];
                double gap = i + 1 < hits.size() ? hits[i + 1] - h : stepLen;
                if (! straight && i + 1 == hits.size())
                {
                    // último golpe: hasta el mismo golpe del compás siguiente
                    const double next = hits.front() + barLen * std::ceil ((h + 1.0) / barLen);
                    gap = juce::jmax (1.0, next - h);
                }
                const double open = juce::jmin (stepLen, gap) * (1.0 - 0.45 * hard);
                const double rise = juce::jmax (0.002 * sr, open * 0.5 * (1.0 - hard));
                const double fall = juce::jmax (0.003 * sr, open * 0.5 * (1.0 - hard));
                const float side = (i % 2 == 0) ? -1.0f : 1.0f;
                const float cl = side > 0.0f ? 1.0f - w : 1.0f, cr = side < 0.0f ? 1.0f - w : 1.0f;
                const int o0 = juce::jmax (0, (int) std::ceil (h)), o1 = juce::jmin (n, (int) std::ceil (h + open));
                for (int o = o0; o < o1; ++o)
                {
                    const double a = o - h, b = h + open - o;
                    double e = 1.0;
                    if (a < rise) e *= 0.5 - 0.5 * std::cos (pi * a / rise);
                    if (b < fall) e *= 0.5 - 0.5 * std::cos (pi * b / fall);
                    envL[(size_t) o] = juce::jmax (envL[(size_t) o], (float) e * cl);
                    envR[(size_t) o] = juce::jmax (envR[(size_t) o], (float) e * cr);
                }
            }
            Buffer out (in);
            if (out.getNumChannels() < 2) out = padded (in, n);
            auto* l = out.getWritePointer (0);
            auto* r = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                l[i] *= floorGain + (1.0f - floorGain) * envL[(size_t) i];
                r[i] *= floorGain + (1.0f - floorGain) * envR[(size_t) i];
            }
            return out;
        }

        case slowMo:
        {
            // ESTIRAR ×1.25..×4 con el mismo tono (WSOLA). SUAVIDAD = largo del grano (20..90 ms).
            const double stretch = juce::jmin (pick (stretches, ctx.k[0]), (double) (n + ctx.tailSamples()) / n);
            const int N = (int) (expMap (ctx.u (1), 0.020, 0.090) * sr);
            const int outLen = juce::jmax (1, (int) std::lround (n * stretch));
            auto out = wsola (in, stretch, N, sr, outLen);
            tone (out, ctx.u (2), sr);
            widen (out, ctx.u (3), sr);
            if (outLen > n) endFade (out, sr);
            return out;
        }

        case reverseFx:
        {
            // La palabra al revés; FUNDIDO = cuánto de la palabra ocupa la entrada (curva de crecida)
            Buffer out (in);
            if (out.getNumChannels() < 2) out = padded (in, n);
            reverse (out);
            const int fade = juce::jmax (1, (int) ((double) ctx.u (0) * n),juce::jmin (n, (int) (0.003 * sr)));
            for (int c = 0; c < 2; ++c)
            {
                auto* x = out.getWritePointer (c);
                for (int i = 0; i < fade; ++i)
                {
                    const float p = (float) i / (float) fade;
                    x[i] *= p * p * (3.0f - 2.0f * p) * p;           // crece despacio y llega suave
                }
            }
            fadeOut (out, juce::jmin (n / 4, (int) (0.003 * sr)));   // el ataque original queda al final: sin clic
            tone (out, ctx.u (1), sr);
            widen (out, ctx.u (2), sr);
            return out;
        }

        case glitch:
        {
            // La palabra en celdas de TAMAÑO. En cada celda, con probabilidad DENSIDAD, pasa algo: repetir la
            // anterior, redoble, al revés, salto, corte, salto de tono, freno o una celda al azar. AZAR hace los
            // eventos más raros (y los abre en estéreo); con PATRÓN, los eventos caen sobre todo en sus golpes.
            const double density = ctx.u (0), wild = ctx.u (1);
            const int range = juce::roundToInt (ctx.u (2) * 12.0f);
            const double g = juce::jmax (0.004 * sr, pick (glitchDivs, ctx.k[3]) * beat);
            const double cxf = juce::jmin (0.002 * sr, g / 6.0);
            const auto hits = patternTimes (ctx, ctx.stepSeconds() * sr, n);
            juce::Random rng ((juce::int64) ctx.seed * 7919 + 101);
            auto out = make (n);
            const int cells = juce::jmax (1, (int) std::ceil (n / g));
            int on, off;
            activeSpan (in, on, off);
            const double srcLo = on, srcHi = juce::jmax ((double) on, off - g);   // los saltos caen dentro de la voz

            auto randomPitch = [&]
            {
                constexpr int jumps[] = { -12, -7, -5, -3, 3, 5, 7, 12 };
                std::vector<int> ok;
                for (int j : jumps) if (std::abs (j) <= range) ok.push_back (j);
                if (ok.empty()) { ok.push_back (-range); ok.push_back (range); }
                return std::exp2 (ok[(size_t) rng.nextInt ((int) ok.size())] / 12.0);
            };

            int events = 0;
            for (int i = 0; i < cells; ++i)
            {
                const double t0 = i * g, t1 = juce::jmin ((double) n, (i + 1) * g);
                double prob = density;
                if (! hits.empty())
                {
                    bool onHit = false;
                    for (double h : hits) if (h >= t0 - 0.5 && h < t1) { onHit = true; break; }
                    prob = onHit ? juce::jmin (1.0, density * 1.5) : density * 0.5;
                }
                if (rng.nextDouble() >= prob)
                {
                    place (out, in, slot (t0, t1, t0, 1.0, cxf));
                    continue;
                }
                float gL, gR;
                panGains (ctx.pingPong() ? (events % 2 == 0 ? -0.85f : 0.85f)
                                         : (rng.nextFloat() * 2.0f - 1.0f) * 0.6f * (float) wild, gL, gR);
                ++events;
                const double pitch = range > 0 && rng.nextDouble() < 0.4 * wild ? randomPitch() : 1.0;

                // pesos de cada evento
                const double wts[] = { i > 0 ? 2.0 : 0.0,             // repetir la celda anterior
                                       4.0,                           // redoble
                                       1.5 + 2.0 * wild,              // al revés
                                       1.0 + 2.0 * wild,              // salto
                                       i > 0 ? 2.0 : 0.0,             // corte
                                       range > 0 ? 2.0 + wild : 0.0,  // salto de tono
                                       2.0 * wild,                    // freno
                                       1.5 * wild };                  // celda al azar
                double sum = 0.0;
                for (double v : wts) sum += v;
                double pickV = rng.nextDouble() * sum;
                int ev = 0;
                while (ev < 7 && pickV >= wts[ev]) { pickV -= wts[ev]; ++ev; }

                switch (ev)
                {
                    case 0: place (out, in, slot (t0, t1, t0 - g, pitch, cxf, gL, gR)); break;
                    case 1:
                    {
                        constexpr int calm[] = { 2, 4 }, wildDivs[] = { 2, 3, 4, 6, 8 };
                        int m = rng.nextDouble() < wild ? wildDivs[rng.nextInt (5)] : calm[rng.nextInt (2)];
                        while (m > 2 && (t1 - t0) / m < 0.012 * sr) --m;
                        const double sub = (t1 - t0) / m, sxf = juce::jmin (cxf, sub / 4.0);
                        for (int q = 0; q < m; ++q)
                        {
                            // cada golpe suena el 70 % de su lugar: el redoble se oye aunque la vocal sea pareja
                            const double sp = pitch * (wild > 0.5 ? std::exp2 (q * (wild - 0.5) / 6.0) : 1.0);
                            place (out, in, slot (t0 + q * sub, t0 + (q + 0.7) * sub, t0, sp, sxf, gL, gR));
                        }
                        break;
                    }
                    case 2: place (out, in, slot (t0, t1, t1, -pitch, cxf, gL, gR)); break;
                    case 3:
                    {
                        const int jump = (1 + rng.nextInt (1 + (int) (2.0 * wild))) * (rng.nextBool() ? 1 : -1);
                        const double src = juce::jlimit (srcLo, srcHi, t0 + jump * g);
                        place (out, in, slot (t0, t1, src, pitch, cxf, gL, gR));
                        break;
                    }
                    case 4:
                    {
                        const double keep = rng.nextBool() ? 0.5 : 0.0;    // corta la celda entera o la mitad
                        if (keep > 0.0) place (out, in, slot (t0, t0 + (t1 - t0) * keep, t0, 1.0, cxf));
                        break;
                    }
                    case 5: place (out, in, slot (t0, t1, t0, randomPitch(), cxf, gL, gR)); break;
                    case 6:
                    {
                        auto p = slot (t0, t1, t0, 1.0, cxf, gL, gR);
                        p.accel = -1.0 / juce::jmax (1.0, p.len);          // la cinta se frena dentro de la celda
                        place (out, in, p);
                        break;
                    }
                    default:
                    {
                        const double src = srcLo + rng.nextDouble() * (srcHi - srcLo);
                        place (out, in, slot (t0, t1, src, pitch, cxf, gL, gR));
                        break;
                    }
                }
            }
            return out;
        }

        case scratch:
        {
            // El disco va y vuelve con la mano: GIROS movimientos por negra, cada uno con la velocidad en forma
            // de seno (pico = VELOCIDAD). Cada ida avanza un poco más que la vuelta, así el scratch recorre la
            // palabra. FADER: 0 abierto; hasta 5 apaga las vueltas; de 5 a 10 corta cada ida en 2..4 pedacitos.
            const double D = juce::jmax (0.01 * sr, beat / pick (movesPerBeat, ctx.k[1]));
            const double V = expMap (ctx.u (0), 0.6, 3.5);
            const double F = V * D * 2.0 / pi;
            int on, off;
            activeSpan (in, on, off);
            const double lastAnchor = juce::jmax ((double) on, off - F);
            // cada ida+vuelta avanza lo justo para recorrer la palabra hacia el final (sin pasar 0.8 de la ida)
            const double cycles = juce::jmax (1.0, n / (2.0 * D));
            const double adv = juce::jlimit (0.25 * F, 0.8 * F, (lastAnchor - on) / (0.75 * cycles));
            const float fader = ctx.u (2);
            const float backLevel = 1.0f - juce::jmin (1.0f, fader * 2.0f);
            const int chops = fader > 0.5f ? 1 + juce::roundToInt ((fader - 0.5f) * 6.0f) : 1;

            // sin agudos que se doblen al leer rápido
            Buffer src (in);
            if (src.getNumChannels() < 2) src = padded (in, n);
            for (int c = 0; c < 2; ++c)
            {
                Biquad lp1, lp2;
                lp1.set (Biquad::lowPass, sr, juce::jmin (18000.0, 0.45 * sr / V), 0.7071);
                lp2 = lp1;
                auto* x = src.getWritePointer (c);
                for (int i = 0; i < n; ++i) x[i] = lp2.process (lp1.process (x[i]));
            }

            auto out = make (n);
            const float* a = src.getReadPointer (0);
            const float* b = src.getReadPointer (1);
            float* l = out.getWritePointer (0);
            float* r = out.getWritePointer (1);
            const double ramp = 0.0015 * sr;
            for (int o = 0; o < n; ++o)
            {
                const int m = (int) (o / D), k = m / 2;
                const double ph = (o - m * D) / D;
                const double a0 = juce::jmin (on + k * adv, lastAnchor), a1 = juce::jmin (on + (k + 1) * adv, lastAnchor);
                const double curve = 0.5 - 0.5 * std::cos (pi * ph);
                const bool forward = m % 2 == 0;
                const double pos = forward ? a0 + F * curve : a0 + F - (a0 + F - a1) * curve;
                // crossfader: cortes con rampas cortas
                double g = forward ? 1.0 : backLevel;
                if (chops > 1)
                {
                    const double sub = D / chops, inSub = std::fmod (o - m * D, sub), openLen = sub * 0.6;
                    double e = 1.0;
                    if (inSub < ramp) e = 0.5 - 0.5 * std::cos (pi * inSub / ramp);
                    else if (inSub > openLen) e = inSub < openLen + ramp ? 0.5 + 0.5 * std::cos (pi * (inSub - openLen) / ramp) : 0.0;
                    g *= e;
                }
                else if (! forward && backLevel < 1.0f)
                {
                    // la vuelta baja con rampas en sus bordes
                    const double i0 = o - m * D, i1 = D - i0;
                    const double edge = juce::jmin (1.0, juce::jmin (i0, i1) / ramp);
                    g = 1.0 - (1.0 - backLevel) * (0.5 - 0.5 * std::cos (pi * edge));
                }
                float gL, gR;
                sideGains (ctx, k, 0.0f, gL, gR);
                l[o] = (float) g * gL * readCubic (a, n, pos);
                r[o] = (float) g * gR * readCubic (b, n, pos);
            }
            matchRms (out, in, 6.0f);     // el scratch suele quedarse en el arranque, más suave que la palabra
            tone (out, ctx.u (3), sr);
            return out;
        }

        case chop:
        {
            // La palabra en pedazos de PASO (o cortada en los golpes del PATRÓN) que se reacomodan según ORDEN:
            // en orden, al revés, intercalados, de a pares cruzados, en espejo, cada uno dos veces o cada pedazo
            // al revés. AZAR los mezcla; FUNDIDO es el cruce entre pedazos.
            std::vector<double> cuts;
            const double unit = ctx.stepSeconds() * sr * (ctx.k[0] < 3.5f ? 0.5 : ctx.k[0] < 6.5f ? 1.0 : 2.0);
            cuts = patternTimes (ctx, unit, n);
            if (cuts.empty())
            {
                const double s = pick (stepDivs, ctx.k[0]) * beat;
                for (double t = 0.0; t < n; t += s) cuts.push_back (t);
            }
            cuts.push_back (n);
            const int S = (int) cuts.size() - 1;
            const int mode = juce::jlimit (0, 6, (int) std::lround (ctx.u (1) * 6.0f));
            std::vector<int> order ((size_t) S);
            for (int j = 0; j < S; ++j)
            {
                int v = j;
                switch (mode)
                {
                    case 1: v = S - 1 - j; break;                                              // al revés
                    case 2: v = j < (S + 1) / 2 ? 2 * j : 2 * (j - (S + 1) / 2) + 1; break;     // intercalado
                    case 3: v = (j ^ 1) < S ? (j ^ 1) : j; break;                              // pares cruzados
                    case 4: v = j < (S + 1) / 2 ? j : S - 1 - j; break;                        // espejo
                    case 5: v = j / 2; break;                                                  // cada uno dos veces
                    default: break;                                                            // en orden
                }
                order[(size_t) j] = v;
            }
            juce::Random rng ((juce::int64) ctx.seed * 104729 + 7);
            const float randomness = ctx.u (2);
            for (int j = 0; j < S; ++j)
                if (rng.nextFloat() < randomness)
                    std::swap (order[(size_t) j], order[(size_t) rng.nextInt (S)]);

            double minLen = n;
            for (int j = 0; j < S; ++j) minLen = juce::jmin (minLen, cuts[(size_t) j + 1] - cuts[(size_t) j]);
            const double cxf = juce::jmin (expMap (ctx.u (3), 0.0015, 0.04) * sr, juce::jmax (8.0, 0.45 * minLen));
            auto out = make (n);
            for (int j = 0; j < S; ++j)
            {
                const double t0 = cuts[(size_t) j], t1 = cuts[(size_t) j + 1];
                const double from = cuts[(size_t) order[(size_t) j]];
                float gL, gR;
                sideGains (ctx, j, 0.0f, gL, gR);
                if (mode == 6) place (out, in, slot (t0, t1, from + (t1 - t0), -1.0, cxf, gL, gR));
                else           place (out, in, slot (t0, t1, from, 1.0, cxf, gL, gR));
            }
            return out;
        }

        default:
            return in;
    }
}
} // namespace exhale::fx::rhythm
