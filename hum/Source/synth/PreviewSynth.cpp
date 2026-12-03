#include "PreviewSynth.h"
#include <atomic>
#include <cmath>
#include <vector>

// Seis instrumentos sintetizados para escuchar los acordes. Cada voz suma en el bus de su sonido; el piano
// eléctrico (trémolo) y el órgano (rotativo) tienen su efecto en el bus. Al final: volumen suavizado y un
// recorte suave de seguridad. En process() no se reserva memoria ni se bloquea: todo se prepara en prepare().
namespace hum
{
namespace
{
constexpr double twoPi = 6.283185307179586;
constexpr double pi = 3.141592653589793;
constexpr int blockLen = 32;                    // sub-bloque de control (muestras)

inline double noteHz (double note)              { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
// Coeficiente por muestra para bajar 60 dB en t60 segundos
inline float t60Coef (double t60, double sr)    { return (float) std::pow (10.0, -3.0 / (juce::jmax (1.0e-4, t60) * sr)); }
// Valor que cambia con la altura: 'atC4' en el DO central, multiplicado por 'perOctave' en cada octava
inline double keyScale (int note, double atC4, double perOctave, double lo, double hi)
{
    return juce::jlimit (lo, hi, atC4 * std::pow (perOctave, (note - 60) / 12.0));
}
inline float velCurve (float v, float floor, float power) { return floor + (1.0f - floor) * std::pow (v, power); }

// Paneo de potencia constante (centro = 1 en cada lado)
inline void panGains (float pan, float& gl, float& gr)
{
    const float a = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * 0.25f * (float) pi;
    gl = std::cos (a) * 1.41421356f;
    gr = std::sin (a) * 1.41421356f;
}

// ------------------------------------------------------------------------------------------ seno por tabla
struct SineTable
{
    static constexpr int size = 2048;
    float t[size + 1] {};
    SineTable()
    {
        for (int i = 0; i <= size; ++i) t[i] = (float) std::sin (twoPi * i / size);
    }
};
const SineTable sineTab;

inline float wrap01 (float p) { return p - std::floor (p); }
// Seno de una fase en vueltas (1 = una vuelta), con interpolación lineal
inline float sin1 (float phase)
{
    const float x = phase * (float) SineTable::size;
    int i = (int) x;
    const float f = x - (float) i;
    i &= SineTable::size - 1;
    return sineTab.t[i] + f * (sineTab.t[i + 1] - sineTab.t[i]);
}

// ------------------------------------------------------------------------------------------ piezas
struct Rng
{
    juce::uint32 s = 1;
    float next()  { s = s * 1664525u + 1013904223u; return (float) (juce::int32) s * 4.6566129e-10f; }   // -1..1
    float uni()   { return 0.5f + 0.5f * next(); }                                                          // 0..1
};

// Sierra con polyBLEP (sin aliasing audible)
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt;                return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt;    return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Saw
{
    float phase = 0.0f, inc = 0.0f;
    float next()
    {
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return 2.0f * phase - 1.0f - polyBlep (phase, inc);
    }
};

// Filtro de estado variable (TPT): paso bajo y paso banda
struct Svf
{
    float g = 0.0f, k = 1.4142f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
    void set (double fc, double q, double sr)
    {
        fc = juce::jlimit (10.0, sr * 0.45, fc);
        g = (float) std::tan (pi * fc / sr);
        k = (float) (1.0 / q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void copyCoefs (const Svf& o) { g = o.g; k = o.k; a1 = o.a1; a2 = o.a2; a3 = o.a3; }
    void reset()                  { ic1 = ic2 = 0.0f; }
    float lp (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }
    float bp (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v1;
    }
};

struct OnePole
{
    float a = 0.0f, y = 0.0f;
    void set (double fc, double sr) { a = (float) std::exp (-twoPi * juce::jlimit (5.0, sr * 0.45, fc) / sr); }
    float lp (float x)              { y = x + a * (y - x); return y; }
    float hp (float x)              { return x - lp (x); }
};

// Envolvente: ataque curvo (como un condensador), caída y relajación exponenciales
struct Env
{
    enum class Stage { off, attack, decay, release };
    Stage stage = Stage::off;
    float y = 0.0f, attCoef = 0.0f, decCoef = 1.0f, sus = 1.0f, relCoef = 0.0f;

    void set (double sr, double attackS, double decayT60, float sustain, double releaseT60)
    {
        attCoef = (float) std::exp (-std::log (5.0) / (juce::jmax (1.0e-4, attackS) * sr));   // llega a 1 en attackS
        decCoef = t60Coef (decayT60, sr);
        sus = sustain;
        relCoef = t60Coef (releaseT60, sr);
    }
    void start()   { y = 0.0f; stage = Stage::attack; }
    void release() { if (stage != Stage::off) stage = Stage::release; }
    bool done() const { return stage == Stage::off; }
    float next()
    {
        switch (stage)
        {
            case Stage::attack:
                y = 1.25f + (y - 1.25f) * attCoef;
                if (y >= 1.0f) { y = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                y = sus + (y - sus) * decCoef;
                if (sus < 1.0e-4f && y < 1.0e-4f) { y = 0.0f; stage = Stage::off; }
                break;
            case Stage::release:
                y *= relCoef;
                if (y < 1.0e-4f) { y = 0.0f; stage = Stage::off; }
                break;
            case Stage::off:
                break;
        }
        return y;
    }
};

// ------------------------------------------------------------------------------------------ piano
// Modal: cada parcial es un fasor que gira y se apaga solo. Dos por parcial (cuerdas apenas desafinadas: una
// se apaga rápido y la otra lento, la doble caída del piano real). Inarmonía leve, brillo según la fuerza,
// golpe del martillo (ruido + golpe grave de la tabla) y apagador al soltar.
struct Piano
{
    static constexpr int maxPartials = 28, maxModes = maxPartials * 2;
    int n = 0;                                                  // modos en uso (múltiplo de 4)
    float re[maxModes] {}, im[maxModes] {}, c[maxModes] {}, s[maxModes] {};
    float w[maxModes] {}, r[maxModes] {}, rDamp[maxModes] {};
    float att = 0.0f, attInc = 0.0f;
    float noiseAmp = 0.0f, noiseCoef = 0.0f;
    float kRe = 0.0f, kIm = 0.0f, kC = 1.0f, kS = 0.0f;         // golpe grave
    float energy = 1.0f, gain = 1.0f;
    bool hasDamper = true;
    Svf noiseBp;
    Rng rng;

    void setMode (int j, double hz, double t60, double amp, double phase, double dampT60, double sr)
    {
        const double ww = twoPi * hz / sr, rr = std::pow (10.0, -3.0 / (t60 * sr));
        w[j] = (float) ww;
        r[j] = (float) rr;
        rDamp[j] = (float) std::pow (10.0, -3.0 / (dampT60 * sr));
        c[j] = (float) (rr * std::cos (ww));
        s[j] = (float) (rr * std::sin (ww));
        re[j] = (float) (amp * std::cos (phase));
        im[j] = (float) (amp * std::sin (phase));
    }

    void start (int note, float vel, double sr, juce::uint32 seed)
    {
        rng.s = seed;
        const double f0 = noteHz (note), v = vel;
        const double B = keyScale (note, 0.00012, 1.6, 0.00003, 0.002);      // inarmonía
        const double bright = 400.0 + 6000.0 * v * v;                         // más fuerza, más brillo (Hz)
        const double t60 = keyScale (note, 12.0, 0.55, 1.2, 30.0);            // caída lenta de la fundamental
        const double dampT = keyScale (note, 0.28, 0.85, 0.12, 0.45);         // con el apagador puesto
        const double fMax = juce::jmin (0.45 * sr, 16000.0);
        const double detune = 0.00012 + 0.00018 * rng.uni();                 // ~0.2..0.5 cents entre cuerdas
        hasDamper = note < 89;                                                // los agudos no tienen apagador

        double amp[maxPartials] {}, hz[maxPartials] {}, sum2 = 0.0;
        int count = 0;
        for (int k = 1; k <= maxPartials; ++k)
        {
            const double f = k * f0 * std::sqrt (1.0 + B * k * k);
            if (f > fMax) break;
            double a = std::pow ((double) k, -0.6);
            a *= 0.3 + 0.7 * std::abs (std::sin (pi * k * 0.12));            // martillo a ~1/8 de la cuerda
            a /= 1.0 + (f / bright) * (f / bright);
            a /= std::sqrt (1.0 + (80.0 / f) * (80.0 / f));                   // poca fundamental en los graves
            amp[count] = a;
            hz[count] = f;
            sum2 += a * a;
            ++count;
        }
        const double norm = 1.0 / std::sqrt (juce::jmax (1.0e-12, sum2));
        n = 0;
        for (int k = 0; k < count; ++k)
        {
            const double f = hz[k];
            const double rate = (1.0 + 0.1 * k) / t60 + 0.6 * (f / 2000.0) * (f / 2000.0);
            const double slow = 1.0 / rate, fast = juce::jmax (0.08, slow / 4.5);
            const double ph = twoPi * rng.uni();                          // fases al azar: menos pico al ataque
            const double dT = dampT / (1.0 + f / 3000.0);
            setMode (n++, f * (1.0 + detune), fast, amp[k] * norm * 0.45, ph, juce::jmin (dT, fast), sr);
            setMode (n++, f * (1.0 - detune), slow, amp[k] * norm * 0.55, ph, juce::jmin (dT, slow), sr);
        }
        while ((n & 3) != 0) setMode (n++, 0.0, 1.0, 0.0, 0.0, 1.0, sr);

        att = 0.0f;
        attInc = (float) (1.0 / ((0.0045 - 0.003 * v) * sr));
        noiseAmp = (float) (0.03 + 0.07 * v * v);
        noiseCoef = t60Coef (0.035 - 0.015 * v, sr);
        noiseBp.reset();
        noiseBp.set (900.0 + 2600.0 * v, 0.9, sr);
        const double kw = twoPi * (85.0 + 30.0 * rng.uni()) / sr, kr = std::pow (10.0, -3.0 / (0.09 * sr));
        kC = (float) (kr * std::cos (kw));
        kS = (float) (kr * std::sin (kw));
        kRe = (float) (0.04 * v);
        kIm = 0.0f;
        gain = velCurve (vel, 0.15f, 1.7f);
        energy = 1.0f;
    }

    void release()
    {
        if (! hasDamper) return;
        for (int j = 0; j < n; ++j)
            if (rDamp[j] < r[j])
            {
                r[j] = rDamp[j];
                c[j] = r[j] * std::cos (w[j]);
                s[j] = r[j] * std::sin (w[j]);
            }
    }

    void render (float* out, int len)
    {
        // de a 4 fasores a la vez: cadenas independientes que el procesador solapa
        for (int j = 0; j < n; j += 4)
        {
            float r0 = re[j], r1 = re[j + 1], r2 = re[j + 2], r3 = re[j + 3];
            float i0 = im[j], i1 = im[j + 1], i2 = im[j + 2], i3 = im[j + 3];
            const float c0 = c[j], c1 = c[j + 1], c2 = c[j + 2], c3 = c[j + 3];
            const float s0 = s[j], s1 = s[j + 1], s2 = s[j + 2], s3 = s[j + 3];
            for (int i = 0; i < len; ++i)
            {
                const float a0 = r0 * c0 - i0 * s0; i0 = r0 * s0 + i0 * c0; r0 = a0;
                const float a1 = r1 * c1 - i1 * s1; i1 = r1 * s1 + i1 * c1; r1 = a1;
                const float a2 = r2 * c2 - i2 * s2; i2 = r2 * s2 + i2 * c2; r2 = a2;
                const float a3 = r3 * c3 - i3 * s3; i3 = r3 * s3 + i3 * c3; r3 = a3;
                out[i] += (i0 + i1) + (i2 + i3);
            }
            re[j] = r0; re[j + 1] = r1; re[j + 2] = r2; re[j + 3] = r3;
            im[j] = i0; im[j + 1] = i1; im[j + 2] = i2; im[j + 3] = i3;
        }

        const bool noisy = noiseAmp > 1.0e-6f;
        for (int i = 0; i < len; ++i)
        {
            float x = out[i];
            if (noisy)
            {
                x += noiseBp.bp (rng.next()) * noiseAmp;
                noiseAmp *= noiseCoef;
            }
            const float a = kRe * kC - kIm * kS;
            kIm = kRe * kS + kIm * kC;
            kRe = a;
            x += kIm;
            if (att < 1.0f)
            {
                att = juce::jmin (1.0f, att + attInc);
                x *= 0.5f - 0.5f * sin1 (0.5f * att + 0.25f);       // rampa coseno de unos ms
            }
            out[i] = x * gain;
        }

        energy = kRe * kRe + kIm * kIm;
        for (int j = 0; j < n; ++j) energy += re[j] * re[j] + im[j] * im[j];
    }

    bool finished() const { return att >= 1.0f && energy < 1.0e-9f && noiseAmp < 1.0e-5f; }
};

// ------------------------------------------------------------------------------------------ piano eléctrico
// FM de 2 operadores: cuerpo (1:1, el índice baja después del golpe) y la lengüeta (1:14, campana muy corta).
// El trémolo estéreo va en el bus.
struct EPiano
{
    float pC = 0.0f, pM = 0.0f, pT = 0.0f, incC = 0.0f, incT = 0.0f;
    float idx = 0.0f, idxSus = 0.0f, idxCoef = 1.0f;            // índices en vueltas (x 2pi = radianes)
    float tIdx = 0.0f, tIdxCoef = 1.0f, tAmp = 0.0f, tAmpCoef = 1.0f;
    float gain = 1.0f;
    Env env;

    void start (int note, float vel, double sr)
    {
        const double f0 = noteHz (note), v = vel;
        incC = (float) (f0 / sr);
        incT = (float) (14.0 * f0 / sr);
        pC = pM = pT = 0.0f;
        const double keyIdx = juce::jlimit (0.45, 1.3, 1.0 - (note - 60) / 48.0);
        idx = (float) ((0.14 + 0.3 * v * v) * keyIdx);
        idxSus = (float) ((0.08 + 0.08 * v) * keyIdx);
        idxCoef = t60Coef (keyScale (note, 1.4, 0.7, 0.3, 3.0), sr);
        // la lengüeta se apaga en los agudos para no doblar por encima de Nyquist
        const double tineLimit = juce::jmin (0.42 * sr, 15000.0) / 15.0;
        const double tineFade = juce::jlimit (0.0, 1.0, (tineLimit - f0) / (0.3 * tineLimit));
        tIdx = (float) (0.06 + 0.18 * v);
        tIdxCoef = t60Coef (0.12, sr);
        tAmp = (float) ((0.3 + 0.4 * v) * tineFade);
        tAmpCoef = t60Coef (0.5, sr);
        gain = velCurve (vel, 0.2f, 1.4f);
        env.set (sr, 0.0012 + 0.002 * (1.0 - v), keyScale (note, 10.0, 0.7, 2.0, 18.0), 0.0f, 0.22);
        env.start();
    }

    void render (float* out, int len)
    {
        for (int i = 0; i < len; ++i)
        {
            const float e = env.next() * gain;
            const float body = sin1 (wrap01 (pC + idx * sin1 (pM)));
            const float tine = sin1 (wrap01 (pC + tIdx * sin1 (pT)));
            out[i] = e * (body + tAmp * tine);
            pC += incC; if (pC >= 1.0f) pC -= 1.0f;
            pM += incC; if (pM >= 1.0f) pM -= 1.0f;
            pT += incT; if (pT >= 1.0f) pT -= 1.0f;
            idx = idxSus + (idx - idxSus) * idxCoef;
            tIdx *= tIdxCoef;
            tAmp *= tAmpCoef;
        }
    }
};

// ------------------------------------------------------------------------------------------ pad
// Cinco sierras abiertas en estéreo: una central fuerte (reforzada con un seno en fase) y cuatro desafinadas más
// bajas, así el pad se mueve sin pozos de volumen. Deriva lenta y un paso bajo suave que se abre con la envolvente.
// Ataque lento y cola larga.
struct Pad
{
    static constexpr int numSaws = 5, core = 2;
    Saw osc[numSaws];
    float baseInc[numSaws] {}, gl[numSaws] {}, gr[numSaws] {}, drift[numSaws] {}, driftRate[numSaws] {};
    float sineL = 0.0f, sineR = 0.0f;
    Svf fl, fr;
    OnePole ol, orr;
    Env env;
    float cutoff = 1000.0f, gain = 1.0f;
    double sr = 44100.0;

    void start (int note, float vel, double sampleRate, Rng& rng)
    {
        sr = sampleRate;
        static constexpr float cents[numSaws] = { -14.0f, -6.0f, 0.0f, 6.5f, 14.5f };
        static constexpr float amps[numSaws]  = { 0.4f, 0.5f, 1.0f, 0.5f, 0.4f };
        static constexpr float pans[numSaws]  = { -1.0f, 0.6f, 0.0f, -0.55f, 1.0f };
        const double f0 = noteHz (note);
        float sum2 = 0.0f;
        for (float a : amps) sum2 += a * a;
        const float norm = 1.0f / std::sqrt (sum2);
        for (int j = 0; j < numSaws; ++j)
        {
            baseInc[j] = (float) (f0 * std::pow (2.0, cents[j] / 1200.0) / sr);
            osc[j].inc = baseInc[j];
            osc[j].phase = rng.uni();
            panGains (pans[j], gl[j], gr[j]);
            gl[j] *= norm * amps[j];
            gr[j] *= norm * amps[j];
            drift[j] = rng.uni();
            driftRate[j] = (float) ((0.07 + 0.2 * rng.uni()) / sr);
        }
        sineL = -0.4f * gl[core];                 // la fundamental de la sierra es -sen: se suma en fase
        sineR = -0.4f * gr[core];
        cutoff = (float) (juce::jlimit (1200.0, 5000.0, 900.0 + 2.5 * f0) * (0.75 + 0.35 * vel));
        gain = velCurve (vel, 0.5f, 1.0f);
        fl.reset(); fr.reset(); ol.y = 0.0f; orr.y = 0.0f;
        env.set (sr, 0.5, 2.5, 0.85f, 1.8);
        env.start();
        control();
    }

    // cada blockLen muestras: deriva lenta (±1.7 cents) y filtro que se abre con la envolvente
    void control()
    {
        for (int j = 0; j < numSaws; ++j)
        {
            drift[j] = wrap01 (drift[j] + driftRate[j] * (float) blockLen);
            osc[j].inc = baseInc[j] * (1.0f + 0.001f * sin1 (drift[j]));
        }
        const double fc = cutoff * (0.35f + 0.65f * env.y);
        fl.set (fc, 0.6, sr);
        fr.copyCoefs (fl);
        ol.set (fc * 1.5, sr);
        orr.a = ol.a;
    }

    void render (float* L, float* R, int len)
    {
        for (int i = 0; i < len; ++i)
        {
            float l = 0.0f, r = 0.0f;
            for (int j = 0; j < numSaws; ++j)
            {
                const float x = osc[j].next();
                l += x * gl[j];
                r += x * gr[j];
            }
            const float sn = sin1 (osc[core].phase);
            l += sn * sineL;
            r += sn * sineR;
            const float e = env.next() * gain;
            L[i] = ol.lp (fl.lp (l)) * e;
            R[i] = orr.lp (fr.lp (r)) * e;
        }
    }
};

// ------------------------------------------------------------------------------------------ cuerdas
// Sección: seis sierras desafinadas (una central fuerte, las demás más bajas), cada una con su vibrato que entra
// tarde, por un filtro cálido.
struct Strings
{
    static constexpr int numSaws = 6;
    Saw osc[numSaws];
    float baseInc[numSaws] {}, gl[numSaws] {}, gr[numSaws] {}, vib[numSaws] {}, vibRate[numSaws] {};
    Svf fl, fr;
    OnePole hl, hr;
    Env env;
    float cutoff = 3000.0f, gain = 1.0f, age = 0.0f;
    double sr = 44100.0;

    void start (int note, float vel, double sampleRate, Rng& rng)
    {
        sr = sampleRate;
        static constexpr float cents[numSaws] = { -15.0f, -7.0f, 0.0f, 7.5f, 15.5f, 22.0f };
        static constexpr float amps[numSaws]  = { 0.35f, 0.5f, 1.0f, 0.5f, 0.35f, 0.25f };
        static constexpr float pans[numSaws]  = { -0.8f, 0.5f, 0.0f, -0.45f, 0.75f, -0.2f };
        const double f0 = noteHz (note);
        float sum2 = 0.0f;
        for (float a : amps) sum2 += a * a;
        const float norm = 1.0f / std::sqrt (sum2);
        for (int j = 0; j < numSaws; ++j)
        {
            baseInc[j] = (float) (f0 * std::pow (2.0, cents[j] / 1200.0) / sr);
            osc[j].inc = baseInc[j];
            osc[j].phase = rng.uni();
            panGains (pans[j], gl[j], gr[j]);
            gl[j] *= norm * amps[j];
            gr[j] *= norm * amps[j];
            vib[j] = rng.uni();
            vibRate[j] = (float) ((4.8 + 0.9 * rng.uni()) / sr);
        }
        cutoff = (float) (juce::jlimit (2200.0, 7500.0, 2000.0 + 2.0 * f0) * (0.7 + 0.4 * vel));
        gain = velCurve (vel, 0.45f, 1.0f);
        age = 0.0f;
        fl.reset(); fr.reset();
        hl.set (140.0, sr); hr.set (140.0, sr);
        hl.y = 0.0f; hr.y = 0.0f;
        env.set (sr, 0.22, 3.0, 0.9f, 0.9);
        env.start();
        control();
    }

    // cada blockLen muestras: vibrato que entra tarde (~7 cents) y filtro que se abre con el arco
    void control()
    {
        age += (float) (blockLen / sr);
        const float depth = 0.004f * juce::jlimit (0.0f, 1.0f, (age - 0.35f) / 0.7f);
        for (int j = 0; j < numSaws; ++j)
        {
            vib[j] = wrap01 (vib[j] + vibRate[j] * (float) blockLen);
            osc[j].inc = baseInc[j] * (1.0f + depth * sin1 (vib[j]));
        }
        fl.set (cutoff * (0.55f + 0.45f * env.y), 0.75, sr);
        fr.copyCoefs (fl);
    }

    void render (float* L, float* R, int len)
    {
        for (int i = 0; i < len; ++i)
        {
            float l = 0.0f, r = 0.0f;
            for (int j = 0; j < numSaws; ++j)
            {
                const float x = osc[j].next();
                l += x * gl[j];
                r += x * gr[j];
            }
            const float e = env.next() * gain;
            L[i] = hl.hp (fl.lp (l)) * e;
            R[i] = hr.hp (fr.lp (r)) * e;
        }
    }
};

// ------------------------------------------------------------------------------------------ órgano
// Barras de sinusoides (16', 8', 4', 2 2/3', 2') con el pliegue de las ruedas fónicas en el agudo y clic de
// tecla. El rotativo va en el bus.
struct Organ
{
    static constexpr int bars = 5;
    float ph[bars] {}, inc[bars] {}, lev[bars] {};
    float gain = 1.0f, clickAmp = 0.0f, clickCoef = 0.0f;
    Svf clickBp;
    Env env;
    Rng rng;

    void start (int note, float vel, double sr, juce::uint32 seed)
    {
        static constexpr float ratio[bars] = { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f };
        static constexpr float level[bars] = { 0.55f, 1.0f, 0.6f, 0.35f, 0.3f };
        rng.s = seed;
        const double f0 = noteHz (note);
        float bar[bars], sum2 = 0.0f;
        for (int j = 0; j < bars; ++j) bar[j] = level[j];
        bar[0] *= juce::jlimit (0.25f, 1.0f, (float) (note - 30) / 18.0f);      // menos 16' en los graves
        for (float l : bar) sum2 += l * l;
        const float norm = 1.0f / std::sqrt (sum2);
        for (int j = 0; j < bars; ++j)
        {
            double f = ratio[j] * f0;
            while (f > 6000.0) f *= 0.5;                                     // pliegue de las ruedas fónicas
            inc[j] = (float) (f / sr);
            lev[j] = f < 0.45 * sr ? bar[j] * norm : 0.0f;
            ph[j] = rng.uni();
        }
        gain = velCurve (vel, 0.7f, 1.0f);
        clickAmp = 0.12f + 0.08f * vel;
        clickCoef = t60Coef (0.012, sr);
        clickBp.reset();
        clickBp.set (2600.0, 0.8, sr);
        env.set (sr, 0.002, 1.0, 1.0f, 0.06);
        env.start();
    }

    void release()
    {
        env.release();
        clickAmp += 0.05f;                                                    // el contacto también suena al soltar
    }

    void render (float* out, int len)
    {
        for (int i = 0; i < len; ++i)
        {
            float x = 0.0f;
            for (int j = 0; j < bars; ++j)
            {
                x += lev[j] * sin1 (ph[j]);
                ph[j] += inc[j];
                if (ph[j] >= 1.0f) ph[j] -= 1.0f;
            }
            x *= env.next() * gain;
            if (clickAmp > 1.0e-5f)
            {
                x += clickBp.bp (rng.next()) * clickAmp;
                clickAmp *= clickCoef;
            }
            out[i] = x;
        }
    }
};

// ------------------------------------------------------------------------------------------ pluck
// Karplus-Strong: un retardo de un período con un paso bajo de un polo en el lazo (ajustado para que la
// fundamental y los agudos tarden lo que queremos en apagarse) y un pasa-todo que afina la fracción.
// Al soltar no se toca el lazo (cambiarlo de golpe hace un clic): se apaga la salida.
struct Pluck
{
    float* line = nullptr;                   // memoria del sintetizador (reservada en prepare)
    int capacity = 0, len = 1, w = 0;
    double sr = 44100.0, period = 100.0, w0 = 0.01;
    float lpGain = 0.0f, lpP = 0.0f, lpY = 0.0f;
    float apC = 0.0f, apX = 0.0f, apY = 0.0f;
    int excPos = 0, excLen = 0, fadeN = 1;
    float beta = 0.15f, sqAmp = 0.0f, noiseAmp = 0.0f, gain = 1.0f;
    OnePole noiseLp, noiseLp2;
    float dcX = 0.0f, dcY = 0.0f, dcR = 0.999f;
    float rel = 1.0f, relCoef = 1.0f;
    int quiet = 0;
    Rng rng;

    // Filtro del lazo: t60 (s) en la fundamental y en un agudo; y la fracción del período en el pasa-todo
    void tune (double t60Low, double t60High)
    {
        const double f0 = sr / period;
        const double fh = juce::jmin (0.45 * sr, juce::jmax (2500.0, 3.0 * f0));
        const double w1 = w0, wh = twoPi * fh / sr;
        const double g1 = std::pow (10.0, -3.0 / (t60Low * f0)), g2 = std::pow (10.0, -3.0 / (t60High * f0));
        const double ratio = (g1 * g1) / (g2 * g2);
        double p = 0.0;
        if (fh > 1.2 * f0 && ratio > 1.0001)
        {
            const double b = (std::cos (wh) - ratio * std::cos (w1)) / (ratio - 1.0);
            if (b < -1.0) p = -b - std::sqrt (b * b - 1.0);
        }
        p = juce::jlimit (0.0, 0.95, p);
        const double g = juce::jmin (0.99997, g1 * std::sqrt (1.0 - 2.0 * p * std::cos (w1) + p * p) / (1.0 - p));
        lpP = (float) p;
        lpGain = (float) (g * (1.0 - p));
        const double tauLp = std::atan2 (p * std::sin (w1), 1.0 - p * std::cos (w1)) / w1;
        len = juce::jlimit (1, capacity, (int) std::floor (period - tauLp - 0.5));
        const double d = juce::jlimit (0.1, 1.9, period - len - tauLp);
        apC = (float) (std::sin ((1.0 - d) * w1 * 0.5) / std::sin ((1.0 + d) * w1 * 0.5));
    }

    void start (int note, float vel, double sampleRate, juce::uint32 seed)
    {
        sr = sampleRate;
        rng.s = seed;
        double f0 = noteHz (note);
        while (f0 < 20.5) f0 *= 2.0;                                         // lo más grave sube de octava
        period = sr / f0;
        w0 = twoPi * f0 / sr;
        tune (keyScale (note, 4.5, 0.78, 1.5, 9.0), 0.5 + 0.5 * vel);
        std::fill (line, line + len, 0.0f);
        w = 0;
        lpY = apX = apY = 0.0f;
        dcX = dcY = 0.0f;
        dcR = (float) (1.0 - twoPi * 20.0 / sr);
        excPos = 0;
        excLen = juce::jmax (2, (int) std::round (period));
        fadeN = juce::jmax (1, juce::jmin (excLen / 4, (int) (0.0003 * sr)));
        beta = 0.12f + 0.1f * rng.uni();
        sqAmp = 0.25f + 0.35f * vel;
        noiseAmp = 0.12f + 0.25f * vel;
        noiseLp.y = noiseLp2.y = 0.0f;
        noiseLp.set (700.0 + 3000.0 * vel * vel, sr);
        noiseLp2.a = noiseLp.a;
        gain = velCurve (vel, 0.2f, 1.5f);
        rel = relCoef = 1.0f;
        quiet = 0;
    }

    void release() { relCoef = t60Coef (0.2, sr); }

    void render (float* out, int n)
    {
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float e = 0.0f;
            if (excPos < excLen)
            {
                // forma de la cuerda pulsada (triángulo) + su derivada (más brillo) + ruido filtrado, con bordes suaves
                const float t = (float) excPos / (float) excLen;
                const float tri = t < beta ? t / beta : (1.0f - t) / (1.0f - beta);
                const float slope = t < beta ? 1.0f - beta : -beta;
                e = (tri - 0.5f) + slope * sqAmp + noiseLp2.lp (noiseLp.lp (rng.next())) * noiseAmp;
                e *= juce::jmin (1.0f, (float) (excPos + 1) / (float) fadeN, (float) (excLen - excPos) / (float) fadeN);
                ++excPos;
            }
            const float d = line[w];
            lpY = lpGain * d + lpP * lpY;
            const float ap = apC * lpY + apX - apC * apY;
            apX = lpY;
            apY = ap;
            const float y = e + ap;
            line[w] = y;
            if (++w >= len) w = 0;
            const float o = y - dcX + dcR * dcY;                             // sin continua
            dcX = y;
            dcY = o;
            out[i] = o * gain * rel;
            rel *= relCoef;
            pk = juce::jmax (pk, std::abs (o) * rel);
        }
        quiet = (excPos >= excLen && pk < 1.0e-4f) ? quiet + 1 : 0;
    }

    bool finished() const { return quiet >= 4; }
};

// ------------------------------------------------------------------------------------------ rotativo
// Rotativo liviano para el órgano: los agudos (bocina) giran con efecto Doppler y trémolo; los graves (tambor)
// apenas se mueven. Entra mono, sale estéreo.
struct Rotary
{
    std::vector<float> hi, lo;
    int size = 1, w = 0;
    OnePole split;
    float hornPh = 0.0f, hornInc = 0.0f, drumPh = 0.0f, drumInc = 0.0f;
    float base = 1.0f, depth = 0.0f, drumDepth = 0.0f;

    void prepare (double sr)
    {
        size = (int) std::ceil (0.004 * sr) + 4;
        hi.assign ((size_t) size, 0.0f);
        lo.assign ((size_t) size, 0.0f);
        split.set (800.0, sr);
        hornInc = (float) (0.83 / sr);
        drumInc = (float) (0.67 / sr);
        base = (float) (0.0011 * sr);
        depth = (float) (0.00028 * sr);
        drumDepth = (float) (0.00008 * sr);
        reset();
    }

    void reset()
    {
        std::fill (hi.begin(), hi.end(), 0.0f);
        std::fill (lo.begin(), lo.end(), 0.0f);
        split.y = 0.0f;
        w = 0;
    }

    float read (const float* b, float delay) const
    {
        float pos = (float) w - delay;
        if (pos < 0.0f) pos += (float) size;
        int i = (int) pos;
        const float f = pos - (float) i;
        if (i >= size) i -= size;
        const int j = i + 1 < size ? i + 1 : 0;
        return b[i] + f * (b[j] - b[i]);
    }

    void process (float* L, float* R, int n)
    {
        const float* h = hi.data();
        const float* l = lo.data();
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (L[i] + R[i]);
            const float low = split.lp (x);
            hi[(size_t) w] = x - low;
            lo[(size_t) w] = low;
            const float sh = sin1 (hornPh), ch = sin1 (wrap01 (hornPh + 0.25f)), sd = sin1 (drumPh);
            const float hL = read (h, base + depth * sh), hR = read (h, base - depth * sh);
            const float dL = read (l, base + drumDepth * sd), dR = read (l, base - drumDepth * sd);
            L[i] = hL * (1.0f - 0.18f * (0.5f + 0.5f * ch)) + dL * (1.0f - 0.06f * (0.5f + 0.5f * sd));
            R[i] = hR * (1.0f - 0.18f * (0.5f - 0.5f * ch)) + dR * (1.0f - 0.06f * (0.5f - 0.5f * sd));
            if (++w >= size) w = 0;
            hornPh += hornInc; if (hornPh >= 1.0f) hornPh -= 1.0f;
            drumPh += drumInc; if (drumPh >= 1.0f) drumPh -= 1.0f;
        }
    }
};

// Recorte suave de seguridad: lineal hasta 0.7 y después se dobla hacia 1
inline float softClip (float x)
{
    const float t = 0.7f, a = std::abs (x);
    if (a <= t) return x;
    const float y = t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t));
    return x < 0.0f ? -y : y;
}

// Ganancia de cada sonido (igualadas por RMS con HumSynthCheck)
constexpr float soundGain[PreviewSynth::numSounds] = { 0.2f, 0.179f, 0.073f, 0.0975f, 0.061f, 0.365f };

// ------------------------------------------------------------------------------------------ voz
struct Voice
{
    bool active = false, keyDown = false, fading = false;
    int note = 0, sound = 0, fadeLeft = 0;
    juce::uint32 order = 0;
    float level = 0.0f, gl = 1.0f, gr = 1.0f;
    // nota en espera mientras la voz robada se apaga
    int nextNote = -1, nextSound = 0;
    float nextVel = 0.0f;
    bool nextHeld = false;

