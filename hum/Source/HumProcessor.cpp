#include "HumProcessor.h"
#include "HumEditor.h"
#include "HumPresets.h"
#include "I18n.h"
#include "analysis/Notes.h"

using namespace hum;
using inhale::Take;
using inhale::TakePtr;
using inhale::Recorder;
using inhale::T;

namespace
{
constexpr double maxTakeSeconds = 120.0;

// canales MIDI del sonido de prueba (cada fuente los suyos, para que no se apaguen notas entre ellas)
constexpr int chIn = 1, chListen = 4, chAudition = 7;
constexpr int maskAll = 7, maskChordsBass = 3;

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
    t->analyse();
    return t;
}

void addVoice (juce::AudioBuffer<float>& out, int outCh, const juce::AudioBuffer<float>& src, int dstOff, int srcOff, int count)
{
    if (outCh >= 2)
    {
        out.addFrom (0, dstOff, src, 0, srcOff, count);
        out.addFrom (1, dstOff, src, juce::jmin (1, src.getNumChannels() - 1), srcOff, count);
    }
    else if (outCh == 1)
    {
        out.addFrom (0, dstOff, src, 0, srcOff, count, 0.5f);
        out.addFrom (0, dstOff, src, juce::jmin (1, src.getNumChannels() - 1), srcOff, count, 0.5f);
    }
}

juce::String chordToString (const Chord& c)
{
    return juce::String (c.root) + ":" + juce::String (quality (c.quality).id) + ":" + juce::String (c.bass);
}

std::optional<Chord> chordFromString (const juce::String& s)
{
    auto parts = juce::StringArray::fromTokens (s, ":", "");
    if (parts.size() != 3) return std::nullopt;
    const int q = qualityIndex (parts[1]);
    if (q < 0) return std::nullopt;
    Chord c;
    c.root = pcOf (parts[0].getIntValue());
    c.quality = q;
    c.bass = parts[2].getIntValue() < 0 ? -1 : pcOf (parts[2].getIntValue());
    return c;
}

std::atomic<int> snapshotIds { 0 };
} // namespace

// =============================================================================================
// Análisis de la voz en segundo plano: altura cuadro a cuadro (pYIN) y notas.
class HumProcessor::AnalysisThread : public juce::Thread
{
public:
    explicit AnalysisThread (HumProcessor& p) : juce::Thread ("HUM analysis"), owner (p) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            wait (-1);
            for (;;)
            {
                if (threadShouldExit()) return;
                Job job;
                {
                    const juce::ScopedLock sl (owner.jobLock);
                    if (owner.jobs.empty()) break;
                    job = owner.jobs.front();
                    owner.jobs.erase (owner.jobs.begin());
                }
                owner.busy.store (true);
                Result r;
                r.layer = job.layer;
                r.id = job.id;
                r.trackOnly = job.trackOnly;
                r.take = job.take;
                if (job.take != nullptr)
                {
                    r.track = trackPitch (job.take->audio, job.take->sampleRate, &stop);
                    if (! job.trackOnly && ! threadShouldExit())
                        r.notes = transcribe (r.track);
                }
                if (threadShouldExit()) return;
                {
                    const juce::ScopedLock sl (owner.jobLock);
                    owner.results.push_back (std::move (r));
                }
                owner.busy.store (false);
            }
        }
    }

    std::atomic<bool> stop { false };

private:
    HumProcessor& owner;
};

// =============================================================================================
HumProcessor::HumProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.addParameterListener (wp->getParameterID(), this);
    liveParam = apvts.getRawParameterValue (pid::live);
    midiParam = apvts.getRawParameterValue (pid::midi);
    volumeParam = apvts.getRawParameterValue (pid::volume);
    soundParam = apvts.getRawParameterValue (pid::sound);

    loadFavourites();
    rebuild();

    analysisThread = std::make_unique<AnalysisThread> (*this);
    analysisThread->startThread (juce::Thread::Priority::low);
    startTimerHz (30);
}

HumProcessor::~HumProcessor()
{
    stopTimer();
    analysisThread->stop.store (true);
    analysisThread->signalThreadShouldExit();
    analysisThread->notify();
    analysisThread->stopThread (6000);
    live.store (nullptr);
    snapshots.clear();
}

bool HumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void HumProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    if (std::abs (sampleRate - currentSampleRate) > 0.5) needsResample = true;
    currentSampleRate = sampleRate;
    synth.prepare (sampleRate, juce::jmax (16, samplesPerBlock));
    synthMidi.ensureSize (4096);
    scratchMidi.ensureSize (4096);
    inActive = {};
    outActive = {};
    listenActive = {};
    auditionPlayingCount = 0;
    wasPlaying = false;
}

// ---------------------------------------------------------------------------------------------
// audio
void HumProcessor::offAll (Active& a, juce::MidiBuffer& out, int channelBase, int sample)
{
    if (! a.any) return;
    for (int t = 0; t < 3; ++t)
        for (int m = 0; m < 128; ++m)
            if (a.on[(size_t) t][(size_t) m])
            {
                out.addEvent (juce::MidiMessage::noteOff (channelBase + t, m), sample);
                a.on[(size_t) t][(size_t) m] = false;
            }
    a.any = false;
}

