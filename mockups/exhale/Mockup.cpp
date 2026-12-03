// Maqueta de la interfaz de EXHALE: dibuja la interfaz completa (1280 x 910) con las mismas piezas
// que INHALE y la guarda en PNG. No tiene audio: la toma y los efectos son de ejemplo.
//
//   ExhaleMockup <carpeta de salida> [--doc EFECTOS.md]

#include <juce_gui_basics/juce_gui_basics.h>
#include "ui/Theme.h"
#include "Catalog.h"

using namespace inhale::ui;
using exhale::catalog;

namespace
{
bool en = false;

juce::String T (const char* es, const char* e) { return juce::String::fromUTF8 (en ? e : es); }
juce::String T (const exhale::Text& t)          { return t.empty() ? juce::String() : T (t.es, t.en); }
juce::String U (const char* s)                  { return juce::String::fromUTF8 (s); }

juce::String joinBits (const juce::StringArray& bits)
{
    juce::StringArray b;
    for (auto& s : bits) if (s.isNotEmpty()) b.add (s);
    return b.joinIntoString (U ("  \xc2\xb7  "));
}

// ============================================================================ datos de ejemplo
constexpr double takeSeconds = 8.0, bpm = 120.0, barS = 4 * 60.0 / bpm, stepS = barS / 16.0;

struct Word { double a, b; int syll; float lvl; };
const Word words[] = {
    { 0.10, 0.62, 2, 0.78f }, { 0.92, 1.38, 2, 0.95f }, { 1.55, 2.05, 3, 0.70f }, { 2.40, 2.85, 2, 0.82f },
    { 3.05, 3.50, 2, 0.90f }, { 3.62, 4.05, 2, 0.74f }, { 4.45, 4.95, 3, 0.80f }, { 5.25, 5.85, 3, 0.92f },
    { 6.15, 6.70, 2, 0.72f }, { 7.05, 7.75, 3, 0.88f },
};
constexpr int numWords = (int) std::size (words);

float wordEnv (const Word& w, double t)
{
    if (t < w.a || t > w.b) return 0.0f;
    const double u = (t - w.a) / (w.b - w.a);
    const double att = juce::jmin (1.0, (t - w.a) / 0.03), rel = juce::jmin (1.0, (w.b - t) / 0.09);
    const double syl = 0.62 + 0.38 * std::pow (std::abs (std::sin (juce::MathConstants<double>::pi * w.syll * u)), 0.6);
    return (float) (w.lvl * att * rel * syl);
}

float jitter (double t, int salt = 0)
{
    const auto k = (juce::uint32) (t * 9173.0) * 2654435761u + (juce::uint32) salt * 40503u;
    return (float) ((k >> 8) & 0xffff) / 65535.0f;
}

float takeAmp (double t)
{
    float a = 0.008f + 0.006f * jitter (t);
    for (auto& w : words) a = juce::jmax (a, wordEnv (w, t));
    const float grain = jitter (t, 3), fine = jitter (t * 0.37, 5);
    return a * (0.5f + 0.32f * grain + 0.18f * fine);
}

// Igual que takeAmp, pero la textura cambia cada q segundos de la toma: al leer la toma más lento, los rasgos se estiran.
float takeAmpQ (double t, double q)
{
    float a = 0.008f;
    for (auto& w : words) a = juce::jmax (a, wordEnv (w, t));
    const double k = std::floor (t / q);
    return a * (0.5f + 0.32f * jitter (k * 0.731, 3) + 0.18f * jitter (k * 0.193, 5));
}

enum class Look { echo, hall, tapeStop, freeze };

struct Region
{
    double a, b;          // segundos de la toma
    int family, effect;
    double tail;          // segundos de cola (0 = efecto de inserción)
};

const Region regions[] = {
    { 0.92, 1.38, 0, 0, 4.0 },   // 1  ECO · DIGITAL
    { 3.05, 4.05, 1, 1, 3.0 },   // 2  ESPACIO · HALL
    { 5.25, 5.85, 4, 4, 0.0 },   // 3  TONO · FRENO
    { 7.05, 7.75, 8, 0, 2.6 },   // 4  ESPECIAL · CONGELAR (la cola da la vuelta al inicio del loop)
};
constexpr int numRegions = (int) std::size (regions);

struct State
{
    bool english = false;
    int region = 0;
    Look look = Look::echo;
    int pattern = 7, space = 2, tail = 2;
    bool withVoice = false, wrap = true;
    std::array<float, 4> knobs { 0.5f, 0.55f, 0.6f, 0.7f };
    std::array<float, 4> send { 0.15f, 0.3f, 0.45f, 0.75f };
    juce::String preset;
    juce::Colour panel { 0xff4d4f51 };   // gris neutro (INHALE es pizarra azulada)
};

const exhale::Effect& effectOf (const Region& r) { return catalog()[(size_t) r.family].fx[(size_t) r.effect]; }

juce::String regionName (const Region& r)
{
    const auto& f = catalog()[(size_t) r.family];
    const auto& e = f.fx[(size_t) r.effect];
    return r.family == 0 ? T (f.name) + " " + T (e.name) : T (e.name);
}

juce::StringArray patternNames()
{
    return { T ("LIBRE", "FREE"), T ("PAREJO", "EVEN"), T ("PUNTILLO", "DOTTED"), T ("TRESILLO", "TRIPLET"), "SWING",
             T ("3-3-2", "TRESILLO"), "CLAVE", "DEMBOW", T ("GALOPE", "GALLOP"), T ("FRENA", "DECEL"),
             T ("AZAR", "RANDOM"), T ("PROPIO", "USER") };
}

juce::String tailText (int i)
{
    static const char* lab[] = { "1/2", "1", "2", "4", "8" };
    if (i == 1) return T ("1 COMPÁS", "1 BAR");
    return U (lab[i]) + (i == 0 ? T (" COMPÁS", " BAR") : T (" COMPASES", " BARS"));
}

// ============================================================================ piezas (como los controles de INHALE)
struct KnobLook
{
    float R = 36.0f, scaleR = 55.0f, scaleSize = 12.0f;
    int lobes = 10;
    float a0 = -135.0f, a1 = 135.0f, captionDy = 76.0f, captionSize = 13.5f;
    juce::StringArray scale;
    bool scaleMedium = false;
    juce::String scaleTitle;
    float scaleTitleDy = 0.0f;
};

KnobLook bigKnob() { return {}; }
KnobLook smallKnob()
{
    KnobLook k;
    k.R = 31.0f; k.scaleR = 46.0f; k.scaleSize = 11.0f; k.lobes = 9; k.captionDy = 120.0f; k.captionSize = 12.5f;
    return k;
}

void drawKnob (juce::Graphics& g, float cx, float cy, const KnobLook& st, float prop, const juce::String& caption, bool dim = false)
{
    const float a = dim ? 0.32f : 1.0f;
    const int n = st.scale.isEmpty() ? 11 : st.scale.size();
    for (int i = 0; i < n; ++i)
    {
        const float ang = st.a0 + (st.a1 - st.a0) * (float) i / (float) (n - 1);
        const auto p = pol (cx, cy, st.scaleR, ang);
        text (g, st.scale.isEmpty() ? juce::String (i) : st.scale[i], p.x, p.y, st.scaleSize, col::ink.withMultipliedAlpha (a),
              Anchor::middle, 0.0f, st.scaleMedium, true);
    }
    if (st.scaleTitle.isNotEmpty())
        text (g, st.scaleTitle, cx, cy + st.scaleTitleDy, 12.0f, col::ink.withMultipliedAlpha (a), Anchor::middle, 1.6f, true, true);
    knob (g, cx, cy, st.R, st.a0 + (st.a1 - st.a0) * prop, st.lobes);
    label (g, caption.isEmpty() ? U ("\xe2\x80\x94") : caption, cx, cy + st.captionDy, dim ? 0.45f : 1.0f, Anchor::middle, st.captionSize);
}

struct SelLook
{
    float r = 84.0f, a0 = -150.0f, a1 = 150.0f, L = 92.0f, w = 28.0f, size = 12.0f, tracking = 1.0f, captionDy = 112.0f;
    bool three = false;
};

void drawSelector (juce::Graphics& g, float cx, float cy, const SelLook& st, const juce::StringArray& labs, int index,
                   const juce::String& caption, float alpha = 1.0f)
{
    const int n = labs.size();
    auto angleOf = [&] (int i) { return n <= 1 ? 0.0f : st.a0 + (st.a1 - st.a0) * (float) i / (float) (n - 1); };
    for (int i = 0; i < n; ++i)
    {
        const float a = angleOf (i), s = std::sin (juce::degreesToRadians (a));
        Anchor anchor;
        juce::Point<float> p;
        float nudge = 0.0f;
        if (st.three)
        {
            anchor = s < -0.3f ? Anchor::end : s > 0.3f ? Anchor::start : Anchor::middle;
            p = pol (cx, cy, anchor == Anchor::middle ? st.r + 6.0f : st.r, a);
        }
        else
        {
            anchor = s < -0.1f ? Anchor::end : s > 0.1f ? Anchor::start : Anchor::middle;
            p = pol (cx, cy, anchor == Anchor::middle ? st.r + 4.0f : st.r, a);
            nudge = std::abs (s) < 0.3f ? (s < 0 ? -4.0f : s > 0 ? 4.0f : 0.0f) : 0.0f;
        }
        const auto c = (i == index ? col::inkHi : col::ink).withMultipliedAlpha (i == index ? juce::jmax (alpha, 0.7f) : alpha);
        text (g, labs[i], p.x + nudge, p.y, st.size, c, anchor, st.tracking, true, true);
    }
    lever (g, cx, cy, angleOf (index), st.L, st.w);
    if (caption.isNotEmpty()) label (g, caption, cx, cy + st.captionDy);
}

void drawToggle (juce::Graphics& g, float cx, float cy, const juce::String& top, const juce::String& bottom, bool on, bool locked = false)
{
    text (g, top, cx, cy - 56, 12.5f, on ? col::inkHi : col::ink, Anchor::middle, 1.4f, true, true);
    text (g, bottom, cx, cy + 56, 12.5f, (on ? col::ink : col::inkHi).withMultipliedAlpha (locked ? 0.4f : 1.0f), Anchor::middle, 1.4f, true, true);
    toggle (g, cx, cy, on, 34.0f);
}

void drawPush (juce::Graphics& g, float cx, float cy, float R, int symbol, float lamp, const juce::String& caption)
{
    jewel (g, cx, cy - 62.0f, 6.5f, lamp);
    pushButton (g, cx, cy, R, symbol, false);
    label (g, caption, cx, cy + 78.0f);
}

// ============================================================================ barra superior
void drawToolbar (juce::Graphics& g, const State& s)
{
    g.setColour (col::toolbar);
    g.fillRect (0, 0, design::W, 46);
    g.setColour (juce::Colours::black);
    g.fillRect (0.0f, 44.5f, (float) design::W, 1.5f);

    auto button = [&] (juce::Rectangle<float> r)
    {
        g.setColour (col::tbButton);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (col::tbEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    };
    auto caption = [&] (juce::Rectangle<float> r, const juce::String& t, juce::Colour c, float size = 12.5f, float ls = 0.8f)
    {
        text (g, t, r.getCentreX(), r.getCentreY(), size, c, Anchor::middle, ls, true, false);
    };
    const auto dimText = juce::Colour (0xff7d838a);

    button ({ 8, 8, 64, 30 });
    g.setColour (col::tbEdge);
    g.drawVerticalLine (40, 12.0f, 34.0f);
    juce::Path a, b;
    a.startNewSubPath (27, 17); a.lineTo (21, 23); a.lineTo (27, 29);
    b.startNewSubPath (53, 17); b.lineTo (59, 23); b.lineTo (53, 29);
    g.setColour (col::tbText);
    const juce::PathStrokeType st (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.strokePath (a, st);
    g.strokePath (b, st);

    const juce::Rectangle<float> preset { 76, 8, 300, 30 };
    button (preset);
    caption (preset, s.preset, col::tbText, 13.0f, 0.3f);
    juce::Path tri;
    tri.addTriangle (preset.getRight() - 5, preset.getBottom() - 4, preset.getRight() - 5, preset.getBottom() - 10,
                     preset.getRight() - 11, preset.getBottom() - 4);
    g.setColour (juce::Colour (0xff9aa0a6));
    g.fillPath (tri);

    button ({ 386, 8, 40, 30 });  caption ({ 386, 8, 40, 30 }, "IN", col::amber);
    button ({ 432, 8, 64, 30 });  caption ({ 432, 8, 64, 30 }, "SYNC", col::amber);
    text (g, "120 BPM", 508, 23, 12.5f, juce::Colour (0xffc3c7cb), Anchor::start, 0.8f, true, false);
    text (g, "DAW", 516 + textWidth ("120 BPM", 12.5f, 0.8f), 23, 9.5f, dimText, Anchor::start, 1.0f, true, false);

    text (g, "ECO AUDIO  EXHALE", 798, 23, 11.0f, juce::Colour (0xff8a9097), Anchor::middle, 3.0f, true, false);

    button ({ 996, 8, 76, 30 });
    caption (juce::Rectangle<float> { 996, 8, 38, 30 }.translated (2, 0), "EN", en ? col::amber : dimText, 12.0f);
    caption (juce::Rectangle<float> { 1034, 8, 38, 30 }.translated (-2, 0), "ES", en ? dimText : col::amber, 12.0f);
    g.setColour (juce::Colour (0xff5a6068));
    g.drawVerticalLine (1034, 15.0f, 31.0f);

    button ({ 1080, 8, 70, 30 });
    caption ({ 1080, 8, 70, 30 }, T ("GUARDAR", "SAVE"), col::tbText, en ? 12.5f : 11.0f, en ? 0.8f : 0.5f);
    button ({ 1156, 8, 70, 30 });
    caption ({ 1156, 8, 70, 30 }, T ("REINICIAR", "RESET"), col::tbText, en ? 12.5f : 10.0f, en ? 0.8f : 0.3f);
    button ({ 1232, 8, 40, 30 });
    caption ({ 1232, 8, 40, 30 }, U ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"), col::tbText, 12.5f, 0.5f);
}

// ============================================================================ pantallas
juce::Path mirrored (const std::vector<float>& amp, float xStart, float yc, float h, float minA = 0.012f)
{
    juce::Path p;
    const int n = (int) amp.size();
    if (n == 0) return p;
    for (int i = 0; i < n; ++i)
    {
        const float a = juce::jlimit (minA, 1.0f, amp[(size_t) i]);
        if (i == 0) p.startNewSubPath (xStart + (float) i, yc - a * h); else p.lineTo (xStart + (float) i, yc - a * h);
    }
    for (int i = n - 1; i >= 0; --i)
        p.lineTo (xStart + (float) i, yc + juce::jlimit (minA, 1.0f, amp[(size_t) i]) * h);
    p.closeSubPath();
    return p;
}

// ---------------------------------------------------------------------------- TOMA
void drawTake (juce::Graphics& g, juce::Rectangle<float> box, const State& s)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.setOrigin (box.getPosition().toInt());
    const float Wd = box.getWidth(), Hd = box.getHeight();
    const auto lb = juce::Rectangle<float> (0, 0, Wd, Hd);
    windowBack (g, lb);
    const float x0 = 16.0f, x1 = Wd - 16.0f, yc = Hd * 0.58f, h = Hd * 0.24f;
    const double pps = (x1 - x0) / takeSeconds;
    auto X = [&] (double t) { return x0 + (float) (t * pps); };

    // compases y tiempos
    for (int beat = 0; beat <= 16; ++beat)
    {
        const float x = X (beat * barS / 4.0);
        g.setColour (col::ink.withAlpha (beat % 4 == 0 ? 0.09f : 0.035f));
        g.drawVerticalLine ((int) x, 24.0f, Hd - 15.0f);
        if (beat % 4 == 0 && beat < 16) lcd (g, juce::String (beat / 4 + 1), x + 4, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f);
    }
    g.setColour (col::ink.withAlpha (0.06f));
    g.drawHorizontalLine ((int) yc, x0, x1);

    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> ((int) x0 - 2, 0, (int) (x1 - x0) + 4, (int) Hd));

    // colas: cuña que sale de cada región (si VUELTA está encendida, lo que pasa del final sigue al inicio)
    for (int i = 0; i < numRegions; ++i)
    {
        const auto& r = regions[i];
        if (r.tail <= 0.0) continue;
        const float alpha = i == s.region ? 0.2f : 0.09f;
        auto wedge = [&] (float xa, float xb, float yh, float a0, float a1)
        {
            juce::Path w;
            w.startNewSubPath (xa, yc - yh);
            w.lineTo (xb, yc);
            w.lineTo (xa, yc + yh);
            w.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col::ink.withAlpha (a0), xa, 0, col::ink.withAlpha (a1), xb, 0, false));
            g.fillPath (w);
        };
        const double end = r.b + r.tail;
        if (end <= takeSeconds || ! s.wrap)
            wedge (X (r.b), X (end), h + 4, alpha, 0.0f);
        else
        {
            const double frac = (takeSeconds - r.b) / r.tail;
            wedge (X (r.b), X (end), h + 4, alpha, 0.0f);   // la parte que queda dentro se recorta sola
            const float yh = (float) ((h + 4) * (1.0 - frac));
            wedge (X (0.0), X (end - takeSeconds), yh, alpha * (float) (1.0 - frac), 0.0f);
        }
    }

