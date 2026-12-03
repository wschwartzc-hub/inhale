// Prueba del análisis de la voz de HUM con tarareos sintéticos (vibrato, entradas desde abajo, desafinación,
// ruido) y de la detección de tonalidad.
//   HumAnalysisCheck               todas las pruebas
//   HumAnalysisCheck toma.wav      transcribe un archivo y muestra las notas y el tono
#include "analysis/Notes.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include <random>

using namespace hum;

namespace
{
int failures = 0;

void expect (bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::cout << "FALLA: " << what << "\n"; }
}

struct HumNote
{
    int midi;
    double start, dur;
    bool scoop = false;
    float level = 1.0f;
};

struct HumStyle
{
    double sr = 48000;
    float detuneCents = 0;
    float vibratoCents = 35;
    float noiseDb = -50;
    float glideSec = 0.04f;
    float dipAt = -1;               // si > 0: bajón de energía (re-articulación) en este segundo
    unsigned seed = 1;
};

// Tarareo: armónicos con caída suave y un formante, altura con deslizamientos entre notas ligadas, vibrato que
// entra tarde, entradas desde abajo y envolvente por nota.
juce::AudioBuffer<float> synthHum (const std::vector<HumNote>& notes, const HumStyle& st, double tailSec = 0.4)
{
    double endSec = 0;
    for (auto& n : notes) endSec = juce::jmax (endSec, n.start + n.dur);
    const int total = (int) ((endSec + tailSec) * st.sr);
    juce::AudioBuffer<float> buf (1, total);
    buf.clear();
    auto* out = buf.getWritePointer (0);
    std::mt19937 rng (st.seed);
    std::normal_distribution<float> noise (0.0f, 1.0f);
    const float noiseGain = juce::Decibels::decibelsToGain (st.noiseDb);

    double phase = 0;
    for (int i = 0; i < total; ++i)
    {
        const double t = i / st.sr;
        // nota actual y vecina
        int cur = -1;
        for (size_t k = 0; k < notes.size(); ++k)
            if (t >= notes[k].start && t < notes[k].start + notes[k].dur) cur = (int) k;
        float amp = 0, m = 0;
        if (cur >= 0)
        {
            const auto& n = notes[(size_t) cur];
            const double into = t - n.start, left = n.start + n.dur - t;
            m = (float) n.midi;
            // deslizamiento desde la nota anterior si está ligada
            if (cur > 0)
            {
                const auto& prev = notes[(size_t) cur - 1];
                if (std::abs (prev.start + prev.dur - n.start) < 1e-6 && into < st.glideSec)
                    m = (float) prev.midi + (float) (n.midi - prev.midi) * (float) (0.5 + 0.5 * into / st.glideSec);
            }
            if (cur + 1 < (int) notes.size())
            {
                const auto& nx = notes[(size_t) cur + 1];
                if (std::abs (n.start + n.dur - nx.start) < 1e-6 && left < st.glideSec)
                    m = (float) n.midi + (float) (nx.midi - n.midi) * (float) (0.5 * (1.0 - left / st.glideSec));
            }
            if (n.scoop && into < 0.09) m -= 1.6f * (float) (1.0 - into / 0.09);
            // vibrato
            const double vibIn = juce::jlimit (0.0, 1.0, (into - 0.22) / 0.2);
            m += (float) (vibIn * st.vibratoCents / 100.0 * std::sin (2 * juce::MathConstants<double>::pi * 5.6 * t));
            m += st.detuneCents / 100.0f;
            // envolvente (sin cortes entre notas ligadas)
            const bool legatoIn = cur > 0 && std::abs (notes[(size_t) cur - 1].start + notes[(size_t) cur - 1].dur - n.start) < 1e-6;
            const bool legatoOut = cur + 1 < (int) notes.size() && std::abs (n.start + n.dur - notes[(size_t) cur + 1].start) < 1e-6;
            amp = n.level;
            if (! legatoIn) amp *= (float) juce::jmin (1.0, into / 0.025);
            if (! legatoOut) amp *= (float) juce::jmin (1.0, left / 0.04);
            if (st.dipAt > 0 && std::abs (t - st.dipAt) < 0.03) amp *= 0.12f;
        }
        if (amp > 0)
        {
            const double f0 = 440.0 * std::pow (2.0, (m - 69.0) / 12.0);
            phase += f0 / st.sr;
            phase -= std::floor (phase);
            double s = 0;
            for (int k = 1; k * f0 < 5000.0 && k <= 40; ++k)
            {
                const double fk = k * f0;
                const double formant = 1.0 + 1.5 * std::exp (-std::pow ((fk - 700.0) / 250.0, 2.0));
                s += std::sin (2 * juce::MathConstants<double>::pi * phase * k) * formant / std::pow ((double) k, 1.3);
            }
            out[i] = (float) (0.18 * amp * s);
        }
        out[i] += noiseGain * noise (rng);
    }
    return buf;
}

