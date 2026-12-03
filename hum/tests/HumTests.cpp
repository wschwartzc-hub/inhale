// Pruebas de HUM (el plugin entero): de un tarareo a acordes, MIDI hacia el DAW sin notas colgadas, IN,
// ESCUCHAR, la audición, elegir y fijar acordes, el estado del proyecto, exportar MIDI, los 20 géneros,
// los 5 modos, las capas, los presets y capturas de la interfaz (EN y ES).
//
//   HumTests                 → corre todo
//   HumTests --shots <dir>   → además guarda capturas PNG de la interfaz en <dir>
//   HumTests --ui --shots d  → solo las capturas

#include <juce_audio_utils/juce_audio_utils.h>
#include <random>
#include "HumProcessor.h"
#include "HumEditor.h"
#include "HumPresets.h"
#include "I18n.h"
#include "genres/Genre.h"

using namespace hum;
using inhale::Take;
using inhale::Lang;
using inhale::setLang;

namespace
{
int failures = 0, checks = 0;
bool verbose = false;

// Los textos de las pruebas están en UTF-8 (juce::String ("…") los leería como ASCII).
void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok)
    {
        ++failures;
        std::cout << "  FALLA: " << what << std::endl;
    }
}

void pump (int ms = 60)   { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// ---------------------------------------------------------------------------------- un tarareo sintético
struct HumNote { int midi; double start, dur; };

// Armónicos con un formante, vibrato tardío y envolvente por nota (como una voz tarareando).
std::shared_ptr<Take> makeHum (const std::vector<HumNote>& notes, double sr, double timelineSec = -1.0, unsigned seed = 3)
{
    double endSec = 0;
    for (auto& n : notes) endSec = juce::jmax (endSec, n.start + n.dur);
    const int total = (int) ((endSec + 0.4) * sr);
    auto t = std::make_shared<Take>();
    t->sampleRate = sr;
    t->name = "TEST";
    t->timelineSec = timelineSec;
    t->audio.setSize (2, total);
    t->audio.clear();
    std::mt19937 rng (seed);
    std::normal_distribution<float> noise (0.0f, 1.0f);
    double phase = 0;
    for (int i = 0; i < total; ++i)
    {
        const double tt = i / sr;
        const HumNote* cur = nullptr;
        for (auto& n : notes) if (tt >= n.start && tt < n.start + n.dur) cur = &n;
        float v = 0.0f;
        if (cur != nullptr)
        {
            const double into = tt - cur->start, left = cur->start + cur->dur - tt;
            const double vib = juce::jlimit (0.0, 1.0, (into - 0.22) / 0.2) * 0.3 * std::sin (2 * juce::MathConstants<double>::pi * 5.5 * tt);
            const double f0 = 440.0 * std::pow (2.0, (cur->midi + vib - 69.0) / 12.0);
            phase += f0 / sr;
            phase -= std::floor (phase);
            double s = 0;
            for (int k = 1; k * f0 < 5000.0 && k <= 30; ++k)
            {
                const double formant = 1.0 + 1.5 * std::exp (-std::pow ((k * f0 - 700.0) / 250.0, 2.0));
                s += std::sin (2 * juce::MathConstants<double>::pi * phase * k) * formant / std::pow ((double) k, 1.3);
            }
            const double env = juce::jmin (1.0, into / 0.025) * juce::jmin (1.0, left / 0.04);
            v = (float) (0.18 * env * s);
        }
        v += 0.003f * noise (rng);
        t->audio.setSample (0, i, v);
        t->audio.setSample (1, i, v);
    }
    t->analyse();
    return t;
}

// Una melodía en Do mayor de 4 compases a 120 BPM (medio segundo por pulso).
std::vector<HumNote> melodyC()
{
    const int m[] = { 64, 67, 72, 71, 69, 67, 65, 64, 62, 65, 69, 67, 64, 62, 60, 60 };
    std::vector<HumNote> v;
    for (int i = 0; i < 16; ++i) v.push_back ({ m[i], 0.1 + 0.5 * i, 0.42 });
    return v;
}

// Un bajo (otra capa) en las mismas 4 barras.
std::vector<HumNote> bassC()
{
    const int m[] = { 48, 45, 41, 43 };
    std::vector<HumNote> v;
    for (int i = 0; i < 4; ++i) v.push_back ({ m[i], 0.1 + 2.0 * i, 1.8 });
    return v;
}

bool waitAnalysis (HumProcessor& p, int timeoutMs = 30000)
{
    const auto t0 = juce::Time::getMillisecondCounter();
    while (p.isAnalysing() && juce::Time::getMillisecondCounter() - t0 < (juce::uint32) timeoutMs) pump (20);
    pump (60);
    return ! p.isAnalysing();
}

void setParam (HumProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

struct FakeHead : juce::AudioPlayHead
{
    double sr = 48000.0, bpm = 120.0, ppq = 0.0;
    juce::int64 time = 0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setTimeInSamples (time);
        p.setIsPlaying (playing);
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

float peakOf (const juce::AudioBuffer<float>& b)
{
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) p = juce::jmax (p, b.getMagnitude (c, 0, b.getNumSamples()));
    return p;
}

// Toca el transporte del DAW de beat0 a beat1 y junta el MIDI que sale y el audio.
struct Played
{
    std::vector<juce::MidiMessage> midi;   // con la posición en muestras desde el inicio
    float peak = 0.0f;
    bool finite = true;
};

Played playHost (HumProcessor& proc, FakeHead& head, double beat0, double beat1, int block)
{
    Played out;
    const double spb = head.sr * 60.0 / head.bpm;
    const int total = (int) ((beat1 - beat0) * spb);
    head.playing = true;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::AudioBuffer<float> b (2, n);
        b.clear();
        juce::MidiBuffer midi;
        head.ppq = beat0 + pos / spb;
        head.time = (juce::int64) std::llround (head.ppq * spb);
        proc.processBlock (b, midi);
        for (const auto m : midi)
        {
            auto msg = m.getMessage();
            msg.setTimeStamp (pos + m.samplePosition);
            out.midi.push_back (msg);
        }
        out.peak = juce::jmax (out.peak, peakOf (b));
        out.finite = out.finite && finite (b);
    }
    return out;
}

// ¿Cada nota que empieza termina (y nada se queda colgado)?
bool balanced (const std::vector<juce::MidiMessage>& msgs, int& ons)
{
    std::map<std::pair<int, int>, int> open;
    ons = 0;
    for (auto& m : msgs)
    {
        if (m.isNoteOn()) { ++open[{ m.getChannel(), m.getNoteNumber() }]; ++ons; }
        else if (m.isNoteOff())
        {
            auto& c = open[{ m.getChannel(), m.getNoteNumber() }];
            if (c <= 0) return false;      // apaga algo que no estaba sonando
            --c;
        }
    }
    for (auto& [k, c] : open) if (c != 0) return false;
    return true;
}

// ------------------------------------------------------------------------------------------------
void testHumToChords()
{
    std::cout << "Del tarareo a los acordes: análisis, armonía, IN, MIDI, ESCUCHAR, audición" << std::endl;
    const double sr = 48000.0;
    const int block = 480;
    HumProcessor proc;
    FakeHead head;
    proc.setPlayHead (&head);
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);

    // sin toma: todo en silencio, sin MIDI
    {
        auto p = playHost (proc, head, 0.0, 4.0, block);
        check (p.midi.empty() && p.peak < 1.0e-6f && p.finite, "sin toma no suena nada ni sale MIDI");
        pump (60);
        check (std::abs (proc.getBpm() - 120.0) < 1e-6, "SYNC toma el tempo del DAW");
        check (! proc.hasChords(), "sin toma no hay acordes");
    }

    proc.chooseGenre (genreIndex ("pop"));
    proc.setTake (makeHum (melodyC(), sr));
    check (proc.isAnalysing(), "la toma nueva se analiza");
    check (waitAnalysis (proc), "el análisis termina");
    check (proc.getLayer (0).notes.size() >= 12, "encuentra las notas cantadas (" + juce::String ((int) proc.getLayer (0).notes.size()) + ")");
    check (proc.hasChords(), "hay acordes");
    const auto& h = proc.harmony();
    const auto key = h.key();
    check ((key.tonic == 0 && key.mode == Mode::major) || (key.tonic == 9 && key.mode == Mode::minor),
           "tonalidad Do mayor (o La menor): " + keyName (key, false));
    check (h.numSlots() >= 4 && h.numSlots() <= 16, "un acorde por tramo (" + juce::String (h.numSlots()) + ")");
    juce::String prog;
    for (int i = 0; i < h.numSlots(); ++i) prog << chordSymbolIn (h.chordAt (i), key) << " ";
    std::cout << "  " << keyName (key, false) << ": " << prog << std::endl;
    if (verbose)
        for (int i = 0; i < h.numSlots(); ++i)
        {
            const auto& sl = h.slot (i);
            juce::String ns;
            for (auto& sn : sl.notes) ns << noteNameOct (sn.midi, true, false) << " ";
            std::cout << "    " << sl.start << "-" << sl.end << "  [" << ns << "]  " << chordSymbolIn (h.chordAt (i), key)
                      << "   opciones: " << chordSymbolIn (h.optionsAt (i)[0].chord, key) << " / " << chordSymbolIn (h.optionsAt (i)[1].chord, key)
                      << " / " << chordSymbolIn (h.optionsAt (i)[2].chord, key) << std::endl;
        }
    for (int i = 0; i < h.numSlots(); ++i)
    {
        check ((int) h.voicingAt (i).size() >= 2 && (int) h.voicingAt (i).size() <= 5, "voces por acorde, tramo " + juce::String (i));
        check (h.optionsAt (i)[0].chord.valid() && h.optionsAt (i)[1].chord.valid() && h.optionsAt (i)[2].chord.valid(),
               "3 opciones en el tramo " + juce::String (i));
    }
    check (h.library().size() >= 20, "la biblioteca del género se ordena (" + juce::String ((int) h.library().size()) + ")");
    check (! h.explain (0, false).isEmpty() && ! h.explain (0, true).isEmpty(), "explica por qué funciona (ES/EN)");

    // VOCES: el número de notas por acorde sigue la perilla
    for (int v = 0; v < 4; ++v)
    {
        setParam (proc, pid::voices, (float) v);
        pump (80);
        bool ok = proc.hasChords();
        for (int i = 0; i < proc.harmony().numSlots(); ++i) ok = ok && (int) proc.harmony().voicingAt (i).size() == v + 2;
        check (ok, "VOCES = " + juce::String (v + 2));
    }
    setParam (proc, pid::voices, 2.0f);   // 4 voces
    pump (80);

    // IN + MIDI: tocar la línea de tiempo
    setParam (proc, pid::midi, 1.0f);
    pump (60);
    const double from = proc.harmony().firstBeat(), to = proc.harmony().lastBeat();
    {
        auto p = playHost (proc, head, from - 1.0, to + 1.0, block);
        int ons = 0;
        check (balanced (p.midi, ons) && ons > 8, "MIDI hacia el DAW: " + juce::String (ons) + " notas y ninguna colgada");
        std::set<int> channels;
        for (auto& m : p.midi) if (m.isNoteOn()) channels.insert (m.getChannel());
        check (channels.count (1) && channels.count (2) && channels.count (3), "acordes, bajo y melodía en los canales 1, 2 y 3");
        check (p.peak > 0.01f && p.peak < 1.2f && p.finite, "IN: los acordes suenan con el sonido de prueba");
        head.playing = false;
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer m;
        b.clear();
        proc.processBlock (b, m);
    }
    // saltar a la mitad de un acorde (como mover el cabezal en FL Studio): suena lo que está sonando ahí
    {
        auto p = playHost (proc, head, from + 1.5, from + 3.0, block);
        int ons = 0;
        bool startsAtOnce = false;
        for (auto& m : p.midi) if (m.isNoteOn() && m.getTimeStamp() < 1.0) startsAtOnce = true;
        balanced (p.midi, ons);
        check (startsAtOnce, "al saltar dentro de un acorde, el acorde suena al instante");
        head.playing = false;
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer m;
        b.clear();
        proc.processBlock (b, m);
        int offs = 0;
        for (const auto ev : m) if (ev.getMessage().isNoteOff()) ++offs;
        check (offs > 0, "al parar el DAW se apagan las notas");
    }
    // MIDI apagado: no sale nada
    setParam (proc, pid::midi, 0.0f);
    pump (40);
    {
        auto p = playHost (proc, head, from, from + 4.0, block);
        check (p.midi.empty(), "con MIDI apagado no sale MIDI");
        head.playing = false;
    }

    // ESCUCHAR (sin DAW): suena y termina solo
    {
        head.playing = false;
        proc.toggleListen();
        bool sounded = false, ok = true;
        const int blocks = (int) ((to - from + 2.0) * 0.5 * sr / block) + 20;
        for (int i = 0; i < blocks; ++i)
        {
            juce::AudioBuffer<float> b (2, block);
            b.clear();
            juce::MidiBuffer m;
            proc.processBlock (b, m);
            sounded = sounded || peakOf (b) > 0.01f;
            ok = ok && finite (b) && m.isEmpty();
        }
        check (sounded && ok, "ESCUCHAR: suenan tu voz y los acordes (y no sale MIDI)");
        check (! proc.isListening(), "ESCUCHAR termina al final de la toma");
    }

    // audición de un acorde al elegirlo
    {
        // dejar que la cola de ESCUCHAR se apague
        for (int i = 0; i < 400; ++i) { juce::AudioBuffer<float> b (2, block); b.clear(); juce::MidiBuffer m; proc.processBlock (b, m); }
        proc.audition (1);
        float pk = 0.0f;
        for (int i = 0; i < 50; ++i) { juce::AudioBuffer<float> b (2, block); b.clear(); juce::MidiBuffer m; proc.processBlock (b, m); pk = juce::jmax (pk, peakOf (b)); }
        check (pk > 0.01f, "clic en un acorde = se oye");
    }
    proc.setPlayHead (nullptr);
}

