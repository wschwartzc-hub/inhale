// Pruebas de EXHALE: los 72 efectos en el render, la pista completa (con VUELTA), las regiones,
// la reproducción en la línea de tiempo (IN), ESCUCHAR, el estado del proyecto, exportar, los presets
// y capturas de la interfaz (EN y ES).
//
//   ExhaleTests                 → corre todo
//   ExhaleTests --shots <dir>   → además guarda capturas PNG de la interfaz en <dir>

#include <juce_audio_utils/juce_audio_utils.h>
#include "ExProcessor.h"
#include "ExEditor.h"
#include "ExPresets.h"
#include "Catalog.h"
#include "Render.h"
#include "I18n.h"

using namespace exhale;
using inhale::Take;
using inhale::Lang;
using inhale::setLang;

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

bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

float peak (const juce::AudioBuffer<float>& b)
{
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) p = juce::jmax (p, b.getMagnitude (c, 0, b.getNumSamples()));
    return p;
}

RegionFx defaultsFor (int family, int effect)
{
    RegionFx f;
    f.family = family;
    f.effect = effect;
    f.k = fx::info (family, effect).defaults;
    if (f.insert()) { f.fadeIn = 0.0f; f.fadeOut = 0.0f; f.mix = insertMixDefault; }
    return f;
}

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

