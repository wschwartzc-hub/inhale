#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "I18n.h"
#include <map>

using namespace inhale;

namespace
{
constexpr double maxTakeSeconds = 90.0;

std::shared_ptr<Take> resampleTake (const Take& src, double newRate)
{
    auto t = std::make_shared<Take>();
    t->name = src.name;
    t->sampleRate = newRate;
    t->timelineSec = src.timelineSec;
    const double ratio = src.sampleRate / newRate;
    const int outLen = (int) std::floor (src.length() / ratio);
    t->audio.setSize (2, juce::jmax (1, outLen));
    for (int c = 0; c < 2; ++c)
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, src.audio.getReadPointer (juce::jmin (c, src.audio.getNumChannels() - 1)),
                        t->audio.getWritePointer (c), outLen);
    }
    for (auto w : src.words)
        t->words.push_back ({ (juce::int64) std::llround (w.start / ratio), (juce::int64) std::llround (w.end / ratio) });
    std::vector<Word> words = t->words;
    t->analyse();          // calcula los picos para dibujar
    t->words = words;      // pero conserva las palabras (pueden venir editadas a mano)
    return t;
}

void addTo (juce::AudioBuffer<float>& out, int outCh, const juce::AudioBuffer<float>& src, int dstOff, int srcOff, int count)
{
    if (outCh >= 2)
    {
        out.addFrom (0, dstOff, src, 0, srcOff, count);
        out.addFrom (1, dstOff, src, 1, srcOff, count);
    }
    else if (outCh == 1)
    {
        out.addFrom (0, dstOff, src, 0, srcOff, count, 0.5f);
        out.addFrom (0, dstOff, src, 1, srcOff, count, 0.5f);
    }
}
} // namespace

// =============================================================================================
class InhaleProcessor::RenderThread : public juce::Thread
{
public:
    explicit RenderThread (InhaleProcessor& p) : juce::Thread ("INHALE render"), owner (p) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            wait (-1);
            for (;;)
            {
                if (threadShouldExit()) return;
                RenderJob job;
                {
                    const juce::ScopedLock sl (owner.jobLock);
                    job = owner.pendingJob;
                }
                if (job.id == lastDone) break;

                owner.renderBusy.store (true);
                bool aborted = false;
                std::vector<std::shared_ptr<const Swell>> out;

                // lo ya hecho con los mismos ajustes y la misma toma se reutiliza
                if (job.take != cacheTake || ! (job.settings == cacheSettings))
                {
                    cache.clear();
                    cacheTake = job.take;
                    cacheSettings = job.settings;
                }
                for (int w : job.words)
                {
                    if (threadShouldExit()) return;
                    if (owner.jobCounter.load() != job.id) { aborted = true; break; }
                    auto it = cache.find (w);
                    if (it == cache.end())
                    {
                        auto s = std::make_shared<const Swell> (renderSwell (*job.take, w, job.settings));
                        it = cache.emplace (w, s).first;
                    }
                    out.push_back (it->second);
                }

                if (! aborted)
                {
                    const juce::ScopedLock sl (owner.jobLock);
                    owner.pendingSwells = std::move (out);
                    owner.pendingResultId = job.id;
                    lastDone = job.id;
                }
                owner.renderBusy.store (false);
            }
        }
    }

private:
    InhaleProcessor& owner;
    int lastDone = 0;
    std::map<int, std::shared_ptr<const Swell>> cache;
    TakePtr cacheTake;
    SwellSettings cacheSettings;
};

// =============================================================================================
InhaleProcessor::InhaleProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.addParameterListener (wp->getParameterID(), this);
    liveParam = apvts.getRawParameterValue (pid::live);

    renderThread = std::make_unique<RenderThread> (*this);
    renderThread->startThread (juce::Thread::Priority::low);
    startTimerHz (30);
}

InhaleProcessor::~InhaleProcessor()
{
    stopTimer();
    renderThread->signalThreadShouldExit();
    renderThread->notify();
    renderThread->stopThread (4000);
    live.store (nullptr);
    snapshots.clear();
}

bool InhaleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void InhaleProcessor::prepareToPlay (double sampleRate, int)
{
    if (std::abs (sampleRate - currentSampleRate) > 0.5) needsResample = true;
    currentSampleRate = sampleRate;
}

void InhaleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int ch = inCh; ch < outCh; ++ch)
        buffer.clear (ch, 0, n);
    if (inCh == 1 && outCh >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);   // voz mono: el seco va a los dos lados

    bool hasTransport = false, playing = false;
    juce::int64 time = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto t = pos->getTimeInSamples()) { hasTransport = true; time = *t; }
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) hostBpm.store (*b);
        }

    recorder.process (buffer, n, hasTransport, playing, time);   // graba la entrada seca

    auto* snap = live.load (std::memory_order_acquire);
    if (snap == nullptr) return;

    // los swells suenan solos en la línea de tiempo, antes de cada palabra elegida
    if (liveParam->load() > 0.5f && playing && hasTransport && recorder.state() != Recorder::recording)
    {
        for (const auto& e : snap->entries)
        {
            const auto& a = e.swell->audio;
            const juce::int64 len = a.getNumSamples();
            const juce::int64 s0 = juce::jmax (time, e.start), s1 = juce::jmin (time + n, e.start + len);
            if (s1 <= s0) continue;
            addTo (buffer, outCh, a, (int) (s0 - time), (int) (s0 - e.start), (int) (s1 - s0));
        }
    }

    // LISTEN
    int pp = previewPos.load();
    if (pp >= 0)
    {
        const auto& pv = snap->preview;
        const int len = pv.getNumSamples();
        if (pp >= len || pv.getNumChannels() < 2)
        {
            previewPos.compare_exchange_strong (pp, -1);
        }
        else
        {
            const int cnt = juce::jmin (n, len - pp);
            addTo (buffer, outCh, pv, 0, pp, cnt);
            previewPos.compare_exchange_strong (pp, pp + cnt >= len ? -1 : pp + cnt);
        }
    }
}

juce::AudioProcessorEditor* InhaleProcessor::createEditor()
{
    return new InhaleEditor (*this);
}

// ---------------------------------------------------------------------------------------------
// toma
void InhaleProcessor::setTake (std::shared_ptr<Take> t)
{
    if (t != nullptr && std::abs (t->sampleRate - currentSampleRate) > 0.5)
        t = resampleTake (*t, currentSampleRate);
    take = t;
    selection.clear();
    focusWord = -1;
    if (take != nullptr && ! take->words.empty())
    {
        selection = { 0 };
        focusWord = 0;
    }
    swells.clear();
    previewPos.store (-1);
    requestRender();
    publishSnapshot();
}

bool InhaleProcessor::loadAudioFile (const juce::File& file, juce::String* error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
    {
        if (error) *error = T ("No se pudo abrir el archivo de audio.", "Couldn't open that audio file.");
        return false;
    }
    const int len = (int) juce::jmin ((juce::int64) (maxTakeSeconds * reader->sampleRate), reader->lengthInSamples);
    if (len < 64)
    {
        if (error) *error = T ("El archivo está vacío.", "The file is empty.");
        return false;
    }
    auto t = std::make_shared<Take>();
    t->sampleRate = reader->sampleRate;
    t->audio.setSize (2, len);
    reader->read (&t->audio, 0, len, 0, true, true);
    if (reader->numChannels == 1)
        t->audio.copyFrom (1, 0, t->audio, 0, 0, len);
    t->name = inhale::upper (file.getFileNameWithoutExtension());
    t->timelineSec = -1.0;
    t->analyse();
    setTake (t);
    return true;
}

void InhaleProcessor::clearTake()
{
    recorder.cancel();
    setTake (nullptr);
}

void InhaleProcessor::toggleRecord()
{
    previewPos.store (-1);
    const auto s = recorder.state();
    if (s == Recorder::armed || s == Recorder::recording) recorder.stop();
    else                                                  recorder.arm (currentSampleRate, maxTakeSeconds);
}

bool InhaleProcessor::isSelected (int w) const
{
    return std::find (selection.begin(), selection.end(), w) != selection.end();
}

void InhaleProcessor::selectWord (int w, bool toggle)
{
    if (take == nullptr || w < 0 || w >= (int) take->words.size()) return;
    if (toggle)
    {
        auto it = std::find (selection.begin(), selection.end(), w);
        if (it != selection.end() && selection.size() > 1)
        {
            selection.erase (it);
            if (focusWord == w) focusWord = selection.back();
        }
        else if (it == selection.end())
        {
            selection.push_back (w);
            std::sort (selection.begin(), selection.end());
            focusWord = w;
        }
    }
    else
    {
        selection = { w };
        focusWord = w;
    }
    requestRender();
}