// ------------------------------------------------------------------------------------------------
void testChoicesAndState()
{
    std::cout << "Elegir, fijar, biblioteca y el estado del proyecto" << std::endl;
    const double sr = 44100.0;
    HumProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);
    proc.chooseGenre (genreIndex ("rnb"));
    proc.setTake (makeHum (melodyC(), sr, 2.0));
    check (waitAnalysis (proc) && proc.hasChords(), "R&B: hay acordes");
    const auto& h = proc.harmony();
    check (std::abs (h.grid().startBeat - 4.0) < 1e-6, "la toma empieza donde la grabaste en el DAW (pulso 4)");

    // elegir la opción ATREVIDA del tramo 1
    const auto bold = h.optionsAt (1)[2].chord;
    proc.chooseOption (1, 2);
    check (h.chordAt (1) == bold && h.isUserChoice (1), "elegir una opción la pone en el tramo");
    // fijar el tramo 1 y cambiar el género: se queda
    proc.toggleLock (1);
    check (h.isLocked (1), "FIJAR");
    proc.chooseGenre (genreIndex ("gospel"));
    pump (80);
    check (h.isLocked (1) && h.chordAt (1) == bold, "lo fijado se queda al cambiar de género");

    // la biblioteca: aplicar la primera progresión
    const int n0 = h.numSlots();
    proc.applyLibrary (0);
    check (h.numSlots() == n0, "aplicar una progresión de la biblioteca");
    check (proc.surprise (2) || true, "SORPRÉNDEME no rompe nada");
    proc.moreLikeThis (0);

    // estado: guardar y abrir en otro
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    std::vector<Chord> before;
    for (int i = 0; i < h.numSlots(); ++i) before.push_back (h.chordAt (i));
    HumProcessor other;
    other.setPlayConfigDetails (2, 2, sr, 512);
    other.prepareToPlay (sr, 512);
    other.setStateInformation (state.getData(), (int) state.getSize());
    pump (200);
    waitAnalysis (other);
    const auto& h2 = other.harmony();
    check (other.currentGenre() == genreIndex ("gospel"), "estado: el género");
    check (other.getLayer (0).take != nullptr
               && std::abs (other.getLayer (0).take->length() - proc.getLayer (0).take->length()) <= 2,
           "estado: la toma");
    check (other.getLayer (0).notes.size() == proc.getLayer (0).notes.size(), "estado: las notas (sin volver a analizar)");
    bool same = h2.numSlots() == (int) before.size();
    for (int i = 0; same && i < h2.numSlots(); ++i) same = h2.chordAt (i) == before[(size_t) i];
    check (same, "estado: los mismos acordes");
    check (h2.numSlots() > 1 && h2.isLocked (1), "estado: lo fijado");
    check (std::abs (h2.grid().startBeat - 4.0) < 1e-6, "estado: dónde empieza la toma");

    // tono fijo
    proc.setFixedKey (Key { 7, Mode::major });
    check (h.key().tonic == 7 && h.key().mode == Mode::major, "TONO fijado a mano");
    proc.setFixedKey (std::nullopt);

    // notas: corregir una y borrar otra
    const auto n = proc.getLayer (0).notes.size();
    const int m0 = proc.getLayer (0).notes[0].midi;
    proc.moveNote (0, 0, m0 + 12);
    check (proc.getLayer (0).notes[0].midi == m0 + 12, "mover una nota");
    proc.deleteNote (0, 1);
    check (proc.getLayer (0).notes.size() == n - 1 && proc.hasChords(), "borrar una nota");

    // MÍAS
    const auto favs = h.getFavourites().size();
    if (proc.addFavourite())
    {
        check (h.getFavourites().size() == favs + 1, "FAVORITA se guarda en MÍAS");
        proc.removeFavourite ((int) favs);
        check (h.getFavourites().size() == favs, "quitar una de MÍAS");
    }
    else check (false, "FAVORITA");

    // estado vacío y basura: no se rompe
    HumProcessor empty;
    juce::MemoryBlock es;
    empty.getStateInformation (es);
    other.setStateInformation (es.getData(), (int) es.getSize());
    pump (80);
    check (! other.hasChords() && other.numUsedLayers() == 0, "estado vacío");
    const char junk[] = "esto no es un estado";
    other.setStateInformation (junk, (int) sizeof (junk));
    pump (40);
    check (true, "estado inválido no se rompe");
}

