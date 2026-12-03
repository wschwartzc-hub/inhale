#pragma once

#include "ui/Theme.h"
#include "../ExProcessor.h"

namespace exhale::ui
{
using namespace inhale::ui;

// TOMA: la grabación con sus regiones. Arrastrar sobre la voz marca una región; las asas mueven los bordes
// de la región elegida; arrastrar dentro de una región la mueve; doble clic en una palabra la marca entera.
class TakeView : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit TakeView (ExhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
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
    std::function<void (const juce::String&)> onMessage;

private:
    enum class Drag { none, create, moveStart, moveEnd, moveRegion, pan };
    void viewRange (double& start, double& len) const;
    double sampleAtX (float x) const;
    float xOfSample (double s) const;
    int regionAt (double sample) const;
    int handleAt (float x, float y, bool& isStart) const;
    int wordAt (double sample) const;
    void markWord (int word);

    ExhaleProcessor& proc;
    double viewStart = 0.0, viewLen = 0.0;    // viewLen 0 = toda la toma
    double dragViewStart = 0.0;
    Drag drag = Drag::none;
    bool moved = false, dropHover = false;
    int dragRegion = -1;
    juce::int64 downSample = 0, createA = 0, createB = 0, origStart = 0, origEnd = 0;
    const float x0 = 16.0f;
};

// THROW: la región elegida con su efecto (la voz en gris, el efecto en claro), su cola y la rejilla del tempo.
// Clic = escuchar; arrastrar = llevar el archivo de la región al DAW.
class ThrowView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ThrowView (ExhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override  { dragged = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onDragOut, onEmptyClick;

private:
    struct Cache
    {
        const void* render = nullptr;
        int width = 0, version = -1;
        double pps = 0.0;
        int span = 0;
        std::vector<float> dryL, dryR, outL, outR;
    };
    void rebuild (const RegionRender&, int cols);
    ExhaleProcessor& proc;
    Cache cache;
    bool dragged = false;
};

// REGIONES: las 8 casillas. Clic elige la región; clic derecho la quita.
class RegionList : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RegionList (ExhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cellOf (int i) const;
    ExhaleProcessor& proc;
};

// Ventanita con la descripción del efecto
class DescWindow : public juce::Component
{
public:
    explicit DescWindow (ExhaleProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    ExhaleProcessor& proc;
};

juce::String joinBits (const juce::StringArray& bits);
juce::String regionTitle (const RegionFx&);   // "ECO DIGITAL", "HALL", "FRENO"...
} // namespace exhale::ui