void InhaleProcessor::addWordStart (juce::int64 sample)
{
    if (take == nullptr) return;
    auto t = std::make_shared<Take> (*take);
    sample = juce::jlimit ((juce::int64) 0, t->length() - 1, sample);
    for (auto& w : t->words)
        if (std::abs (w.start - sample) < (juce::int64) (0.03 * t->sampleRate)) return;   // ya hay uno ahí

    Word nw { sample, juce::jmin (t->length(), sample + (juce::int64) (0.6 * t->sampleRate)) };
    int idx = 0;
    while (idx < (int) t->words.size() && t->words[(size_t) idx].start < sample) ++idx;
    if (idx > 0)
    {
        auto& prev = t->words[(size_t) idx - 1];
        if (prev.end > sample) { nw.end = juce::jmax (nw.end, prev.end); prev.end = sample; }
    }
    if (idx < (int) t->words.size()) nw.end = juce::jmin (nw.end, t->words[(size_t) idx].start);
    t->words.insert (t->words.begin() + idx, nw);

    take = t;
    for (auto& s : selection) if (s >= idx) ++s;
    selection = { idx };
    focusWord = idx;
    requestRender();
}

void InhaleProcessor::removeWord (int w)
{
    if (take == nullptr || w < 0 || w >= (int) take->words.size()) return;
    auto t = std::make_shared<Take> (*take);
    t->words.erase (t->words.begin() + w);
    take = t;
    std::vector<int> sel;
    for (auto s : selection)
        if (s != w) sel.push_back (s > w ? s - 1 : s);
    if (sel.empty() && ! take->words.empty()) sel = { juce::jmin (w, (int) take->words.size() - 1) };
    selection = sel;
    focusWord = selection.empty() ? -1 : selection.front();
    requestRender();
}

// ---------------------------------------------------------------------------------------------
// render
SwellSettings InhaleProcessor::currentSettings() const
{
    auto idx = [this] (const char* id) { return juce::roundToInt (apvts.getRawParameterValue (id)->load()); };
    auto val = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    SwellSettings s;
    s.mode = idx (pid::mode);
    s.pattern = idx (pid::pattern);
    s.space = idx (pid::space);
    s.lengthIndex = idx (pid::length);
    s.size = val (pid::size);
    s.tone = val (pid::tone);
    s.rate = val (pid::rate);
    s.width = val (pid::width);
    s.userL = userL;
    s.userR = userR;
    s.randomSeed = randomSeed;
    s.stutter = val (pid::stutter) > 0.5f;
    s.slice = idx (pid::slice);
    s.pitch = idx (pid::pitch);
    s.source = idx (pid::source);
    s.roll = val (pid::roll);
    s.gate = val (pid::gate);
    s.bpm = getBpm();
    return s;
}

double InhaleProcessor::getBpm() const
{
    const double h = hostBpm.load();
    if (apvts.getRawParameterValue (pid::sync)->load() > 0.5f && h > 0.0) return juce::jlimit (20.0, 400.0, h);
    return apvts.getRawParameterValue (pid::bpm)->load();
}

void InhaleProcessor::requestRender()
{
    RenderJob j;
    j.take = take;
    j.words = take != nullptr ? selection : std::vector<int>();
    j.settings = currentSettings();
    j.id = ++jobCounter;
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = j;
    }
    lastRenderBpm = j.settings.bpm;
    renderDirty = false;
    if (j.take == nullptr || j.words.empty())
    {
        installResult ({}, j.id);
        return;
    }
    renderThread->notify();
}

void InhaleProcessor::renderNow()
{
    std::vector<std::shared_ptr<const Swell>> out;
    const auto s = currentSettings();
    if (take != nullptr)
        for (int w : selection)
            out.push_back (std::make_shared<const Swell> (renderSwell (*take, w, s)));
    const int id = ++jobCounter;
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = RenderJob { take, selection, s, id };
    }
    lastRenderBpm = s.bpm;
    renderDirty = false;
    installResult (std::move (out), id);
}

void InhaleProcessor::installResult (std::vector<std::shared_ptr<const Swell>> result, int jobId)
{
    if (jobId != jobCounter.load()) return;    // llegó tarde: ya se pidió otro
    swells = std::move (result);
    ++renderVersion;
    publishSnapshot();
}

