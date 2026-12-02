// Pruebas de INHALE: detección de palabras, render de todos los modos/patrones, reproducción
// en la línea de tiempo, guardado del estado y capturas de la interfaz (EN y ES).
//
//   InhaleTests                 → corre todo
//   InhaleTests --shots <dir>   → además guarda capturas PNG de la interfaz en <dir>

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "I18n.h"
#include "dsp/Take.h"
#include "dsp/Patterns.h"
#include "dsp/SwellRenderer.h"

using namespace inhale;

namespace
{
int failures = 0, checks = 0;

void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok)
    {
        ++failures;
        std::cout << "  FALLA: " << what << std::endl;
    }
}

// Una "voz" sintética: palabras con ataque rápido, sílabas y caída, separadas por silencios.
const double wordStarts[] = { 0.40, 1.05, 1.70, 2.55, 3.35, 4.45, 5.30, 6.30, 7.10 };
const double wordLens[]   = { 0.45, 0.40, 0.55, 0.45, 0.80, 0.50, 0.65, 0.50, 1.20 };

std::shared_ptr<Take> makeTake (double sr, double timelineSec = 1.0)
{
    auto t = std::make_shared<Take>();
    t->sampleRate = sr;
    t->name = "TEST";
    t->timelineSec = timelineSec;
    const int n = (int) (9.0 * sr);
    t->audio.setSize (2, n);
    t->audio.clear();
    juce::Random rnd (7);
    for (int w = 0; w < 9; ++w)
    {
        const int s0 = (int) (wordStarts[w] * sr), len = (int) (wordLens[w] * sr);
        const double f0 = 140.0 + 25.0 * w;
        double ph = 0.0;
        for (int i = 0; i < len + (int) (0.08 * sr) && s0 + i < n; ++i)
        {
            const double u = i / sr;
            const double att = juce::jmin (1.0, u / 0.012);
            const double rel = i > len ? std::exp (-(i - len) / (0.015 * sr)) : 1.0;
            const double syl = 0.55 + 0.45 * std::abs (std::sin (juce::MathConstants<double>::pi * u * 5.0));
            ph += 2.0 * juce::MathConstants<double>::pi * f0 / sr;
            const double v = (0.5 * std::sin (ph) + 0.25 * std::sin (2.0 * ph) + 0.15 * std::sin (3.0 * ph)
                              + 0.05 * (rnd.nextDouble() * 2.0 - 1.0)) * att * rel * syl * 0.7;
            t->audio.setSample (0, s0 + i, (float) v);
            t->audio.setSample (1, s0 + i, (float) v);
        }
    }
    t->analyse();
    return t;
}

double rms (const float* x, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += (double) x[i] * x[i];
    return n > 0 ? std::sqrt (s / n) : 0.0;
}

// ------------------------------------------------------------------------------------------------
void testWordDetection()
{
    std::cout << "Detección de palabras" << std::endl;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto t = makeTake (sr);
        check (t->words.size() == 9, "se esperaban 9 palabras a " + juce::String (sr) + " Hz, hay " + juce::String ((int) t->words.size()));
        for (size_t i = 0; i < t->words.size() && i < 9; ++i)
        {
            const double err = std::abs ((double) t->words[i].start / sr - wordStarts[i]);
            check (err < 0.015, "palabra " + juce::String ((int) i + 1) + " a " + juce::String (err * 1000.0, 1) + " ms del inicio real");
        }
        check (t->peaks.size() == (size_t) (t->length() / Take::peakBlock + 1), "picos para dibujar");
    }
    // silencio: ninguna palabra
    Take silent;
    silent.audio.setSize (2, 48000);
    silent.audio.clear();
    silent.analyse();
    check (silent.words.empty(), "el silencio no tiene palabras");
}

// ------------------------------------------------------------------------------------------------
void testPatterns()
{
    std::cout << "Patrones" << std::endl;
    for (int p = 0; p < numPatterns; ++p)
        for (int space = 0; space < numSpaces; ++space)
            for (double len : { 4.0, 16.0, 32.0 })
                for (bool st : { false, true })
                {
                    RhythmSettings r;
                    r.pattern = p; r.space = space; r.lengthSteps = len; r.stutter = st;
                    r.userL = 0x1111; r.userR = 0x4444;
                    const auto hits = computeHits (r);
                    if (p == patSmooth && ! st) { check (hits.empty(), "SUAVE no tiene golpes"); continue; }
                    check (! hits.empty(), "patrón " + juce::String (p) + " tiene golpes");
                    for (auto& h : hits)
                    {
                        check (h.step >= -1e-9 && h.step < len, "golpe dentro del largo (patrón " + juce::String (p) + ")");
                        if (space == spacePingPong) check (h.lane == 0 || h.lane == 1, "ping-pong alterna carriles");
                        check (h.level > 0.0f && h.level <= 1.0f, "nivel del golpe");
                    }
                }
}

