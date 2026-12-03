// Prueba del sonido de prueba de HUM (PreviewSynth): los 6 sonidos a 44.1 y 96 kHz.
//   HumSynthCheck              revisa todo (sale con código 1 si algo falla)
//   HumSynthCheck carpeta      además guarda WAV (44.1 kHz) para escucharlos: la progresión con cada sonido
//                              (hum_<sonido>.wav) y una nota sola, DO central (hum_<sonido>_nota.wav)
//
// Revisa: sin NaN ni infinitos, picos, volumen parejo entre sonidos (RMS), que se apague solo después de la
// cola, que reset() corte al instante, robo de voces sin saltos, afinación y CPU. Además imprime un perfil de
// cada sonido (ataque, caída, relajación y brillo en el tiempo) para revisar que suene como debe.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "synth/PreviewSynth.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using hum::PreviewSynth;
using Buffer = juce::AudioBuffer<float>;

namespace
{
const char* const names[PreviewSynth::numSounds] = { "piano", "piano electrico", "pad", "cuerdas", "organo", "pluck" };
const char* const fileNames[PreviewSynth::numSounds] = { "piano", "epiano", "pad", "cuerdas", "organo", "pluck" };
int failures = 0;

void expect (bool ok, const juce::String& what)
{
    if (ok) return;
    ++failures;
    std::printf ("FALLA: %s\n", what.toRawUTF8());
}

float db (double x) { return (float) (20.0 * std::log10 (juce::jmax (1.0e-9, x))); }

// ------------------------------------------------------------------------------------------ tocar
struct Ev { double t; juce::MidiMessage m; };

// Toca los eventos en bloques de tamaños raros: cada evento cae en cualquier posición dentro de su bloque.
// 'prefill' llena el buffer antes (para ver que process() suma y no reemplaza).
Buffer play (PreviewSynth& s, std::vector<Ev> evs, double seconds, double sr, int channels = 2, float prefill = 0.0f)
{
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    const int total = (int) std::ceil (seconds * sr);
    Buffer out (channels, total);
    for (int c = 0; c < channels; ++c)
        juce::FloatVectorOperations::fill (out.getWritePointer (c), prefill, total);
    static const int sizes[] = { 512, 1, 333, 61, 1021, 7, 480, 127, 2048, 13, 257, 64, 999 };
    juce::MidiBuffer midi;
    size_t e = 0;
    for (int pos = 0, k = 0; pos < total; ++k)
    {
        const int n = juce::jmin (sizes[k % juce::numElementsInArray (sizes)], total - pos);
        midi.clear();
        while (e < evs.size() && (int) std::floor (evs[e].t * sr) < pos + n)
        {
            midi.addEvent (evs[e].m, juce::jmax (0, (int) std::floor (evs[e].t * sr) - pos));
            ++e;
        }
        s.process (out, pos, n, midi);
        pos += n;
    }
    return out;
}

// Am9 - Fmaj7 - C - G/B, 2 s por acorde (de varios canales, con fuerzas 104..112) y después CC 123
const std::vector<std::vector<int>> chords = {
    { 45, 52, 55, 60, 71 },          // Am9
    { 41, 48, 52, 57, 64 },          // Fmaj7
    { 48, 55, 60, 64, 67 },          // C
    { 47, 55, 62, 67 },              // G/B
};

std::vector<Ev> progression()
{
    std::vector<Ev> ev;
    for (size_t c = 0; c < chords.size(); ++c)
    {
        const double t0 = 2.0 * (double) c;
        int k = 0;
        for (int n : chords[c])
        {
            const int ch = 1 + (k + (int) c) % 16;
            const int vel = 104 + (k * 3) % 9;
            ev.push_back ({ t0 + 0.0007 * k, juce::MidiMessage::noteOn (ch, n, (juce::uint8) vel) });
            if (c + 1 < chords.size()) ev.push_back ({ t0 + 1.985 + 0.002 * k, juce::MidiMessage::noteOff (ch, n) });
            ++k;
        }
    }
    ev.push_back ({ 8.0, juce::MidiMessage::allNotesOff (1) });
    return ev;
}

std::vector<Ev> chordAt (const std::vector<int>& notes, double t, int vel, double off = -1.0)
{
    std::vector<Ev> ev;
    for (int n : notes)
    {
        ev.push_back ({ t, juce::MidiMessage::noteOn (1, n, (juce::uint8) vel) });
        if (off > t) ev.push_back ({ off, juce::MidiMessage::noteOff (1, n) });
    }
    return ev;
}

// ------------------------------------------------------------------------------------------ medidas
bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

float peak (const Buffer& b, int start = 0, int len = -1)
{
    if (len < 0) len = b.getNumSamples() - start;
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) p = juce::jmax (p, b.getMagnitude (c, start, len));
    return p;
}