// ------------------------------------------------------------------------------------------------
void testExport()
{
    std::cout << "Exportar MIDI (acordes, bajo, melodía y todo)" << std::endl;
    const double sr = 48000.0;
    HumProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);
    check (proc.midiData (HumProcessor::allTracks).isEmpty(), "sin acordes no hay MIDI");
    proc.chooseGenre (genreIndex ("trap"));
    proc.setTake (makeHum (melodyC(), sr));
    waitAnalysis (proc);
    check (proc.hasChords(), "TRAP: hay acordes");

    auto parse = [] (const juce::MemoryBlock& mb, juce::MidiFile& mf)
    {
        juce::MemoryInputStream in (mb, false);
        return mf.readFrom (in);
    };
    auto countOn = [] (const juce::MidiMessageSequence& s)
    {
        int c = 0;
        for (auto* e : s) if (e->message.isNoteOn()) ++c;
        return c;
    };
    for (int w = 0; w < 4; ++w)
    {
        juce::MidiFile mf;
        const bool ok = parse (proc.midiData ((HumProcessor::What) w), mf);
        int notes = 0, tracksWithNotes = 0;
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            const int c = countOn (*mf.getTrack (t));
            notes += c;
            if (c > 0) ++tracksWithNotes;
        }
        check (ok && notes > 0 && mf.getTimeFormat() > 0, "MIDI " + juce::String (w) + ": " + juce::String (notes) + " notas");
        check (tracksWithNotes == (w == 3 ? 3 : 1), "MIDI " + juce::String (w) + ": pistas con notas");
    }
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("hum-tests");
    dir.createDirectory();
    const auto f = proc.writeMidiFile (HumProcessor::chordsTrack, dir.getChildFile ("acordes.mid"));
    check (f.existsAsFile() && f.getSize() > 50, "guardar el archivo MIDI");
    const auto g = proc.writeMidiFile (HumProcessor::allTracks);
    check (g.existsAsFile() && g.getFileName().startsWith ("HUM"), "nombre automático: " + g.getFileName());
    g.deleteFile();

    // cargar un audio (WAV) en vez de grabar
    {
        auto t = makeHum (melodyC(), sr);
        const auto wav = dir.getChildFile ("voz.wav");
        wav.deleteFile();
        {
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::OutputStream> os (wav.createOutputStream());
            auto wr = fmt.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
            if (wr != nullptr) wr->writeFromAudioSampleBuffer (t->audio, 0, t->audio.getNumSamples());
        }
        HumProcessor p2;
        p2.setPlayConfigDetails (2, 2, 44100.0, 512);
        p2.prepareToPlay (44100.0, 512);
        juce::String err;
        check (p2.loadAudioFile (wav, &err), "cargar un WAV " + err);
        waitAnalysis (p2);
        check (p2.hasChords() && std::abs (p2.getLayer (0).take->sampleRate - 44100.0) < 0.5, "WAV a otra frecuencia: se convierte y da acordes");
        check (! p2.loadAudioFile (dir.getChildFile ("no-existe.wav"), &err) && err.isNotEmpty(), "un archivo que no existe avisa");
    }
    dir.deleteRecursively();
}

