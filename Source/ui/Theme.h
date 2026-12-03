#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Colores, letras y piezas dibujadas (estilo rack vintage sobrio: panel pizarra, serigrafía crema).
// Todo está en "pixeles de diseño": la interfaz completa mide design::W x design::H.
namespace inhale::ui
{
namespace design
{
    inline constexpr int W = 1280, H = 910;
}

// Color del panel: cada plugin de la familia puede tener el suyo (EXHALE lo define en su CMake).
#ifndef ECO_PANEL_ARGB
 #define ECO_PANEL_ARGB 0xff424f59
#endif

namespace col
{
    inline const juce::Colour bg       { 0xff0d1013 };
    inline const juce::Colour panel    { (juce::uint32) ECO_PANEL_ARGB };
    inline const juce::Colour ink      { 0xffd4cebb };   // serigrafía crema
    inline const juce::Colour inkHi    { 0xfff0ede4 };
    inline const juce::Colour lcd      { 0xffcfc9b6 };
    inline const juce::Colour lcdDim   { 0xff7c8790 };
    inline const juce::Colour waveDim  { 0xff6c7781 };
    inline const juce::Colour window   { 0xff141920 };
    inline const juce::Colour toolbar  { 0xff3a4047 };
    inline const juce::Colour tbButton { 0xff2a2f35 };
    inline const juce::Colour tbEdge   { 0xff1f2328 };
    inline const juce::Colour tbText   { 0xffe3e3e4 };
    inline const juce::Colour amber    { 0xffc99a3e };
    inline const juce::Colour recRed   { 0xff9c2a24 };
}

// Letra Jost. size = tamaño de la letra (como font-size en CSS), tracking en pixeles.
juce::Font font (float size, bool medium = true, float trackingPx = 0.0f);

enum class Anchor { start, middle, end };

// Texto centrado verticalmente en y. ink = sombra sutil de serigrafía.
void text (juce::Graphics&, const juce::String&, float x, float y, float size, juce::Colour,
           Anchor = Anchor::middle, float trackingPx = 1.2f, bool medium = true, bool inkShadow = false);
float textWidth (const juce::String&, float size, float trackingPx = 1.2f, bool medium = true);

// Etiqueta serigrafiada de sección (MODE, SIZE...)
inline void label (juce::Graphics& g, const juce::String& s, float x, float y, float alpha = 1.0f,
                   Anchor a = Anchor::middle, float size = 13.5f)
{
    text (g, s, x, y, size, col::ink.withMultipliedAlpha (alpha), a, 1.8f, true, true);
}

// Texto de pantalla (LCD)
inline void lcd (juce::Graphics& g, const juce::String& s, float x, float y, juce::Colour c = col::lcd,
                 Anchor a = Anchor::start, float size = 11.0f, float tracking = 1.2f)
{
    text (g, s, x, y, size, c, a, tracking, true, false);
}

// Punto en polar: ángulo en grados, 0 = arriba, sentido horario.
inline juce::Point<float> pol (float cx, float cy, float r, float deg)
{
    const float a = juce::degreesToRadians (deg);
    return { cx + r * std::sin (a), cy - r * std::cos (a) };
}

// Piezas
void panelUnit (juce::Graphics&, juce::Rectangle<float> r, bool earLeft, bool earRight);
void screw (juce::Graphics&, float cx, float cy, float r = 8.5f);
void knob (juce::Graphics&, float cx, float cy, float R, float angleDeg, int lobes = 10);
void lever (juce::Graphics&, float cx, float cy, float angleDeg, float L = 104.0f, float w = 30.0f, float front = 0.56f);
void pushButton (juce::Graphics&, float cx, float cy, float R, int symbol, bool pressed = false);   // 0 rec, 1 play, 2 stop
void jewel (juce::Graphics&, float cx, float cy, float r, float lit);   // lit 0..1
void toggle (juce::Graphics&, float cx, float cy, bool up, float len = 36.0f);
void key (juce::Graphics&, juce::Rectangle<float> r, const juce::String& lab, float size = 11.0f,
          float tracking = 1.4f, bool grip = false, bool lit = false, bool enabled = true);
void emblem (juce::Graphics&, float cx, float cy, float s);
void windowBack (juce::Graphics&, juce::Rectangle<float> r);
void windowFront (juce::Graphics&, juce::Rectangle<float> r);
void grain (juce::Graphics&, juce::Rectangle<float> r, float alpha);
} // namespace inhale::ui