// ------------------------------------------------------------------------------------------------
void testRender()
{
    std::cout << "Render de swells (modos x patrones x espacios x stutter)" << std::endl;
    auto t = makeTake (48000.0);
    int renders = 0;
    for (int m = 0; m < numModes; ++m)
        for (int p : { (int) patSmooth, (int) patTresillo, (int) patDembow, (int) patTriplet, (int) patUser })
            for (int space = 0; space < numSpaces; ++space)
                for (bool st : { false, true })
                {
                    SwellSettings s;
                    s.mode = m; s.pattern = p; s.space = space; s.stutter = st;
                    s.userL = 0x0f0f; s.userR = 0xf0f0;
                    s.lengthIndex = (m + p) % numLengths;
                    s.source = (m + space) % numSources;
                    s.pitch = st ? -7 : 0;
                    s.roll = st ? 8.0f : 5.0f;
                    const int word = 4;
                    const auto sw = renderSwell (*t, word, s);
                    ++renders;
                    const juce::String tag = modeName (m) + "/" + patternName (p) + "/" + spaceName (space) + (st ? "/stutter" : "");
                    const int L = sw.audio.getNumSamples();
                    const int expected = (int) std::llround (s.lengthSeconds() * 48000.0);
                    check (std::abs (L - expected) <= 1, tag + ": largo " + juce::String (L) + " vs " + juce::String (expected));
                    check (sw.onset == t->words[(size_t) word].start, tag + ": termina en la palabra");
                    bool finite = true;
                    float peak = 0.0f;
                    for (int c = 0; c < sw.audio.getNumChannels(); ++c)
                        for (int i = 0; i < L; ++i)
                        {
                            const float v = sw.audio.getSample (c, i);
                            finite = finite && std::isfinite (v);
                            peak = juce::jmax (peak, std::abs (v));
                        }
                    check (finite, tag + ": sin NaN/Inf");
                    check (peak <= 1.0f, tag + ": pico " + juce::String (peak));
                    check (peak > 0.01f, tag + ": no está vacío");
                    // crescendo: el último cuarto suena más que el primero
                    if (L > 24000)   // de medio segundo en adelante
                    {
                        double a = 0.0, b = 0.0;
                        for (int c = 0; c < 2; ++c)
                        {
                            a += rms (sw.audio.getReadPointer (c), L / 4);
                            b += rms (sw.audio.getReadPointer (c) + L - L / 4, L / 4);
                        }
                        check (b > a * 1.05 || b > 0.05, tag + ": crece hacia la palabra");
                    }
                    if (space == spaceMono)
                    {
                        float diff = 0.0f;
                        for (int i = 0; i < L; ++i) diff = juce::jmax (diff, std::abs (sw.audio.getSample (0, i) - sw.audio.getSample (1, i)));
                        check (diff < 1.0e-4f, tag + ": MONO es igual en L y R");
                    }
                }
    std::cout << "  " << renders << " swells" << std::endl;
}

// ------------------------------------------------------------------------------------------------
struct FakeHead : juce::AudioPlayHead
{
    juce::int64 time = 0;
    bool playing = true;
    double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setTimeInSamples (time);
        p.setIsPlaying (playing);
        p.setBpm (bpm);
        return p;
    }
};