double rms (const Buffer& b, int start, int len)
{
    start = juce::jlimit (0, b.getNumSamples(), start);
    len = juce::jlimit (0, b.getNumSamples() - start, len);
    if (len <= 0) return 0.0;
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < len; ++i)
        {
            const double x = b.getSample (c, start + i);
            s += x * x;
        }
    return std::sqrt (s / ((double) len * b.getNumChannels()));
}

// Salto más grande en [start, end): segunda diferencia |x[n] - 2x[n-1] + x[n-2]| (un corte brusco da un pico ahí)
float maxJump (const Buffer& b, int start = 2, int end = -1)
{
    if (end < 0) end = b.getNumSamples();
    float m = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = juce::jmax (2, start); i < juce::jmin (end, b.getNumSamples()); ++i)
            m = juce::jmax (m, std::abs (b.getSample (c, i) - 2.0f * b.getSample (c, i - 1) + b.getSample (c, i - 2)));
    return m;
}

Buffer join (const Buffer& a, const Buffer& b)
{
    Buffer j (2, a.getNumSamples() + b.getNumSamples());
    for (int c = 0; c < 2; ++c)
    {
        j.copyFrom (c, 0, a, c, 0, a.getNumSamples());
        j.copyFrom (c, a.getNumSamples(), b, c, 0, b.getNumSamples());
    }
    return j;
}

std::vector<float> mono (const Buffer& b)
{
    std::vector<float> m ((size_t) b.getNumSamples());
    for (int i = 0; i < b.getNumSamples(); ++i)
        m[(size_t) i] = b.getNumChannels() > 1 ? 0.5f * (b.getSample (0, i) + b.getSample (1, i)) : b.getSample (0, i);
    return m;
}

// Espectro de magnitud (Hann) de 2^order muestras desde 'start'
std::vector<float> spectrum (const std::vector<float>& x, int start, int order)
{
    const int n = 1 << order;
    std::vector<float> d ((size_t) (2 * n), 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const int k = start + i;
        const float w = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n);
        d[(size_t) i] = (k >= 0 && k < (int) x.size()) ? x[(size_t) k] * w : 0.0f;
    }
    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (d.data());
    d.resize ((size_t) (n / 2 + 1));
    return d;
}

// Centroide espectral (Hz) en una ventana de ~45 ms alrededor del instante t (sin empezar antes de 0)
float centroid (const std::vector<float>& x, double t, double sr)
{
    const int order = sr > 60000.0 ? 12 : 11, n = 1 << order;
    const auto mag = spectrum (x, juce::jmax (0, (int) (t * sr) - n / 2), order);
    double num = 0.0, den = 0.0;
    for (size_t k = 1; k < mag.size(); ++k)
    {
        const double f = (double) k * sr / n;
        if (f < 20.0) continue;
        num += f * mag[k];
        den += mag[k];
    }
    return den > 0.0 ? (float) (num / den) : 0.0f;
}

// Afinación: el pico más fuerte cerca de 'hz' (interpolado), en cents respecto a 'hz'
float tuningCents (const std::vector<float>& x, double from, double sr, double hz)
{
    const int order = sr > 60000.0 ? 16 : 15, n = 1 << order;
    const auto mag = spectrum (x, (int) (from * sr), order);
    const int lo = juce::jmax (2, (int) (hz * 0.97 * n / sr)), hi = juce::jmin ((int) mag.size() - 2, (int) (hz * 1.03 * n / sr) + 1);
    int best = lo;
    for (int k = lo; k <= hi; ++k)
        if (mag[(size_t) k] > mag[(size_t) best]) best = k;
    const double a = std::log (mag[(size_t) best - 1] + 1.0e-12), b = std::log (mag[(size_t) best] + 1.0e-12),
                 c = std::log (mag[(size_t) best + 1] + 1.0e-12);
    const double den = a - 2.0 * b + c;
    const double p = std::abs (den) > 1.0e-12 ? 0.5 * (a - c) / den : 0.0;
    const double f = ((double) best + p) * sr / n;
    return (float) (1200.0 * std::log2 (f / hz));
}