void HumProcessor::scheduleRange (const HumPlayback& s, double b0, double b1, double spb, int n, bool fresh,
                                  int mask, int chBase, Active& act, juce::MidiBuffer& out)
{
    auto sampleAt = [&] (double b) { return juce::jlimit (0, n - 1, (int) std::floor ((b - b0) * spb)); };
    auto vel = [] (float v) { return (juce::uint8) juce::jlimit (1, 127, (int) std::lround (v * 127.0f)); };
    const auto& ev = s.events;

    // al empezar o saltar: lo que ya estaba sonando en este punto (acordes y bajo; la melodía no se corta a la mitad)
    if (fresh)
        for (auto& e : ev)
        {
            if (e.start >= b0) break;
            if ((mask & (1 << e.track)) == 0 || e.track == NoteEvent::melody) continue;
            if (e.end > b0 + 1.0e-6 && ! act.on[(size_t) e.track][(size_t) e.midi])
            {
                out.addEvent (juce::MidiMessage::noteOn (chBase + e.track, e.midi, vel (e.velocity)), 0);
                act.on[(size_t) e.track][(size_t) e.midi] = true;
                act.any = true;
            }
        }

    // finales de notas que empezaron antes
    auto it = std::lower_bound (s.byEnd.begin(), s.byEnd.end(), b0, [&] (int i, double b) { return ev[(size_t) i].end < b; });
    for (; it != s.byEnd.end() && ev[(size_t) *it].end < b1; ++it)
    {
        const auto& e = ev[(size_t) *it];
        if (e.start >= b0 || (mask & (1 << e.track)) == 0) continue;
        if (act.on[(size_t) e.track][(size_t) e.midi])
        {
            out.addEvent (juce::MidiMessage::noteOff (chBase + e.track, e.midi), sampleAt (e.end));
            act.on[(size_t) e.track][(size_t) e.midi] = false;
        }
    }

    // inicios (y los finales que caen en el mismo bloque)
    auto jt = std::lower_bound (ev.begin(), ev.end(), b0, [] (const HumPlayback::Event& e, double b) { return e.start < b; });
    for (; jt != ev.end() && jt->start < b1; ++jt)
    {
        const auto& e = *jt;
        if ((mask & (1 << e.track)) == 0) continue;
        const int at = sampleAt (e.start);
        if (act.on[(size_t) e.track][(size_t) e.midi])
            out.addEvent (juce::MidiMessage::noteOff (chBase + e.track, e.midi), at);
        out.addEvent (juce::MidiMessage::noteOn (chBase + e.track, e.midi, vel (e.velocity)), at);
        if (e.end < b1)
        {
            out.addEvent (juce::MidiMessage::noteOff (chBase + e.track, e.midi), juce::jmax (at, sampleAt (e.end)));
            act.on[(size_t) e.track][(size_t) e.midi] = false;
        }
        else
        {
            act.on[(size_t) e.track][(size_t) e.midi] = true;
            act.any = true;
        }
    }
}

void HumProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int ch = inCh; ch < outCh; ++ch)
        buffer.clear (ch, 0, n);
    if (inCh == 1 && outCh >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);   // voz mono: pasa a los dos lados

    bool hasTransport = false, playing = false, hasPpq = false;
    juce::int64 time = 0;
    double ppq = 0, bpm = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto t = pos->getTimeInSamples()) { hasTransport = true; time = *t; }
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store (*b); }
            if (auto p = pos->getPpqPosition()) { hasPpq = true; ppq = *p; }
            if (auto ts = pos->getTimeSignature()) hostNumerator.store (juce::jlimit (1, 16, ts->numerator));
        }

    recorder.process (buffer, n, hasTransport, playing, time);   // graba la entrada seca

    midi.clear();
    synthMidi.clear();
    hostPlaying.store (playing);
    const double sr = currentSampleRate;
    auto* snap = live.load (std::memory_order_acquire);

    // ---- ESCUCHAR: órdenes
    const int cmd = listenCommand.exchange (0);
    if (cmd == 2 || (cmd == 1 && snap == nullptr))
    {
        offAll (listenActive, synthMidi, chListen, 0);
        listenBeat = -1.0;
        listenSnap = nullptr;
    }
    else if (cmd == 1)
    {
        offAll (listenActive, synthMidi, chListen, 0);
        listenBeat = snap->from;
        listenSnap = nullptr;
    }
    const bool listening = listenBeat >= -0.5 && snap != nullptr;

    // ---- IN (sonido de prueba en la línea de tiempo) y MIDI hacia el DAW
    const bool liveOn = liveParam->load() > 0.5f, midiOn = midiParam->load() > 0.5f;
    if (playing && hasPpq && bpm > 0.0 && snap != nullptr)
    {
        const double spb = sr * 60.0 / bpm;
        const double b0 = ppq, b1 = ppq + (double) n / spb;
        const bool jump = ! wasPlaying || std::abs (b0 - lastPpqEnd) > 0.05 || inSnap != snap;
        if (jump)
        {
            offAll (inActive, synthMidi, chIn, 0);
            offAll (outActive, midi, 1, 0);
        }
        if (liveOn && ! listening) scheduleRange (*snap, b0, b1, spb, n, jump, maskChordsBass, chIn, inActive, synthMidi);
        else offAll (inActive, synthMidi, chIn, 0);
        if (midiOn) scheduleRange (*snap, b0, b1, spb, n, jump, maskAll, 1, outActive, midi);
        else offAll (outActive, midi, 1, 0);
        lastPpqEnd = b1;
        inSnap = snap;
        hostBeat.store (b0);
        wasPlaying = true;
    }
    else
    {
        offAll (inActive, synthMidi, chIn, 0);
        offAll (outActive, midi, 1, 0);
        hostBeat.store (-1.0);
        wasPlaying = false;
    }

    // ---- ESCUCHAR: los acordes y tu voz, con el reloj propio
    if (listening)
    {
        const double spb = sr * 60.0 / juce::jmax (20.0, snap->bpm);
        const bool fresh = listenSnap != snap;
        if (fresh) offAll (listenActive, synthMidi, chListen, 0);
        const double b0 = listenBeat, b1 = b0 + (double) n / spb;
        scheduleRange (*snap, b0, b1, spb, n, fresh, maskChordsBass, chListen, listenActive, synthMidi);
        for (auto& v : snap->voices)
        {
            if (v.take == nullptr) continue;
            const auto& a = v.take->audio;
            const auto s0 = (juce::int64) std::llround ((b0 - v.startBeat) * spb);
            const auto from = juce::jmax ((juce::int64) 0, s0), to = juce::jmin ((juce::int64) a.getNumSamples(), s0 + n);
            if (to > from) addVoice (buffer, outCh, a, (int) (from - s0), (int) from, (int) (to - from));
        }
        listenSnap = snap;
        listenBeat = b1;
        if (b1 >= snap->to)
        {
            offAll (listenActive, synthMidi, chListen, n - 1);
            listenBeat = -1.0;
            listenSnap = nullptr;
        }
    }
    else if (listenBeat >= -0.5)
    {
        offAll (listenActive, synthMidi, chListen, 0);
        listenBeat = -1.0;
    }
    listenBeatUi.store (listenBeat);

    // ---- audición de un acorde (al elegirlo)
    if (const int serial = auditionSerial.load(); serial != auditionSeen)
    {
        const juce::SpinLock::ScopedTryLockType tl (auditionLock);
        if (tl.isLocked())
        {
            auditionSeen = serial;
            for (int i = 0; i < auditionPlayingCount; ++i)
                synthMidi.addEvent (juce::MidiMessage::noteOff (chAudition, auditionPlaying[(size_t) i]), 0);
            auditionPlayingCount = auditionCount;
            for (int i = 0; i < auditionCount; ++i)
            {
                auditionPlaying[(size_t) i] = auditionNotes[(size_t) i];
                synthMidi.addEvent (juce::MidiMessage::noteOn (chAudition, auditionNotes[(size_t) i], (juce::uint8) 96), 0);
            }
            auditionLeft = (int) (1.5 * sr);
        }
    }
    if (auditionPlayingCount > 0)
    {
        auditionLeft -= n;
        if (auditionLeft <= 0)
        {
            const int at = juce::jlimit (0, n - 1, n + auditionLeft - 1);
            for (int i = 0; i < auditionPlayingCount; ++i)
                synthMidi.addEvent (juce::MidiMessage::noteOff (chAudition, auditionPlaying[(size_t) i]), at);
            auditionPlayingCount = 0;
        }
    }

    // ---- sonido de prueba (se suma a la voz que pasa)
    const float v = volumeParam->load() / 10.0f;
    synth.setSound (juce::jlimit (0, numSounds - 1, juce::roundToInt (soundParam->load())));
    synth.setVolume (v * v);
    synth.process (buffer, 0, n, synthMidi);
}