void testProcessor()
{
    std::cout << "Procesador: línea de tiempo, LISTEN, estado" << std::endl;
    const double sr = 48000.0;
    const int block = 512;
    InhaleProcessor proc;
    FakeHead head;
    proc.setPlayHead (&head);
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);

    // tempo del DAW
    {
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer midi;
        b.clear();
        head.bpm = 100.0;
        proc.processBlock (b, midi);
        check (std::abs (proc.getBpm() - 100.0) < 1e-6, "SYNC toma el tempo del DAW");
    }

    proc.setTake (makeTake (sr, 1.0));
    check (proc.getTake() != nullptr && proc.getTake()->words.size() == 9, "la toma quedó cargada con 9 palabras");
    proc.selectWord (2, false);
    proc.selectWord (5, true);
    check (proc.getSelection().size() == 2 && proc.getFocusWord() == 5, "dos palabras elegidas");
    proc.renderNow();
    auto sw = proc.getFocusSwell();
    check (sw != nullptr && sw->wordIndex == 5, "swell de la palabra enfocada");

    // reproducción en la línea de tiempo: suena justo antes de la palabra 3 y no antes
    auto t = proc.getTake();
    const juce::int64 onset = (juce::int64) std::llround ((1.0 + (double) t->words[2].start / sr) * sr);
    const juce::int64 L = (juce::int64) std::llround (proc.currentSettings().lengthSeconds() * sr);
    auto energyAt = [&] (juce::int64 from, int samples)
    {
        double e = 0.0;
        juce::MidiBuffer midi;
        for (juce::int64 pos = from; pos < from + samples; pos += block)
        {
            juce::AudioBuffer<float> b (2, block);
            b.clear();
            head.time = pos;
            proc.processBlock (b, midi);
            e += rms (b.getReadPointer (0), block) + rms (b.getReadPointer (1), block);
        }
        return e;
    };
    const double before = energyAt (onset - L - 8 * block, 4 * block);
    const double during = energyAt (onset - 8 * block, 6 * block);
    check (before < 1.0e-6, "silencio antes de que empiece el swell");
    check (during > 1.0e-3, "el swell suena antes de la palabra (IN)");

    // IN apagado
    proc.apvts.getParameter (pid::live)->setValueNotifyingHost (0.0f);
    check (energyAt (onset - 8 * block, 6 * block) < 1.0e-6, "IN apagado: no suena");
    proc.apvts.getParameter (pid::live)->setValueNotifyingHost (1.0f);

    // LISTEN
    head.playing = false;
    proc.toggleListen();
    check (proc.isListening(), "LISTEN empieza");
    check (energyAt (0, 20 * block) > 1.0e-3, "LISTEN suena con el DAW parado");
    proc.toggleListen();
    check (! proc.isListening(), "LISTEN se detiene");
    head.playing = true;

    // la voz pasa sin cambios
    {
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer midi;
        for (int i = 0; i < block; ++i) { b.setSample (0, i, 0.25f); b.setSample (1, i, -0.25f); }
        head.time = 0;
        proc.processBlock (b, midi);
        check (std::abs (b.getSample (0, 100) - 0.25f) < 1e-6f && std::abs (b.getSample (1, 100) + 0.25f) < 1e-6f, "la señal seca pasa igual");
    }

    // estado: guardar y recuperar
    proc.apvts.getParameter (pid::mode)->setValueNotifyingHost (proc.apvts.getParameter (pid::mode)->convertTo0to1 ((float) modeDub));
    proc.togglePad (0, 3);
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    check (state.getSize() > 1000, "el estado incluye la toma");

    InhaleProcessor other;
    other.setPlayConfigDetails (2, 2, sr, block);
    other.prepareToPlay (sr, block);
    other.setStateInformation (state.getData(), (int) state.getSize());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    auto t2 = other.getTake();
    check (t2 != nullptr, "la toma vuelve al abrir el proyecto");
    if (t2 != nullptr)
    {
        check (t2->words.size() == t->words.size(), "mismas palabras");
        check (std::abs (t2->timelineSec - 1.0) < 1e-9, "misma posición en la línea de tiempo");
        double err = 0.0;
        for (int i = 0; i < t->length(); i += 97) err = juce::jmax (err, (double) std::abs (t->audio.getSample (0, i) - t2->audio.getSample (0, i)));
        check (err < 1.0e-3, "el audio de la toma se guarda bien (error " + juce::String (err) + ")");
    }
    check (other.getSelection() == proc.getSelection(), "misma selección");
    check (other.currentSettings().mode == modeDub, "mismo modo");
    check (other.getUserMask (0) == proc.getUserMask (0), "mismo patrón propio");

    // estado restaurado desde otro hilo (algunos DAW y pluginval lo hacen): los parámetros cambian al momento,
    // y la toma llega por el hilo de mensajes
    {
        InhaleProcessor third;
        third.setPlayConfigDetails (2, 2, sr, block);
        third.prepareToPlay (sr, block);
        juce::Thread::launch ([&] { third.setStateInformation (state.getData(), (int) state.getSize()); });
        const auto until = juce::Time::getMillisecondCounter() + 2000;
        while (third.currentSettings().mode != modeDub && juce::Time::getMillisecondCounter() < until)
            juce::Thread::sleep (5);
        check (third.currentSettings().mode == modeDub, "estado desde otro hilo: el modo cambia al momento");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        check (third.getTake() != nullptr && third.getUserMask (0) == proc.getUserMask (0), "estado desde otro hilo: toma y patrón propio");
    }
    {
        // si el plugin se borra antes de que llegue el mensaje, no pasa nada
        auto gone = std::make_unique<InhaleProcessor>();
        juce::WaitableEvent done;
        juce::Thread::launch ([&] { gone->setStateInformation (state.getData(), (int) state.getSize()); done.signal(); });
        done.wait (2000);
        gone.reset();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        check (true, "borrar el plugin con un estado pendiente");
    }

    {
        // como pluginval: valores al azar (un interruptor en 0.3 sigue "apagado"), restaurar, y todo vuelve exacto
        juce::MemoryBlock s0;
        other.getStateInformation (s0);
        std::vector<float> saved;
        for (auto* p : other.getParameters()) saved.push_back (p->getValue());
        juce::Random rnd (7);
        for (auto* p : other.getParameters()) p->setValue (rnd.nextFloat());
        other.setStateInformation (s0.getData(), (int) s0.getSize());
        float worst = 0.0f;
        for (size_t i = 0; i < saved.size(); ++i)
            worst = juce::jmax (worst, std::abs (other.getParameters()[(int) i]->getValue() - saved[i]));
        check (worst < 1.0e-5f, "cada parámetro vuelve a su valor exacto (diferencia " + juce::String (worst) + ")");
    }

    // exportar
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("inhale-test-swell.wav");
    proc.renderNow();
    const auto f = proc.writeSwellFile (tmp);
    check (f.existsAsFile() && f.getSize() > 1000, "exporta el WAV");
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        check (r != nullptr && r->numChannels == 2 && r->bitsPerSample == 24, "WAV estéreo de 24 bits");
    }
    tmp.deleteFile();

    // presets de fábrica: todos cargan y renderizan
    for (const auto& item : proc.getPresetList())
    {
        if (item.user) continue;
        proc.loadPreset (item);
        proc.renderNow();
        check (proc.getFocusSwell() != nullptr, "preset " + item.name);
    }
    proc.setPlayHead (nullptr);
}