void pump (int ms = 60)   { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// ------------------------------------------------------------------------------------------------
void testEffects()
{
    std::cout << "Render: los 72 efectos" << std::endl;
    const double sr = 48000.0;
    auto t = makeTake (sr);
    const int w = 4;
    Region reg;
    reg.start = t->words[(size_t) w].start;
    reg.end = t->wordEnd (w);
    const int n = (int) reg.length();
    const float dryPeak = t->audio.getMagnitude (0, (int) reg.start, n);

    for (int f = 0; f < numFamilies; ++f)
        for (int e = 0; e < 8; ++e)
        {
            const auto tag = familyName (f) + " " + effectName (f, e);
            reg.fx = defaultsFor (f, e);
            reg.seed = 11;
            const auto r = renderRegion (*t, reg, 120.0);
            check (r.add.getNumChannels() == 2, tag + ": 2 canales");
            check (finite (r.add), tag + ": sin NaN");
            check (r.start == reg.start && r.length == n, tag + ": ubicado en la región");
            check (r.insert == isInsert (f, e), tag + ": envío / inserción");
            const float pk = peak (r.add);
            check (pk > 1.0e-4f, tag + ": suena");
            check (pk < 4.0f * dryPeak + 0.05f, tag + ": pico razonable (" + juce::String (pk / dryPeak, 2) + " x la voz)");
            if (r.insert)
            {
                check ((int) r.dryGain.size() == n, tag + ": ganancia del seco en toda la región");
                check (r.add.getNumSamples() >= n, tag + ": cubre la región");
                check (r.add.getNumSamples() <= n + (int) (20.5 * sr), tag + ": no pasa del límite de la cola");
            }
            else
            {
                check (r.dryGain.empty(), tag + ": un envío no toca la voz");
                const int cap = n + (int) std::ceil (tailBars (reg.fx.tail) * 240.0 / 120.0 * sr) + 2;
                check (r.add.getNumSamples() <= cap, tag + ": la cola respeta COLA");
            }

            // determinista
            const auto r2 = renderRegion (*t, reg, 120.0);
            bool same = r2.add.getNumSamples() == r.add.getNumSamples();
            for (int c = 0; same && c < 2; ++c)
                for (int i = 0; i < r.add.getNumSamples(); i += 7)
                    if (std::abs (r.add.getSample (c, i) - r2.add.getSample (c, i)) > 0.0f) { same = false; break; }
            check (same, tag + ": mismo resultado dos veces");
        }

    // MONO: los dos lados iguales; MEZCLA 0: silencio
    reg.fx = defaultsFor (0, 0);
    reg.fx.space = 0;
    {
        const auto r = renderRegion (*t, reg, 120.0);
        float diff = 0.0f;
        for (int i = 0; i < r.add.getNumSamples(); ++i) diff = juce::jmax (diff, std::abs (r.add.getSample (0, i) - r.add.getSample (1, i)));
        check (diff < 1.0e-6f, "MONO: izquierda = derecha");
    }
    reg.fx.mix = 0.0f;
    check (peak (renderRegion (*t, reg, 120.0).add) < 1.0e-6f, "MEZCLA 0: no suena");

    // COLA: más compases, cola más larga (un eco largo)
    reg.fx = defaultsFor (0, 0);
    reg.fx.k[1] = 9.0f;   // REALIMENTACIÓN alta
    reg.fx.tail = 0;
    const int shortTail = renderRegion (*t, reg, 120.0).add.getNumSamples();
    reg.fx.tail = 4;
    const int longTail = renderRegion (*t, reg, 120.0).add.getNumSamples();
    check (longTail > shortTail, "COLA de 8 compases más larga que la de 1/2 (" + juce::String (shortTail) + " / " + juce::String (longTail) + ")");
    check (shortTail <= n + (int) (1.0 * sr) + 2, "COLA 1/2 compás a 120 BPM: hasta 1 s después de la región");
}

void testCompose()
{
    std::cout << "Pista completa, VUELTA y archivos de región" << std::endl;
    const double sr = 48000.0;
    auto t = makeTake (sr);
    const int len = (int) t->length();

    auto dry = composeTrack (*t, {});
    float err = 0.0f;
    for (int i = 0; i < len; i += 3) err = juce::jmax (err, std::abs (dry.getSample (0, i) - t->audio.getSample (0, i)));
    check (dry.getNumSamples() == len && err < 1.0e-7f, "sin regiones la pista es la voz");

    // un envío en la última palabra: la cola pasa del final
    Region reg;
    reg.start = t->words.back().start;
    reg.end = t->wordEnd ((int) t->words.size() - 1);
    reg.fx = defaultsFor (0, 0);
    reg.fx.k[1] = 8.0f;
    reg.fx.tail = 3;
    auto rr = std::make_shared<const RegionRender> (renderRegion (*t, reg, 120.0));
    const auto lin = composeTrack (*t, { rr });
    check (lin.getNumSamples() > len, "la cola sigue después del final de la toma");
    const auto wr = wrapTrack (lin, len);
    check (wr.getNumSamples() == len, "VUELTA: tan larga como la toma");
    check (rms (wr.getReadPointer (0), (int) (0.3 * sr)) > rms (t->audio.getReadPointer (0), (int) (0.3 * sr)) + 1.0e-4,
           "VUELTA: la cola suena al principio");

    // tramo para ESCUCHAR = el mismo pedazo de la pista
    const auto part = composeRange (*t, { rr }, reg.start - 1000, 20000);
    err = 0.0f;
    for (int i = 0; i < 20000; ++i) err = juce::jmax (err, std::abs (part.getSample (1, i) - lin.getSample (1, (int) reg.start - 1000 + i)));
    check (err < 1.0e-6f, "composeRange = un pedazo de la pista");

    // archivos: solo el efecto / con la voz
    const auto fxOnly = regionFile (*t, *rr, false);
    const auto withV = regionFile (*t, *rr, true);
    check (fxOnly.getNumSamples() == rr->add.getNumSamples(), "SOLO EFECTO: tan largo como el efecto");
    check (withV.getNumSamples() >= rr->length, "CON VOZ: al menos la región");
    check (rms (withV.getReadPointer (0), rr->length) > rms (fxOnly.getReadPointer (0), rr->length), "CON VOZ lleva la voz");

    // limitador de seguridad
    juce::AudioBuffer<float> loud (2, 48000);
    for (int i = 0; i < 48000; ++i) for (int c = 0; c < 2; ++c) loud.setSample (c, i, 1.8f * (float) std::sin (i * 0.05));
    safetyLimit (loud, sr);
    check (peak (loud) <= 0.9661f && finite (loud), "el limitador no deja pasar de -0.3 dBFS");
}

void testRegions()
{
    std::cout << "Regiones" << std::endl;
    const double sr = 48000.0;
    ExhaleProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);
    auto t = makeTake (sr);
    proc.setTake (t);
    check (proc.getSlots().size() == 1 && proc.getFocus() == 0, "al llegar la toma ya hay una región en la última palabra");
    check (proc.getSlots()[0].region.start == proc.getTake()->words.back().start, "la región empieza en la última palabra");

    const auto& w = proc.getTake()->words;
    check (proc.addRegion (w[1].start, w[1].end) == 0, "marcar otra región (queda primera, en orden)");
    check (proc.getSlots().size() == 2 && proc.getFocus() == 0, "la nueva queda elegida");
    check (proc.addRegion (w[1].start + 100, w[1].end + 2000) < 0, "no se puede empezar dentro de otra");
    const int r0 = proc.addRegion (w[0].start, w[1].start + 5000);
    check (r0 == 0 && proc.getSlots()[0].region.end == w[1].start, "una región que pisa a la siguiente se acorta");

    // cada región guarda su efecto
    proc.focusRegion (1);
    proc.chooseEffect (1, 2);
    const auto fx1 = proc.currentFx();
    proc.focusRegion (0);
    proc.chooseEffect (0, 3);
    check (proc.getSlots()[1].region.fx == fx1, "la región 2 guarda su efecto");
    proc.focusRegion (1);
    check (proc.currentFx() == fx1, "al volver a la región 2 las perillas muestran su efecto");
    check (proc.getSlots()[0].region.fx.family == 0 && proc.getSlots()[0].region.fx.effect == 3, "la región 1 tiene el suyo");

    // las perillas (o la automatización) cambian la región elegida
    proc.apvts.getParameter (pid::k1)->setValueNotifyingHost (0.9f);
    pump();
    check (std::abs (proc.getSlots()[1].region.fx.k[0] - 9.0f) < 0.01f, "mover una perilla cambia la región elegida");
    check (proc.isPresetModified(), "y la marca como modificada");

    // bordes: no se pisan con las vecinas
    proc.setRegionBounds (1, 0, w[2].end);
    check (proc.getSlots()[1].region.start == proc.getSlots()[0].region.end, "el borde se detiene en la región anterior");
    proc.setRegionBounds (1, proc.getSlots()[1].region.start, proc.getSlots()[1].region.start + 10);
    check (proc.getSlots()[1].region.length() >= proc.minRegionSamples(), "largo mínimo");

    // hasta 8
    proc.clearRegions();
    check (proc.getSlots().empty() && proc.getFocus() == -1, "quitar todas");
    for (int i = 0; i < 9; ++i) proc.addRegion (w[(size_t) i].start, w[(size_t) i].end);
    check ((int) proc.getSlots().size() == maxRegions, "máximo 8 regiones");
    check (proc.addRegion (w[8].start, w[8].end) < 0, "la novena no entra");
    proc.removeRegion (3);
    check ((int) proc.getSlots().size() == 7, "quitar una");
    for (int i = 1; i < (int) proc.getSlots().size(); ++i)
        check (proc.getSlots()[(size_t) i].region.start >= proc.getSlots()[(size_t) i - 1].region.end, "en orden y sin pisarse");

    // render de todas
    proc.renderNow();
    for (int i = 0; i < (int) proc.getSlots().size(); ++i) check (proc.getRender (i) != nullptr, "render de la región " + juce::String (i + 1));
    proc.setTake (nullptr);
    check (proc.getSlots().empty(), "sin toma no hay regiones");
}