std::shared_ptr<const Swell> InhaleProcessor::getFocusSwell() const
{
    for (size_t i = 0; i < selection.size() && i < swells.size(); ++i)
        if (selection[i] == focusWord && swells[i] != nullptr && swells[i]->wordIndex == focusWord)
            return swells[i];
    return {};
}

void InhaleProcessor::publishSnapshot()
{
    auto snap = std::make_unique<PlaybackSnapshot>();
    if (take != nullptr)
    {
        for (size_t i = 0; i < selection.size() && i < swells.size(); ++i)
        {
            const auto& sw = swells[i];
            if (sw == nullptr || sw->audio.getNumSamples() == 0) continue;
            if (take->hasTimeline())
            {
                const double onsetSec = take->timelineSec + (double) sw->onset / take->sampleRate;
                const auto start = (juce::int64) std::llround (onsetSec * currentSampleRate) - sw->audio.getNumSamples();
                snap->entries.push_back ({ start, sw });
            }
        }

        if (auto sw = getFocusSwell())
        {
            // vista previa: el swell y después la palabra (hasta su final + un respiro)
            const int L = sw->audio.getNumSamples();
            const auto wEnd = take->words[(size_t) sw->wordIndex].end;
            const int tail = (int) juce::jmin ((juce::int64) (2.5 * take->sampleRate),
                                               juce::jmax ((juce::int64) (0.6 * take->sampleRate), wEnd - sw->onset + (juce::int64) (0.35 * take->sampleRate)),
                                               take->length() - sw->onset);
            snap->preview.setSize (2, L + juce::jmax (0, tail));
            snap->preview.clear();
            snap->preview.copyFrom (0, 0, sw->audio, 0, 0, L);
            snap->preview.copyFrom (1, 0, sw->audio, 1, 0, L);
            if (tail > 0)
                for (int c = 0; c < 2; ++c)
                    snap->preview.copyFrom (c, L, take->audio, c, (int) sw->onset, tail);
            snap->previewSwellLength = L;
        }
    }
    previewLen.store (snap->preview.getNumSamples());
    live.store (snap.get(), std::memory_order_release);
    snapshots.emplace_back (juce::Time::getMillisecondCounter(), std::move (snap));
}

// ---------------------------------------------------------------------------------------------
// LISTEN
void InhaleProcessor::toggleListen()
{
    if (previewPos.load() >= 0) { previewPos.store (-1); return; }
    if (previewLen.load() > 0) previewPos.store (0);
}

float InhaleProcessor::getListenProgress() const
{
    const int p = previewPos.load(), len = previewLen.load();
    return (p < 0 || len <= 0) ? -1.0f : (float) p / (float) len;
}

float InhaleProcessor::getPreviewSwellFraction() const
{
    auto* s = live.load();
    if (s == nullptr || s->preview.getNumSamples() == 0) return 0.7f;
    return (float) s->previewSwellLength / (float) s->preview.getNumSamples();
}

// ---------------------------------------------------------------------------------------------
// exportar
juce::File InhaleProcessor::swellFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("INHALE Swells");
    f.createDirectory();
    return f;
}

juce::File InhaleProcessor::writeSwellFile (const juce::File& target)
{
    auto sw = getFocusSwell();
    if (sw == nullptr || sw->audio.getNumSamples() == 0) return {};

    juce::File file = target;
    if (file == juce::File())
    {
        const auto s = currentSettings();
        auto name = juce::String ("INHALE ") + modeName (s.mode) + " " + patternName (s.pattern) + " "
                  + lengthLabel (s.lengthIndex).replaceCharacter ('/', '-') + " W" + juce::String (sw->wordIndex + 1)
                  + " " + juce::Time::getCurrentTime().formatted ("%H%M%S");
        file = swellFolder().getChildFile (juce::File::createLegalFileName (name) + ".wav");
    }
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return {};
    auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions()
                                               .withSampleRate (sw->sampleRate)
                                               .withNumChannels (2)
                                               .withBitsPerSample (24));
    if (writer == nullptr) return {};
    writer->writeFromAudioSampleBuffer (sw->audio, 0, sw->audio.getNumSamples());
    writer.reset();
    return file;
}