    Piano piano;
    EPiano epiano;
    Pad pad;
    Strings strings;
    Organ organ;
    Pluck pluck;
};
} // namespace

// ============================================================================================ sintetizador
struct PreviewSynth::Impl
{
    double sr = 44100.0;
    bool prepared = false;
    Voice voices[maxVoices];
    std::vector<float> pluckPool;
    float bus[numSounds][2][blockLen] {};
    Rotary rotary;
    int rotaryTail = 0, fadeLen = 1, gridPos = 0;      // gridPos: muestras desde el último paso de control
    float tremPh = 0.0f, tremInc = 0.0f;
    juce::uint32 counter = 0;
    Rng rng;
    juce::SmoothedValue<float> volume { 0.8f };

    std::atomic<float> volumeTarget { 0.8f };
    std::atomic<int> soundSel { 0 }, sounding { 0 };
    std::atomic<bool> resetPending { false }, releasePending { false };

    void prepare (double sampleRate)
    {
        sr = juce::jlimit (8000.0, 768000.0, sampleRate);
        const int pluckCap = (int) std::ceil (sr / 20.0) + 8;
        pluckPool.assign ((size_t) pluckCap * (size_t) maxVoices, 0.0f);
        for (int i = 0; i < maxVoices; ++i)
        {
            voices[i].pluck.line = pluckPool.data() + (size_t) i * (size_t) pluckCap;
            voices[i].pluck.capacity = pluckCap;
        }
        rotary.prepare (sr);
        fadeLen = juce::jmax (1, (int) std::round (0.004 * sr));
        tremInc = (float) (4.3 / sr);
        volume.reset (sr, 0.05);
        volume.setCurrentAndTargetValue (volumeTarget.load());
        hardReset();
        resetPending = false;
        releasePending = false;
        prepared = true;
    }