void testProcessor()
{
    std::cout << "Procesador: IN, VUELTA, ESCUCHAR, estado, exportar, presets" << std::endl;
    const double sr = 48000.0;
    const int block = 512;
    ExhaleProcessor proc;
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

    auto t = makeTake (sr, 1.0);
    proc.setTake (t);
    const auto& w = proc.getTake()->words;
    proc.chooseEffect (0, 0);
    proc.apvts.getParameter (pid::k2)->setValueNotifyingHost (0.8f);   // eco largo
    pump();
    proc.addRegion (w[2].start, w[2].end);
    proc.chooseEffect (0, 2);
    proc.renderNow();
    check (proc.getSlots().size() == 2 && proc.getRender (0) != nullptr && proc.getRender (1) != nullptr, "dos regiones con su throw");

    const auto base = (juce::int64) (1.0 * sr);
    const int takeLen = (int) proc.getTake()->length();

    // IN: tocar la toma en la línea de tiempo = la pista completa
    auto play = [&] (juce::int64 from, int samples, bool feedTake)
    {
        juce::AudioBuffer<float> out (2, samples);
        out.clear();
        juce::MidiBuffer midi;
        for (int pos = 0; pos < samples; pos += block)
        {
            const int cnt = juce::jmin (block, samples - pos);
            juce::AudioBuffer<float> b (2, cnt);
            b.clear();
            if (feedTake)
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < cnt; ++i)
                    {
                        const auto ts = from + pos + i - base;
                        if (ts >= 0 && ts < takeLen) b.setSample (c, i, proc.getTake()->audio.getSample (c, (int) ts));
                    }
            head.time = from + pos;
            proc.processBlock (b, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, cnt);
        }
        return out;
    };
    auto setWrap = [&] (bool on)
    {
        proc.apvts.getParameter (pid::wrap)->setValueNotifyingHost (on ? 1.0f : 0.0f);
        pump();
    };

    setWrap (false);
    {
        std::vector<RegionRenderPtr> list { proc.getRender (0), proc.getRender (1) };
        const auto track = composeTrack (*proc.getTake(), list);
        const auto out = play (base, track.getNumSamples(), true);
        float err = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < track.getNumSamples(); ++i) err = juce::jmax (err, std::abs (out.getSample (c, i) - track.getSample (c, i)));
        check (err < 1.0e-4f, "IN: lo que suena en el DAW = la pista completa (error " + juce::String (err) + ")");
        check (track.getNumSamples() > takeLen, "la cola del eco pasa del final");
    }
    {
        // sin voz que entre: suena solo el efecto, y nada antes de la primera región
        const auto quiet = play (base, (int) (w[0].start), false);
        check (peak (quiet) < 1.0e-6f, "LINEAL: nada antes de la primera región");
        setWrap (true);
        const auto wrapped = play (base, (int) (w[0].start), false);
        check (peak (wrapped) > 1.0e-3f, "VUELTA: la cola del final suena al principio");
    }
    {
        proc.apvts.getParameter (pid::live)->setValueNotifyingHost (0.0f);
        const auto off = play (base + (juce::int64) w[2].start, (int) (0.5 * sr), false);
        check (peak (off) < 1.0e-6f, "IN apagado: no suena");
        proc.apvts.getParameter (pid::live)->setValueNotifyingHost (1.0f);
        head.playing = false;
        const auto stopped = play (base + (juce::int64) w[2].start, (int) (0.5 * sr), false);
        check (peak (stopped) < 1.0e-6f, "con el DAW parado no suena IN");
        head.playing = true;
    }

    // la voz pasa sin cambios fuera de las regiones de inserción
    {
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer midi;
        for (int i = 0; i < block; ++i) { b.setSample (0, i, 0.25f); b.setSample (1, i, -0.25f); }
        head.time = 0;
        proc.processBlock (b, midi);
        check (std::abs (b.getSample (0, 100) - 0.25f) < 1e-6f && std::abs (b.getSample (1, 100) + 0.25f) < 1e-6f, "la señal seca pasa igual");
    }

    // ESCUCHAR
    head.playing = false;
    proc.focusRegion (1);
    proc.toggleListen();
    check (proc.isListening(), "ESCUCHAR empieza");
    check (peak (play (0, 40 * block, false)) > 1.0e-3f, "ESCUCHAR suena con el DAW parado");
    check (proc.getListenSample() >= 0, "se sabe qué muestra suena");
    proc.toggleListen();
    check (! proc.isListening(), "ESCUCHAR se detiene");
    head.playing = true;

    // estado: guardar y recuperar
    proc.focusRegion (0);
    proc.apvts.getParameter (pid::space)->setValueNotifyingHost (1.0f);   // PING-PONG
    pump();
    const auto savedSlots = proc.getSlots();
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    check (state.getSize() > 1000, "el estado incluye la toma");

    ExhaleProcessor other;
    other.setPlayConfigDetails (2, 2, sr, block);
    other.prepareToPlay (sr, block);
    other.setStateInformation (state.getData(), (int) state.getSize());
    pump (80);
    auto t2 = other.getTake();
    check (t2 != nullptr, "la toma vuelve al abrir el proyecto");
    if (t2 != nullptr)
    {
        check (t2->words.size() == proc.getTake()->words.size(), "mismas palabras");
        check (std::abs (t2->timelineSec - 1.0) < 1e-9, "misma posición en la línea de tiempo");
        double err = 0.0;
        for (int i = 0; i < t2->length(); i += 97)
            err = juce::jmax (err, (double) std::abs (proc.getTake()->audio.getSample (0, i) - t2->audio.getSample (0, i)));
        check (err < 1.0e-3, "el audio de la toma se guarda bien (error " + juce::String (err) + ")");
    }
    check (other.getSlots().size() == savedSlots.size(), "mismas regiones");
    for (size_t i = 0; i < juce::jmin (other.getSlots().size(), savedSlots.size()); ++i)
    {
        const auto& a = other.getSlots()[i].region;
        const auto& b = savedSlots[i].region;
        check (a.start == b.start && a.end == b.end && a.seed == b.seed, "región " + juce::String ((int) i + 1) + ": mismos bordes");
        check (a.fx == b.fx, "región " + juce::String ((int) i + 1) + ": mismo efecto");
    }
    check (other.getFocus() == 0 && other.currentFx().space == 2, "misma región elegida y sus perillas");

    // estado restaurado desde otro hilo (algunos DAW y pluginval lo hacen)
    {
        ExhaleProcessor third;
        third.setPlayConfigDetails (2, 2, sr, block);
        third.prepareToPlay (sr, block);
        juce::Thread::launch ([&] { third.setStateInformation (state.getData(), (int) state.getSize()); });
        const auto until = juce::Time::getMillisecondCounter() + 2000;
        while (third.currentFx().space != 2 && juce::Time::getMillisecondCounter() < until)
            juce::Thread::sleep (5);
        check (third.currentFx().space == 2, "estado desde otro hilo: los parámetros cambian al momento");
        pump (120);
        check (third.getTake() != nullptr && third.getSlots().size() == savedSlots.size(), "estado desde otro hilo: toma y regiones");
    }
    {
        // si el plugin se borra antes de que llegue el mensaje, no pasa nada
        auto gone = std::make_unique<ExhaleProcessor>();
        juce::WaitableEvent done;
        juce::Thread::launch ([&] { gone->setStateInformation (state.getData(), (int) state.getSize()); done.signal(); });
        done.wait (2000);
        gone.reset();
        pump (50);
        check (true, "borrar el plugin con un estado pendiente");
    }
    {
        // como pluginval: valores al azar, restaurar, y todo vuelve exacto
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
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    proc.renderNow();
    for (int full = 0; full < 2; ++full)
    {
        const auto target = tmp.getChildFile (full ? "exhale-test-full.wav" : "exhale-test-throw.wav");
        const auto f = full ? proc.writeFullTrackFile (target) : proc.writeRegionFile (0, target);
        check (f.existsAsFile() && f.getSize() > 1000, full ? "exporta la pista completa" : "exporta el throw");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        check (r != nullptr && r->numChannels == 2 && r->bitsPerSample == 24, "WAV estéreo de 24 bits");
        if (r != nullptr && full) check ((int) r->lengthInSamples == takeLen, "con VUELTA la pista completa dura lo mismo que la toma");
        f.deleteFile();
    }

    // presets de fábrica: todos cargan (en la región elegida) y renderizan
    for (const auto& item : proc.getPresetList())
    {
        if (item.user) continue;
        proc.loadPreset (item);
        pump (5);
        proc.renderNow();
        check (proc.getRender (proc.getFocus()) != nullptr && proc.getPresetName() == item.name, "preset " + item.name);
    }
    check (proc.getNumPrograms() == (int) factoryPresets().size(), "programas = presets de fábrica");
    proc.setPlayHead (nullptr);
}

