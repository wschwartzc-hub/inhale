#include "ExProcessor.h"
#include "ExEditor.h"
#include "ExPresets.h"
#include "Catalog.h"
#include "I18n.h"
#include "fx/ExDsp.h"

using namespace exhale;
using inhale::Take;
using inhale::TakePtr;
using inhale::Recorder;
using inhale::T;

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
    auto words = t->words;
    t->analyse();
    t->words = words;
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

// valores de ENTRADA, SALIDA, DUCK y MEZCLA según el tipo de efecto
struct SendDefaults { float fadeIn, fadeOut, duck, mix; };
SendDefaults kindDefaults (bool insert)
{
    return insert ? SendDefaults { 0.0f, 0.0f, 4.5f, insertMixDefault } : SendDefaults { 1.5f, 3.0f, 4.5f, sendMixDefault };
}

juce::uint32 newSeed()   { return (juce::uint32) juce::Random::getSystemRandom().nextInt (1 << 30) + 1; }

void writeWav (const juce::File& file, const juce::AudioBuffer<float>& b, double sr, bool& ok)
{
    ok = false;
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return;
    auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr) return;
    ok = writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace

// =============================================================================================
class ExhaleProcessor::RenderThread : public juce::Thread
{
public:
    explicit RenderThread (ExhaleProcessor& p) : juce::Thread ("EXHALE render"), owner (p) {}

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
                if (job.take != cacheTake) { cache.clear(); cacheTake = job.take; }

                std::map<int, RegionRenderPtr> out;
                bool aborted = false;
                for (auto& [uid, region] : job.regions)
                {
                    if (threadShouldExit()) return;
                    if (owner.jobCounter.load() != job.id) { aborted = true; break; }
                    out[uid] = get (*job.take, region, job.bpm);
                }
                if (! aborted)
                {
                    const juce::ScopedLock sl (owner.jobLock);
                    owner.pendingResult = { std::move (out), job.id };
                    lastDone = job.id;
                }
                owner.renderBusy.store (false);
            }
        }
    }

private:
    // lo ya hecho con la misma región, los mismos ajustes y el mismo tempo se reutiliza
    RegionRenderPtr get (const Take& t, const Region& r, double bpm)
    {
        for (auto& c : cache)
            if (c.region.start == r.start && c.region.end == r.end && c.region.seed == r.seed
                && c.region.fx.sameSound (r.fx) && std::abs (c.bpm - bpm) < 1.0e-6)
                return c.render;
        auto rr = std::make_shared<const RegionRender> (renderRegion (t, r, bpm));
        cache.push_back ({ r, bpm, rr });
        if (cache.size() > 32) cache.erase (cache.begin());
        return rr;
    }

    struct Cached { Region region; double bpm; RegionRenderPtr render; };
    ExhaleProcessor& owner;
    int lastDone = 0;
    std::vector<Cached> cache;
    TakePtr cacheTake;
};

// =============================================================================================
ExhaleProcessor::ExhaleProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout (&familyForNames))
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.addParameterListener (wp->getParameterID(), this);
    liveParam = apvts.getRawParameterValue (pid::live);
    wrapParam = apvts.getRawParameterValue (pid::wrap);

    renderThread = std::make_unique<RenderThread> (*this);
    renderThread->startThread (juce::Thread::Priority::low);
    startTimerHz (30);
}

ExhaleProcessor::~ExhaleProcessor()
{
    stopTimer();
    renderThread->signalThreadShouldExit();
    renderThread->notify();
    renderThread->stopThread (4000);
    live.store (nullptr);
    snapshots.clear();
}

bool ExhaleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void ExhaleProcessor::prepareToPlay (double sampleRate, int)
{
    if (std::abs (sampleRate - currentSampleRate) > 0.5) needsResample = true;
    currentSampleRate = sampleRate;
}

void ExhaleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    // IN: las regiones suenan en la línea de tiempo (las inserciones reemplazan la voz que entra)
    if (liveParam->load() > 0.5f && playing && hasTransport && recorder.state() != Recorder::recording)
    {
        const int chans = juce::jmin (2, outCh);
        for (const auto& e : snap->entries)
        {
            const auto& r = *e.render;
            if (! r.insert || e.from > 0) continue;
            const juce::int64 a = juce::jmax (time, e.start), b = juce::jmin (time + n, e.start + (juce::int64) r.dryGain.size());
            for (int c = 0; c < chans; ++c)
            {
                auto* x = buffer.getWritePointer (c);
                for (auto t = a; t < b; ++t)
                    x[t - time] *= r.dryGain[(size_t) (t - e.start)];
            }
        }
        for (const auto& e : snap->entries)
        {
            const auto& a = e.render->add;
            const juce::int64 len = a.getNumSamples();
            const juce::int64 s0 = juce::jmax (time, e.start + e.from), s1 = juce::jmin (time + n, e.start + len);
            if (s1 <= s0) continue;
            addTo (buffer, outCh, a, (int) (s0 - time), (int) (s0 - e.start), (int) (s1 - s0));
        }
    }

    // ESCUCHAR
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

