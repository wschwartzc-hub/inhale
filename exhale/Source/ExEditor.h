#pragma once

#include "ExProcessor.h"
#include "ui/Controls.h"
#include "ui/ExDisplays.h"
#include "ui/ExToolbar.h"

namespace exhale::ui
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
class Rack : public juce::Component
{
public:
    explicit Rack (ExhaleProcessor&);
    void tick();
    float currentScale = 1.0f;
    std::function<void (float)> onScale;

private:
    void updateTooltips();
    void dragOut (juce::Component* source, bool fullTrack);
    void saveAndReveal (bool fullTrack);
    void exportFile (bool fullTrack);
    void loadFile();
    void about();
    void message (const juce::String& m, int ms = 4000)   { toolbar.showMessage (m, ms); }

    ExhaleProcessor& proc;
    Background background;
    Toolbar toolbar;
    TakeView takeView;
    ThrowView throwView;
    RegionList regionList;
    DescWindow descWindow;
    KeyButton zoomOut, zoomIn, fitKey, wrapKey, fullKey, dragKey;
    std::vector<std::unique_ptr<KeyButton>> familyKeys;
    PushButton rec, listen;
    Knob tail;
    Selector effect;
    std::unique_ptr<Knob> fxKnobs[4];
    Selector pattern, space;
    ToggleSwitch withVoice;
    Knob fadeIn, fadeOut, duck, mix;

    // para repintar solo lo que cambió
    RegionFx lastFx;
    inhale::TakePtr lastTake;
    std::vector<std::pair<juce::int64, juce::int64>> lastBounds;
    int lastFocus = -2, lastRenderVersion = -1, lastLang = -1, lastRecState = -1, lastCount = -1;
    bool lastRendering = false, lastListening = false, lastWrap = false;
    double lastBpm = 0.0;
    std::shared_ptr<juce::FileChooser> chooser;
};
} // namespace exhale::ui

class ExhaleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExhaleEditor (ExhaleProcessor&);
    ~ExhaleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyScale (float s);

    ExhaleProcessor& proc;
    exhale::ui::Rack rack;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExhaleEditor)
};