// ------------------------------------------------------------------------------------------------
void snapshot (ExhaleProcessor& proc, const juce::File& file, float scale)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (inhale::ui::design::W, inhale::ui::design::H);
    pump (150);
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
    ExhaleProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);

    setLang (Lang::en);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
        check (ed != nullptr, "el editor abre");
        check (std::abs ((double) ed->getWidth() / ed->getHeight() - (double) inhale::ui::design::W / inhale::ui::design::H) < 0.01,
               "proporción de la ventana");
        proc.editorBeingDeleted (ed.get());
    }
    if (shots == juce::File()) return;
    shots.createDirectory();
    setLang (Lang::es);
    snapshot (proc, shots.getChildFile ("exhale-empty-es.png"), 1.0f);

    // varias regiones con efectos distintos, como en la maqueta
    proc.setTake (makeTake (sr));
    const auto& w = proc.getTake()->words;
    proc.chooseEffect (0, 0);
    proc.focusRegion (0);
    proc.chooseEffect (0, 1);
    struct Mark { int word, family, effect; };
    for (auto m : { Mark { 1, 1, 0 }, Mark { 3, 4, 2 }, Mark { 5, 2, 1 } })
    {
        proc.addRegion (w[(size_t) m.word].start, w[(size_t) m.word].end);
        proc.chooseEffect (m.family, m.effect);
    }
    proc.focusRegion (3);
    proc.renderNow();
    snapshot (proc, shots.getChildFile ("exhale-regions-es.png"), 2.0f);
    setLang (Lang::en);
    snapshot (proc, shots.getChildFile ("exhale-regions-en.png"), 2.0f);

    proc.focusRegion (1);
    proc.renderNow();
    snapshot (proc, shots.getChildFile ("exhale-insert-en.png"), 2.0f);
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
        if (juce::String (argv[i]) == "--ui") quick = true;   // solo la interfaz (para las capturas)
    }

    if (! quick)
    {
        testEffects();
        testCompose();
        testRegions();
        testProcessor();
    }
    testEditor (shots);

    std::cout << std::endl << checks << " comprobaciones, " << failures << " fallas" << std::endl;
    return failures == 0 ? 0 : 1;
}