juce::AudioProcessorEditor* ExhaleProcessor::createEditor()
{
    return new ExhaleEditor (*this);
}

// ---------------------------------------------------------------------------------------------
// toma
void ExhaleProcessor::setTake (std::shared_ptr<Take> t, bool autoRegion)
{
    if (t != nullptr && std::abs (t->sampleRate - currentSampleRate) > 0.5)
        t = resampleTake (*t, currentSampleRate);
    {
        const juce::ScopedLock sl (stateLock);
        take = t;
        slots.clear();
        focus = -1;
    }
    renders.clear();
    previewPos.store (-1);

    // una región lista en la última palabra (lo más común: el throw al final de la frase)
    if (autoRegion && take != nullptr && ! take->words.empty())
    {
        const int last = (int) take->words.size() - 1;
        addRegion (take->words[(size_t) last].start, take->wordEnd (last));
    }
    requestRender();
    publishSnapshot();
}

bool ExhaleProcessor::loadAudioFile (const juce::File& file, juce::String* error)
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

void ExhaleProcessor::clearTake()
{
    recorder.cancel();
    setTake (nullptr);
}

void ExhaleProcessor::toggleRecord()
{
    previewPos.store (-1);
    const auto s = recorder.state();
    if (s == Recorder::armed || s == Recorder::recording) recorder.stop();
    else                                                  recorder.arm (currentSampleRate, maxTakeSeconds);
}

// ---------------------------------------------------------------------------------------------
// regiones
juce::int64 ExhaleProcessor::minRegionSamples() const
{
    return (juce::int64) (0.03 * (take != nullptr ? take->sampleRate : currentSampleRate));
}

void ExhaleProcessor::sortSlots()
{
    const int focusUid = focus >= 0 && focus < (int) slots.size() ? slots[(size_t) focus].uid : -1;
    std::sort (slots.begin(), slots.end(), [] (const Slot& a, const Slot& b) { return a.region.start < b.region.start; });
    focus = -1;
    for (int i = 0; i < (int) slots.size(); ++i)
        if (slots[(size_t) i].uid == focusUid) focus = i;
}

void ExhaleProcessor::regionLimits (int index, juce::int64& minStart, juce::int64& maxEnd) const
{
    minStart = 0;
    maxEnd = take != nullptr ? take->length() : 0;
    if (index > 0 && index <= (int) slots.size())                   minStart = slots[(size_t) index - 1].region.end;
    if (index >= 0 && index + 1 < (int) slots.size())                maxEnd = slots[(size_t) index + 1].region.start;
}

int ExhaleProcessor::addRegion (juce::int64 start, juce::int64 end)
{
    if (take == nullptr || (int) slots.size() >= maxRegions) return -1;
    if (end < start) std::swap (start, end);
    const auto len = take->length(), minLen = minRegionSamples();
    start = juce::jlimit ((juce::int64) 0, len, start);
    end = juce::jlimit ((juce::int64) 0, len, juce::jmax (end, start + minLen));
    for (auto& s : slots)
    {
        if (start >= s.region.start && start < s.region.end) return -1;     // empieza dentro de otra
        if (start < s.region.start && end > s.region.start) end = s.region.start;
    }
    if (end - start < minLen) return -1;

    Slot sl;
    sl.region.start = start;
    sl.region.end = end;
    sl.region.fx = currentFx();
    sl.region.seed = newSeed();
    sl.uid = nextUid();
    sl.preset = getPresetName();
    sl.modified = isPresetModified();
    {
        const juce::ScopedLock lock (stateLock);
        slots.push_back (sl);
        focus = (int) slots.size() - 1;
        sortSlots();
    }
    requestRender();
    publishSnapshot();
    return focus;
}

