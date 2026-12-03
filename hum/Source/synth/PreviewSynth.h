#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

// Sonido de prueba de HUM: 6 instrumentos sintetizados (sin muestras) para escuchar los acordes encima del beat.
// Al DAW va el MIDI; esto solo sirve para elegir de oído.
// Tiempo real: process() no reserva memoria ni bloquea.
namespace hum
{
class PreviewSynth
{
public:
    enum Sound { piano = 0, epiano, pad, strings, organ, pluck };
    static constexpr int numSounds = 6;
    static constexpr int maxVoices = 32;

    PreviewSynth();
    ~PreviewSynth();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();                                   // corta todo al instante
    void setSound (int sound);                      // las notas nuevas usan este sonido
    void setVolume (float gain);                    // 0..1 (lineal, suavizado)
    void allNotesOff();                             // suelta todas las notas (con su release)

    // Suma el sonido a buffer (1 o 2 canales) en [startSample, startSample + numSamples). Las posiciones de los
    // eventos de midi son relativas a startSample. Note on/off de cualquier canal; CC 123 = allNotesOff.
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const juce::MidiBuffer& midi);

    bool isSilent() const;                          // ninguna voz sonando

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace hum
