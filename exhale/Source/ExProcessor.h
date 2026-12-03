#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "ExParams.h"
#include "Render.h"
#include <map>

// Lo que el hilo de audio reproduce: cada región ubicada en la línea de tiempo y la vista previa.
struct ExPlayback
{
    struct Entry
    {
        juce::int64 start = 0;           // muestra del DAW donde empieza la región
        int from = 0;                    // desde qué muestra del render suena (VUELTA: solo lo que pasó del final)
        exhale::RegionRenderPtr render;
    };
    std::vector<Entry> entries;
    juce::AudioBuffer<float> preview;    // ESCUCHAR: la región en su contexto
    juce::int64 previewStart = 0;        // muestra de la toma donde empieza la vista previa
};

class ExhaleProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::Timer
{
public:
    ExhaleProcessor();
    ~ExhaleProcessor() override;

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
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- toma (hilo de mensajes) --------------------------------------------------------------
    inhale::TakePtr getTake() const                     { return take; }
    void setTake (std::shared_ptr<inhale::Take> newTake, bool autoRegion = true);
    bool loadAudioFile (const juce::File& file, juce::String* error = nullptr);
    void clearTake();
    void toggleRecord();
    const inhale::Recorder& getRecorder() const         { return recorder; }
    bool isRecording() const                            { return recorder.state() == inhale::Recorder::recording; }
    bool isArmed() const                                { return recorder.state() == inhale::Recorder::armed; }

    // --- regiones (hilo de mensajes) ------------------------------------------------------------
    struct Slot
    {
        exhale::Region region;
        int uid = 0;                     // identifica la región aunque cambien sus bordes
        juce::String preset { "Default" };
        bool modified = false;
    };
    const std::vector<Slot>& getSlots() const           { return slots; }
    int getFocus() const                                { return focus; }
    void focusRegion (int index);
    int addRegion (juce::int64 start, juce::int64 end);  // -1 si no cabe (máximo 8, sin pisarse)
    void removeRegion (int index);
    void setRegionBounds (int index, juce::int64 start, juce::int64 end);
    void clearRegions();
    // límites para mover un borde sin pisar a las vecinas
    void regionLimits (int index, juce::int64& minStart, juce::int64& maxEnd) const;
    juce::int64 minRegionSamples() const;

    // elegir efecto desde la interfaz: carga sus valores de fábrica
    void chooseEffect (int family, int effect);
    exhale::RegionFx currentFx() const;                  // lo que dicen los parámetros

    // --- render ---------------------------------------------------------------------------------
    exhale::RegionRenderPtr getRender (int slotIndex) const;
    bool isRendering() const                            { return renderBusy.load() || renderDirty; }
    int getRenderVersion() const                        { return renderVersion; }
    void renderNow();                                    // síncrono (pruebas y exportar)

    // --- ESCUCHAR -----------------------------------------------------------------------------
    void toggleListen();
    bool isListening() const                            { return previewPos.load() >= 0; }
    float getListenProgress() const;
    juce::int64 getListenSample() const;                 // muestra de la toma que suena (-1 = nada)

    // --- exportar -----------------------------------------------------------------------------
    juce::File writeRegionFile (int slotIndex, const juce::File& target = {});
    juce::File writeFullTrackFile (const juce::File& target = {});
    juce::AudioBuffer<float> fullTrack() const;          // la voz con todas las regiones (con VUELTA si está)
    static juce::File exportFolder();

    // --- tempo --------------------------------------------------------------------------------
    double getBpm() const;
    bool hostProvidesTempo() const                      { return hostBpm.load() > 0.0; }

    // --- presets (de la región elegida) --------------------------------------------------------
    struct PresetItem { juce::String name; bool user = false; int factoryIndex = -1; juce::File file; };
    std::vector<PresetItem> getPresetList() const;
    void loadPreset (const PresetItem&);
    void stepPreset (int delta);
    bool saveUserPreset (const juce::String& name);
    void resetToDefault();
    juce::String getPresetName() const;
    bool isPresetModified() const;
    static juce::File userPresetFolder();

    float uiScale = 0.0f;   // 0 = el editor elige

    std::atomic<int> familyForNames { 0 };    // para los nombres de EFECTO en el DAW (antes de apvts)
    juce::AudioProcessorValueTreeState apvts;

private:
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void syncFocusFromParams();
    void loadFxIntoParams (const exhale::RegionFx&);
    void setParam (const char* id, float value);
    void requestRender();
    void publishSnapshot();
    void sortSlots();
    int nextUid()                                       { return ++uidCounter; }
    juce::ValueTree takeToTree() const;
    juce::ValueTree slotsToTree() const;
    void restoreFromTrees (const juce::ValueTree& takeTree, const juce::ValueTree& ui);
    void applyPresetValues (int family, int effect, const std::vector<std::pair<juce::String, float>>& values);

    struct RenderJob
    {
        inhale::TakePtr take;
        std::vector<std::pair<int, exhale::Region>> regions;   // uid, región
        double bpm = 120.0;
        int id = 0;
    };
    struct RenderResult { std::map<int, exhale::RegionRenderPtr> renders; int id = -1; };
    class RenderThread;
    std::unique_ptr<RenderThread> renderThread;
    juce::CriticalSection jobLock;
    RenderJob pendingJob;
    RenderResult pendingResult;
    std::atomic<bool> renderBusy { false };
    std::atomic<int> jobCounter { 0 };
    bool renderDirty = false;
    juce::uint32 dirtySince = 0;
    int renderVersion = 0;
    double lastRenderBpm = 0.0;

    inhale::TakePtr take;
    inhale::Recorder recorder;
    std::vector<Slot> slots;
    int focus = -1;
    int uidCounter = 0;
    std::map<int, exhale::RegionRenderPtr> renders;   // uid → render
    juce::String templatePreset { "Default" };          // sin regiones: lo que dicen los parámetros
    bool templateModified = false;
    mutable juce::CriticalSection stateLock;           // getStateInformation puede llegar de otro hilo

    std::atomic<ExPlayback*> live { nullptr };
    std::vector<std::pair<juce::uint32, std::unique_ptr<ExPlayback>>> snapshots;
    std::atomic<int> previewPos { -1 };
    std::atomic<int> previewLen { 0 };
    std::atomic<juce::int64> previewStartSample { 0 };

    std::atomic<double> hostBpm { 0.0 };
    double currentSampleRate = 48000.0;
    bool needsResample = false;

    std::atomic<bool> paramsChanged { false }, userEdited { false };
    std::atomic<bool> loadingParams { false };
    int currentProgram = 0;
    std::atomic<float>* liveParam = nullptr;
    std::atomic<float>* wrapParam = nullptr;

    JUCE_DECLARE_WEAK_REFERENCEABLE (ExhaleProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExhaleProcessor)
};