juce::AudioProcessorEditor* HumProcessor::createEditor()
{
    return new HumEditor (*this);
}

// ---------------------------------------------------------------------------------------------
// tomas
bool HumProcessor::layersMode() const    { return currentMode() == SingMode::layers; }

int HumProcessor::numUsedLayers() const
{
    int n = 0;
    for (auto& l : layers) if (l.take != nullptr) ++n;
    return n;
}

void HumProcessor::setCurrentLayer (int i)
{
    currentLayer = juce::jlimit (0, maxLayers - 1, i);
}

double HumProcessor::layerOffsetBeats (int i) const
{
    const auto& base = layers[0].take;
    const auto& t = layers[(size_t) juce::jlimit (0, maxLayers - 1, i)].take;
    if (base == nullptr || t == nullptr || ! base->hasTimeline() || ! t->hasTimeline()) return 0.0;
    return (t->timelineSec - base->timelineSec) * getBpm() / 60.0;
}

bool HumProcessor::isAnalysing() const
{
    for (auto& l : layers) if (l.job != 0) return true;
    return false;
}

void HumProcessor::setTake (std::shared_ptr<Take> t)
{
    if (t != nullptr && std::abs (t->sampleRate - currentSampleRate) > 0.5)
        t = resampleTake (*t, currentSampleRate);
    const int L = layersMode() ? currentLayer : 0;
    {
        const juce::ScopedLock sl (stateLock);
        auto& l = layers[(size_t) L];
        l = Layer();
        l.take = t;
    }
    listenCommand.store (2);
    if (L == 0) harm.clearChoices();
    if (t != nullptr)
    {
        ++takeNumber;
        requestAnalysis (L, false);
        if (layersMode() && L + 1 < maxLayers) currentLayer = L + 1;
    }
    rebuild();
}

bool HumProcessor::loadAudioFile (const juce::File& file, juce::String* error)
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
    if (len < (int) (0.2 * reader->sampleRate))
    {
        if (error) *error = T ("El archivo es demasiado corto.", "The file is too short.");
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

void HumProcessor::clearTake()
{
    recorder.cancel();
    {
        const juce::ScopedLock sl (stateLock);
        for (auto& l : layers) l = Layer();
    }
    currentLayer = 0;
    listenCommand.store (2);
    harm.clearChoices();
    rebuild();
}

void HumProcessor::clearLayer (int i)
{
    if (i < 0 || i >= maxLayers) return;
    {
        const juce::ScopedLock sl (stateLock);
        layers[(size_t) i] = Layer();
        // las capas siguientes bajan un lugar (sin huecos)
        for (int k = i; k + 1 < maxLayers; ++k) std::swap (layers[(size_t) k], layers[(size_t) k + 1]);
        for (int k = 0; k < maxLayers; ++k)
            for (auto& nt : layers[(size_t) k].notes) nt.layer = k;
    }
    currentLayer = juce::jmin (currentLayer, numUsedLayers());
    rebuild();
}

void HumProcessor::toggleRecord()
{
    listenCommand.store (2);
    const auto s = recorder.state();
    if (s == Recorder::armed || s == Recorder::recording) recorder.stop();
    else                                                  recorder.arm (currentSampleRate, maxTakeSeconds);
}

void HumProcessor::moveNote (int l, int index, int newMidi)
{
    if (l < 0 || l >= maxLayers) return;
    auto& notes = layers[(size_t) l].notes;
    if (index < 0 || index >= (int) notes.size()) return;
    {
        const juce::ScopedLock sl (stateLock);
        notes[(size_t) index].midi = juce::jlimit (24, 100, newMidi);
        notes[(size_t) index].confidence = 1.0f;     // corregida a mano: ya no es dudosa
    }
    rebuild();
}

void HumProcessor::deleteNote (int l, int index)
{
    if (l < 0 || l >= maxLayers) return;
    auto& notes = layers[(size_t) l].notes;
    if (index < 0 || index >= (int) notes.size()) return;
    {
        const juce::ScopedLock sl (stateLock);
        notes.erase (notes.begin() + index);
    }
    rebuild();
}

// ---------------------------------------------------------------------------------------------
// análisis
void HumProcessor::requestAnalysis (int l, bool trackOnly)
{
    auto& layer = layers[(size_t) l];
    if (layer.take == nullptr) { layer.job = 0; return; }
    Job j;
    j.layer = l;
    j.id = ++jobCounter;
    j.take = layer.take;
    j.trackOnly = trackOnly;
    layer.job = trackOnly ? 0 : j.id;           // solo la curva: las notas ya están (no se espera)
    {
        const juce::ScopedLock sl (jobLock);
        // lo pendiente de la misma capa ya no sirve
        jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [l] (const Job& o) { return o.layer == l; }), jobs.end());
        jobs.push_back (j);
    }
    analysisThread->notify();
}