    // regiones
    for (int i = 0; i < numRegions; ++i)
    {
        const auto& r = regions[i];
        g.setColour (col::ink.withAlpha (i == s.region ? 0.1f : 0.05f));
        g.fillRect (X (r.a), yc - h - 7, X (r.b) - X (r.a), 2 * h + 14);
    }

    // forma de onda
    std::vector<float> amp ((size_t) (x1 - x0 + 1));
    for (size_t px = 0; px < amp.size(); ++px)
    {
        float m = 0.0f;
        for (int k = 0; k < 4; ++k) m = juce::jmax (m, takeAmp (((double) px + k / 4.0) / pps));
        amp[px] = std::pow (m, 0.8f);
    }
    const auto wave = mirrored (amp, x0, yc, h);
    g.setColour (col::waveDim);
    g.fillPath (wave);
    for (int i = 0; i < numRegions; ++i)
    {
        const auto& r = regions[i];
        juce::Graphics::ScopedSaveState s2 (g);
        g.reduceClipRegion (juce::Rectangle<float> (X (r.a), 0, X (r.b) - X (r.a), Hd).toNearestInt());
        g.setColour (i == s.region ? col::lcd : col::lcd.withAlpha (0.62f));
        g.fillPath (wave);
    }

    // inicios de palabra
    for (auto& w : words)
    {
        g.setColour (col::ink.withAlpha (0.35f));
        g.drawLine (X (w.a), yc - h - 12, X (w.a), yc - h - 8, 1.2f);
    }