    void hardReset()
    {
        for (auto& v : voices)
        {
            v.active = v.keyDown = v.fading = false;
            v.nextNote = -1;
        }
        for (auto& b : bus)
            for (auto& ch : b)
                std::fill (std::begin (ch), std::end (ch), 0.0f);
        rotary.reset();
        rotaryTail = 0;
        gridPos = 0;
        volume.setCurrentAndTargetValue (volumeTarget.load());
        sounding = 0;
    }

    // ----------------------------------------------------------------------------------- notas
    void startVoice (Voice& v, int note, float vel, int sound, bool held)
    {
        v.active = true;
        v.keyDown = true;
        v.fading = false;
        v.nextNote = -1;
        v.note = note;
        v.sound = sound;
        v.order = ++counter;
        v.level = 1.0f;
        panGains (juce::jlimit (-0.35f, 0.35f, (float) (note - 64) / 32.0f), v.gl, v.gr);
        rng.next();
        const juce::uint32 seed = rng.s ^ (juce::uint32) (note * 7919);
        switch (sound)
        {
            case PreviewSynth::piano:   v.piano.start (note, vel, sr, seed); break;
            case PreviewSynth::epiano:  v.epiano.start (note, vel, sr); break;
            case PreviewSynth::pad:     v.pad.start (note, vel, sr, rng); break;
            case PreviewSynth::strings: v.strings.start (note, vel, sr, rng); break;
            case PreviewSynth::organ:   v.organ.start (note, vel, sr, seed); break;
            default:                    v.pluck.start (note, vel, sr, seed); break;
        }
        if (! held) releaseVoice (v);
    }