void HumProcessor::collectAnalysis()
{
    std::vector<Result> rs;
    {
        const juce::ScopedLock sl (jobLock);
        rs.swap (results);
    }
    bool changed = false;
    for (auto& r : rs)
    {
        // la capa con esa toma (las capas pueden haber cambiado de lugar)
        Layer* lp = nullptr;
        int index = 0;
        for (int i = 0; i < maxLayers; ++i)
            if (layers[(size_t) i].take != nullptr && layers[(size_t) i].take == r.take) { lp = &layers[(size_t) i]; index = i; }
        if (lp == nullptr) continue;
        auto& l = *lp;
        if (r.trackOnly)
        {
            // la curva de una toma restaurada (las notas ya estaban)
            if (! l.hasTrack)
            {
                const juce::ScopedLock sl (stateLock);
                l.track = std::move (r.track);
                l.hasTrack = true;
                changed = true;
            }
            continue;
        }
        if (r.id != l.job) continue;            // llegó un análisis más nuevo de la misma toma
        {
            const juce::ScopedLock sl (stateLock);
            l.track = std::move (r.track);
            l.hasTrack = true;
            l.notes = std::move (r.notes.notes);
            l.tuning = r.notes.tuningCents;
            for (auto& nt : l.notes) nt.layer = index;
            l.job = 0;
        }
        changed = true;
    }
    if (changed)
    {
        focus = 0;
        rebuild();
    }
}

// ---------------------------------------------------------------------------------------------
// armonía
int HumProcessor::currentGenre() const
{
    return juce::jlimit (0, numGenres() - 1, juce::roundToInt (apvts.getRawParameterValue (pid::genre)->load()));
}

SingMode HumProcessor::currentMode() const
{
    return (SingMode) juce::jlimit (0, numSingModes - 1, juce::roundToInt (apvts.getRawParameterValue (pid::mode)->load()));
}

int HumProcessor::numGrooves() const
{
    return (int) genre (currentGenre()).grooves.size();
}

Settings HumProcessor::currentSettings() const
{
    auto val = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto idx = [&] (const char* id) { return juce::roundToInt (val (id)); };
    Settings s;
    s.genre = currentGenre();
    s.mode = currentMode();
    s.fixedKey = fixedKey;
    s.color = juce::jlimit (0.0f, 1.0f, val (pid::color) / 10.0f);
    s.richness = juce::jlimit (0.0f, 1.0f, val (pid::rich) / 10.0f);
    s.humanize = juce::jlimit (0.0f, 1.0f, val (pid::humanize) / 10.0f);
    s.swing = juce::jlimit (0.0f, 1.0f, val (pid::swing) / 10.0f);
    s.voices = 2 + juce::jlimit (0, 3, idx (pid::voices));
    s.spread = juce::jlimit (0, 2, idx (pid::spread));
    s.octave = juce::jlimit (0, 4, idx (pid::reg)) - 2;
    s.change = juce::jlimit (0, 3, idx (pid::change));
    s.rhythm = juce::jlimit (0, numRhythms - 1, idx (pid::rhythm));
    s.groove = juce::jlimit (0, juce::jmax (0, numGrooves() - 1), groove);
    return s;
}

Grid HumProcessor::currentGrid() const
{
    Grid g;
    g.bpm = getBpm();
    g.beatsPerBar = beatsPerBar();
    const auto& base = layers[0].take;
    g.startBeat = base != nullptr && base->hasTimeline() ? base->timelineSec * g.bpm / 60.0 : 0.0;
    return g;
}

std::vector<SungNote> HumProcessor::collectNotes() const
{
    std::vector<SungNote> out;
    const int count = layersMode() ? maxLayers : 1;
    const double secPerBeat = 60.0 / getBpm();
    for (int l = 0; l < count; ++l)
    {
        const auto& layer = layers[(size_t) l];
        if (layer.take == nullptr) continue;
        const double off = layerOffsetBeats (l) * secPerBeat;
        for (auto nt : layer.notes)
        {
            nt.start += off;
            nt.end += off;
            nt.layer = l;
            out.push_back (nt);
        }
    }
    return out;
}

void HumProcessor::rebuild()
{
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    struct Timing
    {
        HumProcessor& p; double t0;
        ~Timing() { p.lastRebuildMs = juce::Time::getMillisecondCounterHiRes() - t0; p.lastRebuildAt = juce::Time::getMillisecondCounter(); }
    } timing { *this, t0 };
    harm.setSettings (currentSettings());
    harm.setNotes (collectNotes(), currentGrid());
    harm.solve();
    {
        const juce::ScopedLock sl (stateLock);
        choicesCache = choicesToTree();
    }
    focus = juce::jlimit (0, juce::jmax (0, harm.numSlots() - 1), focus);
    lastBpm = getBpm();
    lastNumerator = beatsPerBar();
    ++version;
    publishSnapshot();
}

void HumProcessor::solveNow()
{
    collectAnalysis();
    rebuild();
}

void HumProcessor::publishSnapshot()
{
    auto snap = std::make_unique<HumPlayback>();
    const auto grid = currentGrid();
    snap->bpm = grid.bpm;

    if (harm.numSlots() > 0)
    {
        for (auto& e : harm.performance())
            if (e.end > e.start && e.midi >= 0 && e.midi < 128)
                snap->events.push_back ({ e.start, e.end, e.midi, juce::jlimit (0, 2, e.track), e.velocity });

        // la misma nota en la misma pista no se pisa: la anterior termina donde empieza la siguiente
        auto& ev = snap->events;
        std::sort (ev.begin(), ev.end(), [] (auto& a, auto& b)
                   { return a.track != b.track ? a.track < b.track : a.midi != b.midi ? a.midi < b.midi : a.start < b.start; });
        for (size_t i = 1; i < ev.size(); ++i)
            if (ev[i].track == ev[i - 1].track && ev[i].midi == ev[i - 1].midi && ev[i - 1].end > ev[i].start)
                ev[i - 1].end = ev[i].start;
        ev.erase (std::remove_if (ev.begin(), ev.end(), [] (auto& e) { return e.end - e.start < 1.0e-4; }), ev.end());
        std::sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.start < b.start; });
        snap->byEnd.resize (ev.size());
        for (size_t i = 0; i < ev.size(); ++i) snap->byEnd[i] = (int) i;
        std::sort (snap->byEnd.begin(), snap->byEnd.end(), [&ev] (int a, int b) { return ev[(size_t) a].end < ev[(size_t) b].end; });
    }

    double from = harm.numSlots() > 0 ? harm.firstBeat() : 1.0e9, to = harm.numSlots() > 0 ? harm.lastBeat() : -1.0e9;
    const int count = layersMode() ? maxLayers : 1;
    for (int l = 0; l < count; ++l)
    {
        const auto& layer = layers[(size_t) l];
        if (layer.take == nullptr) continue;
        const double start = grid.startBeat + layerOffsetBeats (l);
        snap->voices.push_back ({ layer.take, start });
        from = juce::jmin (from, start);
        to = juce::jmax (to, start + layer.take->seconds() * grid.bpm / 60.0);
    }
    if (from > to) from = to = 0.0;
    snap->from = from;
    snap->to = to + 0.25;
    snap->bpm = grid.bpm;

    live.store (snap.get(), std::memory_order_release);
    snapshots.emplace_back (juce::Time::getMillisecondCounter(), std::move (snap));
}

