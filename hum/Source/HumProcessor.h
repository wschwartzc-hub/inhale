#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/Take.h"
#include "HumParams.h"
#include "engine/Harmony.h"
#include "analysis/Pitch.h"
#include "synth/PreviewSynth.h"
#include <array>

// Lo que el hilo de audio toca: las notas de los acordes, el bajo y la melodía (en pulsos del DAW) y las tomas
// para ESCUCHAR. Se reemplaza entera cada vez que cambia algo (nunca se modifica mientras suena).
struct HumPlayback
{
    struct Event
    {
        double start = 0, end = 0;       // pulsos
        int midi = 60;
        int track = 0;                   // hum::NoteEvent::Track
        float velocity = 0.8f;
    };
    std::vector<Event> events;           // ordenadas por inicio
    std::vector<int> byEnd;              // índices ordenados por final

    struct Voice
    {
        inhale::TakePtr take;
        double startBeat = 0;            // pulso en el que empieza la toma
    };
    std::vector<Voice> voices;
    double bpm = 120.0;
    double from = 0, to = 0;             // lo que suena con ESCUCHAR
};

class HumProcessor : public juce::AudioProcessor,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::Timer
{
public:
    HumProcessor();
    ~HumProcessor() override;

    // --- audio ------------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- tomas (hilo de mensajes) --------------------------------------------------------------
    // Una capa = una toma con sus notas. Fuera del modo CAPAS solo cuenta la capa 1.
    struct Layer
    {
        inhale::TakePtr take;
        hum::PitchTrack track;               // la curva de la voz (para dibujarla)
        std::vector<hum::SungNote> notes;    // en segundos de la toma
        float tuning = 0;                    // afinación general corregida (cents)
        int job = 0;                         // análisis pendiente (0 = ninguno)
        bool hasTrack = false;
    };
    const Layer& getLayer (int i) const                 { return layers[(size_t) juce::jlimit (0, hum::maxLayers - 1, i)]; }
    int getCurrentLayer() const                         { return currentLayer; }
    void setCurrentLayer (int i);
    int numUsedLayers() const;                           // capas con toma
    bool layersMode() const;
    int getTakeNumber() const                           { return takeNumber; }
    double layerOffsetBeats (int layer) const;          // dónde empieza la capa respecto a la capa 1

    bool loadAudioFile (const juce::File& file, juce::String* error = nullptr);
    void setTake (std::shared_ptr<inhale::Take> take);  // a la capa actual (y analiza)
    void clearTake();                                    // borra todas las capas
    void clearLayer (int layer);
    void toggleRecord();
    const inhale::Recorder& getRecorder() const         { return recorder; }
    bool isRecording() const                            { return recorder.state() == inhale::Recorder::recording; }
    bool isArmed() const                                { return recorder.state() == inhale::Recorder::armed; }
    bool isAnalysing() const;

    // corregir las notas a mano
    void moveNote (int layer, int index, int newMidi);
    void deleteNote (int layer, int index);

    // --- armonía (hilo de mensajes) -------------------------------------------------------------
    const hum::Harmonizer& harmony() const              { return harm; }
    int getVersion() const                              { return version; }   // cambia cuando cambia la armonía
    bool hasChords() const                              { return harm.numSlots() > 0; }
    int getFocus() const                                { return focus; }
    void setFocus (int slot);
    void chooseOption (int slot, int option);            // 0 SEGURA, 1 CON COLOR, 2 ATREVIDA
    void chooseChord (int slot, const hum::Chord&);
    void toggleLock (int slot);
    void moreLikeThis (int slot);
    bool surprise (int slot);
    void applyLibrary (int index);
    bool addFavourite();
    void removeFavourite (int favourite);
    void clearChoices();
    std::optional<hum::Key> getFixedKey() const         { return fixedKey; }
    void setFixedKey (std::optional<hum::Key>);
    int getGroove() const                               { return groove; }
    int numGrooves() const;
    void setGroove (int g);
    void chooseGenre (int genre);                        // elige el género y carga sus valores iniciales
    int currentGenre() const;
    hum::SingMode currentMode() const;
    hum::Settings currentSettings() const;
    void solveNow();                                     // síncrono (pruebas)

    // --- escuchar ----------------------------------------------------------------------------
    void toggleListen();
    bool isListening() const                            { return listenBeatUi.load() >= -0.5; }
    double getPlayBeat() const;                          // pulso que suena (-1 = nada)
    void audition (int slot);                            // toca el acorde del tramo un momento
    void auditionChord (const hum::Chord&, int slot);    // toca otro acorde (una opción) con las voces del tramo
    bool hostIsPlaying() const                          { return hostPlaying.load(); }

    // --- exportar -----------------------------------------------------------------------------
    enum What { chordsTrack = 0, bassTrack, melodyTrack, allTracks };
    juce::File writeMidiFile (What, const juce::File& target = {});
    juce::MemoryBlock midiData (What) const;
    static juce::File exportFolder();

    // --- tempo --------------------------------------------------------------------------------
    double getBpm() const;
    bool hostProvidesTempo() const                      { return hostBpm.load() > 0.0; }
    int beatsPerBar() const                             { return juce::jlimit (1, 16, hostNumerator.load()); }