void ExhaleProcessor::removeRegion (int index)
{
    if (index < 0 || index >= (int) slots.size()) return;
    renders.erase (slots[(size_t) index].uid);
    bool reload = false;
    {
        const juce::ScopedLock lock (stateLock);
        slots.erase (slots.begin() + index);
        if (slots.empty())          focus = -1;
        else if (index == focus)    { focus = juce::jmin (index, (int) slots.size() - 1); reload = true; }
        else if (index < focus)     --focus;
    }
    if (reload) loadFxIntoParams (slots[(size_t) focus].region.fx);
    requestRender();
    publishSnapshot();
}

void ExhaleProcessor::clearRegions()
{
    {
        const juce::ScopedLock lock (stateLock);
        slots.clear();
        focus = -1;
    }
    renders.clear();
    previewPos.store (-1);
    requestRender();
    publishSnapshot();
}

void ExhaleProcessor::setRegionBounds (int index, juce::int64 start, juce::int64 end)
{
    if (index < 0 || index >= (int) slots.size() || take == nullptr) return;
    juce::int64 lo, hi;
    regionLimits (index, lo, hi);
    const auto minLen = minRegionSamples();
    if (hi - lo < minLen) return;
    start = juce::jlimit (lo, hi - minLen, start);
    end = juce::jlimit (start + minLen, hi, end);
    auto& r = slots[(size_t) index].region;
    if (r.start == start && r.end == end) return;
    {
        const juce::ScopedLock lock (stateLock);
        r.start = start;
        r.end = end;
    }
    renderDirty = true;                       // se vuelve a hacer cuando el mouse se queda quieto
    dirtySince = juce::Time::getMillisecondCounter();
}

void ExhaleProcessor::focusRegion (int index)
{
    if (index < 0 || index >= (int) slots.size() || index == focus) return;
    {
        const juce::ScopedLock lock (stateLock);
        focus = index;
    }
    loadFxIntoParams (slots[(size_t) index].region.fx);
    previewPos.store (-1);
    publishSnapshot();
}

RegionFx ExhaleProcessor::currentFx() const
{
    auto val = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto idx = [&] (const char* id) { return juce::roundToInt (val (id)); };
    RegionFx f;
    f.family = juce::jlimit (0, numFamilies - 1, idx (pid::family));
    f.effect = juce::jlimit (0, 7, idx (pid::effect));
    for (int i = 0; i < 4; ++i) f.k[(size_t) i] = val (pid::knobs[i]);
    f.tail = juce::jlimit (0, numTails - 1, idx (pid::tail));
    f.pattern = juce::jlimit (0, numPatterns - 1, idx (pid::pattern));
    f.space = juce::jlimit (0, numSpaces - 1, idx (pid::space));
    f.withVoice = val (pid::withVoice) > 0.5f;
    f.fadeIn = val (pid::fadeIn);
    f.fadeOut = val (pid::fadeOut);
    f.duck = val (pid::duck);
    f.mix = val (pid::mix);
    return f;
}

void ExhaleProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float v = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - v) > 1.0e-6f)
            p->setValueNotifyingHost (v);
    }
}

void ExhaleProcessor::loadFxIntoParams (const RegionFx& f)
{
    loadingParams = true;
    setParam (pid::family, (float) f.family);
    setParam (pid::effect, (float) f.effect);
    for (int i = 0; i < 4; ++i) setParam (pid::knobs[i], f.k[(size_t) i]);
    setParam (pid::tail, (float) f.tail);
    setParam (pid::pattern, (float) f.pattern);
    setParam (pid::space, (float) f.space);
    setParam (pid::withVoice, f.withVoice ? 1.0f : 0.0f);
    setParam (pid::fadeIn, f.fadeIn);
    setParam (pid::fadeOut, f.fadeOut);
    setParam (pid::duck, f.duck);
    setParam (pid::mix, f.mix);
    loadingParams = false;
}

void ExhaleProcessor::chooseEffect (int family, int effect)
{
    family = juce::jlimit (0, numFamilies - 1, family);
    effect = juce::jlimit (0, 7, effect);
    const bool wasInsert = currentFx().insert();
    const auto inf = fx::info (family, effect);
    setParam (pid::family, (float) family);
    setParam (pid::effect, (float) effect);
    for (int i = 0; i < 4; ++i) setParam (pid::knobs[i], inf.defaults[(size_t) i]);
    if (isInsert (family, effect) != wasInsert)
    {
        const auto d = kindDefaults (isInsert (family, effect));
        setParam (pid::fadeIn, d.fadeIn);
        setParam (pid::fadeOut, d.fadeOut);
        setParam (pid::duck, d.duck);
        setParam (pid::mix, d.mix);
    }
    syncFocusFromParams();
}

