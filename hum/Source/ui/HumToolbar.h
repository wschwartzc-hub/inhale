#pragma once

#include "ui/Theme.h"
#include "../HumProcessor.h"

namespace hum::ui
{
using namespace inhale::ui;
// Barra superior plana: presets, IN (los acordes suenan en la línea de tiempo), SYNC/BPM, MIDI (hacia el DAW),
// idioma, GUARDAR, REINICIAR y menú.
class Toolbar : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Toolbar (HumProcessor&);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void showMessage (const juce::String& msg, int millis = 4000);
    void tick();                                  // lo llama el editor (30 Hz)

    std::function<void()> onLoadFile, onOpenExportFolder, onClearTake, onAbout;
    std::function<void (int)> onExport;           // HumProcessor::What
    std::function<void (float)> onScale;
    std::function<float()> currentScale;

private:
    enum Item { none, prev, next, preset, live, sync, bpm, midi, langEn, langEs, save, reset, more };
    Item itemAt (juce::Point<float>) const;
    juce::Rectangle<float> boxOf (Item) const;
    bool bpmEditable() const;
    void showPresetMenu();
    void showMoreMenu();
    void askPresetName();
    void setBpm (float value);
    void toggleParam (const char* id);

    HumProcessor& proc;
    Item hover = none, pressed = none;
    float dragStartBpm = 120.0f;
    juce::String message;
    juce::uint32 messageUntil = 0;
    juce::String lastDrawn;
    std::unique_ptr<juce::AlertWindow> nameWindow;
};
} // namespace hum::ui
