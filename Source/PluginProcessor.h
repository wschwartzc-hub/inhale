#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"
#include "dsp/Take.h"
#include "dsp/SwellRenderer.h"

// Lo que el hilo de audio reproduce: los swells ubicados en la línea de tiempo y la vista previa.
struct PlaybackSnapshot
{
    struct Entry { juce::int64 start = 0; std::shared_ptr<const inhale::Swell> swell; };
    std::vector<Entry> entries;            // start = muestra del DAW donde empieza el swell
    juce::AudioBuffer<float> preview;      // swell + palabra (para LISTEN)
    int previewSwellLength = 0;
};

class InhaleProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::Timer
{
public:
    InhaleProcessor();
    ~InhaleProcessor() override;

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
    void setTake (std::shared_ptr<inhale::Take> newTake);
    bool loadAudioFile (const juce::File& file, juce::String* error = nullptr);
    void clearTake();
    void toggleRecord();
    const inhale::Recorder& getRecorder() const         { return recorder; }
    bool isRecording() const                            { return recorder.state() == inhale::Recorder::recording; }
    bool isArmed() const                                { return recorder.state() == inhale::Recorder::armed; }

    // palabras elegidas: la "enfocada" es la que se escucha y se arrastra; todas suenan en la línea de tiempo
    int getFocusWord() const                            { return focusWord; }
    const std::vector<int>& getSelection() const        { return selection; }
    bool isSelected (int word) const;
    void selectWord (int word, bool toggleInSelection);
    void addWordStart (juce::int64 sample);
    void removeWord (int word);

    // --- render ---------------------------------------------------------------------------------
    std::shared_ptr<const inhale::Swell> getFocusSwell() const;
    bool isRendering() const                            { return renderBusy.load() || renderDirty; }
    int getRenderVersion() const                        { return renderVersion; }
    inhale::SwellSettings currentSettings() const;
    void renderNow();                                    // síncrono (pruebas y exportar)

    // --- LISTEN -------------------------------------------------------------------------------
    void toggleListen();
    bool isListening() const                            { return previewPos.load() >= 0; }
    float getListenProgress() const;                     // 0..1 sobre swell + palabra
    float getPreviewSwellFraction() const;               // dónde está la palabra dentro de la vista previa

    // --- exportar -----------------------------------------------------------------------------
    juce::File writeSwellFile (const juce::File& target = {});    // vacío = carpeta de swells
    static juce::File swellFolder();

    // --- tempo --------------------------------------------------------------------------------
    double getBpm() const;
    bool hostProvidesTempo() const                      { return hostBpm.load() > 0.0; }

    // --- patrón propio ------------------------------------------------------------------------
    juce::uint16 getUserMask (int lane) const           { return lane == 0 ? userL : userR; }
    juce::uint32 getRandomSeed() const                  { return randomSeed; }
    void togglePad (int lane, int step);

    // --- presets ------------------------------------------------------------------------------
    struct PresetItem { juce::String name; bool user = false; int factoryIndex = -1; juce::File file; };
    std::vector<PresetItem> getPresetList() const;
    void loadPreset (const PresetItem&);
    void stepPreset (int delta);
    bool saveUserPreset (const juce::String& name);
    void resetToDefault();
    juce::String getPresetName() const                  { return presetName; }
    bool isPresetModified() const                       { return presetModified.load(); }
    static juce::File userPresetFolder();

    float uiScale = 0.0f;   // 0 = el editor elige

    juce::AudioProcessorValueTreeState apvts;

private:
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void requestRender();
    void installResult (std::vector<std::shared_ptr<const inhale::Swell>> swells, int jobId);
    void publishSnapshot();
    void applyValues (const std::vector<std::pair<const char*, float>>& values);
    void setParam (const char* id, float value);
    juce::ValueTree takeToTree() const;
    void takeFromTree (const juce::ValueTree&, const juce::ValueTree& ui);

    struct RenderJob
    {
        inhale::TakePtr take;
        std::vector<int> words;
        inhale::SwellSettings settings;
        int id = 0;
    };
    class RenderThread;
    std::unique_ptr<RenderThread> renderThread;
    juce::CriticalSection jobLock;
    RenderJob pendingJob;
    std::vector<std::shared_ptr<const inhale::Swell>> pendingSwells;
    int pendingResultId = -1;
    std::atomic<bool> renderBusy { false };
    std::atomic<int> jobCounter { 0 };
    bool renderDirty = false;
    juce::uint32 dirtySince = 0;
    int renderVersion = 0;

    inhale::TakePtr take;
    inhale::Recorder recorder;
    std::vector<int> selection;
    int focusWord = -1;
    std::vector<std::shared_ptr<const inhale::Swell>> swells;   // uno por palabra elegida (mismo orden que selection)

    // reproducción (el audio lee 'live'; los viejos se borran después, desde el hilo de mensajes)
    std::atomic<PlaybackSnapshot*> live { nullptr };
    std::vector<std::pair<juce::uint32, std::unique_ptr<PlaybackSnapshot>>> snapshots;
    std::atomic<int> previewPos { -1 };
    std::atomic<int> previewLen { 0 };

    std::atomic<double> hostBpm { 0.0 };
    double lastRenderBpm = 0.0;
    double currentSampleRate = 48000.0;

    juce::uint16 userL = 0, userR = 0;
    juce::uint32 randomSeed = 1;
    int lastPattern = 0;

    juce::String presetName { "Default" };
    std::atomic<bool> presetModified { false }, paramsChanged { false };
    std::atomic<bool> applyingPreset { false };
    bool needsResample = false;
    int currentProgram = 0;

    std::atomic<float>* liveParam = nullptr;

    JUCE_DECLARE_WEAK_REFERENCEABLE (InhaleProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InhaleProcessor)
};
