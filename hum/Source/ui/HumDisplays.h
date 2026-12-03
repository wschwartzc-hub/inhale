#pragma once

#include "ui/Theme.h"
#include "../HumProcessor.h"

namespace hum::ui
{
using namespace inhale::ui;

// Lo que se ve de la línea de tiempo (en pulsos). VOZ y ACORDES la comparten para quedar alineadas.
struct TimeAxis
{
    double from = 0.0, to = 32.0;
    static constexpr float gutter = 40.0f, rightPad = 10.0f;

    float xOf (double beat, float width) const
    {
        const float x0 = gutter, x1 = width - rightPad;
        return x0 + (x1 - x0) * (float) ((beat - from) / juce::jmax (1.0e-6, to - from));
    }
    double beatAt (float x, float width) const
    {
        const float x0 = gutter, x1 = width - rightPad;
        return from + (to - from) * (double) ((x - x0) / juce::jmax (1.0f, x1 - x0));
    }
    double span() const                 { return to - from; }
    void scroll (double beats)          { from += beats; to += beats; }
};

// VOZ: tus notas sobre los compases, la curva real de tu voz detrás, las dudosas punteadas, el tramo elegido
// y el cabezal. Arrastrar una nota hacia arriba o abajo la corrige; clic derecho la borra.
class VoiceView : public juce::Component, public juce::SettableTooltipClient
{
public:
    VoiceView (HumProcessor& p, TimeAxis& t) : proc (p), axis (t) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool dropHover = false;
    std::function<void()> onFit, onChanged;
    std::function<void (const juce::String&)> onMessage;

private:
    struct NoteRef { int layer = -1, index = -1; };
    struct Rows { int lo = 57, hi = 71; float y0 = 26, y1 = 112, rowH = 6; };
    Rows rows() const;
    float rowY (const Rows&, double midi) const;
    int midiAt (const Rows&, float y) const;
    double layerStart (int layer) const;
    double beatOfSec (int layer, double sec) const;
    std::vector<int> shownLayers() const;
    NoteRef noteAt (juce::Point<float>) const;
    juce::Rectangle<float> noteRect (const Rows&, int layer, const SungNote&) const;
    void showNoteMenu (NoteRef);

    HumProcessor& proc;
    TimeAxis& axis;
    NoteRef dragNote, hoverNote;
    int dragMidi = 0;
    bool dragging = false, panning = false;
    double panFrom = 0;
};

// ACORDES: un bloque por tramo con su nombre y su función, los golpes y el bajo.
// Clic = elegirlo y oírlo · doble clic = fijarlo · clic derecho = sus opciones.
class ChordsView : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChordsView (HumProcessor& p, TimeAxis& t) : proc (p), axis (t) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh();                                      // vuelve a leer lo que suena
    std::function<void (const juce::String&)> onMessage;
    std::function<void()> onChanged;

private:
    int slotAt (float x) const;
    void showMenu (int slot);
    HumProcessor& proc;
    TimeAxis& axis;
    std::vector<NoteEvent> perf;
};

// PROGRESIONES: las ganadoras del género ordenadas por cuánto encajan, y MÍAS.
class LibraryView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LibraryView (HumProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override       { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void showMine (bool mine)                               { tab = mine ? 1 : 0; scroll = 0; repaint(); }
    std::function<void (const juce::String&)> onMessage;
    std::function<void()> onChanged;

private:
    std::vector<int> visibleEntries() const;            // índices en harmony().library()
    int rowAt (float y) const;
    bool isCurrent (const LibraryMatch&) const;
    HumProcessor& proc;
    int tab = 0, scroll = 0, hover = -1;
    static constexpr float rowH = 38.0f, top = 28.0f;
};

// Las 3 opciones del acorde elegido: SEGURA, CON COLOR y ATREVIDA.
class OptionCards : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OptionCards (HumProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onChanged;

private:
    juce::Rectangle<float> card (int i) const;
    HumProcessor& proc;
};

// Teclado con las notas del acorde elegido y tu nota en ámbar. Clic = oírlo.
class PianoView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PianoView (HumProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override       { proc.audition (proc.getFocus()); }

private:
    HumProcessor& proc;
};

// Por qué funciona el acorde, en una línea.
class WhyView : public juce::Component
{
public:
    explicit WhyView (HumProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    HumProcessor& proc;
};
} // namespace hum::ui