// Envolvente: RMS en ventanas de 5 ms
std::vector<float> envelope (const std::vector<float>& x, double sr, int& hop)
{
    hop = juce::jmax (1, (int) (0.005 * sr));
    std::vector<float> e;
    for (size_t i = 0; i + (size_t) hop <= x.size(); i += (size_t) hop)
    {
        double s = 0.0;
        for (int k = 0; k < hop; ++k) s += (double) x[i + (size_t) k] * x[i + (size_t) k];
        e.push_back ((float) std::sqrt (s / hop));
    }
    return e;
}

void writeWav (const juce::File& file, const Buffer& b, double sr)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) { expect (false, "no se pudo escribir " + file.getFullPathName()); return; }
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

// ------------------------------------------------------------------------------------------ pruebas
struct Result { float peakDb = 0.0f, rmsDb = 0.0f, chordPeakDb = 0.0f, stealRatio = 0.0f, cutRatio = 0.0f; };

Result checkSound (int sound, double sr, const juce::File& wavDir)
{
    const juce::String tag = juce::String (names[sound]) + " a " + juce::String (sr / 1000.0, 1) + " kHz";
    Result res;

    // progresión completa + cola
    {
        PreviewSynth s;
        s.prepare (sr, 512);
        s.setSound (sound);
        s.setVolume (1.0f);
        const auto out = play (s, progression(), 11.0, sr);
        expect (finite (out), tag + ": NaN o infinito");
        const float pk = peak (out);
        res.peakDb = db (pk);
        res.rmsDb = db (rms (out, 0, (int) (8.0 * sr)));
        expect (pk < 0.95f, tag + ": pico " + juce::String (pk, 3));
        expect (s.isSilent(), tag + ": no se apaga después de 3 s de cola");
        expect (peak (out, (int) (10.5 * sr)) < 1.0e-4f, tag + ": todavía suena al final de la cola");
        expect (rms (out, (int) (0.5 * sr), (int) (1.0 * sr)) > 0.003, tag + ": casi no suena");
        if (wavDir != juce::File() && sr < 50000.0)
            writeWav (wavDir.getChildFile (juce::String ("hum_") + fileNames[sound] + ".wav"), out, sr);
    }

    // un acorde de 5 notas a la vez con fuerza 110 y volumen 1: por debajo de -1 dBFS
    {
        PreviewSynth s;
        s.prepare (sr, 480);
        s.setSound (sound);
        s.setVolume (1.0f);
        const auto out = play (s, chordAt (chords[0], 0.01, 110, 2.5), 3.5, sr);
        res.chordPeakDb = db (peak (out));
        expect (res.chordPeakDb < -1.0f, tag + ": acorde de 5 notas con pico " + juce::String (res.chordPeakDb, 2) + " dBFS");
    }

    // process() suma (no reemplaza) y buffers mono
    {
        PreviewSynth a, b;
        for (auto* s : { &a, &b }) { s->prepare (sr, 512); s->setSound (sound); s->setVolume (0.7f); }
        const auto ev = chordAt (chords[2], 0.05, 100, 0.6);
        const auto clean = play (a, ev, 1.0, sr);
        auto added = play (b, ev, 1.0, sr, 2, 0.25f);
        float diff = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < clean.getNumSamples(); ++i)
                diff = juce::jmax (diff, std::abs (added.getSample (c, i) - 0.25f - clean.getSample (c, i)));
        expect (diff < 1.0e-5f, tag + ": process() no suma al buffer (" + juce::String (diff) + ")");

        PreviewSynth m;
        m.prepare (sr, 512);
        m.setSound (sound);
        m.setVolume (0.7f);
        const auto one = play (m, ev, 1.0, sr, 1);
        expect (finite (one) && rms (one, 0, one.getNumSamples()) > 0.001 && peak (one) < 0.95f, tag + ": buffer mono");
    }

    // reset() corta al instante
    {
        PreviewSynth s;
        s.prepare (sr, 512);
        s.setSound (sound);
        s.setVolume (1.0f);
        play (s, chordAt (chords[1], 0.0, 100), 0.4, sr);
        s.reset();
        expect (s.isSilent(), tag + ": isSilent() falso después de reset()");
        const auto after = play (s, {}, 0.2, sr);
        expect (peak (after) <= 0.0f, tag + ": suena después de reset()");
    }

    // robo de voces: 32 notas de este sonido (algunas ya soltadas) y después 40 notas de pad graves y suaves que les
    // roban la voz (primero las soltadas más bajas, después las más viejas y al final pad a pad), y CC 120. Ese pad
    // entra lento y casi no tiene agudos: un corte brusco se vería como un salto más grande que lo que sonaba (justo
    // antes, o lo mismo sin robo).
    {
        PreviewSynth s;
        s.prepare (sr, 512);
        s.setSound (sound);
        s.setVolume (0.35f);
        std::vector<Ev> first, second;
        for (int k = 0; k < 32; ++k)
        {
            first.push_back ({ 0.02 * k, juce::MidiMessage::noteOn (1 + k % 16, 40 + k, (juce::uint8) (80 + (k * 13) % 47)) });
            if (k % 4 == 1) first.push_back ({ 0.02 * k + 0.1, juce::MidiMessage::noteOff (1 + k % 16, 40 + k) });
        }
        const auto a = play (s, first, 1.0, sr);
        s.setSound (PreviewSynth::pad);
        for (int k = 0; k < 40; ++k)
            second.push_back ({ 0.02 * k, juce::MidiMessage::noteOn (2, 36 + (k * 5) % 24, (juce::uint8) 40) });
        second.push_back ({ 1.4, juce::MidiMessage::allSoundOff (1) });
        const auto out = join (a, play (s, second, 1.6, sr));
        PreviewSynth q;                                         // lo mismo sin las notas que roban
        q.prepare (sr, 512);
        q.setSound (sound);
        q.setVolume (0.35f);
        const auto qa = play (q, first, 1.0, sr);
        const auto noSteal = join (qa, play (q, {}, 1.6, sr));
        expect (finite (out), tag + ": NaN en la prueba de robo");
        expect (peak (out) < 0.7f, tag + ": la prueba de robo llega al recorte (" + juce::String (peak (out), 2) + ")");
        const auto at = [sr] (double t) { return (int) (t * sr); };
        const float floor = 1.0e-4f;
        const float natural = juce::jmax (maxJump (out, at (0.75), at (1.0)), maxJump (noSteal, at (1.0), at (2.4)));
        res.stealRatio = maxJump (out, at (1.0), at (2.4)) / (natural + floor);
        const float padCut = maxJump (out, at (2.4), at (2.45)) / (maxJump (out, at (2.2), at (2.4)) + floor);
        expect (res.stealRatio < 1.5f, tag + ": salto al robar voces (" + juce::String (res.stealRatio, 2) + " veces lo que sonaba)");
        expect (padCut < 1.5f, tag + ": salto con CC 120 sobre el pad (" + juce::String (padCut, 2) + " veces)");
        expect (s.isSilent() && peak (out, at (2.41)) < 1.0e-6f, tag + ": suena después de CC 120");
    }

    // CC 120 sobre 24 notas sostenidas de este sonido: se apaga en unos ms, sin saltar
    {
        PreviewSynth s;
        s.prepare (sr, 512);
        s.setSound (sound);
        s.setVolume (0.5f);
        std::vector<Ev> ev;
        for (int k = 0; k < 24; ++k) ev.push_back ({ 0.01 * k, juce::MidiMessage::noteOn (1, 43 + 2 * k, (juce::uint8) 100) });
        ev.push_back ({ 0.8, juce::MidiMessage::allSoundOff (3) });
        const auto out = play (s, ev, 1.0, sr);
        const auto at = [sr] (double t) { return (int) (t * sr); };
        res.cutRatio = maxJump (out, at (0.8), at (0.85)) / (maxJump (out, at (0.6), at (0.8)) + 1.0e-4f);
        expect (res.cutRatio < 1.5f, tag + ": salto con CC 120 (" + juce::String (res.cutRatio, 2) + " veces lo que sonaba)");
        expect (s.isSilent() && peak (out, at (0.81)) < 1.0e-6f, tag + ": suena después de CC 120");
    }

    // setSound solo cambia las notas nuevas
    {
        PreviewSynth a, b;
        for (auto* s : { &a, &b }) { s->prepare (sr, 512); s->setSound (sound); s->setVolume (1.0f); }
        const auto ev = chordAt ({ 57, 64 }, 0.01, 100);
        const auto ref = play (a, ev, 0.6, sr);
        auto first = play (b, ev, 0.3, sr);
        b.setSound ((sound + 1) % PreviewSynth::numSounds);
        const auto second = play (b, {}, 0.3, sr);
        float diff = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < second.getNumSamples(); ++i)
                diff = juce::jmax (diff, std::abs (second.getSample (c, i) - ref.getSample (c, i + first.getNumSamples())));
        expect (diff < 1.0e-6f, tag + ": setSound cambió una nota que ya sonaba");
    }
    return res;
}