    // banderas con número y efecto; asas de la región elegida
    for (int i = 0; i < numRegions; ++i)
    {
        const auto& r = regions[i];
        const bool sel = i == s.region;
        const float xa = X (r.a), xb = X (r.b);
        const auto lab = juce::String (i + 1) + "  " + regionName (r);
        const float tw = textWidth (lab, 9.5f, 0.8f) + 16.0f;
        const juce::Rectangle<float> flag (xa, 17.0f, tw, 13.0f);
        if (sel)
        {
            g.setColour (col::lcd);
            g.fillRoundedRectangle (flag, 2.0f);
            lcd (g, lab, xa + 6, 23.5f, col::window, Anchor::start, 9.5f, 0.8f);
            g.setColour (col::lcd);
            for (float x : { xa, xb })
            {
                g.drawLine (x, 30.0f, x, Hd - 15.0f, 1.3f);
                g.fillRoundedRectangle (x - 2.5f, yc - 8, 5.0f, 16.0f, 1.5f);
            }
        }
        else
        {
            g.setColour (col::lcdDim.withAlpha (0.8f));
            g.drawRoundedRectangle (flag.reduced (0.5f), 2.0f, 1.0f);
            lcd (g, lab, xa + 6, 23.5f, col::lcdDim, Anchor::start, 9.5f, 0.8f);
            g.setColour (col::lcd.withAlpha (0.35f));
            g.drawLine (xa, 30.0f, xa, yc + h + 7, 1.0f);
        }
    }
    g.restoreState();