    // --- presets (del arreglo) -----------------------------------------------------------------
    struct PresetItem { juce::String name; bool user = false; int factoryIndex = -1; juce::File file; };
    std::vector<PresetItem> getPresetList() const;
    void loadPreset (const PresetItem&);
    void stepPreset (int delta);
    bool saveUserPreset (const juce::String& name);
    void resetToDefault();                               // los valores del género elegido (la toma se queda)
    juce::String getPresetName() const                  { return presetName; }
    bool isPresetModified() const                       { return presetModified; }
    static juce::File userPresetFolder();
    static juce::File favouritesFile();

    float uiScale = 0.0f;   // 0 = el editor elige

    juce::AudioProcessorValueTreeState apvts;

private:
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void setParam (const char* id, float value);
    void applyGenreDefaults (int genre, const std::vector<std::pair<juce::String, float>>& overrides);
    void requestAnalysis (int layer, bool trackOnly);
    void collectAnalysis();
    void rebuild();                                      // notas → armonía → lo que suena
    void publishSnapshot();
    void loadFavourites();
    void saveFavourites() const;
    hum::Grid currentGrid() const;
    std::vector<hum::SungNote> collectNotes() const;
    juce::ValueTree layersToTree() const;
    juce::ValueTree choicesToTree() const;
    void restoreFromTrees (const juce::ValueTree& layersTree, const juce::ValueTree& choices, const juce::ValueTree& ui);

    // ---- análisis en segundo plano
    struct Job { int layer = 0; int id = 0; inhale::TakePtr take; bool trackOnly = false; };
    struct Result { int layer = 0; int id = 0; inhale::TakePtr take; hum::PitchTrack track; hum::Transcription notes; bool trackOnly = false; };
    class AnalysisThread;
    std::unique_ptr<AnalysisThread> analysisThread;
    juce::CriticalSection jobLock;
    std::vector<Job> jobs;
    std::vector<Result> results;
    std::atomic<int> jobCounter { 0 };
    std::atomic<bool> busy { false };

    std::array<Layer, hum::maxLayers> layers;
    int currentLayer = 0;
    int takeNumber = 0;
    inhale::Recorder recorder;

    hum::Harmonizer harm;
    int version = 0;
    int focus = 0;
    int groove = 0;
    std::optional<hum::Key> fixedKey;
    bool dirty = false;
    juce::uint32 dirtySince = 0;
    double lastBpm = 0;
    double lastRebuildMs = 0;               // lo que tardó el último cálculo de la armonía
    juce::uint32 lastRebuildAt = 0;
    int lastNumerator = 4;
    juce::Random random;

    void setPresetName (const juce::String& name, bool modified);
    juce::String presetName { "Default" };
    juce::ValueTree choicesCache { "CHOICES" };
    bool presetModified = false;
    int currentProgram = 0;
    std::atomic<bool> loadingParams { false }, userEdited { false }, harmonyChanged { false };
    mutable juce::CriticalSection stateLock;           // getStateInformation puede llegar de otro hilo

    // ---- lo que suena
    std::atomic<HumPlayback*> live { nullptr };
    std::vector<std::pair<juce::uint32, std::unique_ptr<HumPlayback>>> snapshots;

    struct Active                                       // notas sonando por pista (para apagarlas)
    {
        std::array<std::array<bool, 128>, 3> on {};
        bool any = false;
    };
    void offAll (Active&, juce::MidiBuffer&, int channelBase, int sample);
    void scheduleRange (const HumPlayback&, double b0, double b1, double samplesPerBeat, int numSamples, bool fresh,
                        int trackMask, int channelBase, Active&, juce::MidiBuffer&);

    hum::PreviewSynth synth;
    juce::MidiBuffer synthMidi, scratchMidi;
    Active inActive, outActive, listenActive;
    HumPlayback* inSnap = nullptr;          // la instantánea con la que sonaba IN (hilo de audio)
    HumPlayback* listenSnap = nullptr;
    double lastPpqEnd = -1.0e9;
    bool wasPlaying = false;
    double listenBeat = -1.0;               // hilo de audio
    std::atomic<double> listenBeatUi { -1.0 };
    std::atomic<int> listenCommand { 0 };   // 1 empezar, 2 parar
    std::atomic<double> hostBeat { -1.0 };
    std::atomic<bool> hostPlaying { false };

    // audición de un acorde
    juce::SpinLock auditionLock;
    std::array<int, 8> auditionNotes {};
    int auditionCount = 0;
    std::atomic<int> auditionSerial { 0 };
    int auditionSeen = 0;                   // hilo de audio
    std::array<int, 8> auditionPlaying {};
    int auditionPlayingCount = 0;
    int auditionLeft = 0;

    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int> hostNumerator { 4 };
    double currentSampleRate = 48000.0;
    bool needsResample = false;
    std::atomic<float>* liveParam = nullptr;
    std::atomic<float>* midiParam = nullptr;
    std::atomic<float>* volumeParam = nullptr;
    std::atomic<float>* soundParam = nullptr;

    JUCE_DECLARE_WEAK_REFERENCEABLE (HumProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HumProcessor)
};