// Perfil de una nota (DO central, fuerza 100, 2 s apretada) para revisar que suene como debe
void profile (int sound, double sr, const juce::File& wavDir)
{
    PreviewSynth s;
    s.prepare (sr, 512);
    s.setSound (sound);
    s.setVolume (1.0f);
    const auto out = play (s, chordAt ({ 60 }, 0.0, 100, 2.0), 4.0, sr);
    if (wavDir != juce::File() && sr < 50000.0)
        writeWav (wavDir.getChildFile (juce::String ("hum_") + fileNames[sound] + "_nota.wav"), out, sr);
    const auto x = mono (out);
    int hop = 1;
    const auto e = envelope (x, sr, hop);
    const float top = *std::max_element (e.begin(), e.end());
    auto at = [&] (double t) { return e[(size_t) juce::jlimit (0, (int) e.size() - 1, (int) (t * sr / hop))]; };
    int attackEnd = 0;
    while (attackEnd < (int) e.size() && e[(size_t) attackEnd] < 0.9f * top) ++attackEnd;
    const int offFrame = (int) (2.0 * sr / hop);
    const float atOff = at (1.995);
    int relEnd = offFrame;
    while (relEnd < (int) e.size() && e[(size_t) relEnd] > atOff * 0.01f) ++relEnd;     // -40 dB
    std::printf ("  %-16s ataque %4.0f ms  a 0.5 s %5.1f dB  a 1.9 s %5.1f dB  relajacion (-40 dB) %5.2f s  "
                 "brillo %5.0f / %5.0f / %5.0f Hz  afinacion %+5.2f c\n",
                 names[sound], 1000.0 * attackEnd * hop / sr, db (at (0.5) / top), db (at (1.9) / top),
                 (relEnd - offFrame) * hop / sr, centroid (x, 0.03, sr), centroid (x, 0.3, sr), centroid (x, 1.5, sr),
                 tuningCents (x, 0.15, sr, 261.6255653));
    // afinación de lo que no tiene voces desafinadas a propósito
    if (sound != PreviewSynth::pad && sound != PreviewSynth::strings)
        expect (std::abs (tuningCents (x, 0.15, sr, 261.6255653)) < 2.0f, juce::String (names[sound]) + ": desafinado");
}

