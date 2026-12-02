#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <cmath>

// Piezas de DSP para el render (todo fuera de tiempo real: procesan buffers completos).
namespace inhale::dsp
{
inline constexpr double twoPi = 6.283185307179586;

inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

// Lectura con interpolación cúbica (Hermite). Fuera de rango = 0.
float readCubic (const float* x, int len, double pos);

// Filtro biquad (RBJ). Se puede cambiar la frecuencia en cualquier momento.
struct Biquad
{
    enum Type { lowPass, highPass, bandPass };
    void set (Type t, double sampleRate, double freq, double q = 0.7071);
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0.0f; }
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

struct OnePoleLP
{
    void set (double sampleRate, double freq) { a = (float) std::exp (-twoPi * juce::jlimit (5.0, sampleRate * 0.49, freq) / sampleRate); }
    float process (float x) { y = (1.0f - a) * x + a * y; return y; }
    float a = 0.0f, y = 0.0f;
};

// Reverb de red de retardos con realimentación (8 líneas, mezcla Hadamard).
// Salida estéreo, solo señal procesada (sin seco).
class FdnReverb
{
public:
    struct Settings
    {
        double rt60 = 2.0;          // segundos
        float roomScale = 1.0f;     // multiplica el largo de las líneas (0.3 .. 1.8)
        float dampHz = 8000.0f;     // absorción de agudos dentro de la cola
        float modulation = 0.2f;    // 0..1 (chorus en la cola)
        float diffusion = 0.7f;     // 0..1 (difusores a la entrada)
        juce::uint32 seed = 1;
    };

    void prepare (double sampleRate, const Settings&);
    // in: mono (inLen muestras, después silencio). out: outLen muestras por canal.
    void process (const float* in, int inLen, float* outL, float* outR, int outLen);

private:
    static constexpr int N = 8;
    struct Line { std::vector<float> buf; int len = 0, pos = 0; float g = 0; OnePoleLP damp; double lfoPhase = 0, lfoInc = 0; float lfoDepth = 0; };
    struct Allpass { std::vector<float> buf; int pos = 0; float g = 0.6f; float process (float x); };
    Line lines[N];
    Allpass diff[4];
    double sr = 48000.0;
};

// Cambio de afinación granular (para shimmer y stutter). Mantiene la duración.
void pitchShift (const float* in, int len, float* out, double semitones, double sampleRate, double grainMs = 70.0);

// Ventana de Hann en 0..1
inline float hann (float t) { return t <= 0.0f || t >= 1.0f ? 0.0f : 0.5f - 0.5f * std::cos ((float) twoPi * t); }

// Pico absoluto de un bloque
float peakOf (const float* x, int len);
} // namespace inhale::dsp