// ---------------------------------------------------------------------------------------------
// patrón propio
void InhaleProcessor::togglePad (int lane, int step)
{
    step = juce::jlimit (0, 15, step);
    const auto s = currentSettings();
    if (s.pattern != patUser)
    {
        patternToMasks (s.rhythm(), userL, userR);
        setParam (pid::pattern, (float) patUser);
        lastPattern = patUser;
    }
    const auto bit = (juce::uint16) (1u << step);
    if (s.space == spacePingPong)
    {
        if (lane == 0) userL ^= bit; else userR ^= bit;
    }
    else
    {
        const bool on = ((userL | userR) & bit) != 0;
        if (on) { userL &= (juce::uint16) ~bit; userR &= (juce::uint16) ~bit; }
        else    { userL |= bit; userR |= bit; }
    }
    presetModified.store (true);
    paramsChanged.store (true);
}

// ---------------------------------------------------------------------------------------------
// parámetros y timer
void InhaleProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == pid::live) return;
    paramsChanged.store (true);
    if (! applyingPreset && id != pid::sync && id != pid::bpm) presetModified.store (true);
}

void InhaleProcessor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();

    if (recorder.state() == Recorder::finished)
        if (auto t = recorder.collect())
            setTake (std::shared_ptr<Take> (t.release()));

    if (needsResample)
    {
        needsResample = false;
        if (take != nullptr && std::abs (take->sampleRate - currentSampleRate) > 0.5)
        {
            take = resampleTake (*take, currentSampleRate);
            requestRender();
        }
        publishSnapshot();
    }

    // AZAR: cada vez que se elige, un ritmo nuevo
    const int pat = juce::roundToInt (apvts.getRawParameterValue (pid::pattern)->load());
    if (pat != lastPattern)
    {
        if (pat == patRandom) randomSeed = (juce::uint32) juce::Random::getSystemRandom().nextInt (1 << 30) + 1;
        lastPattern = pat;
        paramsChanged.store (true);
    }

    if (paramsChanged.exchange (false))
    {
        renderDirty = true;
        dirtySince = now;
    }
    if (take != nullptr && std::abs (getBpm() - lastRenderBpm) > 0.01 && ! renderDirty)
    {
        renderDirty = true;
        dirtySince = now;
    }
    if (renderDirty && now - dirtySince > 60)
        requestRender();

    {
        std::vector<std::shared_ptr<const Swell>> result;
        int id = -1;
        {
            const juce::ScopedLock sl (jobLock);
            if (pendingResultId >= 0)
            {
                result = std::move (pendingSwells);
                id = pendingResultId;
                pendingResultId = -1;
            }
        }
        if (id >= 0) installResult (std::move (result), id);
    }

    // borra las instantáneas viejas (el audio ya no puede estar leyéndolas)
    auto* current = live.load();
    snapshots.erase (std::remove_if (snapshots.begin(), snapshots.end(), [&] (const auto& p)
                     { return p.second.get() != current && now - p.first > 2000; }),
                     snapshots.end());
}

void InhaleProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

// ---------------------------------------------------------------------------------------------
// presets
juce::File InhaleProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ECO Audio").getChildFile ("INHALE").getChildFile ("Presets");
}

std::vector<InhaleProcessor::PresetItem> InhaleProcessor::getPresetList() const
{
    std::vector<PresetItem> list;
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        list.push_back ({ f[(size_t) i].name, false, i, {} });
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.inhalepreset");
    files.sort();
    for (auto& file : files)
        list.push_back ({ file.getFileNameWithoutExtension(), true, -1, file });
    return list;
}

void InhaleProcessor::applyValues (const std::vector<std::pair<const char*, float>>& values)
{
    applyingPreset = true;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (id == pid::live || id == pid::sync || id == pid::bpm) continue;
            rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    for (auto& [id, v] : values) setParam (id, v);
    applyingPreset = false;
    presetModified.store (false);
    paramsChanged.store (true);
}