    lcd (g, joinBits ({ "VOCAL LOOP", "8.0 S", T ("4 COMPASES", "4 BARS"), T ("10 PALABRAS", "10 WORDS"),
                        s.wrap ? T ("LOOP: VUELTA", "LOOP: WRAP") : juce::String() }), 14.0f, 11.0f);
    lcd (g, T ("REGIÓN ", "REGION ") + juce::String (s.region + 1) + T (" DE ", " OF ") + juce::String (numRegions)
            + U ("  \xc2\xb7  ") + T ("ARRASTRA PARA MARCAR OTRA", "DRAG TO MARK ANOTHER"),
         Wd - 14.0f, 11.0f, col::lcdDim, Anchor::end);
    windowFront (g, lb);
}

// ---------------------------------------------------------------------------- THROW
void drawThrow (juce::Graphics& g, juce::Rectangle<float> box, const State& s)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.setOrigin (box.getPosition().toInt());
    const float Wd = box.getWidth(), Hd = box.getHeight();
    const auto lb = juce::Rectangle<float> (0, 0, Wd, Hd);
    windowBack (g, lb);
    const auto& r = regions[s.region];
    const auto& fx = effectOf (r);
    const bool insert = fx.kind == exhale::Kind::insert;
    const float x0 = 16.0f, x1 = Wd - 16.0f;
    const double len = r.b - r.a;
    const double shown = insert ? len * 1.25 : len + r.tail + 0.15;
    const double pps = (x1 - x0 - 14.0) / shown;
    const float xs = x0 + 10.0f;
    auto X = [&] (double t) { return xs + (float) (t * pps); };   // t: segundos desde el inicio de la región
    const float gTop = 26.0f, gBot = Hd - 15.0f;

    // rejilla 1/16 y tiempos
    for (int k = 0; ; ++k)
    {
        const float x = X (k * stepS);
        if (x > x1) break;
        const bool beat = k % 4 == 0;
        g.setColour (col::ink.withAlpha (beat ? 0.08f : 0.03f));
        g.drawVerticalLine ((int) x, gTop, gBot);
        if (beat && stepS * 4 * pps > 18.0) lcd (g, juce::String (k / 4 + 1), x + 4, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f);
    }

    const bool stereo = s.space != 0;
    struct Lane { juce::String lab; float yc, h; int salt; };
    std::vector<Lane> lanes;
    if (stereo) lanes = { { "L", Hd * 0.44f, Hd * 0.15f, 1 }, { "R", Hd * 0.75f, Hd * 0.15f, 2 } };
    else        lanes = { { {}, Hd * 0.6f, Hd * 0.3f, 1 } };

    const int n = (int) (x1 - x0);
    auto dryAt = [&] (double t) { return t < 0.0 || t > len ? 0.0f : takeAmp (r.a + t); };

    for (size_t li = 0; li < lanes.size(); ++li)
    {
        const auto& ln = lanes[li];
        g.setColour (col::ink.withAlpha (0.06f));
        g.drawHorizontalLine ((int) ln.yc, x0, x1);
        std::vector<float> wet ((size_t) n, 0.0f), dry ((size_t) n, 0.0f), proc ((size_t) n, 0.0f);
        for (int px = 0; px < n; ++px)
        {
            const double t = (x0 + px - xs) / pps;
            dry[(size_t) px] = dryAt (t);
            float w = 0.0f;
            switch (s.look)
            {
                case Look::echo:
                {
                    // ecos en dembow (3 + 3 + 2 dieciseisavos), alternando lados en ping-pong
                    static const int steps[] = { 3, 6, 8, 11, 14, 16, 19, 22, 24, 27, 30 };
                    int k = 0;
                    for (int st : steps)
                    {
                        ++k;
                        const bool left = (k % 2) == 1;
                        if (stereo && s.space == 2 && left != (li == 0)) continue;
                        const double d = st * stepS;
                        const double tt = t - d;
                        if (tt < 0.0 || tt > len) continue;
                        const float lvl = 0.85f * std::pow (0.8f, (float) (k - 1)) * (s.space == 2 ? 1.0f : 0.8f);
                        w = juce::jmax (w, dryAt (tt) * lvl * (0.94f + 0.06f * jitter (t, ln.salt)));
                    }
                    break;
                }
                case Look::hall:
                {
                    // cola de reverb: crece con la palabra y cae despacio
                    if (t < 0.0) break;
                    const double grow = juce::jmin (1.0, t / juce::jmax (0.05, len * 0.9));
                    const double fall = t > len ? std::exp (-(t - len) / (r.tail * 0.32)) : 1.0;
                    const float tex = 0.72f + 0.28f * jitter (t * 3.0, ln.salt * 7);
                    w = (float) (0.62 * std::pow (grow, 0.7) * fall) * tex;
                    break;
                }
                case Look::freeze:
                {
                    if (t < len * 0.75) break;
                    const double held = t - len * 0.75;
                    const double env = juce::jmin (1.0, held / 0.08) * std::exp (-held / (r.tail * 0.75));
                    const float motion = 0.85f + 0.15f * (float) std::sin (held * 5.0 + ln.salt);
                    w = (float) (0.55 * env) * motion * (0.9f + 0.1f * jitter (t, ln.salt));
                    break;
                }
                case Look::tapeStop:
                {
                    // la cinta se frena desde el 35 % de la región: la palabra se lee cada vez más lento
                    // (se estira y baja de tono) y lo que no alcanza a sonar se pierde
                    const double start = len * 0.35;
                    if (t < 0.0 || t >= len) break;
                    double src = t, u = 0.0;
                    if (t > start)
                    {
                        u = (t - start) / (len - start);
                        src = start + (len - start) * (u - u * u * 0.5);   // velocidad de 1 a 0
                    }
                    proc[(size_t) px] = takeAmpQ (r.a + src, 0.0022) * (float) std::pow (1.0 - u, 0.6);
                    break;
                }
            }
            wet[(size_t) px] = std::pow (juce::jlimit (0.0f, 1.0f, w), 0.85f);
        }

        if (insert)
        {
            g.setColour (col::waveDim.withAlpha (0.45f));
            g.fillPath (mirrored (dry, x0, ln.yc, ln.h));
            g.setColour (col::lcd);
            g.fillPath (mirrored (proc, x0, ln.yc, ln.h));
        }
        else
        {
            juce::ColourGradient cg (col::lcd, X (len), 0, col::lcd.withAlpha (0.18f), x1, 0, false);
            cg.addColour (0.5, col::lcd.withAlpha (0.55f));
            g.setGradientFill (cg);
            g.fillPath (mirrored (wet, x0, ln.yc, ln.h));
            g.setColour (col::waveDim);
            g.fillPath (mirrored (dry, x0, ln.yc, ln.h));
        }
        if (ln.lab.isNotEmpty()) lcd (g, ln.lab, x0 - 10.0f, ln.yc - ln.h + 2.0f, col::lcdDim, Anchor::start, 9.5f);
    }

    // inicio y fin de la región; fin de la cola
    g.setColour (col::lcd);
    g.drawLine (xs, 22.0f, xs, Hd - 8.0f, 1.6f);
    g.setColour (col::lcd.withAlpha (0.45f));
    g.drawLine (X (len), 22.0f, X (len), Hd - 8.0f, 1.1f);
    if (s.look == Look::tapeStop)
    {
        // curva de velocidad de la cinta
        juce::Path p;
        const double start = len * 0.35;
        for (int i = 0; i <= 60; ++i)
        {
            const double t = len * i / 60.0;
            const double v = t < start ? 1.0 : 1.0 - (t - start) / (len - start);
            const float x = X (t), y = gTop + 4 + (float) (1.0 - v) * (gBot - gTop - 8);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        const float dash[] = { 3.0f, 3.0f };
        juce::Path d;
        juce::PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2);
        g.setColour (col::amber.withAlpha (0.85f));
        g.fillPath (d);
        lcd (g, T ("VELOCIDAD", "SPEED"), X (len) + 6, gBot - 6, col::amber.withAlpha (0.85f), Anchor::start, 9.0f);
    }
    else
    {
        const float xt = X (len + r.tail);
        if (xt < x1)
        {
            const float dash[] = { 2.0f, 3.0f };
            g.setColour (col::lcdDim);
            g.drawDashedLine ({ xt, gTop, xt, gBot }, dash, 2, 1.0f);
        }
    }

    // encabezado
    juce::StringArray bits { T (catalog()[(size_t) r.family].name) + " " + T (fx.name) };
    if (s.look == Look::echo) bits.add (patternNames()[s.pattern]);
    bits.add (s.space == 0 ? juce::String ("MONO") : s.space == 1 ? T ("ANCHO", "WIDE") : juce::String ("PING-PONG"));
    if (! insert) bits.add (T ("COLA ", "TAIL ") + tailText (s.tail));
    bits.add (juce::String (insert ? len : len + r.tail, 2) + " S");
    lcd (g, juce::String (s.region + 1) + "   " + joinBits (bits), 14.0f, 12.0f, col::lcd, Anchor::start, 11.0f);
    lcd (g, insert ? T ("CON VOZ  (INSERCIÓN)", "WITH VOICE  (INSERT)")
                   : (s.withVoice ? T ("CON VOZ", "WITH VOICE") : T ("SOLO EFECTO", "EFFECT ONLY")),
         Wd - 14.0f, 12.0f, col::lcdDim, Anchor::end);
    windowFront (g, lb);
}