// Los parámetros (perillas, automatización del DAW) mandan sobre la región elegida
void ExhaleProcessor::syncFocusFromParams()
{
    const auto f = currentFx();
    if (focus >= 0 && focus < (int) slots.size())
    {
        auto& r = slots[(size_t) focus].region;
        if (f != r.fx)
        {
            const bool sound = ! f.sameSound (r.fx);
            const juce::ScopedLock lock (stateLock);
            if (f.pattern == patRandom && r.fx.pattern != patRandom) r.seed = newSeed();   // AZAR: un ritmo nuevo
            r.fx = f;
            if (sound)
            {
                renderDirty = true;
                dirtySince = juce::Time::getMillisecondCounter();
            }
        }
    }
    if (userEdited.exchange (false))
    {
        const juce::ScopedLock lock (stateLock);
        if (focus >= 0 && focus < (int) slots.size()) slots[(size_t) focus].modified = true;
        else                                          templateModified = true;
    }
}

// ---------------------------------------------------------------------------------------------
// render
double ExhaleProcessor::getBpm() const
{
    const double h = hostBpm.load();
    if (apvts.getRawParameterValue (pid::sync)->load() > 0.5f && h > 0.0) return juce::jlimit (20.0, 400.0, h);
    return apvts.getRawParameterValue (pid::bpm)->load();
}

void ExhaleProcessor::requestRender()
{
    RenderJob j;
    j.take = take;
    if (take != nullptr)
        for (auto& s : slots) j.regions.emplace_back (s.uid, s.region);
    j.bpm = getBpm();
    j.id = ++jobCounter;
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = j;
    }
    lastRenderBpm = j.bpm;
    renderDirty = false;
    if (j.regions.empty())
    {
        renders.clear();
        ++renderVersion;
        publishSnapshot();
        return;
    }
    renderThread->notify();
}

void ExhaleProcessor::renderNow()
{
    std::map<int, RegionRenderPtr> out;
    const double bpm = getBpm();
    if (take != nullptr)
        for (auto& s : slots)
            out[s.uid] = std::make_shared<const RegionRender> (renderRegion (*take, s.region, bpm));
    const int id = ++jobCounter;
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = RenderJob { take, {}, bpm, id };
        for (auto& s : slots) pendingJob.regions.emplace_back (s.uid, s.region);
        pendingResult = {};
    }
    lastRenderBpm = bpm;
    renderDirty = false;
    renders = std::move (out);
    ++renderVersion;
    publishSnapshot();
}

RegionRenderPtr ExhaleProcessor::getRender (int i) const
{
    if (i < 0 || i >= (int) slots.size()) return {};
    auto it = renders.find (slots[(size_t) i].uid);
    return it != renders.end() ? it->second : RegionRenderPtr();
}

void ExhaleProcessor::publishSnapshot()
{
    auto snap = std::make_unique<ExPlayback>();
    if (take != nullptr)
    {
        std::vector<RegionRenderPtr> list;
        for (int i = 0; i < (int) slots.size(); ++i)
            if (auto r = getRender (i)) list.push_back (r);

        if (take->hasTimeline())
        {
            const auto base = (juce::int64) std::llround (take->timelineSec * currentSampleRate);
            const auto takeLen = take->length();
            const bool wrap = wrapParam->load() > 0.5f;
            for (auto& r : list)
            {
                snap->entries.push_back ({ base + r->start, 0, r });
                // VUELTA: lo que pasa del final de la toma suena también al principio (en un loop)
                if (wrap && r->start + r->add.getNumSamples() > takeLen)
                    snap->entries.push_back ({ base + r->start - takeLen, (int) (takeLen - r->start), r });
            }
        }

        if (focus >= 0)
            if (auto f = getRender (focus))
            {
                // ESCUCHAR: un respiro antes de la región, la región y toda su cola
                const double sr = take->sampleRate;
                const auto from = juce::jmax ((juce::int64) 0, f->start - (juce::int64) (0.25 * sr));
                const auto to = f->start + juce::jmax (f->length, f->add.getNumSamples()) + (juce::int64) (0.15 * sr);
                const int len = (int) juce::jlimit ((juce::int64) 1, (juce::int64) (40.0 * sr), to - from);
                snap->preview = composeRange (*take, list, from, len);
                dsp::fadeIn (snap->preview, (int) (0.005 * sr));
                dsp::fadeOut (snap->preview, (int) (0.03 * sr));
                snap->previewStart = from;
            }
    }
    previewLen.store (snap->preview.getNumSamples());
    previewStartSample.store (snap->previewStart);
    if (previewPos.load() >= snap->preview.getNumSamples()) previewPos.store (-1);
    live.store (snap.get(), std::memory_order_release);
    snapshots.emplace_back (juce::Time::getMillisecondCounter(), std::move (snap));
}