// El pluck (Karplus-Strong) es el que más fácil se desafina: se revisa en todo el teclado
void pluckTuning (double sr)
{
    juce::String line;
    for (int note : { 33, 45, 57, 69, 81, 93 })
    {
        PreviewSynth s;
        s.prepare (sr, 512);
        s.setSound (PreviewSynth::pluck);
        s.setVolume (1.0f);
        const auto x = mono (play (s, chordAt ({ note }, 0.0, 100), 1.0, sr));
        const double hz = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        const float c = tuningCents (x, 0.02, sr, hz);
        line << " " << note << ":" << juce::String (c, 2);
        expect (std::abs (c) < 2.0f, "pluck desafinado en la nota " + juce::String (note) + " a " + juce::String (sr) + " Hz");
    }
    std::printf ("  afinacion del pluck a %.1f kHz (cents):%s\n", sr / 1000.0, line.toRawUTF8());
}

// CPU: 16 voces durante 10 s (se vuelven a tocar cada 2.5 s), en bloques de 512
double cpuRatio (int sound, double sr)
{
    PreviewSynth s;
    s.prepare (sr, 512);
    s.setSound (sound);
    s.setVolume (1.0f);
    std::vector<Ev> ev;
    for (int r = 0; r < 4; ++r)
        for (int k = 0; k < 16; ++k)
        {
            ev.push_back ({ 2.5 * r, juce::MidiMessage::noteOn (1, 48 + 2 * k, (juce::uint8) 100) });
            ev.push_back ({ 2.5 * r + 2.45, juce::MidiMessage::noteOff (1, 48 + 2 * k) });
        }
    std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    const int total = (int) (10.0 * sr), bs = 512;
    Buffer out (2, bs);
    juce::MidiBuffer midi;
    size_t e = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int pos = 0; pos < total; pos += bs)
    {
        out.clear();
        midi.clear();
        while (e < ev.size() && (int) (ev[e].t * sr) < pos + bs)
        {
            midi.addEvent (ev[e].m, juce::jmax (0, (int) (ev[e].t * sr) - pos));
            ++e;
        }
        s.process (out, 0, bs, midi);
    }
    return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0;
}
} // namespace

