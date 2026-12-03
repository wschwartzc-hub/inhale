#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

// Altura de la voz cuadro a cuadro (pYIN propio): YIN probabilístico + camino más probable (Viterbi) entre
// alturas y silencio. Pensado para voz cantada o tarareada de 55 Hz a 1.1 kHz.
namespace hum
{
struct PitchTrack
{
    static constexpr double hopSec = 0.01;        // un cuadro cada 10 ms; el cuadro i está centrado en i · hopSec
    std::vector<float> midi;                       // altura en semitonos MIDI (con decimales); 0 = sin voz
    std::vector<float> prob;                       // 0..1: qué tan clara es la altura
    std::vector<float> db;                         // nivel del cuadro en dB FS

    int size() const                   { return (int) midi.size(); }
    bool voiced (int i) const          { return i >= 0 && i < size() && midi[(size_t) i] > 0.0f; }
    static double timeOf (int frame)   { return frame * hopSec; }
    static int frameAt (double sec)    { return (int) std::lround (sec / hopSec); }
};

// Analiza un canal de audio. Si cancel se pone en true, termina antes (devuelve lo que tenga).
PitchTrack trackPitch (const float* samples, int numSamples, double sampleRate, const std::atomic<bool>* cancel = nullptr);

// Mezcla los canales de un buffer y lo analiza.
PitchTrack trackPitch (const juce::AudioBuffer<float>&, double sampleRate, const std::atomic<bool>* cancel = nullptr);

inline float midiToHz (float m)   { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float hzToMidi (float hz)  { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }
} // namespace hum