// ---------------------------------------------------------------------------------------------
// ESCUCHAR
void ExhaleProcessor::toggleListen()
{
    if (previewPos.load() >= 0) { previewPos.store (-1); return; }
    if (previewLen.load() > 0) previewPos.store (0);
}

float ExhaleProcessor::getListenProgress() const
{
    const int p = previewPos.load(), len = previewLen.load();
    return (p < 0 || len <= 0) ? -1.0f : (float) p / (float) len;
}

juce::int64 ExhaleProcessor::getListenSample() const
{
    const int p = previewPos.load();
    return p < 0 ? -1 : previewStartSample.load() + p;
}

// ---------------------------------------------------------------------------------------------
// exportar
juce::File ExhaleProcessor::exportFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("EXHALE Throws");
    f.createDirectory();
    return f;
}

juce::File ExhaleProcessor::writeRegionFile (int i, const juce::File& target)
{
    auto r = getRender (i);
    if (take == nullptr || r == nullptr) return {};
    const auto& fx = slots[(size_t) i].region.fx;
    auto buf = regionFile (*take, *r, fx.withVoice);
    safetyLimit (buf, take->sampleRate);

    juce::File file = target;
    if (file == juce::File())
    {
        auto name = juce::String ("EXHALE R") + juce::String (i + 1) + " " + effectName (fx.family, fx.effect)
                  + (fx.insert() || fx.withVoice ? T (" CON VOZ", " WITH VOICE") : juce::String())
                  + " " + juce::String (juce::roundToInt (getBpm())) + " BPM " + juce::Time::getCurrentTime().formatted ("%H%M%S");
        file = exportFolder().getChildFile (juce::File::createLegalFileName (name) + ".wav");
    }
    bool ok = false;
    writeWav (file, buf, take->sampleRate, ok);
    return ok ? file : juce::File();
}

juce::AudioBuffer<float> ExhaleProcessor::fullTrack() const
{
    if (take == nullptr) return {};
    std::vector<RegionRenderPtr> list;
    for (int i = 0; i < (int) slots.size(); ++i)
        if (auto r = getRender (i)) list.push_back (r);
    auto buf = composeTrack (*take, list);
    if (wrapParam->load() > 0.5f) buf = wrapTrack (buf, (int) take->length());
    safetyLimit (buf, take->sampleRate);
    return buf;
}

juce::File ExhaleProcessor::writeFullTrackFile (const juce::File& target)
{
    if (take == nullptr) return {};
    const auto buf = fullTrack();
    juce::File file = target;
    if (file == juce::File())
    {
        auto name = juce::String ("EXHALE ") + T ("PISTA COMPLETA", "FULL TRACK") + " "
                  + (take->name.isNotEmpty() ? take->name + " " : juce::String())
                  + juce::Time::getCurrentTime().formatted ("%H%M%S");
        file = exportFolder().getChildFile (juce::File::createLegalFileName (name) + ".wav");
    }
    bool ok = false;
    writeWav (file, buf, take->sampleRate, ok);
    return ok ? file : juce::File();
}

// ---------------------------------------------------------------------------------------------
// parámetros y timer
void ExhaleProcessor::parameterChanged (const juce::String& id, float value)
{
    if (id == pid::family) familyForNames.store (juce::jlimit (0, numFamilies - 1, juce::roundToInt (value)));
    if (id == pid::live || id == pid::sync || id == pid::bpm) return;
    paramsChanged.store (true);
    if (! pid::isGlobal (id) && ! loadingParams.load()) userEdited.store (true);
}