void HumProcessor::setFocus (int slot)
{
    focus = juce::jlimit (0, juce::jmax (0, harm.numSlots() - 1), slot);
    ++version;
}

void HumProcessor::chooseOption (int slot, int option)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    const auto& c = harm.optionsAt (slot)[(size_t) juce::jlimit (0, 2, option)].chord;
    if (c.valid()) chooseChord (slot, c);
}

void HumProcessor::chooseChord (int slot, const Chord& c)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    harm.choose (slot, c);
    focus = slot;
    rebuild();
    audition (slot);
}

void HumProcessor::toggleLock (int slot)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    harm.lock (slot, ! harm.isLocked (slot));
    rebuild();
}

void HumProcessor::moreLikeThis (int slot)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    harm.moreLikeThis (slot);
    rebuild();
}

bool HumProcessor::surprise (int slot)
{
    if (slot < 0 || slot >= harm.numSlots()) return false;
    if (! harm.surprise (slot, random)) return false;
    rebuild();
    audition (slot);
    return true;
}

void HumProcessor::applyLibrary (int index)
{
    harm.applyLibrary (index);
    rebuild();
}

void HumProcessor::clearChoices()
{
    harm.clearChoices();
    harm.clearStyle();
    rebuild();
}

void HumProcessor::setFixedKey (std::optional<Key> k)
{
    fixedKey = k;
    rebuild();
}

void HumProcessor::setGroove (int g)
{
    const int n = juce::jmax (1, numGrooves());
    groove = ((g % n) + n) % n;
    rebuild();
}

bool HumProcessor::addFavourite()
{
    if (harm.numSlots() == 0) return false;
    auto f = harm.favouriteFromCurrent();
    if (f.chords.empty()) return false;
    auto favs = harm.getFavourites();
    for (auto& o : favs)
        if (o.minor == f.minor && o.chords == f.chords) return true;   // ya estaba
    favs.insert (favs.begin(), f);
    if (favs.size() > 200) favs.resize (200);
    harm.setFavourites (favs);
    saveFavourites();
    rebuild();
    return true;
}

void HumProcessor::removeFavourite (int i)
{
    auto favs = harm.getFavourites();
    if (i < 0 || i >= (int) favs.size()) return;
    favs.erase (favs.begin() + i);
    harm.setFavourites (favs);
    saveFavourites();
    rebuild();
}

juce::File HumProcessor::favouritesFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ECO Audio").getChildFile ("HUM").getChildFile ("Favourites.xml");
}

void HumProcessor::loadFavourites()
{
    std::vector<Favourite> favs;
    if (auto xml = juce::XmlDocument::parse (favouritesFile()); xml != nullptr && xml->hasTagName ("HUM_FAVOURITES"))
        for (auto* e : xml->getChildWithTagNameIterator ("FAV"))
        {
            Favourite f;
            f.minor = e->getBoolAttribute ("minor");
            f.genre = juce::jmax (0, genreIndex (e->getStringAttribute ("genre")));
            for (auto& s : juce::StringArray::fromTokens (e->getStringAttribute ("chords"), ",", ""))
                if (auto c = chordFromString (s)) f.chords.push_back (*c);
            if (! f.chords.empty()) favs.push_back (f);
        }
    harm.setFavourites (favs);
}

void HumProcessor::saveFavourites() const
{
    juce::XmlElement xml ("HUM_FAVOURITES");
    for (auto& f : harm.getFavourites())
    {
        auto* e = xml.createNewChildElement ("FAV");
        e->setAttribute ("minor", f.minor);
        e->setAttribute ("genre", genre (juce::jlimit (0, numGenres() - 1, f.genre)).def->id);
        juce::StringArray cs;
        for (auto& c : f.chords) cs.add (chordToString (c));
        e->setAttribute ("chords", cs.joinIntoString (","));
    }
    auto file = favouritesFile();
    file.getParentDirectory().createDirectory();
    xml.writeTo (file);
}

void HumProcessor::setPresetName (const juce::String& name, bool modified)
{
    const juce::ScopedLock sl (stateLock);
    presetName = name;
    presetModified = modified;
}

void HumProcessor::chooseGenre (int g)
{
    g = juce::jlimit (0, numGenres() - 1, g);
    applyGenreDefaults (g, {});
    juce::String name = juce::String::fromUTF8 (genre (g).def->en);
    for (auto& p : factoryPresets())
        if (p.values.empty() && genreIndex (p.genre) == g && juce::String (p.name) != "Default") name = p.name;
    setPresetName (name, false);
}

void HumProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float v = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - v) > 1.0e-6f)
            p->setValueNotifyingHost (v);
    }
}

void HumProcessor::applyGenreDefaults (int g, const std::vector<std::pair<juce::String, float>>& overrides)
{
    const auto& d = *genre (g).def;
    loadingParams = true;
    setParam (pid::genre, (float) g);
    setParam (pid::voices, (float) juce::jlimit (0, 3, d.voices - 2));
    setParam (pid::spread, (float) d.spread);
    setParam (pid::reg, 2.0f);
    setParam (pid::change, (float) d.change);
    setParam (pid::rhythm, (float) d.rhythm);
    setParam (pid::sound, (float) d.sound);
    setParam (pid::color, d.color * 10.0f);
    setParam (pid::rich, d.richness * 10.0f);
    setParam (pid::humanize, d.humanize * 10.0f);
    setParam (pid::swing, d.swing * 10.0f);
    for (auto& [id, v] : overrides)
        if (! pid::isGlobal (id) && id != pid::genre)
            setParam (id.toRawUTF8(), v);
    loadingParams = false;
    userEdited.store (false);
    groove = 0;
    rebuild();
}