void InhaleProcessor::loadPreset (const PresetItem& item)
{
    if (! item.user)
    {
        const auto& f = factoryPresets();
        if (item.factoryIndex < 0 || item.factoryIndex >= (int) f.size()) return;
        userL = userR = 0;
        applyValues (f[(size_t) item.factoryIndex].values);
        presetName = item.name;
        currentProgram = item.factoryIndex;
        return;
    }

    auto xml = juce::XmlDocument::parse (item.file);
    if (xml == nullptr || ! xml->hasTagName ("INHALE_PRESET")) return;
    std::vector<std::pair<juce::String, float>> vals;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        vals.emplace_back (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
    std::vector<std::pair<const char*, float>> v;
    for (auto& [id, val] : vals) v.emplace_back (id.toRawUTF8(), val);
    userL = (juce::uint16) xml->getIntAttribute ("userL", 0);
    userR = (juce::uint16) xml->getIntAttribute ("userR", 0);
    applyValues (v);
    lastPattern = juce::roundToInt (apvts.getRawParameterValue (pid::pattern)->load());
    presetName = item.name;
}

void InhaleProcessor::stepPreset (int delta)
{
    const auto list = getPresetList();
    if (list.empty()) return;
    int cur = 0;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == presetName) { cur = i; break; }
    const int next = (cur + delta + (int) list.size()) % (int) list.size();
    loadPreset (list[(size_t) next]);
}

bool InhaleProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    juce::XmlElement xml ("INHALE_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("userL", (int) userL);
    xml.setAttribute ("userR", (int) userR);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (id == pid::live || id == pid::sync || id == pid::bpm) continue;
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", rp->convertFrom0to1 (rp->getValue()));
        }
    auto folder = userPresetFolder();
    folder.createDirectory();
    if (! xml.writeTo (folder.getChildFile (name + ".inhalepreset"))) return false;
    presetName = name;
    presetModified.store (false);
    return true;
}

void InhaleProcessor::resetToDefault()
{
    loadPreset ({ factoryPresets().front().name, false, 0, {} });
}

int InhaleProcessor::getNumPrograms()                       { return (int) factoryPresets().size(); }
int InhaleProcessor::getCurrentProgram()                    { return currentProgram; }
const juce::String InhaleProcessor::getProgramName (int i)
{
    const auto& f = factoryPresets();
    return i >= 0 && i < (int) f.size() ? juce::String (f[(size_t) i].name) : juce::String();
}
void InhaleProcessor::setCurrentProgram (int i)
{
    const auto& f = factoryPresets();
    if (i >= 0 && i < (int) f.size()) loadPreset ({ f[(size_t) i].name, false, i, {} });
}

// ---------------------------------------------------------------------------------------------
// estado (proyecto del DAW): parámetros, palabras elegidas y la toma completa
juce::ValueTree InhaleProcessor::takeToTree() const
{
    juce::ValueTree t ("TAKE");
    if (take == nullptr) return t;
    t.setProperty ("name", take->name, nullptr);
    t.setProperty ("rate", take->sampleRate, nullptr);
    t.setProperty ("timeline", take->timelineSec, nullptr);
    juce::StringArray w;
    for (auto& word : take->words) w.add (juce::String (word.start) + ":" + juce::String (word.end));
    t.setProperty ("words", w.joinIntoString (","), nullptr);

    // audio: 16 bits intercalado, comprimido
    const int len = (int) take->length();
    juce::MemoryBlock pcm ((size_t) len * 4);
    auto* d = static_cast<juce::int16*> (pcm.getData());
    for (int i = 0; i < len; ++i)
        for (int c = 0; c < 2; ++c)
            d[i * 2 + c] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (take->audio.getSample (c, i) * 32767.0f));
    juce::MemoryOutputStream mos;
    {
        juce::GZIPCompressorOutputStream gz (mos, 6);
        gz.write (pcm.getData(), pcm.getSize());
    }
    t.setProperty ("length", len, nullptr);
    t.setProperty ("audio", mos.getMemoryBlock(), nullptr);
    return t;
}