juce::String names (const std::vector<SungNote>& v)
{
    juce::String s;
    for (auto& n : v) s << noteNameOct (n.midi, true, false) << "(" << juce::String (n.start, 2) << ") ";
    return s;
}

void checkMelody (const juce::String& label, const std::vector<HumNote>& notes, const HumStyle& st,
                  std::vector<int> expected = {}, float onsetTol = 0.06f)
{
    if (expected.empty()) for (auto& n : notes) expected.push_back (n.midi);
    auto audio = synthHum (notes, st);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto track = trackPitch (audio, st.sr);
    auto tr = transcribe (track);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;

    bool ok = tr.notes.size() == expected.size();
    for (size_t i = 0; ok && i < expected.size(); ++i)
        ok = tr.notes[i].midi == expected[i];
    if (ok && expected.size() == notes.size())
        for (size_t i = 0; i < notes.size(); ++i)
            if (std::abs (tr.notes[i].start - notes[i].start) > onsetTol)
            {
                ok = false;
                std::cout << "   inicio " << i << ": " << tr.notes[i].start << " (esperado " << notes[i].start << ")\n";
            }
    std::cout << (ok ? "ok    " : "MAL   ") << label.paddedRight (' ', 34) << tr.notes.size() << " notas, afinacion "
              << juce::String (tr.tuningCents, 1) << " c, " << juce::String (ms, 0) << " ms\n";
    if (! ok)
    {
        juce::String exp;
        for (int m : expected) exp << noteNameOct (m, true, false) << " ";
        std::cout << "   esperado: " << exp << "\n   obtenido: " << names (tr.notes) << "\n";
    }
    expect (ok, label);
}