    void releaseVoice (Voice& v)
    {
        v.keyDown = false;
        switch (v.sound)
        {
            case PreviewSynth::piano:   v.piano.release(); break;
            case PreviewSynth::epiano:  v.epiano.env.release(); break;
            case PreviewSynth::pad:     v.pad.env.release(); break;
            case PreviewSynth::strings: v.strings.env.release(); break;
            case PreviewSynth::organ:   v.organ.release(); break;
            default:                    v.pluck.release(); break;
        }
    }

    // A quién le quitamos la voz: la más baja de las ya soltadas; si no hay, la más vieja de las apretadas.
    Voice* victim()
    {
        Voice* best = nullptr;
        for (auto& v : voices)
            if (! v.keyDown && ! v.fading && (best == nullptr || v.level < best->level)) best = &v;
        if (best != nullptr) return best;
        for (auto& v : voices)
            if (v.keyDown && ! v.fading && (best == nullptr || v.order < best->order)) best = &v;
        if (best != nullptr) return best;
        for (auto& v : voices)                                 // todas se están apagando
            if (best == nullptr || v.order < best->order) best = &v;
        return best;
    }

    void noteOn (int note, float vel)
    {
        const int sound = juce::jlimit (0, numSounds - 1, soundSel.load (std::memory_order_relaxed));
        for (auto& v : voices)                                 // la misma nota apretada: se suelta la anterior
            if (v.active && v.keyDown && v.note == note) releaseVoice (v);

        for (auto& v : voices)
            if (! v.active)
            {
                startVoice (v, note, vel, sound, true);
                return;
            }

        // robo: la voz se apaga en unos ms y después arranca la nota nueva
        Voice& v = *victim();
        v.keyDown = false;
        if (! v.fading)
        {
            v.fading = true;
            v.fadeLeft = fadeLen;
        }
        v.nextNote = note;
        v.nextVel = vel;
        v.nextSound = sound;
        v.nextHeld = true;
    }

