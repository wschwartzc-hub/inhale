#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

// Los 72 efectos de EXHALE (9 familias x 8). Todo se procesa fuera de tiempo real: entra la región
// completa (la palabra) y sale el resultado completo.
//
// Reglas para cada efecto:
//  - Entrada: 2 canales, n >= 1 muestras (la región elegida, sin procesar). En los efectos de ENVÍO ya trae
//    las rampas de ENTRADA y SALIDA aplicadas.
//  - ENVÍO (send): devuelve SOLO el efecto (sin la voz seca). Puede durar hasta n + tail muestras, con
//    tail = ctx.samples (ctx.tailSeconds). No hace falta recortar el silencio del final ni normalizar:
//    el render lo hace después (normaliza el pico del efecto al pico de la voz).
//  - INSERCIÓN (insert): devuelve la voz procesada que reemplaza a la región. Normalmente n muestras;
//    puede durar más (hasta n + tail) si el efecto estira el tiempo. Debe sonar con un volumen parecido
//    al de la entrada (RMS dentro de ±3 dB) salvo que el efecto apague el sonido a propósito.
//  - Siempre 2 canales. Nada de NaN ni infinitos; picos razonables (el render pone un limitador de seguridad).
//  - Determinista: el azar sale de ctx.seed.
//  - ctx.space: 0 MONO (el render suma a mono después), 1 ANCHO, 2 PING-PONG (los efectos rítmicos alternan
//    izquierda y derecha; los demás lo tratan como ANCHO).
namespace exhale::fx
{
using Buffer = juce::AudioBuffer<float>;

struct Context
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
    std::array<float, 4> k { 5.0f, 5.0f, 5.0f, 5.0f };   // las 4 perillas del efecto, 0..10
    int pattern = 0;                                     // 0 = LIBRE; si no, un ritmo (ver patternSteps)
    int space = 1;                                       // 0 mono, 1 ancho, 2 ping-pong
    juce::uint32 seed = 1;
    double tailSeconds = 4.0;                            // COLA: máximo después del final de la entrada

    float u (int i) const                { return juce::jlimit (0.0f, 1.0f, k[(size_t) i] / 10.0f); }   // perilla en 0..1
    double stepSeconds() const           { return 15.0 / bpm; }     // 1/16
    double beatSeconds() const           { return 60.0 / bpm; }     // negra
    double barSeconds() const            { return 240.0 / bpm; }    // compás de 4/4
    int samples (double seconds) const   { return juce::jmax (0, (int) std::lround (seconds * sampleRate)); }
    int tailSamples() const              { return samples (tailSeconds); }
    bool mono() const                    { return space == 0; }
    bool pingPong() const                { return space == 2; }

    // Posiciones del ritmo dentro de un compás, en dieciseisavos (0..16). Vacío = LIBRE.
    std::vector<double> patternSteps() const;
};

struct Info
{
    std::array<float, 4> defaults { 5.0f, 5.0f, 5.0f, 5.0f };   // valores al elegir el efecto
    bool usesPattern = false;                                   // PATRÓN cambia el resultado
};

Buffer process (int family, int effect, const Buffer& in, const Context&);
Info info (int family, int effect);

// Cada familia en su archivo
#define EXHALE_FAMILY(ns) namespace ns { Buffer process (int effect, const Buffer& in, const Context&); Info info (int effect); }
EXHALE_FAMILY (echo)      // Echo.cpp
EXHALE_FAMILY (space)     // Space.cpp
EXHALE_FAMILY (motion)    // Motion.cpp
EXHALE_FAMILY (stereo)    // Stereo.cpp
EXHALE_FAMILY (pitch)     // Pitch.cpp
EXHALE_FAMILY (texture)   // Texture.cpp
EXHALE_FAMILY (rhythm)    // Rhythm.cpp
EXHALE_FAMILY (filter)    // Filter.cpp
EXHALE_FAMILY (special)   // Special.cpp
#undef EXHALE_FAMILY
} // namespace exhale::fx