void ExhaleProcessor::timerCallback()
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
            const double ratio = take->sampleRate / currentSampleRate;
            const juce::ScopedLock lock (stateLock);
            take = resampleTake (*take, currentSampleRate);
            for (auto& s : slots)
            {
                s.region.start = juce::jlimit ((juce::int64) 0, take->length(), (juce::int64) std::llround (s.region.start / ratio));
                s.region.end = juce::jlimit (s.region.start, take->length(), (juce::int64) std::llround (s.region.end / ratio));
            }
            renders.clear();
            requestRender();
        }
        publishSnapshot();
    }

    if (paramsChanged.exchange (false))
    {
        syncFocusFromParams();
        publishSnapshot();     // VUELTA cambia lo que suena en la línea de tiempo
    }
    if (take != nullptr && ! slots.empty() && std::abs (getBpm() - lastRenderBpm) > 0.01 && ! renderDirty)
    {
        renderDirty = true;
        dirtySince = now;
    }
    if (renderDirty && now - dirtySince > 60)
        requestRender();

    {
        RenderResult result;
        {
            const juce::ScopedLock sl (jobLock);
            if (pendingResult.id >= 0)
            {
                result = std::move (pendingResult);
                pendingResult = {};
            }
        }
        if (result.id >= 0 && result.id == jobCounter.load())
        {
            renders = std::move (result.renders);
            ++renderVersion;
            publishSnapshot();
        }
    }

    // borra las instantáneas viejas (el audio ya no puede estar leyéndolas)
    auto* current = live.load();
    snapshots.erase (std::remove_if (snapshots.begin(), snapshots.end(), [&] (const auto& p)
                     { return p.second.get() != current && now - p.first > 2000; }),
                     snapshots.end());
}

// ---------------------------------------------------------------------------------------------
// presets
juce::File ExhaleProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ECO Audio").getChildFile ("EXHALE").getChildFile ("Presets");
}

std::vector<ExhaleProcessor::PresetItem> ExhaleProcessor::getPresetList() const
{
    std::vector<PresetItem> list;
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        list.push_back ({ f[(size_t) i].name, false, i, {} });
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.exhalepreset");
    files.sort();
    for (auto& file : files)
        list.push_back ({ file.getFileNameWithoutExtension(), true, -1, file });
    return list;
}

void ExhaleProcessor::applyPresetValues (int family, int effect, const std::vector<std::pair<juce::String, float>>& values)
{
    family = juce::jlimit (0, numFamilies - 1, family);
    effect = juce::jlimit (0, 7, effect);
    RegionFx f;
    f.family = family;
    f.effect = effect;
    f.k = fx::info (family, effect).defaults;
    const auto d = kindDefaults (isInsert (family, effect));
    f.fadeIn = d.fadeIn; f.fadeOut = d.fadeOut; f.duck = d.duck; f.mix = d.mix;
    for (auto& [id, v] : values)
    {
        for (int i = 0; i < 4; ++i) if (id == pid::knobs[i]) f.k[(size_t) i] = juce::jlimit (0.0f, 10.0f, v);
        if (id == pid::tail)      f.tail = juce::jlimit (0, numTails - 1, juce::roundToInt (v));
        if (id == pid::pattern)   f.pattern = juce::jlimit (0, numPatterns - 1, juce::roundToInt (v));
        if (id == pid::space)     f.space = juce::jlimit (0, numSpaces - 1, juce::roundToInt (v));
        if (id == pid::withVoice) f.withVoice = v > 0.5f;
        if (id == pid::fadeIn)    f.fadeIn = juce::jlimit (0.0f, 10.0f, v);
        if (id == pid::fadeOut)   f.fadeOut = juce::jlimit (0.0f, 10.0f, v);
        if (id == pid::duck)      f.duck = juce::jlimit (0.0f, 10.0f, v);
        if (id == pid::mix)       f.mix = juce::jlimit (0.0f, 10.0f, v);
    }
    loadFxIntoParams (f);
    userEdited.store (false);
    syncFocusFromParams();
}

void ExhaleProcessor::loadPreset (const PresetItem& item)
{
    juce::String name = item.name;
    if (! item.user)
    {
        const auto& list = factoryPresets();
        if (item.factoryIndex < 0 || item.factoryIndex >= (int) list.size()) return;
        const auto& p = list[(size_t) item.factoryIndex];
        std::vector<std::pair<juce::String, float>> v;
        for (auto& [id, val] : p.values) v.emplace_back (id, val);
        applyPresetValues (p.family, p.effect, v);
        currentProgram = item.factoryIndex;
    }
    else
    {
        auto xml = juce::XmlDocument::parse (item.file);
        if (xml == nullptr || ! xml->hasTagName ("EXHALE_PRESET")) return;
        std::vector<std::pair<juce::String, float>> v;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            v.emplace_back (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
        applyPresetValues (xml->getIntAttribute ("family", 0), xml->getIntAttribute ("effect", 0), v);
    }
    const juce::ScopedLock lock (stateLock);
    if (focus >= 0 && focus < (int) slots.size()) { slots[(size_t) focus].preset = name; slots[(size_t) focus].modified = false; }
    else                                          { templatePreset = name; templateModified = false; }
}

void ExhaleProcessor::stepPreset (int delta)
{
    const auto list = getPresetList();
    if (list.empty()) return;
    int cur = 0;
    const auto now = getPresetName();
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == now) { cur = i; break; }
    loadPreset (list[(size_t) ((cur + delta + (int) list.size()) % (int) list.size())]);
}