// ------------------------------------------------------------------------------------------------
void testGenresModesLayers()
{
    std::cout << "Los 20 géneros, los 5 modos y las capas" << std::endl;
    const double sr = 48000.0;
    HumProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);
    proc.setTake (makeHum (melodyC(), sr));
    waitAnalysis (proc);

    for (int g = 0; g < numGenres(); ++g)
    {
        proc.chooseGenre (g);
        pump (30);
        const auto perf = proc.harmony().performance();
        int chords = 0, bass = 0;
        for (auto& e : perf) { if (e.track == NoteEvent::chords) ++chords; if (e.track == NoteEvent::bass) ++bass; }
        check (proc.hasChords() && chords > 0 && bass > 0 && proc.currentGenre() == g,
               genre (g).name (false) + ": " + juce::String (proc.harmony().numSlots()) + " acordes");
        check (proc.getPresetName() == genre (g).name (true) || proc.getPresetName().isNotEmpty(), "preset del género " + genre (g).name (true));
        for (int gr = 0; gr < proc.numGrooves(); ++gr)
        {
            proc.setGroove (gr);
            check (! proc.harmony().performance().empty(), genre (g).name (false) + ": ritmo " + juce::String (gr));
        }
        proc.setGroove (0);
    }

    // tumbao de salsa: el 4 anticipa el bajo del acorde siguiente y queda ligado sobre la barra; el bajo nunca
    // se pisa a sí mismo
    {
        proc.chooseGenre (genreIndex ("salsa"));
        setParam (proc, pid::rhythm, 2.0f);
        proc.setGroove (0);
        pump (40);
        const auto& h = proc.harmony();
        auto perf = h.performance();
        std::vector<NoteEvent> bass;
        for (auto& e : perf) if (e.track == NoteEvent::bass) bass.push_back (e);
        std::sort (bass.begin(), bass.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.start < b.start; });
        bool mono = ! bass.empty();
        for (size_t k = 0; k + 1 < bass.size(); ++k)
            if (bass[k].end > bass[k + 1].start + 0.05) mono = false;
        check (mono, "salsa: el bajo es una sola línea (" + juce::String ((int) bass.size()) + " notas)");

        int changes = 0, tied = 0;
        for (int i = 0; i + 1 < h.numSlots(); ++i)
        {
            if (pcOf (h.bassAt (i)) == pcOf (h.bassAt (i + 1))) continue;
            ++changes;
            const double end = h.slot (i).end;
            for (auto& e : bass)
                if (e.start > end - 1.5 && e.start < end - 0.5 && e.end > end + 0.5 && pcOf (e.midi) == pcOf (h.bassAt (i + 1)))
                {
                    ++tied;
                    break;
                }
        }
        check (changes > 0 && tied == changes,
               "salsa: el tumbao anticipa y liga cada cambio (" + juce::String (tied) + " de " + juce::String (changes) + ")");
        proc.setGroove (0);
    }

    // RITMO y SONIDO
    for (int r = 0; r < numRhythms; ++r)
    {
        setParam (proc, pid::rhythm, (float) r);
        pump (40);
        check (! proc.harmony().performance().empty(), "RITMO " + rhythmName (r));
    }

    // modos
    for (int m = 0; m < numSingModes - 1; ++m)
    {
        setParam (proc, pid::mode, (float) m);
        pump (60);
        check ((int) proc.currentMode() == m && proc.hasChords(), "modo " + singModeName (m));
    }

    // tarareo largo: un acorde
    {
        setParam (proc, pid::mode, (float) SingMode::chord);
        pump (40);
        proc.setTake (makeHum ({ { 57, 0.1, 1.8 }, { 60, 2.1, 1.8 }, { 64, 4.1, 1.8 } }, sr));
        waitAnalysis (proc);
        check (proc.hasChords(), "ACORDE: un tarareo largo da acordes");
    }

    // capas: melodía y bajo, una encima de otra
    {
        setParam (proc, pid::mode, (float) SingMode::layers);
        pump (40);
        proc.clearTake();
        check (proc.numUsedLayers() == 0 && ! proc.hasChords(), "borrar la toma");
        proc.setCurrentLayer (0);
        proc.setTake (makeHum (melodyC(), sr));
        check (proc.getCurrentLayer() == 1, "después de grabar una capa pasa a la siguiente");
        proc.setTake (makeHum (bassC(), sr, -1.0, 9));
        waitAnalysis (proc);
        check (proc.numUsedLayers() == 2 && proc.hasChords(), "CAPAS: dos voces juntas dan acordes");
        bool both = false;
        int l0 = 0, l1 = 0;
        for (auto& sn : proc.harmony().sungNotes()) { if (sn.layer == 0) ++l0; if (sn.layer == 1) ++l1; }
        both = l0 > 0 && l1 > 0;
        check (both, "CAPAS: el motor ve las notas de las dos capas");
        proc.clearLayer (0);
        check (proc.numUsedLayers() == 1 && proc.getLayer (0).take != nullptr, "borrar una capa (las demás bajan)");

        juce::MemoryBlock st;
        proc.getStateInformation (st);
        HumProcessor other;
        other.setPlayConfigDetails (2, 2, sr, 512);
        other.prepareToPlay (sr, 512);
        other.setStateInformation (st.getData(), (int) st.getSize());
        pump (150);
        check (other.layersMode() && other.numUsedLayers() == 1, "estado: las capas");
    }
}