// ---------------------------------------------------------------------------- REGIONES
void drawRegions (juce::Graphics& g, juce::Rectangle<float> box, const State& s)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.setOrigin (box.getPosition().toInt());
    const float Wd = box.getWidth(), Hd = box.getHeight();
    const auto lb = juce::Rectangle<float> (0, 0, Wd, Hd);
    windowBack (g, lb);
    const float colW = (Wd - 20.0f) / 2.0f, rowH = (Hd - 14.0f) / 4.0f;
    for (int i = 0; i < 8; ++i)
    {
        const float x = 10.0f + (float) (i / 4) * colW, y = 8.0f + (float) (i % 4) * rowH;
        const juce::Rectangle<float> cell (x, y, colW - 6.0f, rowH - 2.0f);
        const bool used = i < numRegions, sel = i == s.region;
        if (sel)
        {
            g.setColour (col::lcd.withAlpha (0.14f));
            g.fillRoundedRectangle (cell, 2.5f);
        }
        const auto c = sel ? col::lcd : used ? col::lcdDim.brighter (0.25f) : col::lcdDim.withAlpha (0.45f);
        lcd (g, juce::String (i + 1), cell.getX() + 7, cell.getCentreY(), c, Anchor::start, 10.0f);
        if (used)
        {
            const auto& r = regions[i];
            lcd (g, regionName (r), cell.getX() + 22, cell.getCentreY(), c, Anchor::start, 10.0f, 0.9f);
            if (effectOf (r).kind == exhale::Kind::send)
            {
                // pequeña cuña: deja cola
                juce::Path w;
                const float xr = cell.getRight() - 8, yy = cell.getCentreY();
                w.addTriangle (xr - 14, yy - 4, xr - 14, yy + 4, xr, yy);
                g.setColour (c.withMultipliedAlpha (0.8f));
                g.fillPath (w);
            }
        }
        else
            lcd (g, T ("LIBRE", "EMPTY"), cell.getX() + 22, cell.getCentreY(), c, Anchor::start, 10.0f, 0.9f);
    }
    windowFront (g, lb);
}