bool ExhaleProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    const auto f = currentFx();
    juce::XmlElement xml ("EXHALE_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("family", f.family);
    xml.setAttribute ("effect", f.effect);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (pid::isGlobal (id) || id == pid::family || id == pid::effect) continue;
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", rp->convertFrom0to1 (rp->getValue()));
        }
    auto folder = userPresetFolder();
    folder.createDirectory();
    if (! xml.writeTo (folder.getChildFile (name + ".exhalepreset"))) return false;
    const juce::ScopedLock lock (stateLock);
    if (focus >= 0 && focus < (int) slots.size()) { slots[(size_t) focus].preset = name; slots[(size_t) focus].modified = false; }
    else                                          { templatePreset = name; templateModified = false; }
    return true;
}

void ExhaleProcessor::resetToDefault()
{
    loadPreset ({ factoryPresets().front().name, false, 0, {} });
}

juce::String ExhaleProcessor::getPresetName() const
{
    return focus >= 0 && focus < (int) slots.size() ? slots[(size_t) focus].preset : templatePreset;
}

bool ExhaleProcessor::isPresetModified() const
{
    return focus >= 0 && focus < (int) slots.size() ? slots[(size_t) focus].modified : templateModified;
}

int ExhaleProcessor::getNumPrograms()                       { return (int) factoryPresets().size(); }
int ExhaleProcessor::getCurrentProgram()                    { return currentProgram; }
const juce::String ExhaleProcessor::getProgramName (int i)
{
    const auto& f = factoryPresets();
    return i >= 0 && i < (int) f.size() ? juce::String (f[(size_t) i].name) : juce::String();
}
void ExhaleProcessor::setCurrentProgram (int i)
{
    const auto& f = factoryPresets();
    if (i >= 0 && i < (int) f.size()) loadPreset ({ f[(size_t) i].name, false, i, {} });
}

// ---------------------------------------------------------------------------------------------
// estado (proyecto del DAW): parámetros, regiones y la toma completa
juce::ValueTree ExhaleProcessor::takeToTree() const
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

juce::ValueTree ExhaleProcessor::slotsToTree() const
{
    juce::ValueTree list ("REGIONS");
    for (auto& s : slots)
    {
        juce::ValueTree r ("REGION");
        const auto& f = s.region.fx;
        r.setProperty ("start", s.region.start, nullptr);
        r.setProperty ("end", s.region.end, nullptr);
        r.setProperty ("seed", (int) s.region.seed, nullptr);
        r.setProperty ("family", f.family, nullptr);
        r.setProperty ("effect", f.effect, nullptr);
        for (int i = 0; i < 4; ++i) r.setProperty (pid::knobs[i], f.k[(size_t) i], nullptr);
        r.setProperty ("tail", f.tail, nullptr);
        r.setProperty ("pattern", f.pattern, nullptr);
        r.setProperty ("space", f.space, nullptr);
        r.setProperty ("withVoice", f.withVoice, nullptr);
        r.setProperty ("fadeIn", f.fadeIn, nullptr);
        r.setProperty ("fadeOut", f.fadeOut, nullptr);
        r.setProperty ("duck", f.duck, nullptr);
        r.setProperty ("mix", f.mix, nullptr);
        r.setProperty ("preset", s.preset, nullptr);
        r.setProperty ("modified", s.modified, nullptr);
        list.appendChild (r, nullptr);
    }
    return list;
}