// ---------------------------------------------------------------------------------------------
// escuchar
void HumProcessor::toggleListen()
{
    if (isListening()) { listenCommand.store (2); listenBeatUi.store (-1.0); return; }
    listenCommand.store (1);
    listenBeatUi.store (live.load() != nullptr ? live.load()->from : 0.0);
}

double HumProcessor::getPlayBeat() const
{
    if (isListening()) return listenBeatUi.load();
    if (hostPlaying.load() && (liveParam->load() > 0.5f || midiParam->load() > 0.5f)) return hostBeat.load();
    return -1.0;
}

void HumProcessor::audition (int slot)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    std::vector<int> notes = harm.voicingAt (slot);
    notes.insert (notes.begin(), harm.bassAt (slot));
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    auditionCount = 0;
    for (int m : notes)
        if (auditionCount < (int) auditionNotes.size() && m >= 0 && m < 128) auditionNotes[(size_t) auditionCount++] = m;
    ++auditionSerial;
}

void HumProcessor::auditionChord (const Chord& c, int slot)
{
    if (slot < 0 || slot >= harm.numSlots()) return;
    // las notas del acorde lo más cerca posible de las voces que suenan en el tramo
    const auto& cur = harm.voicingAt (slot);
    double mean = 0;
    for (int m : cur) mean += m;
    mean = cur.empty() ? 62.0 : mean / (double) cur.size();
    std::vector<int> notes;
    const auto& d = *genre (currentGenre()).def;
    notes.push_back (d.bassLow + pcOf (c.bassPc() - d.bassLow));
    auto pcs = c.pcs();
    const int nv = juce::jlimit (2, 5, currentSettings().voices);
    if ((int) pcs.size() > nv) pcs.resize ((size_t) nv);
    for (int pc : pcs)
    {
        int m = (int) std::lround (mean) - 6;
        m += pcOf (pc - m);
        notes.push_back (m);
    }
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    auditionCount = 0;
    for (int m : notes)
        if (auditionCount < (int) auditionNotes.size() && m >= 0 && m < 128) auditionNotes[(size_t) auditionCount++] = m;
    ++auditionSerial;
}

// ---------------------------------------------------------------------------------------------
// exportar
juce::File HumProcessor::exportFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("HUM MIDI");
    f.createDirectory();
    return f;
}

juce::MemoryBlock HumProcessor::midiData (What what) const
{
    if (harm.numSlots() == 0) return {};
    const auto ev = harm.performance();
    std::vector<int> tracks;
    if (what == allTracks) tracks = { NoteEvent::chords, NoteEvent::bass, NoteEvent::melody };
    else tracks = { (int) what };
    const int bpb = beatsPerBar();
    const double from = std::floor (harm.firstBeat() / bpb) * bpb;
    juce::StringArray names;
    for (int i = 0; i < harm.numSlots() && names.size() < 8; ++i) names.add (chordSymbolIn (harm.chordAt (i), harm.key()));
    return writeMidi (ev, tracks, getBpm(), bpb, from, "HUM " + names.joinIntoString (" "));
}

juce::File HumProcessor::writeMidiFile (What what, const juce::File& target)
{
    const auto data = midiData (what);
    if (data.isEmpty()) return {};
    juce::File file = target;
    if (file == juce::File())
    {
        juce::String kind;
        switch (what)
        {
            case chordsTrack: kind = T ("ACORDES", "CHORDS"); break;
            case bassTrack:   kind = T ("BAJO", "BASS"); break;
            case melodyTrack: kind = T ("MELODÍA", "MELODY"); break;
            case allTracks:   kind = T ("TODO", "ALL"); break;
        }
        juce::StringArray names;
        for (int i = 0; i < harm.numSlots() && names.size() < 4; ++i)
        {
            const auto s = chordSymbolIn (harm.chordAt (i), harm.key());
            if (names.isEmpty() || names[names.size() - 1] != s) names.add (s);
        }
        auto name = "HUM " + kind + " " + names.joinIntoString (" ") + " " + juce::String (juce::roundToInt (getBpm())) + " BPM "
                  + juce::Time::getCurrentTime().formatted ("%H%M%S");
        file = exportFolder().getChildFile (juce::File::createLegalFileName (name.replace ("/", "-")) + ".mid");
    }
    file.deleteFile();
    if (! file.replaceWithData (data.getData(), data.getSize())) return {};
    return file;
}

// ---------------------------------------------------------------------------------------------
// tempo
double HumProcessor::getBpm() const
{
    const double h = hostBpm.load();
    if (apvts.getRawParameterValue (pid::sync)->load() > 0.5f && h > 0.0) return juce::jlimit (20.0, 400.0, h);
    return apvts.getRawParameterValue (pid::bpm)->load();
}

// ---------------------------------------------------------------------------------------------
// parámetros y timer
void HumProcessor::parameterChanged (const juce::String& id, float)
{
    if (! pid::isPlaybackOnly (id)) harmonyChanged.store (true);
    if (! pid::isGlobal (id) && ! loadingParams.load()) userEdited.store (true);
}

void HumProcessor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();

    if (recorder.state() == Recorder::finished)
        if (auto t = recorder.collect())
            setTake (std::shared_ptr<Take> (t.release()));

    if (needsResample)
    {
        needsResample = false;
        bool any = false;
        {
            const juce::ScopedLock sl (stateLock);
            for (auto& l : layers)
                if (l.take != nullptr && std::abs (l.take->sampleRate - currentSampleRate) > 0.5)
                {
                    l.take = resampleTake (*l.take, currentSampleRate);
                    any = true;
                }
        }
        if (any) publishSnapshot();
    }

    collectAnalysis();

    if (std::abs (getBpm() - lastBpm) > 0.01 || beatsPerBar() != lastNumerator) harmonyChanged.store (true);
    // mientras giras una perilla con una toma muy larga, no recalcula en cada vuelta del timer
    if (harmonyChanged.load() && now - lastRebuildAt >= (juce::uint32) juce::jmin (250.0, 2.0 * lastRebuildMs))
    {
        harmonyChanged.store (false);
        rebuild();
    }
    if (userEdited.exchange (false)) setPresetName (presetName, true);

    // borra las instantáneas viejas (el audio ya no puede estar leyéndolas)
    auto* current = live.load();
    snapshots.erase (std::remove_if (snapshots.begin(), snapshots.end(), [&] (const auto& p)
                     { return p.second.get() != current && now - p.first > 2000; }),
                     snapshots.end());
}