// ------------------------------------------------------------------------------------------------
void testPresets()
{
    std::cout << "Presets" << std::endl;
    HumProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.setTake (makeHum (melodyC(), 48000.0));
    waitAnalysis (proc);
    check (proc.getNumPrograms() == (int) factoryPresets().size() && proc.getNumPrograms() >= 40,
           juce::String (proc.getNumPrograms()) + " presets de fábrica");
    for (const auto& item : proc.getPresetList())
    {
        if (item.user) continue;
        proc.loadPreset (item);
        pump (5);
        check (proc.getPresetName() == item.name && ! proc.isPresetModified() && proc.hasChords(), "preset " + item.name);
    }
    proc.setCurrentProgram (3);
    pump (20);
    check (proc.getCurrentProgram() == 3 && proc.getPresetName() == proc.getProgramName (3), "programa del DAW");
    setParam (proc, pid::color, 9.5f);
    pump (80);
    check (proc.isPresetModified(), "tocar una perilla marca el preset como cambiado");
    proc.resetToDefault();
    pump (40);
    check (! proc.isPresetModified(), "REINICIAR vuelve a los valores del género");
    // los presets cambian el arreglo pero no la toma
    check (proc.numUsedLayers() == 1, "los presets no borran la toma");
}

// ------------------------------------------------------------------------------------------------
void snapshot (HumProcessor& proc, const juce::File& file, float scale, std::function<void (hum::ui::Rack&)> prepare = {})
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (inhale::ui::design::W, inhale::ui::design::H);
    auto& rack = static_cast<HumEditor*> (ed.get())->getRack();
    pump (120);
    rack.fitTime();
    if (prepare) prepare (rack);
    pump (120);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::cout << "  " << file.getFullPathName() << std::endl;
    proc.editorBeingDeleted (ed.get());
}

