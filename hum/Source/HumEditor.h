#pragma once

#include "HumProcessor.h"
#include "ui/Controls.h"
#include "ui/HumDisplays.h"
#include "ui/HumToolbar.h"

namespace hum::ui
{
// Paneles, tornillos y serigrafía fija. Se dibuja una vez en una imagen con la resolución real de la pantalla.
class Background : public juce::Component
{
public:
    void paint (juce::Graphics&) override;

private:
    void draw (juce::Graphics&);
    juce::Image cache;
    float cacheScale = 0.0f;
    int cacheLang = -1;
};

// Toda la interfaz en coordenadas de diseño (1280 x 910). El editor la escala con una transformación.
class Rack : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit Rack (HumProcessor&);
    void tick();
    void fitTime();
    float currentScale = 1.0f;
    std::function<void (float)> onScale;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void updateTooltips();
    void refreshAll();
    void dragOut (juce::Component* source, HumProcessor::What);
    void saveAndReveal (HumProcessor::What);
    void exportFile (HumProcessor::What);
    void loadFile();
    void about();
    void showKeyMenu();
    void message (const juce::String& m, int ms = 4000)   { toolbar.showMessage (m, ms); }
    KeyButton& addKey (Caption label, juce::Rectangle<float> r, float size, float tracking, bool grip = false);

    HumProcessor& proc;
    TimeAxis axis;
    Background background;
    Toolbar toolbar;
    VoiceView voiceView;
    ChordsView chordsView;
    LibraryView libraryView;
    OptionCards cards;
    PianoView piano;
    WhyView why;
    PushButton rec, listen;
    Knob voices, registro, change;
    Selector spread, rhythm, sound;
    Knob volume, color, rich, humanize, swing;
    std::vector<std::unique_ptr<KeyButton>> keys;
    std::vector<KeyButton*> modeKeys, genreKeys, layerKeys;
    KeyButton *keyKey = nullptr, *autoKey = nullptr, *fixKey = nullptr, *zoomOut = nullptr, *zoomIn = nullptr, *fitKey = nullptr;
    KeyButton *dragChords = nullptr, *dragBass = nullptr, *dragMelody = nullptr, *dragAll = nullptr;
    KeyButton *lockKey = nullptr, *moreKey = nullptr, *surpriseKey = nullptr, *favKey = nullptr;

    // para repintar solo lo que cambió
    int lastVersion = -1, lastLang = -1, lastRecState = -1, lastTakes = -1, lastLayers = -1, lastLayer = -1;
    bool lastAnalysing = false, lastPlaying = false;
    double lastBeat = -2.0;
    std::shared_ptr<juce::FileChooser> chooser;
};
} // namespace hum::ui

class HumEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HumEditor (HumProcessor&);
    ~HumEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    hum::ui::Rack& getRack()                    { return rack; }

private:
    void timerCallback() override;
    void applyScale (float s);

    HumProcessor& proc;
    hum::ui::Rack rack;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HumEditor)
};