void analysisTests()
{
    std::cout << "== Notas\n";
    HumStyle st;
    st.detuneCents = 27;
    checkMelody ("menor, voz media, ligado", {
        { 57, 0.30, 0.50, true }, { 60, 0.80, 0.40 }, { 59, 1.20, 0.30 }, { 57, 1.50, 0.70 },
        { 52, 2.40, 0.45, true }, { 55, 2.85, 0.35 }, { 57, 3.20, 0.90 } }, st);

    HumStyle hi; hi.detuneCents = -18; hi.sr = 44100; hi.vibratoCents = 25; hi.seed = 7;
    std::vector<HumNote> fast;
    const int seq[] = { 72, 74, 76, 77, 79, 77, 76, 74, 72, 79, 84, 79 };
    for (int k = 0; k < 12; ++k) fast.push_back ({ seq[k], 0.2 + k * 0.17, 0.13 });
    checkMelody ("aguda, rapida, picada", fast, hi);

    HumStyle lo; lo.detuneCents = 10; lo.seed = 3;
    checkMelody ("grave (hombre), notas largas", {
        { 40, 0.2, 1.0 }, { 43, 1.3, 1.0, true }, { 45, 2.4, 1.2 }, { 48, 3.7, 0.9 } }, lo);

    HumStyle rep; rep.vibratoCents = 15; rep.seed = 11;
    checkMelody ("misma nota repetida con huecos", {
        { 64, 0.2, 0.25 }, { 64, 0.55, 0.25 }, { 64, 0.90, 0.25 }, { 67, 1.25, 0.6 } }, rep);

    HumStyle dip; dip.vibratoCents = 10; dip.dipAt = 0.95f; dip.seed = 5;
    checkMelody ("misma nota re-articulada", { { 62, 0.2, 1.5 } }, dip, { 62, 62 });

    HumStyle vib; vib.vibratoCents = 60; vib.seed = 13;
    checkMelody ("un tarareo largo con mucho vibrato", { { 55, 0.3, 3.0, true } }, vib);

    HumStyle quiet; quiet.noiseDb = -32; quiet.seed = 17;
    checkMelody ("con ruido de fondo", { { 65, 0.3, 0.6 }, { 69, 0.9, 0.6 }, { 72, 1.5, 0.8 }, { 70, 2.4, 0.5 } }, quiet);

    // melodías al azar (ligadas y picadas, con entradas desde abajo, vibrato y desafinación distintos):
    // F de notas (misma nota, inicio a menos de 70 ms)
    {
        int refTotal = 0, detTotal = 0, matched = 0;
        double secs = 0, ms = 0;
        for (unsigned seed = 1; seed <= 24; ++seed)
        {
            std::mt19937 rng (seed * 7919u);
            std::uniform_real_distribution<float> u (0.0f, 1.0f);
            HumStyle s;
            s.seed = seed;
            s.sr = seed % 3 == 0 ? 44100 : 48000;
            s.detuneCents = (u (rng) - 0.5f) * 80.0f;
            s.vibratoCents = 10.0f + 40.0f * u (rng);
            s.noiseDb = -55.0f + 20.0f * u (rng);
            const int base = 45 + (int) (u (rng) * 30.0f);
            std::vector<HumNote> mel;
            double t = 0.3;
            int note = base;
            for (int k = 0; k < 24; ++k)
            {
                const int steps[] = { -5, -4, -3, -2, -2, -1, -1, 0, 1, 1, 2, 2, 3, 4, 5, 7 };
                int next = note + steps[(int) (u (rng) * 16.0f) % 16];
                if (k > 0 && next == note && u (rng) < 0.7f) next += 2;
                note = juce::jlimit (base - 7, base + 9, next);
                const double dur = 0.16 + 0.6 * u (rng) * u (rng) + 0.1;
                mel.push_back ({ note, t, dur, u (rng) < 0.3f, 0.6f + 0.4f * u (rng) });
                const bool legato = u (rng) < 0.5f && mel.back().midi != note + 100;
                t += dur + (legato ? 0.0 : 0.06 + 0.2 * u (rng));
            }
            // dos notas iguales seguidas y ligadas no se pueden distinguir: se separan
            for (size_t k = 1; k < mel.size(); ++k)
                if (mel[k].midi == mel[k - 1].midi && std::abs (mel[k - 1].start + mel[k - 1].dur - mel[k].start) < 1e-6)
                    for (size_t j = k; j < mel.size(); ++j) mel[j].start += 0.08;

            const auto audio = synthHum (mel, s);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto track = trackPitch (audio, s.sr);
            const auto tr = transcribe (track);
            ms += juce::Time::getMillisecondCounterHiRes() - t0;
            secs += audio.getNumSamples() / s.sr;
            std::vector<bool> used (tr.notes.size(), false);
            int m = 0;
            for (auto& r : mel)
                for (size_t k = 0; k < tr.notes.size(); ++k)
                    if (! used[k] && tr.notes[k].midi == r.midi && std::abs (tr.notes[k].start - r.start) < 0.07)
                    {
                        used[k] = true;
                        ++m;
                        break;
                    }
            if (m < (int) mel.size() || tr.notes.size() != mel.size())
            {
                std::cout << "   azar " << seed << ": " << m << "/" << mel.size() << " (detectadas " << tr.notes.size() << ") sobran:";
                for (size_t k = 0; k < tr.notes.size(); ++k)
                    if (! used[k])
                        std::cout << " " << noteNameOct (tr.notes[k].midi, true, false) << "@" << juce::String (tr.notes[k].start, 2)
                                  << "-" << juce::String (tr.notes[k].end, 2) << " conf " << juce::String (tr.notes[k].confidence, 2);
                std::cout << "\n";
                if (juce::SystemStats::getEnvironmentVariable ("HUM_DEBUG", {}).isNotEmpty())
                {
                    for (auto& r : mel) std::cout << "      ref " << noteNameOct (r.midi, true, false) << " " << r.start << "-" << r.start + r.dur << (r.scoop ? " scoop" : "") << "\n";
                    for (auto& d : tr.notes) std::cout << "      det " << noteNameOct (d.midi, true, false) << " " << d.start << "-" << d.end << "\n";
                }
            }
            refTotal += (int) mel.size();
            detTotal += (int) tr.notes.size();
            matched += m;
        }
        const float prec = (float) matched / (float) juce::jmax (1, detTotal), rec = (float) matched / (float) refTotal;
        const float f = 2 * prec * rec / juce::jmax (1e-6f, prec + rec);
        std::cout << (f >= 0.95f ? "ok    " : "MAL   ") << "24 melodias al azar: F = " << juce::String (f, 3) << " (precision "
                  << juce::String (prec, 3) << ", cobertura " << juce::String (rec, 3) << "), " << juce::String (ms / secs, 1)
                  << " ms por segundo de audio\n";
        expect (f >= 0.95f, "melodias al azar");
    }

    // silencio / solo ruido
    {
        juce::AudioBuffer<float> b (1, 48000 * 2);
        std::mt19937 rng (5);
        std::normal_distribution<float> nz (0.0f, 0.003f);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, nz (rng));
        auto tr = transcribe (trackPitch (b, 48000));
        std::cout << (tr.notes.empty() ? "ok    " : "MAL   ") << "solo ruido: " << tr.notes.size() << " notas\n";
        expect (tr.notes.empty(), "solo ruido da notas");
    }

    // afinación general
    for (float det : { -40.0f, -15.0f, 22.0f, 45.0f })
    {
        HumStyle s; s.detuneCents = det; s.seed = 21;
        auto tr = transcribe (trackPitch (synthHum ({ { 60, 0.2, 0.6 }, { 64, 0.8, 0.6 }, { 67, 1.4, 0.8 } }, s), s.sr));
        const bool ok = std::abs (tr.tuningCents - det) < 8.0f && tr.notes.size() == 3 && tr.notes[0].midi == 60;
        std::cout << (ok ? "ok    " : "MAL   ") << "desafinado " << det << " c -> " << juce::String (tr.tuningCents, 1) << " c\n";
        expect (ok, "afinacion " + juce::String (det));
    }
}