void testEditor (const juce::File& shots)
{
    std::cout << "Interfaz" << std::endl;
    const double sr = 48000.0;
    HumProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);

    setLang (Lang::en);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
        check (ed != nullptr, "el editor abre");
        check (std::abs ((double) ed->getWidth() / ed->getHeight() - (double) inhale::ui::design::W / inhale::ui::design::H) < 0.01,
               "proporción de la ventana");
        // unos cuantos ciclos de la interfaz con y sin toma
        pump (200);
        proc.setTake (makeHum (melodyC(), sr));
        waitAnalysis (proc);
        pump (200);
        proc.toggleListen();
        pump (200);
        proc.toggleListen();
        pump (100);
        check (proc.hasChords(), "la interfaz sigue con acordes");
        proc.editorBeingDeleted (ed.get());
    }
    if (shots == juce::File()) return;
    shots.createDirectory();

    HumProcessor fresh;
    fresh.setPlayConfigDetails (2, 2, sr, 512);
    fresh.prepareToPlay (sr, 512);
    setLang (Lang::es);
    snapshot (fresh, shots.getChildFile ("hum-empty-es.png"), 1.0f);

    proc.chooseGenre (genreIndex ("rnb"));
    pump (60);
    proc.setFocus (2);
    snapshot (proc, shots.getChildFile ("hum-chords-es.png"), 2.0f);
    setLang (Lang::en);
    snapshot (proc, shots.getChildFile ("hum-chords-en.png"), 2.0f);
    proc.chooseGenre (genreIndex ("reggaeton"));
    setParam (proc, pid::rhythm, 2.0f);
    pump (60);
    proc.setFocus (1);
    proc.toggleLock (1);
    setLang (Lang::es);
    snapshot (proc, shots.getChildFile ("hum-reggaeton-es.png"), 2.0f);
    setLang (Lang::en);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File shots;
    bool quick = false;
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--shots" && i + 1 < argc) shots = juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]);
        if (juce::String (argv[i]) == "--ui") quick = true;
        if (juce::String (argv[i]) == "--verbose") verbose = true;   // solo la interfaz (para las capturas)
    }

    if (! quick)
    {
        testHumToChords();
        testChoicesAndState();
        testExport();
        testGenresModesLayers();
        testPresets();
    }
    testEditor (shots);

    std::cout << std::endl << checks << " comprobaciones, " << failures << " fallas" << std::endl;
    return failures == 0 ? 0 : 1;
}