void drawDescription (juce::Graphics& g, juce::Rectangle<float> box, const juce::String& txt)
{
    windowBack (g, box);
    float size = 10.5f;
    while (size > 8.0f && textWidth (txt, size, 1.0f) > box.getWidth() - 16.0f) size -= 0.25f;
    lcd (g, txt, box.getCentreX(), box.getCentreY(), col::lcdDim, Anchor::middle, size, 1.0f);
    windowFront (g, box);
}

// ============================================================================ interfaz completa
void drawEditor (juce::Graphics& g, const State& s)
{
    en = s.english;
    col::panel = s.panel;
    const auto& r = regions[s.region];
    const auto& fam = catalog()[(size_t) r.family];
    const auto& fx = fam.fx[(size_t) r.effect];
    const bool insert = fx.kind == exhale::Kind::insert;

    g.fillAll (col::bg);
    panelUnit (g, { 0, 46, 1280, 284 }, true, true);
    panelUnit (g, { 0, 330, 400, 280 }, true, false);
    panelUnit (g, { 400, 330, 880, 280 }, false, true);
    panelUnit (g, { 0, 610, 560, 300 }, true, false);
    panelUnit (g, { 560, 610, 720, 300 }, false, true);

    // ---- panel de pantallas
    label (g, T ("TOMA", "TAKE"), 72, 72, 1.0f, Anchor::start);
    label (g, "THROW", 72, 208, 1.0f, Anchor::start);
    label (g, T ("REGIONES", "REGIONS"), 912, 208, 1.0f, Anchor::start);
    drawTake (g, { 64, 86, 1152, 100 }, s);
    drawThrow (g, { 64, 222, 812, 96 }, s);
    drawRegions (g, { 904, 222, 312, 96 }, s);
    key (g, { 1110, 59, 28.5f, 20 }, U ("\xe2\x88\x92"), 13.0f, 0.0f);
    key (g, { 1142, 59, 28.5f, 20 }, "+", 13.0f, 0.0f);
    key (g, { 1174, 59, 40.5f, 20 }, T ("TODO", "FIT"), 10.0f, 1.2f);
    key (g, { 426, 195, 108.5f, 20 }, s.wrap ? T ("VUELTA", "WRAP") : T ("LINEAL", "LINEAR"), 10.5f, 1.4f, false, s.wrap);
    key (g, { 546, 195, 158.5f, 20 }, T ("PISTA COMPLETA", "FULL TRACK"), 10.5f, 1.4f, true);
    key (g, { 716, 195, 158.5f, 20 }, T ("ARRASTRA AL DAW", "DRAG TO DAW"), 10.5f, 1.4f, true);

    // ---- REC · COLA · ESCUCHAR
    drawPush (g, 86, 450, 34, 0, 0.0f, "REC");
    {
        KnobLook k;
        k.R = 58.0f; k.scaleR = 82.0f; k.scaleSize = 13.5f; k.lobes = 12; k.captionDy = 78.0f;
        k.scale = { "1/2", "1", "2", "4", "8" };
        k.scaleMedium = true;
        k.scaleTitle = T ("COMPASES", "BARS");
        k.scaleTitleDy = -97.0f;
        k.a0 = -120.0f; k.a1 = 120.0f;
        drawKnob (g, 220, 450, k, (float) s.tail / 4.0f, T ("COLA", "TAIL"), insert);
    }
    drawPush (g, 348, 450, 34, 1, 0.0f, T ("ESCUCHAR", "LISTEN"));
    emblem (g, 220, 562, 7);
    {
        const auto line = T ("EXHALE  ·  GENERADOR DE THROWS  ·  TG-1", "EXHALE  ·  THROW GENERATOR  ·  TG-1");
        float size = 11.0f;
        while (size > 8.5f && textWidth (line, size, 1.4f) > 250.0f) size -= 0.25f;
        text (g, line, 220, 586, size, col::ink, Anchor::middle, 1.4f, true, true);
    }

    // ---- FAMILIA (teclas) · EFECTO (selector) · 4 perillas del efecto · descripción
    {
        const float left = 458.0f, right = 1222.0f, gap = 6.0f;
        const float kw = (right - left - gap * (exhale::numFamilies - 1)) / exhale::numFamilies;
        for (int i = 0; i < exhale::numFamilies; ++i)
        {
            const juce::Rectangle<float> kr (left + (float) i * (kw + gap), 346.0f, kw, 24.0f);
            const auto name = T (catalog()[(size_t) i].name);
            float size = 10.5f;
            while (size > 8.5f && textWidth (name, size, 1.0f) > kw - 8.0f) size -= 0.25f;
            key (g, kr, name, size, 1.0f, false, i == r.family);
        }
    }
    {
        juce::StringArray labs;
        for (auto& e : fam.fx) labs.add (T (e.name));
        SelLook sl;
        sl.r = 78.0f; sl.L = 88.0f; sl.w = 27.0f; sl.size = 11.5f; sl.captionDy = 110.0f;
        drawSelector (g, 566, 478, sl, labs, r.effect, T ("EFECTO", "EFFECT"));
    }
    for (int i = 0; i < 4; ++i)
    {
        const auto cap = T (fx.knobs[(size_t) i]);
        drawKnob (g, 788.0f + 130.0f * (float) i, 462, bigKnob(), s.knobs[(size_t) i], cap, cap.isEmpty());
    }
    drawDescription (g, { 722, 556, 512, 26 }, T (fx.desc));

    // ---- PATRÓN · ESPACIO
    {
        SelLook sl;
        sl.captionDy = 130.0f;
        const bool usesPattern = r.family == 0 || r.family == 6 || (r.family == 2 && r.effect == 4) || (r.family == 3 && r.effect == 5);
        drawSelector (g, 180, 750, sl, patternNames(), s.pattern, T ("PATRÓN", "PATTERN"), usesPattern ? 1.0f : 0.42f);
        SelLook sp;
        sp.three = true; sp.r = 68; sp.a0 = -42; sp.a1 = 42; sp.L = 88; sp.w = 26; sp.size = 11.5f; sp.captionDy = 80;
        drawSelector (g, 430, 800, sp, { "MONO", T ("ANCHO", "WIDE"), "PING-PONG" }, s.space, T ("ESPACIO", "SPACE"));
    }

    // ---- ENVÍO: CON VOZ · VUELTA · ENTRADA · SALIDA · DUCK · MEZCLA
    drawToggle (g, 660, 766, T ("CON VOZ", "WITH VOICE"), T ("SOLO EFECTO", "EFFECT ONLY"), insert || s.withVoice, insert);
    label (g, T ("AL DAW", "TO DAW"), 660, 652, 0.75f, Anchor::middle, 12.0f);
    {
        const char* es[] = { "ENTRADA", "SALIDA", "DUCK", "MEZCLA" };
        const char* enl[] = { "FADE IN", "FADE OUT", "DUCK", "MIX" };
        for (int i = 0; i < 4; ++i)
        {
            auto k = smallKnob();
            k.captionDy = 72.0f;
            drawKnob (g, 815.0f + 120.0f * (float) i, 768, k, s.send[(size_t) i], T (es[i], enl[i]), insert && i == 2);
        }
    }
    {
        const auto head = T ("AUTOMATIZACIÓN", "AUTOMATION");
        const float hw = textWidth (head, 12.0f, 1.8f) * 0.5f + 14.0f;
        label (g, head, 995, 652, 0.75f, Anchor::middle, 12.0f);
        g.setColour (col::ink.withAlpha (0.22f));
        g.fillRect (760.0f, 652.0f, 995.0f - hw - 760.0f, 1.0f);
        g.fillRect (995.0f + hw, 652.0f, 1230.0f - 995.0f - hw, 1.0f);
    }

    drawToolbar (g, s);
}