void ExhaleProcessor::restoreFromTrees (const juce::ValueTree& t, const juce::ValueTree& ui)
{
    std::shared_ptr<Take> nt;
    double ratio = 1.0;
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
        {
            ratio = nt->sampleRate / currentSampleRate;
            nt = resampleTake (*nt, currentSampleRate);
        }
    }

    std::vector<Slot> ns;
    if (nt != nullptr)
        for (auto r : ui.getChildWithName ("REGIONS"))
        {
            if ((int) ns.size() >= maxRegions) break;
            Slot s;
            s.region.start = juce::jlimit ((juce::int64) 0, nt->length(), (juce::int64) std::llround ((double) (juce::int64) r.getProperty ("start") / ratio));
            s.region.end = juce::jlimit (s.region.start, nt->length(), (juce::int64) std::llround ((double) (juce::int64) r.getProperty ("end") / ratio));
            if (s.region.end - s.region.start < 2) continue;
            if (! ns.empty() && s.region.start < ns.back().region.end) continue;   // se pisan: no debería pasar
            s.region.seed = (juce::uint32) (int) r.getProperty ("seed", 1);
            auto& f = s.region.fx;
            f.family = juce::jlimit (0, numFamilies - 1, (int) r.getProperty ("family", 0));
            f.effect = juce::jlimit (0, 7, (int) r.getProperty ("effect", 0));
            for (int i = 0; i < 4; ++i) f.k[(size_t) i] = juce::jlimit (0.0f, 10.0f, (float) r.getProperty (pid::knobs[i], 5.0f));
            f.tail = juce::jlimit (0, numTails - 1, (int) r.getProperty ("tail", 2));
            f.pattern = juce::jlimit (0, numPatterns - 1, (int) r.getProperty ("pattern", 0));
            f.space = juce::jlimit (0, numSpaces - 1, (int) r.getProperty ("space", 1));
            f.withVoice = (bool) r.getProperty ("withVoice", false);
            f.fadeIn = (float) r.getProperty ("fadeIn", 1.5f);
            f.fadeOut = (float) r.getProperty ("fadeOut", 3.0f);
            f.duck = (float) r.getProperty ("duck", 4.5f);
            f.mix = (float) r.getProperty ("mix", sendMixDefault);
            s.preset = r.getProperty ("preset", "Default").toString();
            s.modified = (bool) r.getProperty ("modified", false);
            s.uid = nextUid();
            ns.push_back (s);
        }

    {
        const juce::ScopedLock lock (stateLock);
        take = nt;
        slots = std::move (ns);
        focus = juce::jlimit (-1, (int) slots.size() - 1, (int) ui.getProperty ("focus", slots.empty() ? -1 : 0));
        templatePreset = ui.getProperty ("preset", "Default").toString();
        templateModified = (bool) ui.getProperty ("modified", false);
    }
    renders.clear();
    previewPos.store (-1);
    if (focus >= 0) loadFxIntoParams (slots[(size_t) focus].region.fx);
    requestRender();
    publishSnapshot();
}

void ExhaleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("EXHALE");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (apvts.copyState(), nullptr);

    {
        const juce::ScopedLock lock (stateLock);
        juce::ValueTree ui ("UI");
        ui.setProperty ("focus", focus, nullptr);
        ui.setProperty ("preset", templatePreset, nullptr);
        ui.setProperty ("modified", templateModified, nullptr);
        ui.setProperty ("scale", uiScale, nullptr);
        ui.appendChild (slotsToTree(), nullptr);
        root.appendChild (ui, nullptr);
        root.appendChild (takeToTree(), nullptr);
    }

    juce::MemoryOutputStream mos (destData, false);
    root.writeToStream (mos);
}

void ExhaleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.isValid() || ! root.hasType ("EXHALE")) return;

    const auto ui = root.getChildWithName ("UI");

    // Los parámetros se restauran al momento, desde cualquier hilo: el DAW puede leerlos justo después.
    loadingParams = true;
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
    familyForNames.store (juce::jlimit (0, numFamilies - 1, juce::roundToInt (apvts.getRawParameterValue (pid::family)->load())));
    loadingParams = false;
    userEdited.store (false);

    // La toma y las regiones se cambian en el hilo de mensajes.
    auto apply = [this, root, ui]
    {
        uiScale = (float) ui.getProperty ("scale", 0.0f);
        restoreFromTrees (root.getChildWithName ("TAKE"), ui);
        userEdited.store (false);
    };

    if (juce::MessageManager::existsAndIsCurrentThread()) { apply(); return; }

    // si el DAW borra el plugin antes de que llegue el mensaje, no se hace nada
    juce::MessageManager::callAsync ([weak = juce::WeakReference<ExhaleProcessor> (this), apply]
    {
        if (weak != nullptr) apply();
    });
}

// =============================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ExhaleProcessor();
}
