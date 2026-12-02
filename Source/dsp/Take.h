#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>
#include <vector>

namespace inhale
{
// Una palabra (o sílaba fuerte) dentro de la toma: de dónde empieza a dónde termina.
struct Word
{
    juce::int64 start = 0, end = 0;
};

// Busca los inicios de palabra en la toma (envolvente de energía con histéresis).
std::vector<Word> detectWords (const juce::AudioBuffer<float>& audio, double sampleRate);

// La toma grabada (o cargada desde un archivo).
struct Take
{
    juce::AudioBuffer<float> audio;     // siempre 2 canales
    double sampleRate = 48000.0;
    juce::String name;
    double timelineSec = -1.0;          // dónde empieza en la línea de tiempo del DAW (-1 = no se sabe)
    std::vector<Word> words;
    std::vector<float> peaks;           // pico absoluto cada peakBlock muestras (para dibujar)

    static constexpr int peakBlock = 128;

    juce::int64 length() const   { return audio.getNumSamples(); }
    double seconds() const       { return (double) length() / sampleRate; }
    bool hasTimeline() const     { return timelineSec >= 0.0; }
    void analyse();              // calcula words y peaks

    // Fin de la palabra i limitado para usarla como fuente del efecto
    juce::int64 wordEnd (int i) const;
};

using TakePtr = std::shared_ptr<const Take>;

// Graba la entrada desde el hilo de audio, sin bloquear ni reservar memoria.
class Recorder
{
public:
    enum State { idle = 0, armed, recording, finished };

    // hilo de mensajes
    void arm (double sampleRate, double maxSeconds = 90.0);
    void stop();                                    // pide terminar (el audio lo cierra)
    void cancel();
    std::unique_ptr<Take> collect();                // si terminó, entrega la toma (y vuelve a idle)

    // hilo de audio. hostPlaying / timeSamples solo valen si hasTransport.
    void process (const juce::AudioBuffer<float>& in, int numSamples,
                  bool hasTransport, bool hostPlaying, juce::int64 timeSamples);

    State state() const               { return (State) st.load(); }
    bool waitingForPlay() const       { return state() == armed && waitPlay.load(); }
    juce::int64 recorded() const      { return count.load(); }
    double sampleRate() const         { return sr; }
    // picos parciales mientras graba (hilo de mensajes; lectura sin bloqueo)
    const float* livePeaks() const    { return peaks.data(); }
    int numLivePeaks() const          { return (int) (count.load() / Take::peakBlock); }

private:
    std::atomic<int> st { idle };
    std::atomic<bool> stopRequested { false }, waitPlay { false };
    std::atomic<juce::int64> count { 0 };
    juce::AudioBuffer<float> buf;
    std::vector<float> peaks;
    double sr = 48000.0;
    double startSec = -1.0;
    juce::int64 expectedTime = 0;
    bool hadTransport = false;
    float runningPeak = 0.0f;
};
} // namespace inhale