std::vector<SungNote> notesOf (std::initializer_list<int> midis, double each = 0.4)
{
    std::vector<SungNote> v;
    double t = 0;
    for (int m : midis) { SungNote n; n.midi = m; n.start = t; n.end = t + each; t += each; v.push_back (n); }
    return v;
}

void keyTests()
{
    std::cout << "\n== Tonalidad\n";
    struct Case { const char* label; std::vector<SungNote> notes; Key expected; float minorPrior; };
    std::vector<Case> cases = {
        { "DO mayor", notesOf ({ 60, 62, 64, 65, 67, 65, 64, 62, 64, 67, 72, 71, 67, 65, 64, 62, 60 }), { 0, Mode::major }, 0.5f },
        { "LA menor con SOL#", notesOf ({ 69, 72, 76, 74, 72, 71, 68, 69, 64, 72, 71, 69 }), { 9, Mode::minor }, 0.5f },
        { "SOL mayor", notesOf ({ 67, 71, 74, 72, 71, 69, 66, 67, 62, 66, 69, 67 }), { 7, Mode::major }, 0.5f },
        { "MI menor", notesOf ({ 64, 67, 71, 69, 67, 66, 63, 64, 59, 67, 66, 64 }), { 4, Mode::minor }, 0.5f },
        { "SIb mayor", notesOf ({ 70, 74, 77, 75, 74, 72, 69, 70, 65, 72, 74, 70 }), { 10, Mode::major }, 0.5f },
        { "FA# menor", notesOf ({ 66, 69, 73, 71, 69, 68, 65, 66, 61, 69, 68, 66 }), { 6, Mode::minor }, 0.5f },
        { "RE dorico (SI natural)", notesOf ({ 62, 65, 69, 71, 69, 67, 65, 71, 72, 71, 69, 65, 64, 62, 71, 69, 62 }), { 2, Mode::dorian }, 0.5f },
        { "SOL mixolidio (FA natural)", notesOf ({ 67, 71, 74, 77, 74, 72, 71, 65, 67, 77, 76, 74, 65, 67 }), { 7, Mode::mixolydian }, 0.5f },
    };
    for (auto& c : cases)
    {
        auto r = findKey (c.notes, c.minorPrior, true);
        const bool ok = r.key == c.expected;
        std::cout << (ok ? "ok    " : "MAL   ") << juce::String (c.label).paddedRight (' ', 28) << keyName (r.key, false)
                  << " (" << juce::roundToInt (r.confidence * 100) << "%)";
        if (! ok) std::cout << "   2a: " << keyName (r.ranking[1].key, false);
        std::cout << "\n";
        expect (ok, c.label);
    }
    // sin modos: el dórico queda como menor
    auto r = findKey (cases[6].notes, 0.5f, false);
    expect (r.key == Key { 2, Mode::minor }, "sin modos, RE dorico deberia ser RE menor");

    // de punta a punta: tarareo → notas → tonalidad
    HumStyle st; st.detuneCents = 33; st.seed = 9;
    std::vector<HumNote> mel;
    const int m[] = { 57, 60, 64, 62, 60, 59, 56, 57, 52, 60, 59, 57 };
    for (int k = 0; k < 12; ++k) mel.push_back ({ m[k], 0.2 + k * 0.35, 0.3, k % 4 == 0 });
    auto tr = transcribe (trackPitch (synthHum (mel, st), st.sr));
    auto kr = findKey (tr.notes, 0.6f);
    std::cout << (kr.key == Key { 9, Mode::minor } ? "ok    " : "MAL   ") << "tarareo en LA menor -> " << keyName (kr.key, false) << "\n";
    expect (kr.key == Key { 9, Mode::minor }, "tarareo en LA menor");
}

int transcribeFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr) { std::cout << "no se puede leer " << f.getFullPathName() << "\n"; return 1; }
    juce::AudioBuffer<float> b ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto track = trackPitch (b, rd->sampleRate);
    auto tr = transcribe (track);
    auto key = findKey (tr.notes);
    std::cout << f.getFileName() << ": " << tr.notes.size() << " notas, afinacion " << tr.tuningCents << " c, "
              << keyName (key.key, false) << " (" << juce::roundToInt (key.confidence * 100) << "%), "
              << juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) << " ms\n";
    for (auto& n : tr.notes)
        std::cout << "  " << juce::String (n.start, 2).paddedLeft (' ', 7) << " - " << juce::String (n.end, 2).paddedLeft (' ', 7) << "  "
                  << noteNameOct (n.midi, false, false).paddedRight (' ', 6) << juce::String (n.cents, 0).paddedLeft (' ', 4) << " c  conf "
                  << juce::String (n.confidence, 2) << "  vel " << juce::String (n.velocity, 2) << "\n";
    return 0;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc > 1) return transcribeFile (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    analysisTests();
    keyTests();
    std::cout << "\n" << (failures == 0 ? juce::String ("OK") : juce::String (failures) + " fallas") << "\n";
    return failures == 0 ? 0 : 1;
}