void InhaleProcessor::takeFromTree (const juce::ValueTree& t, const juce::ValueTree& ui)
{
    std::shared_ptr<Take> nt;
    if (t.isValid() && t.hasProperty ("audio"))
    {
        nt = std::make_shared<Take>();
        nt->name = t.getProperty ("name").toString();
        nt->sampleRate = (double) t.getProperty ("rate", 48000.0);
        nt->timelineSec = (double) t.getProperty ("timeline", -1.0);
        const int len = (int) t.getProperty ("length", 0);
        if (auto* mb = t.getProperty ("audio").getBinaryData(); mb != nullptr && len > 0)
        {
            juce::MemoryInputStream mis (*mb, false);
            juce::GZIPDecompressorInputStream gz (mis);
            juce::MemoryBlock pcm;
            gz.readIntoMemoryBlock (pcm);
            const int n = juce::jmin (len, (int) (pcm.getSize() / 4));
            nt->audio.setSize (2, juce::jmax (1, n));
            nt->audio.clear();
            auto* d = static_cast<const juce::int16*> (pcm.getData());
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < 2; ++c)
                    nt->audio.setSample (c, i, d[i * 2 + c] / 32767.0f);
        }
        nt->analyse();
        nt->words.clear();
        for (auto& s : juce::StringArray::fromTokens (t.getProperty ("words").toString(), ",", ""))
            if (s.contains (":"))
                nt->words.push_back ({ s.upToFirstOccurrenceOf (":", false, false).getLargeIntValue(),
                                       s.fromFirstOccurrenceOf (":", false, false).getLargeIntValue() });
        if (std::abs (nt->sampleRate - currentSampleRate) > 0.5)
            nt = resampleTake (*nt, currentSampleRate);
    }

    take = nt;
    selection.clear();
    if (take != nullptr)
        for (auto& s : juce::StringArray::fromTokens (ui.getProperty ("selection").toString(), ",", ""))
            if (s.isNotEmpty() && s.getIntValue() < (int) take->words.size()) selection.push_back (s.getIntValue());
    focusWord = (int) ui.getProperty ("focus", selection.empty() ? -1 : selection.front());
    if (! isSelected (focusWord)) focusWord = selection.empty() ? -1 : selection.front();
    swells.clear();
    requestRender();
    publishSnapshot();
}

void InhaleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("INHALE");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (apvts.copyState(), nullptr);

    juce::ValueTree ui ("UI");
    juce::StringArray sel;
    for (auto s : selection) sel.add (juce::String (s));
    ui.setProperty ("selection", sel.joinIntoString (","), nullptr);
    ui.setProperty ("focus", focusWord, nullptr);
    ui.setProperty ("userL", (int) userL, nullptr);
    ui.setProperty ("userR", (int) userR, nullptr);
    ui.setProperty ("seed", (int) randomSeed, nullptr);
    ui.setProperty ("preset", presetName, nullptr);
    ui.setProperty ("modified", presetModified.load(), nullptr);
    ui.setProperty ("scale", uiScale, nullptr);
    root.appendChild (ui, nullptr);
    root.appendChild (takeToTree(), nullptr);

    juce::MemoryOutputStream mos (destData, false);
    root.writeToStream (mos);
}

void InhaleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.isValid() || ! root.hasType ("INHALE")) return;

    const auto ui = root.getChildWithName ("UI");

    // Los parámetros se restauran al momento, desde cualquier hilo: el DAW puede leerlos justo después.
    applyingPreset = true;
    if (const auto params = root.getChildWithName (apvts.state.getType()); params.isValid())
    {
        apvts.replaceState (params);

        // Un interruptor guarda el valor tal cual le llega (0.3 = apagado). Si el estado dice "apagado",
        // replaceState no lo toca y el DAW seguiría viendo 0.3: se deja en el valor exacto.
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            {
                const float exact = rp->convertTo0to1 (apvts.getRawParameterValue (rp->paramID)->load());
                if (std::abs (rp->getValue() - exact) > 1.0e-6f)
                    rp->setValueNotifyingHost (exact);
            }
    }
    applyingPreset = false;
    presetModified.store ((bool) ui.getProperty ("modified", false));

    // La toma, la selección y lo que comparte con la interfaz se cambia en el hilo de mensajes.
    auto apply = [this, root, ui]
    {
        userL = (juce::uint16) (int) ui.getProperty ("userL", 0);
        userR = (juce::uint16) (int) ui.getProperty ("userR", 0);
        randomSeed = (juce::uint32) (int) ui.getProperty ("seed", 1);
        presetName = ui.getProperty ("preset", "Default").toString();
        uiScale = (float) ui.getProperty ("scale", 0.0f);
        lastPattern = juce::roundToInt (apvts.getRawParameterValue (pid::pattern)->load());

        takeFromTree (root.getChildWithName ("TAKE"), ui);
    };

    if (juce::MessageManager::existsAndIsCurrentThread()) { apply(); return; }

    // si el DAW borra el plugin antes de que llegue el mensaje, no se hace nada
    juce::MessageManager::callAsync ([weak = juce::WeakReference<InhaleProcessor> (this), apply]
    {
        if (weak != nullptr) apply();
    });
}

// =============================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InhaleProcessor();
}