int main (int argc, char** argv)
{
    juce::File wavDir;
    if (argc > 1)
    {
        wavDir = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
        wavDir.createDirectory();
    }

    for (const double sr : { 44100.0, 96000.0 })
    {
        std::printf ("\n== %.1f kHz ==\n", sr / 1000.0);
        Result r[PreviewSynth::numSounds];
        double meanDb = 0.0;
        for (int i = 0; i < PreviewSynth::numSounds; ++i)
        {
            r[i] = checkSound (i, sr, wavDir);
            meanDb += r[i].rmsDb / PreviewSynth::numSounds;
        }
        std::printf ("  %-16s %10s %10s %12s %10s %12s %12s\n", "sonido", "pico", "RMS", "vs. media", "acorde", "salto robo", "salto CC120");
        for (int i = 0; i < PreviewSynth::numSounds; ++i)
        {
            const float rel = r[i].rmsDb - (float) meanDb;
            std::printf ("  %-16s %7.2f dB %7.2f dB %9.2f dB %7.2f dB %11.2fx %11.2fx\n", names[i], r[i].peakDb, r[i].rmsDb, rel,
                         r[i].chordPeakDb, r[i].stealRatio, r[i].cutRatio);
            expect (std::abs (rel) <= 3.0f, juce::String (names[i]) + ": volumen " + juce::String (rel, 2) + " dB lejos de la media");
        }
        std::printf ("\n  perfil de una nota (DO central, fuerza 100):\n");
        for (int i = 0; i < PreviewSynth::numSounds; ++i) profile (i, sr, wavDir);
        pluckTuning (sr);
    }

    std::printf ("\n  CPU (16 voces, 10 s; tiempo de cálculo / tiempo real):\n");
    for (int i = 0; i < PreviewSynth::numSounds; ++i)
    {
        const double a = cpuRatio (i, 44100.0), b = cpuRatio (i, 96000.0);
        std::printf ("  %-16s 44.1 kHz %.4f   96 kHz %.4f\n", names[i], a, b);
        expect (b < 0.25, juce::String (names[i]) + ": usa demasiada CPU (" + juce::String (b, 3) + " a 96 kHz)");
    }

    if (wavDir != juce::File()) std::printf ("\n  WAV en %s\n", wavDir.getFullPathName().toRawUTF8());
    std::printf ("\n%s\n", failures == 0 ? "OK" : (juce::String (failures) + " fallas").toRawUTF8());
    return failures == 0 ? 0 : 1;
}
