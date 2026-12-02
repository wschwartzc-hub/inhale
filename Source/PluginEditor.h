#pragma once

#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Displays.h"
#include "ui/Toolbar.h"

namespace inhale::ui
{
// Paneles, tornillos y serigrafía fija. Se dibuja una vez en una imagen con la resolución real de la pantalla.
class Background : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void invalidate()                      { cache = {}; repaint(); }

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
    explicit Rack (InhaleProcessor&);
    void tick();
    float currentScale = 1.0f;
    std::function<void (float)> onScale;

private:
    void updateTooltips();
    void dragSwellOut (juce::Component* source);
    void saveSwellAndReveal();
    void exportSwell();
    void loadFile();
    void about();

    InhaleProcessor& proc;
    Background background;
    Toolbar toolbar;
    TakeDisplay takeDisplay;
    SwellDisplay swellDisplay;
    StepsDisplay stepsDisplay;
    DescWindow descWindow;
    KeyButton zoomOut, zoomIn, fitKey, dragKey;
    PushButton rec, listen;
    Knob length, size, tone, rate, width, roll, pitch, gate;
    Selector mode, pattern, space, source, slice;
    ToggleSwitch stutter;

    // para repintar solo lo que cambió
    SwellSettings lastSettings;
    TakePtr lastTake;
    std::vector<int> lastSelection;
    int lastFocus = -2, lastRenderVersion = -1, lastLang = -1, lastRecState = -1;
    bool lastRendering = false, lastListening = false;
    juce::uint16 lastUserL = 0, lastUserR = 0;
    std::shared_ptr<juce::FileChooser> chooser;
};
} // namespace inhale::ui

class InhaleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit InhaleEditor (InhaleProcessor&);
    ~InhaleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyScale (float s);

    InhaleProcessor& proc;
    inhale::ui::Rack rack;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InhaleEditor)
};