// ---------------------------------------------------------------------------------------------
// presets
juce::File HumProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ECO Audio").getChildFile ("HUM").getChildFile ("Presets");
}

std::vector<HumProcessor::PresetItem> HumProcessor::getPresetList() const
{
    std::vector<PresetItem> list;
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        list.push_back ({ f[(size_t) i].name, false, i, {} });
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.humpreset");
    files.sort();
    for (auto& file : files)
        list.push_back ({ file.getFileNameWithoutExtension(), true, -1, file });
    return list;
}

void HumProcessor::loadPreset (const PresetItem& item)
{
    if (! item.user)
    {
        const auto& list = factoryPresets();
        if (item.factoryIndex < 0 || item.factoryIndex >= (int) list.size()) return;
        const auto& p = list[(size_t) item.factoryIndex];
        std::vector<std::pair<juce::String, float>> v;
        for (auto& [id, val] : p.values) v.emplace_back (id, val);
        applyGenreDefaults (juce::jmax (0, genreIndex (p.genre)), v);
        currentProgram = item.factoryIndex;
    }
    else
    {
        auto xml = juce::XmlDocument::parse (item.file);
        if (xml == nullptr || ! xml->hasTagName ("HUM_PRESET")) return;
        std::vector<std::pair<juce::String, float>> v;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            v.emplace_back (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
        applyGenreDefaults (juce::jmax (0, genreIndex (xml->getStringAttribute ("genre"))), v);
    }
    setPresetName (item.name, false);
}

void HumProcessor::stepPreset (int delta)
{
    const auto list = getPresetList();
    if (list.empty()) return;
    int cur = 0;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == presetName) { cur = i; break; }
    loadPreset (list[(size_t) ((cur + delta + (int) list.size()) % (int) list.size())]);
}

bool HumProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    juce::XmlElement xml ("HUM_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("genre", genre (currentGenre()).def->id);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (pid::isGlobal (id) || id == pid::genre) continue;
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", rp->convertFrom0to1 (rp->getValue()));
        }
    auto folder = userPresetFolder();
    folder.createDirectory();
    if (! xml.writeTo (folder.getChildFile (name + ".humpreset"))) return false;
    setPresetName (name, false);
    return true;
}

void HumProcessor::resetToDefault()
{
    chooseGenre (currentGenre());
}

int HumProcessor::getNumPrograms()                       { return (int) factoryPresets().size(); }
int HumProcessor::getCurrentProgram()                    { return currentProgram; }
const juce::String HumProcessor::getProgramName (int i)
{
    const auto& f = factoryPresets();
    return i >= 0 && i < (int) f.size() ? juce::String (f[(size_t) i].name) : juce::String();
}
void HumProcessor::setCurrentProgram (int i)
{
    const auto& f = factoryPresets();
    if (i < 0 || i >= (int) f.size()) return;
    if (juce::MessageManager::existsAndIsCurrentThread()) { loadPreset ({ f[(size_t) i].name, false, i, {} }); return; }
    juce::MessageManager::callAsync ([weak = juce::WeakReference<HumProcessor> (this), i]
    {
        if (weak != nullptr) weak->loadPreset ({ factoryPresets()[(size_t) i].name, false, i, {} });
    });
}

// ---------------------------------------------------------------------------------------------
// estado (proyecto del DAW): parámetros, capas con su audio y sus notas, lo elegido y lo fijado
juce::ValueTree HumProcessor::layersToTree() const
{
    juce::ValueTree list ("LAYERS");
    for (int i = 0; i < maxLayers; ++i)
    {
        const auto& l = layers[(size_t) i];
        if (l.take == nullptr) continue;
        juce::ValueTree t ("LAYER");
        t.setProperty ("index", i, nullptr);
        t.setProperty ("name", l.take->name, nullptr);
        t.setProperty ("rate", l.take->sampleRate, nullptr);
        t.setProperty ("timeline", l.take->timelineSec, nullptr);
        t.setProperty ("tuning", l.tuning, nullptr);

        // audio: mono, 16 bits, comprimido
        const int len = (int) l.take->length();
        juce::MemoryBlock pcm ((size_t) len * 2);
        auto* d = static_cast<juce::int16*> (pcm.getData());
        const auto& a = l.take->audio;
        const int chans = juce::jmin (2, a.getNumChannels());
        for (int s = 0; s < len; ++s)
        {
            float v = 0;
            for (int c = 0; c < chans; ++c) v += a.getSample (c, s);
            v /= (float) juce::jmax (1, chans);
            d[s] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (v * 32767.0f));
        }
        juce::MemoryOutputStream mos;
        {
            juce::GZIPCompressorOutputStream gz (mos, 6);
            gz.write (pcm.getData(), pcm.getSize());
        }
        t.setProperty ("length", len, nullptr);
        t.setProperty ("audio", mos.getMemoryBlock(), nullptr);

        for (auto& nt : l.notes)
        {
            juce::ValueTree n ("NOTE");
            n.setProperty ("start", nt.start, nullptr);
            n.setProperty ("end", nt.end, nullptr);
            n.setProperty ("midi", nt.midi, nullptr);
            n.setProperty ("cents", nt.cents, nullptr);
            n.setProperty ("conf", nt.confidence, nullptr);
            n.setProperty ("vel", nt.velocity, nullptr);
            t.appendChild (n, nullptr);
        }
        list.appendChild (t, nullptr);
    }
    return list;
}

juce::ValueTree HumProcessor::choicesToTree() const
{
    juce::ValueTree c ("CHOICES");
    auto add = [&c] (const char* type, const std::map<double, Chord>& m)
    {
        for (auto& [beat, chord] : m)
        {
            juce::ValueTree e (type);
            e.setProperty ("beat", beat, nullptr);
            e.setProperty ("chord", chordToString (chord), nullptr);
            c.appendChild (e, nullptr);
        }
    };
    add ("PICK", harm.pickedChoices());
    add ("LOCK", harm.lockedChoices());
    return c;
}

