#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

namespace inhale::ui
{
using Labels = std::function<juce::StringArray()>;
using Caption = std::function<juce::String()>;

// Perilla negra acanalada con su escala serigrafiada y su nombre debajo.
class Knob : public juce::Slider
{
public:
    struct Style
    {
        float R = 36.0f, scaleR = 55.0f, scaleSize = 13.0f;
        int lobes = 10;
        float a0 = -135.0f, a1 = 135.0f;
        float captionDy = 76.0f;          // distancia del centro al nombre
        juce::StringArray scale;          // vacío = 0..10
        bool scaleMedium = false;
        float scaleTracking = 0.0f;
        Caption scaleTitle;               // texto arriba de la escala (p. ej. "BARS")
        float scaleTitleDy = 0.0f;
        float captionSize = 13.5f;
    };

    Knob (juce::AudioProcessorValueTreeState&, const char* paramId, Caption caption, Style);
    void place (float cx, float cy);
    void setDim (bool d)                { if (d != dim) { dim = d; repaint(); } }
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override { return centre.getDistanceFrom ({ (float) x, (float) y }) <= st.scaleR - 4.0f; }

private:
    Caption caption;
    Style st;
    bool dim = false;
    juce::Point<float> centre;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// Selector giratorio: palanca de baquelita y etiquetas alrededor (también la palanca de 3 posiciones).
class Selector : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Style
    {
        float r = 84.0f, a0 = -150.0f, a1 = 150.0f;
        float L = 92.0f, w = 28.0f;
        float size = 12.0f, tracking = 1.0f;
        bool three = false;               // palanca de 3 posiciones (ángulos cortos, etiquetas arriba)
        float captionDy = 112.0f;
        float boxW = 380.0f, boxTop = 120.0f, boxBottom = 130.0f;
    };

    Selector (juce::AudioProcessorValueTreeState&, const char* paramId, Labels labels, Caption caption, Style);
    void place (float cx, float cy);
    int getIndex() const                { return index; }
    void setDim (bool d)                { if (d != dim) { dim = d; repaint(); } }
    std::function<void (int)> onChoose;     // si existe, elegir lo llama en vez de cambiar el parámetro
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override { return centre.getDistanceFrom ({ (float) x, (float) y }) <= st.r + 34.0f; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float angleOf (int i, int n) const;
    void choose (int i);
    Labels labels;
    Caption caption;
    Style st;
    bool dim = false;
    int index = 0, dragStartIndex = 0;
    float wheelAcc = 0.0f;
    juce::Point<float> centre;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Switch de palanca (tuerca cromada + bat negro). Arriba = encendido.
class ToggleSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleSwitch (juce::AudioProcessorValueTreeState&, const char* paramId, Caption top, Caption bottom);
    void place (float cx, float cy);
    std::function<bool()> forcedOn;         // si devuelve true, se ve arriba y no se puede mover
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Caption top, bottom;
    bool on = false;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Botón grande de empuje (REC, LISTEN), con piloto opcional arriba.
class PushButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    PushButton (Caption text, float R) : caption (std::move (text)), radius (R) {}
    void place (float cx, float cy);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override  { pressed = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onClick;
    std::function<int()> symbol;            // 0 rec, 1 play, 2 stop
    std::function<float()> lamp;            // nullptr = sin piloto
    float lampDy = -68.0f, captionDy = 76.0f;

private:
    Caption caption;
    float radius;
    bool pressed = false;
};

// Tecla pequeña (−, +, AJUSTAR, ARRASTRA AL DAW)
class KeyButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    KeyButton (Caption label, float textSize = 11.0f, float trackingPx = 1.4f, bool withGrip = false)
        : lab (std::move (label)), size (textSize), tracking (trackingPx), grip (withGrip) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onClick;
    std::function<void()> onDragOut;        // si existe, arrastrar la tecla lo llama
    std::function<bool()> isEnabledFn;
    std::function<bool()> isLitFn;          // tecla encendida (como un interruptor)

private:
    Caption lab;
    float size, tracking;
    bool grip, dragging = false, down = false;
};
} // namespace inhale::ui
