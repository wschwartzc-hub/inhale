#pragma once

#include "Theme.h"
#include "../PluginProcessor.h"

namespace inhale::ui
{
// TOMA: la grabación completa con sus inicios de palabra. Clic elige la palabra.
class TakeDisplay : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit TakeDisplay (InhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override  { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override            { dropHover = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

    void zoom (double factor, float aroundX = -1.0f);
    void fit()                     { viewLen = 0; repaint(); }
    void showMenu (juce::int64 sampleAt);
    std::function<void (const juce::String&)> onError;

private:
    void viewRange (double& start, double& len) const;
    double sampleAtX (float x) const;
    float xOfSample (double s) const;
    int wordAt (double sample) const;
    InhaleProcessor& proc;
    double viewStart = 0.0, viewLen = 0.0;    // viewLen 0 = toda la toma
    double dragViewStart = 0.0;
    bool dragging = false, dropHover = false;
    const float x0 = 16.0f;
};

// SWELL: lo que suena antes de la palabra, con la palabra a la derecha.
// Clic = escuchar; arrastrar = llevar el archivo al DAW.
class SwellDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SwellDisplay (InhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override  { dragged = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onDragOut;

private:
    struct Cache { int version = -1, width = 0, focus = -1; std::vector<float> l, r, word; double pps = 0; };
    void rebuild (const Swell&, float xo, float x1);
    InhaleProcessor& proc;
    Cache cache;
    bool dragged = false;
};

// RITMO: 16 pasos (último compás antes de la palabra), carril izquierdo y derecho. Clic edita.
class StepsDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepsDisplay (InhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    float padX (int i) const       { return 28.0f + (float) i * 16.0f + (float) (i / 4) * 6.0f; }
    static constexpr float pw = 13.0f, rowL = 28.0f, rowR = 52.0f, rowH = 20.0f;
    InhaleProcessor& proc;
};

// Ventanita con la descripción del modo
class DescWindow : public juce::Component
{
public:
    explicit DescWindow (InhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    InhaleProcessor& proc;
};

juce::String joinBits (const juce::StringArray& bits);
} // namespace inhale::ui