    void noteOff (int note)
    {
        for (auto& v : voices)
        {
            if (v.active && v.keyDown && v.note == note) releaseVoice (v);
            if (v.nextNote == note) v.nextHeld = false;
        }
    }

    void releaseAll()
    {
        for (auto& v : voices)
        {
            if (v.active && v.keyDown) releaseVoice (v);
            v.nextHeld = false;
        }
    }

    void silenceAll()                                         // CC 120: todo se apaga en unos ms
    {
        for (auto& v : voices)
        {
            if (! v.active) continue;
            v.keyDown = false;
            v.nextNote = -1;
            if (! v.fading)
            {
                v.fading = true;
                v.fadeLeft = fadeLen;
            }
        }
    }

    void handleMidi (const juce::uint8* d, int numBytes)
    {
        if (numBytes < 3) return;
        const int status = d[0] & 0xf0;
        if (status == 0x90 && d[2] > 0)        noteOn (d[1] & 0x7f, (float) d[2] / 127.0f);
        else if (status == 0x80 || status == 0x90) noteOff (d[1] & 0x7f);
        else if (status == 0xb0 && d[1] == 123) releaseAll();
        else if (status == 0xb0 && d[1] == 120) silenceAll();
    }

    // ----------------------------------------------------------------------------------- audio
    void renderVoice (Voice& v, int n)
    {
        float l[blockLen] {}, r[blockLen];
        bool stereo = false, finished = false;
        switch (v.sound)
        {
            case PreviewSynth::piano:   v.piano.render (l, n); finished = v.piano.finished(); break;
            case PreviewSynth::epiano:  v.epiano.render (l, n); finished = v.epiano.env.done(); break;
            case PreviewSynth::pad:     v.pad.render (l, r, n); stereo = true; finished = v.pad.env.done(); break;
            case PreviewSynth::strings: v.strings.render (l, r, n); stereo = true; finished = v.strings.env.done(); break;
            case PreviewSynth::organ:   v.organ.render (l, n); finished = v.organ.env.done() && v.organ.clickAmp < 1.0e-5f; break;
            default:                    v.pluck.render (l, n); finished = v.pluck.finished(); break;
        }
        const float g = soundGain[v.sound], gl = g * v.gl, gr = g * v.gr;
        float* bl = bus[v.sound][0];
        float* br = bus[v.sound][1];
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = stereo ? r[i] : a;
            if (v.fading)
            {
                const float k = (float) v.fadeLeft / (float) fadeLen;
                a *= k;
                b *= k;
                if (v.fadeLeft > 0) --v.fadeLeft;
            }
            bl[i] += a * gl;
            br[i] += b * gr;
            pk = juce::jmax (pk, std::abs (a), std::abs (b));
        }
        v.level = pk * g;