juce::Image render (const State& s, float scale)
{
    juce::Image img (juce::Image::ARGB, juce::roundToInt (design::W * scale), juce::roundToInt (design::H * scale), true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawEditor (g, s);
    return img;
}

bool save (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat png;
    return out.openedOk() && png.writeImageToStream (img, out);
}

// ============================================================================ documento del catálogo
void writeDoc (const juce::File& f)
{
    juce::String md;
    md << "# EXHALE · catálogo de efectos\n\n"
       << "9 familias x 8 efectos = 72. Cada efecto usa las 4 perillas del panel con el significado de la tabla.\n"
       << "**Envío**: se suma a la voz y deja cola (se arrastra solo el efecto, o CON VOZ). "
       << "**Inserción**: cambia la voz misma (siempre CON VOZ).\n\n";
    int n = 0;
    for (auto& fam : catalog())
    {
        md << "## " << juce::String::fromUTF8 (fam.name.es) << " / " << juce::String::fromUTF8 (fam.name.en) << "\n\n"
           << juce::String::fromUTF8 (fam.blurb.es) << "\n\n"
           << "| # | Efecto | Tipo | Perillas | Qué hace |\n|---|---|---|---|---|\n";
        for (auto& e : fam.fx)
        {
            juce::StringArray k;
            for (auto& kk : e.knobs) if (! kk.empty()) k.add (juce::String::fromUTF8 (kk.es));
            md << "| " << ++n << " | **" << juce::String::fromUTF8 (e.name.es) << "** (" << juce::String::fromUTF8 (e.name.en) << ") | "
               << (e.kind == exhale::Kind::send ? U ("envío") : U ("inserción")) << " | " << k.joinIntoString (", ") << " | "
               << juce::String::fromUTF8 (e.desc.es) << " |\n";
        }
        md << "\n";
    }
    md << "## Controles comunes\n\n"
       << "- **COLA**: largo máximo de la cola (1/2, 1, 2, 4 u 8 compases).\n"
       << "- **PATRÓN** y **ESPACIO**: los ritmos y el ping-pong de INHALE, para ecos, trémolo, rebote, trance y glitch.\n"
       << "- **ENTRADA / SALIDA**: cuánto tarda el efecto en abrir y cerrar sobre la región (la automatización rápida).\n"
       << "- **DUCK**: la cola baja cuando entra la voz que sigue.\n"
       << "- **MEZCLA**: cuánto efecto.\n"
       << "- **CON VOZ / SOLO EFECTO**: qué se arrastra al DAW y qué suena con IN.\n"
       << "- **VUELTA**: en un loop, la cola que pasa del final vuelve a sonar al inicio.\n";
    f.replaceWithText (md);
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("uso: ExhaleMockup <carpeta> [--doc archivo.md]\n"); return 1; }
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.createDirectory();
    for (int i = 2; i + 1 < argc; ++i)
        if (juce::String (argv[i]) == "--doc") writeDoc (juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]));

    State eco;
    eco.preset = "Dembow Throw";
    eco.knobs = { 0.5f, 0.55f, 0.62f, 0.8f };

    State hall = eco;
    hall.region = 1; hall.look = Look::hall; hall.space = 1; hall.pattern = 0; hall.tail = 2; hall.withVoice = false;
    hall.preset = "Hall Throw";
    hall.knobs = { 0.62f, 0.3f, 0.55f, 0.85f };

    State stop = eco;
    stop.english = true; stop.region = 2; stop.look = Look::tapeStop; stop.space = 1; stop.pattern = 0;
    stop.preset = "Tape Stop Drop";
    stop.knobs = { 0.45f, 0.6f, 0.35f, 0.5f };
    stop.send = { 0.0f, 0.1f, 0.0f, 1.0f };

    State freeze = eco;
    freeze.region = 3; freeze.look = Look::freeze; freeze.space = 1; freeze.pattern = 0; freeze.tail = 1;
    freeze.preset = "Freeze Pad";
    freeze.knobs = { 0.7f, 0.5f, 0.35f, 0.9f };

    bool ok = true;
    ok &= save (render (eco, 2.0f), out.getChildFile ("exhale-eco-es.png"));
    ok &= save (render (hall, 2.0f), out.getChildFile ("exhale-hall-es.png"));
    ok &= save (render (stop, 2.0f), out.getChildFile ("exhale-tapestop-en.png"));
    ok &= save (render (freeze, 2.0f), out.getChildFile ("exhale-congelar-es.png"));

    // variantes de color del panel (mismo estado que el eco)
    const std::pair<const char*, juce::uint32> colours[] = {
        { "gris-claro", 0xff5e6062 }, { "gris", 0xff4d4f51 }, { "gris-oscuro", 0xff3a3b3d }, { "pizarra", 0xff424f59 } };
    for (auto& [name, argb] : colours)
    {
        auto s = eco;
        s.panel = juce::Colour (argb);
        ok &= save (render (s, 1.0f), out.getChildFile (juce::String ("color-") + name + ".png"));
    }
    std::printf (ok ? "listo\n" : "error al guardar\n");
    return ok ? 0 : 1;
}