// ------------------------------------------------------------------------------------------------
void snapshot (InhaleProcessor& proc, const juce::File& file, float scale)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (ui::design::W, ui::design::H);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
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
    InhaleProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);

    // sin toma
    setLang (Lang::en);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
        check (ed != nullptr, "el editor abre");
        check (std::abs ((double) ed->getWidth() / ed->getHeight() - (double) ui::design::W / ui::design::H) < 0.01, "proporción de la ventana");
        proc.editorBeingDeleted (ed.get());
    }
    if (shots == juce::File()) return;
    shots.createDirectory();
    snapshot (proc, shots.getChildFile ("inhale-empty-en.png"), 1.0f);

    proc.setTake (makeTake (sr));
    proc.selectWord (4, false);
    proc.renderNow();
    snapshot (proc, shots.getChildFile ("inhale-classic-en.png"), 2.0f);
    setLang (Lang::es);
    snapshot (proc, shots.getChildFile ("inhale-classic-es.png"), 2.0f);

    for (const auto& item : proc.getPresetList())
        if (item.name == "Tresillo Ping-Pong" || item.name == "Stutter Roll")
        {
            proc.loadPreset (item);
            proc.renderNow();
            setLang (item.name == "Stutter Roll" ? Lang::es : Lang::en);
            snapshot (proc, shots.getChildFile ("inhale-" + item.name.toLowerCase().replaceCharacter (' ', '-') + ".png"), 2.0f);
        }
    setLang (Lang::en);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File shots;
    for (int i = 1; i + 1 < argc; ++i)
        if (juce::String (argv[i]) == "--shots") shots = juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]);

    testWordDetection();
    testPatterns();
    testRender();
    testProcessor();
    testEditor (shots);

    std::cout << std::endl << checks << " comprobaciones, " << failures << " fallas" << std::endl;
    return failures == 0 ? 0 : 1;
}
