#pragma once

#include "Effects.h"
#include "dsp/Blocks.h"
#include <functional>

// Piezas de DSP para los efectos de EXHALE (todo fuera de tiempo real). Las de INHALE (Biquad, OnePoleLP,
// FdnReverb, pitchShift, readCubic, hann) también están disponibles aquí.
namespace exhale::dsp
{
using fx::Buffer;
using inhale::dsp::twoPi;
using inhale::dsp::readCubic;
using inhale::dsp::Biquad;
using inhale::dsp::OnePoleLP;
using inhale::dsp::FdnReverb;
using inhale::dsp::hann;
using inhale::dsp::lerp;

inline constexpr double pi = 3.141592653589793;

// ------------------------------------------------------------------------------------------ buffers
Buffer make (int numSamples);                                   // 2 canales en silencio
Buffer padded (const Buffer& in, int totalSamples);             // la entrada seguida de silencio (o recortada)
std::vector<float> monoOf (const Buffer& in, int totalSamples = -1);
void fromMono (Buffer& out, const std::vector<float>& m);       // mismo audio en los dos canales
void reverse (Buffer&);
float peak (const Buffer&);
float rms (const Buffer&, int start = 0, int len = -1);
void applyGain (Buffer&, float g);
// Iguala el RMS de 'out' al de 'ref' (solo dentro de ±maxDb).
void matchRms (Buffer& out, const Buffer& ref, float maxDb = 12.0f);
// Rampa coseno de 'len' muestras al principio (fadeIn) o al final (fadeOut).
void fadeIn (Buffer&, int len);
void fadeOut (Buffer&, int len);
// Ancho estéreo por medio/lados: 0 = mono, 1 = igual, 2 = el doble de lados.
void setWidth (Buffer&, float width);
// Suma src (desde srcStart, count muestras) en dst a partir de dstStart, con ganancia por canal.
void addFrom (Buffer& dst, int dstStart, const Buffer& src, int srcStart, int count, float gainL, float gainR);
// Paneo de potencia constante: pan -1 (izquierda) .. +1 (derecha)
inline void panGains (float pan, float& gL, float& gR)
{
    const float a = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * 0.25f * (float) pi;
    gL = std::cos (a) * 1.41421356f;
    gR = std::sin (a) * 1.41421356f;
}
inline float dbToGain (float db)     { return std::pow (10.0f, db / 20.0f); }
// Mapea una perilla 0..1 a un rango exponencial (frecuencias, tiempos)
inline double expMap (double u, double lo, double hi) { return lo * std::pow (hi / lo, juce::jlimit (0.0, 1.0, u)); }

// ------------------------------------------------------------------------------------------ retardo
struct DelayLine
{
    void prepare (int maxSamples)   { buf.assign ((size_t) juce::jmax (4, maxSamples + 4), 0.0f); w = 0; }
    void push (float x)             { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    // retardo en muestras (fraccional, >= 1) desde la última muestra escrita
    float read (double d) const;
    void clear()                    { std::fill (buf.begin(), buf.end(), 0.0f); }
    std::vector<float> buf;
    int w = 0;
};

// ------------------------------------------------------------------------------------------ LFO
struct Lfo
{
    enum Shape { sine, triangle, square, saw, random };
    void set (double hz, double sampleRate, Shape s = sine, double phase0 = 0.0, juce::uint32 seed = 1);
    void setRate (double hz)        { inc = hz / sr; }
    float next();                   // -1..1
    double phase = 0.0, inc = 0.0, sr = 48000.0;
    Shape shape = sine;
    float rndA = 0.0f, rndB = 0.0f;
    juce::Random rng;
};

// ------------------------------------------------------------------------------------------ filtros
// Filtro de estado variable (topología TPT): LP, BP y HP a la vez, se puede modular por muestra.
struct Svf
{
    void set (double freq, double q, double sampleRate);
    struct Out { float lp, bp, hp; };
    Out process (float x);
    float lp (float x)      { return process (x).lp; }
    float hp (float x)      { return process (x).hp; }
    float bp (float x)      { return process (x).bp; }
    float notch (float x)   { auto o = process (x); return o.lp + o.hp; }
    void reset()            { ic1 = ic2 = 0.0f; }
    float g = 0, k = 1.4142f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
};

// Inclinación de tono: t 0..1 (0.5 = plano, menos = más oscuro, más = más brillante).
struct Tilt
{
    void set (float t, double sampleRate);
    float process (float x);
    OnePoleLP lp;
    float lowGain = 1.0f, highGain = 1.0f;
};

// ------------------------------------------------------------------------------------------ saturación
inline float softClip (float x)       // tanh rápido, |y| < 1
{
    x = juce::jlimit (-4.0f, 4.0f, x);
    const float x2 = x * x;
    return juce::jlimit (-1.0f, 1.0f, x * (27.0f + x2) / (27.0f + 9.0f * x2));
}
// Saturación de una muestra que se mueve en ±1: amount 0..1 de limpio a muy saturado; x = ±1 sale en ±1.
// Ojo: las señales bajas salen más fuertes (comprime). Para un buffer completo usa saturate().
inline float drive (float x, float amount)
{
    const float g = 1.0f + 24.0f * amount * amount;
    return softClip (x * g) / softClip (g);
}
// Satura un buffer completo. Lo bajo pasa igual (ganancia 1) y lo que se acerca a 'reference' se comprime
// y se redondea (0 = el pico del propio buffer). Sirve dentro de una realimentación: nunca agrega ganancia.
// El nivel de lo fuerte baja (hasta ~-10 dB con amount 1): el render normaliza los envíos después.
void saturate (Buffer&, float amount, float reference = 0.0f);
inline float crushBits (float x, float bits)
{
    const float q = std::pow (2.0f, juce::jlimit (1.0f, 24.0f, bits) - 1.0f);
    return std::round (x * q) / q;
}

// ------------------------------------------------------------------------------------------ dinámica y ruido
struct EnvFollower
{
    void set (double attackMs, double releaseMs, double sampleRate);
    float process (float x);
    float a = 0, r = 0, y = 0;
};

struct Noise
{
    explicit Noise (juce::uint32 seed = 1) : rng ((juce::int64) seed * 2654435761u + 17) {}
    float white()           { return rng.nextFloat() * 2.0f - 1.0f; }
    float pink();
    juce::Random rng;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
};

// ------------------------------------------------------------------------------------------ afinación y tiempo
// Afinación de la voz (YIN): f0 en Hz cada 'hop' muestras; 0 = sin tono (consonantes, silencio).
struct PitchTrack
{
    std::vector<float> f0;
    int hop = 256;
    float at (double sample) const;          // interpolado; 0 si no hay tono
    float median() const;                    // afinación típica (de los cuadros con tono)
};
PitchTrack detectPitch (const float* x, int n, double sampleRate, float minHz = 70.0f, float maxHz = 900.0f);

// PSOLA: cambia la afinación sin cambiar la duración ni (con formant = 1) el timbre de la voz.
// ratioAt (segundos) -> razón de afinación (2 = octava arriba). formant > 1 sube los formantes (voz más chica).
void psola (const float* in, int n, float* out, double sampleRate, const PitchTrack&,
            const std::function<double (double)>& ratioAt, double formant = 1.0);

// Cambio de afinación granular (más simple: también mueve los formantes). semisAt (segundos) -> semitonos.
void granularShift (const float* in, int n, float* out, double sampleRate,
                    const std::function<double (double)>& semisAt, double grainMs = 60.0);

// Lectura a velocidad variable, como una cinta: speedAt (segundos de salida) -> velocidad (1 = normal,
// 0 = parada, negativo = hacia atrás). Lee desde 'startPos'. Devuelve maxOut muestras como máximo y se
// detiene si sale de la entrada.
std::vector<float> varispeed (const float* in, int n, double sampleRate,
                              const std::function<double (double)>& speedAt, int maxOut, double startPos = 0.0);

// Desplazamiento de frecuencia (transformador de Hilbert con dos cadenas pasa-todo).
struct FreqShifter
{
    float process (float x, double shiftHz, double sampleRate);   // corre la fase interna
    struct Chain { float c[4]; float x1[4] {}, x2[4] {}, y1[4] {}, y2[4] {}; float process (float x); };
    Chain a { { 0.47940086558884f, 0.87621849353931f, 0.97659758950819f, 0.99749925593555f } };
    Chain b { { 0.16175849836770f, 0.73302893234149f, 0.94534970032116f, 0.99011134680996f } };
    float aDelay = 0.0f;
    double phase = 0.0;
};

// Reverb estéreo de la voz (mono adentro, estéreo afuera, solo efecto). Usa la FDN de INHALE.
Buffer reverb (const std::vector<float>& monoIn, int outLen, double sampleRate, const FdnReverb::Settings&);
} // namespace exhale::dsp