        if (v.fading && v.fadeLeft == 0)
        {
            if (v.nextNote >= 0) startVoice (v, v.nextNote, v.nextVel, v.nextSound, v.nextHeld);
            else v.active = false;
        }
        else if (finished)
        {
            v.active = false;
        }
    }

    void renderChunk (float* outL, float* outR, int n)
    {
        bool used[numSounds] {};
        for (auto& b : bus)
            for (auto& ch : b)
                std::fill (ch, ch + n, 0.0f);

        // el control corre en una grilla fija: el resultado no depende del tamaño de bloque del host
        if (gridPos == 0)
            for (auto& v : voices)
            {
                if (! v.active) continue;
                if (v.sound == PreviewSynth::pad) v.pad.control();
                else if (v.sound == PreviewSynth::strings) v.strings.control();
            }
        gridPos = (gridPos + n) % blockLen;

        for (auto& v : voices)
            if (v.active)
            {
                used[v.sound] = true;
                renderVoice (v, n);
            }

        // trémolo estéreo del piano eléctrico (siempre corre para no saltar de fase)
        {
            float* L = bus[epiano][0];
            float* R = bus[epiano][1];
            for (int i = 0; i < n; ++i)
            {
                const float s = sin1 (tremPh);
                tremPh += tremInc;
                if (tremPh >= 1.0f) tremPh -= 1.0f;
                if (! used[epiano]) continue;
                L[i] *= 1.0f - 0.05f - 0.22f * (0.5f + 0.5f * s);
                R[i] *= 1.0f - 0.05f - 0.22f * (0.5f - 0.5f * s);
            }
        }
        // rotativo del órgano (más una cola corta: lo que queda en sus retardos)
        if (used[organ]) rotaryTail = rotary.size + blockLen;
        if (rotaryTail > 0)
        {
            rotary.process (bus[organ][0], bus[organ][1], n);
            rotaryTail -= used[organ] ? 0 : n;
            used[organ] = true;
        }

        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f, r = 0.0f;
            for (int s = 0; s < numSounds; ++s)
                if (used[s])
                {
                    l += bus[s][0][i];
                    r += bus[s][1][i];
                }
            const float g = volume.getNextValue();
            l = softClip (l * g);
            r = softClip (r * g);
            if (outR != nullptr)
            {
                outL[i] += l;
                outR[i] += r;
            }
            else
            {
                outL[i] += 0.5f * (l + r);
            }
        }
    }

    void render (float* outL, float* outR, int start, int n)
    {
        while (n > 0)
        {
            const int k = juce::jmin (n, blockLen - gridPos);
            renderChunk (outL + start, outR != nullptr ? outR + start : nullptr, k);
            start += k;
            n -= k;
        }
    }

    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const juce::MidiBuffer& midi)
    {
        juce::ScopedNoDenormals noDenormals;
        if (! prepared) return;
        if (resetPending.exchange (false)) hardReset();
        if (releasePending.exchange (false)) releaseAll();
        volume.setTargetValue (volumeTarget.load (std::memory_order_relaxed));

        const int chans = buffer.getNumChannels();
        startSample = juce::jmax (0, startSample);
        numSamples = juce::jmin (numSamples, buffer.getNumSamples() - startSample);
        float* outL = nullptr;
        float* outR = nullptr;
        if (chans > 0 && numSamples > 0)
        {
            outL = buffer.getWritePointer (0, startSample);
            outR = chans > 1 ? buffer.getWritePointer (1, startSample) : nullptr;
        }
        else
        {
            numSamples = 0;
        }

        int pos = 0;
        for (const auto m : midi)
        {
            const int at = juce::jlimit (0, numSamples, m.samplePosition);
            if (at > pos)
            {
                render (outL, outR, pos, at - pos);
                pos = at;
            }
            handleMidi (m.data, m.numBytes);
        }
        if (pos < numSamples) render (outL, outR, pos, numSamples - pos);

        int count = rotaryTail > 0 ? 1 : 0;
        for (auto& v : voices) count += v.active ? 1 : 0;
        sounding = count;
    }
};

// ============================================================================================ interfaz
PreviewSynth::PreviewSynth() : impl (std::make_unique<Impl>()) {}
PreviewSynth::~PreviewSynth() = default;

void PreviewSynth::prepare (double sampleRate, int maxBlockSize)
{
    juce::ignoreUnused (maxBlockSize);                      // trabaja en sub-bloques propios: sirve cualquier tamaño
    impl->prepare (sampleRate);
}

// reset y allNotesOff se aplican al comienzo del próximo process(): así se pueden llamar desde cualquier hilo
void PreviewSynth::reset()                 { impl->resetPending = true; }
void PreviewSynth::allNotesOff()           { impl->releasePending = true; }
void PreviewSynth::setSound (int sound)    { impl->soundSel = juce::jlimit (0, numSounds - 1, sound); }
void PreviewSynth::setVolume (float gain)  { impl->volumeTarget = juce::jlimit (0.0f, 1.0f, gain); }

void PreviewSynth::process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const juce::MidiBuffer& midi)
{
    impl->process (buffer, startSample, numSamples, midi);
}

bool PreviewSynth::isSilent() const
{
    return impl->resetPending.load() || impl->sounding.load() == 0;
}
} // namespace hum