void HumProcessor::restoreFromTrees (const juce::ValueTree& lt, const juce::ValueTree& choices, const juce::ValueTree& ui)
{
    std::array<Layer, maxLayers> nl;
    for (auto t : lt)
    {
        if (! t.hasType ("LAYER")) continue;
        const int i = juce::jlimit (0, maxLayers - 1, (int) t.getProperty ("index", 0));
        auto take = std::make_shared<Take>();
        take->name = t.getProperty ("name").toString();
        take->sampleRate = (double) t.getProperty ("rate", 48000.0);
        take->timelineSec = (double) t.getProperty ("timeline", -1.0);
        const int len = (int) t.getProperty ("length", 0);
        if (auto* mb = t.getProperty ("audio").getBinaryData(); mb != nullptr && len > 0)
        {
            juce::MemoryInputStream mis (*mb, false);
            juce::GZIPDecompressorInputStream gz (mis);
            juce::MemoryBlock pcm;
            gz.readIntoMemoryBlock (pcm);
            const int n = juce::jmin (len, (int) (pcm.getSize() / 2));
            take->audio.setSize (2, juce::jmax (1, n));
            take->audio.clear();
            auto* d = static_cast<const juce::int16*> (pcm.getData());
            for (int s = 0; s < n; ++s)
            {
                const float v = d[s] / 32767.0f;
                take->audio.setSample (0, s, v);
                take->audio.setSample (1, s, v);
            }
        }
        else continue;
        take->analyse();
        std::shared_ptr<Take> ready = take;
        if (std::abs (take->sampleRate - currentSampleRate) > 0.5) ready = resampleTake (*take, currentSampleRate);

        auto& l = nl[(size_t) i];
        l.take = ready;
        l.tuning = (float) t.getProperty ("tuning", 0.0f);
        for (auto n : t)
        {
            if (! n.hasType ("NOTE")) continue;
            SungNote s;
            s.start = (double) n.getProperty ("start", 0.0);
            s.end = (double) n.getProperty ("end", 0.0);
            s.midi = juce::jlimit (0, 127, (int) n.getProperty ("midi", 60));
            s.cents = (float) n.getProperty ("cents", 0.0f);
            s.confidence = (float) n.getProperty ("conf", 1.0f);
            s.velocity = (float) n.getProperty ("vel", 0.8f);
            s.layer = i;
            if (s.end > s.start) l.notes.push_back (s);
        }
    }

    std::map<double, Chord> picked, locked;
    for (auto e : choices)
        if (auto c = chordFromString (e.getProperty ("chord").toString()))
            (e.hasType ("LOCK") ? locked : picked)[(double) e.getProperty ("beat", 0.0)] = *c;

    {
        const juce::ScopedLock sl (stateLock);
        layers = std::move (nl);
        currentLayer = juce::jlimit (0, maxLayers - 1, (int) ui.getProperty ("layer", 0));
        takeNumber = (int) ui.getProperty ("takes", numUsedLayers());
        groove = (int) ui.getProperty ("groove", 0);
        focus = (int) ui.getProperty ("focus", 0);
        const int tonic = (int) ui.getProperty ("keyTonic", -1);
        if (tonic >= 0) fixedKey = Key { pcOf (tonic), (Mode) juce::jlimit (0, hum::numModes - 1, (int) ui.getProperty ("keyMode", 1)) };
        else fixedKey.reset();
        presetName = ui.getProperty ("preset", "Default").toString();
        presetModified = (bool) ui.getProperty ("modified", false);
    }
    listenCommand.store (2);
    harm.setSettings (currentSettings());
    harm.restoreChoices (std::move (picked), std::move (locked));
    for (int i = 0; i < maxLayers; ++i)
        if (layers[(size_t) i].take != nullptr) requestAnalysis (i, true);   // solo la curva, para dibujarla
    const int keepFocus = focus;
    rebuild();
    focus = juce::jlimit (0, juce::jmax (0, harm.numSlots() - 1), keepFocus);
}

void HumProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("HUM");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (apvts.copyState(), nullptr);

    {
        const juce::ScopedLock lock (stateLock);
        juce::ValueTree ui ("UI");
        ui.setProperty ("scale", uiScale, nullptr);
        ui.setProperty ("focus", focus, nullptr);
        ui.setProperty ("layer", currentLayer, nullptr);
        ui.setProperty ("takes", takeNumber, nullptr);
        ui.setProperty ("groove", groove, nullptr);
        ui.setProperty ("keyTonic", fixedKey ? fixedKey->tonic : -1, nullptr);
        ui.setProperty ("keyMode", fixedKey ? (int) fixedKey->mode : 1, nullptr);
        ui.setProperty ("preset", presetName, nullptr);
        ui.setProperty ("modified", presetModified, nullptr);
        root.appendChild (ui, nullptr);
        root.appendChild (choicesCache.createCopy(), nullptr);
        root.appendChild (layersToTree(), nullptr);
    }

    juce::MemoryOutputStream mos (destData, false);
    root.writeToStream (mos);
}

void HumProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.isValid() || ! root.hasType ("HUM")) return;

    const auto ui = root.getChildWithName ("UI");

    // Los parámetros se restauran al momento, desde cualquier hilo: el DAW puede leerlos justo después.
    loadingParams = true;
    if (const auto params = root.getChildWithName (apvts.state.getType()); params.isValid())
    {
        apvts.replaceState (params);
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            {
                const float exact = rp->convertTo0to1 (apvts.getRawParameterValue (rp->paramID)->load());
                if (std::abs (rp->getValue() - exact) > 1.0e-6f)
                    rp->setValueNotifyingHost (exact);
            }
    }
    loadingParams = false;
    userEdited.store (false);

    // Las tomas y la armonía se cambian en el hilo de mensajes.
    auto apply = [this, root, ui]
    {
        uiScale = (float) ui.getProperty ("scale", 0.0f);
        restoreFromTrees (root.getChildWithName ("LAYERS"), root.getChildWithName ("CHOICES"), ui);
        userEdited.store (false);
        harmonyChanged.store (false);
    };

    if (juce::MessageManager::existsAndIsCurrentThread()) { apply(); return; }

    juce::MessageManager::callAsync ([weak = juce::WeakReference<HumProcessor> (this), apply]
    {
        if (weak != nullptr) apply();
    });
}

// =============================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HumProcessor();
}
