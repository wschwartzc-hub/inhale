// Maqueta de la interfaz de HUM: dibuja la interfaz completa (1280 x 910) con las piezas reales de INHALE y
// EXHALE (perillas, palancas, teclas, pantallas) y la guarda en PNG. No tiene audio: la toma, los acordes y la
// biblioteca son de ejemplo (un tarareo de 8 compases en La menor, género reggaetón).
//
//   HumMockup<Color> <carpeta de salida> [sufijo]      ->  hum<sufijo>-es.png y hum<sufijo>-en.png

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ui/Theme.h"
#include "ui/Controls.h"

using namespace inhale::ui;

namespace
{
bool en = false;

juce::String T (const char* es, const char* e) { return juce::String::fromUTF8 (en ? e : es); }
Caption tr (const char* es, const char* e)     { return [es, e] { return T (es, e); }; }
juce::String U (const char* s)                 { return juce::String::fromUTF8 (s); }

Labels labelsOf (std::vector<std::pair<const char*, const char*>> items)
{
    return [items] { juce::StringArray a; for (auto& [es, e] : items) a.add (T (es, e)); return a; };
}

// ============================================================================ datos de ejemplo
constexpr int numBars = 8, focusBar = 1;
constexpr double bpm = 92.0, beatS = 60.0 / bpm;

struct Note { double beat, len; int midi; bool doubtful = false; };
const Note melody[] = {
    { 0, 1, 64 }, { 1, 1, 69 }, { 2, 1.5, 72 }, { 3.5, 0.5, 71 },
    { 4, 1.5, 69 }, { 5.5, 0.5, 65, true }, { 6, 1, 69 }, { 7, 1, 72 },
    { 8, 1, 67 }, { 9, 1, 64 }, { 10, 1.5, 67 }, { 11.5, 0.5, 72 },
    { 12, 2, 71 }, { 14, 1, 74 }, { 15, 1, 71 },
    { 16, 1.5, 72 }, { 17.5, 0.5, 71 }, { 18, 2, 69 },
    { 20, 1, 69 }, { 21, 1, 72 }, { 22, 1.5, 69 }, { 23.5, 0.5, 67 },
    { 24, 1, 64 }, { 25, 1, 67 }, { 26, 2, 72 },
    { 28, 1, 74 }, { 29, 1, 71 }, { 30, 2, 67 },
};

struct Chord { const char* name; const char* roman; const char* bassEs; const char* bassEn; bool locked; };
const Chord chords[numBars] = {
    { "Am9", "i9", "LA", "A", true },      { "Fmaj7", "VI maj7", "FA", "F", false },
    { "Cadd9", "III add9", "DO", "C", false }, { "G6", "VII6", "SOL", "G", false },
    { "Am7", "i7", "LA", "A", false },     { "Fmaj9", "VI maj9", "FA", "F", false },
    { "C", "III", "DO", "C", false },      { "G/B", "VII/B", "SI", "B", false },
};

struct Option { const char* kindEs; const char* kindEn; const char* name; const char* roman; int fit; };
const Option options[3] = {
    { "1  \xc2\xb7  SEGURA", "1  \xc2\xb7  SAFE", "Fmaj7", "VI maj7", 98 },
    { "2  \xc2\xb7  CON COLOR", "2  \xc2\xb7  COLOURFUL", "Dm9", "iv9", 93 },
    { "3  \xc2\xb7  ATREVIDA", "3  \xc2\xb7  BOLD", "D9", "IV9", 81 },
};

struct Prog { const char* roman; const char* names; const char* tagEs; const char* tagEn; int fit, hits; };
const Prog library[] = {
    { "i  \xe2\x80\x93  VI  \xe2\x80\x93  III  \xe2\x80\x93  VII", "Am \xc2\xb7 F \xc2\xb7 C \xc2\xb7 G", "LA M\xc3\x81S USADA", "THE MOST USED", 97, 5 },
    { "i  \xe2\x80\x93  iv  \xe2\x80\x93  VI  \xe2\x80\x93  V", "Am \xc2\xb7 Dm \xc2\xb7 F \xc2\xb7 E", "CON TENSI\xc3\x93N", "WITH TENSION", 91, 4 },
    { "VI  \xe2\x80\x93  VII  \xe2\x80\x93  i  \xe2\x80\x93  i", "F \xc2\xb7 G \xc2\xb7 Am \xc2\xb7 Am", "\xc3\x89PICA", "EPIC", 88, 4 },
    { "i  \xe2\x80\x93  VII  \xe2\x80\x93  VI  \xe2\x80\x93  V", "Am \xc2\xb7 G \xc2\xb7 F \xc2\xb7 E", "ANDALUZA", "ANDALUSIAN", 84, 4 },
    { "i  \xe2\x80\x93  v  \xe2\x80\x93  VI  \xe2\x80\x93  iv", "Am \xc2\xb7 Em \xc2\xb7 F \xc2\xb7 Dm", "OSCURA", "DARK", 79, 3 },
    { "iv  \xe2\x80\x93  i  \xe2\x80\x93  VII  \xe2\x80\x93  III", "Dm \xc2\xb7 Am \xc2\xb7 G \xc2\xb7 C", "NOST\xc3\x81LGICA", "NOSTALGIC", 75, 3 },
};

const std::vector<std::pair<const char*, const char*>> genres = {
    { "POP", "POP" }, { "TRAP", "TRAP" }, { "R&B", "R&B" }, { "NEO-SOUL", "NEO-SOUL" }, { "REGGAET\xc3\x93N", "REGGAETON" },
    { "DEMBOW", "DEMBOW" }, { "AFROBEATS", "AFROBEATS" }, { "AMAPIANO", "AMAPIANO" }, { "HOUSE", "HOUSE" }, { "LO-FI", "LO-FI" },
    { "GOSPEL", "GOSPEL" }, { "DRILL", "DRILL" }, { "BACHATA", "BACHATA" }, { "CORRIDOS", "CORRIDOS" }, { "SALSA", "SALSA" },
    { "BALADA", "BALLAD" }, { "EDM", "EDM" }, { "CINE", "FILM" }, { "JAZZ", "JAZZ" }, { "ROCK", "ROCK" },
};
constexpr int litGenre = 4;

const std::vector<std::pair<const char*, const char*>> modes = {
    { "MELOD\xc3\x8d" "A", "MELODY" }, { "NOTA ALTA", "TOP NOTE" }, { "BAJO", "BASS" }, { "ACORDE", "CHORD" }, { "CAPAS", "LAYERS" },
};

juce::String noteName (int midi, bool withOctave = true)
{
    static const char* es[] = { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
    static const char* e[]  = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    auto s = juce::String (en ? e[midi % 12] : es[midi % 12]);
    return withOctave ? s + juce::String (midi / 12 - 1) : s;
}

// ============================================================================ geometría (pixeles de diseño)
const juce::Rectangle<float> vozRect    { 256, 84, 656, 132 };
const juce::Rectangle<float> chordRect  { 256, 254, 656, 90 };
const juce::Rectangle<float> libRect    { 936, 84, 280, 260 };
const juce::Rectangle<float> cardsRect  { 64, 414, 496, 56 };
const juce::Rectangle<float> pianoRect  { 64, 480, 496, 104 };
const juce::Rectangle<float> whyRect    { 64, 594, 496, 26 };
constexpr float gutter = 40.0f, rightPad = 10.0f;

float barX (const juce::Rectangle<float>& r, double beat)
{
    const float x0 = r.getX() + gutter, x1 = r.getRight() - rightPad;
    return x0 + (x1 - x0) * (float) (beat / (numBars * 4.0));
}

// ============================================================================ procesador de mentira (solo parámetros)
struct MockProcessor : juce::AudioProcessor
{
    MockProcessor() : apvts (*this, nullptr, "HUM", layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using C = juce::AudioParameterChoice;
        using F = juce::AudioParameterFloat;
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        auto choice = [&] (const char* id, int n, int def)
        {
            juce::StringArray a;
            for (int i = 0; i < n; ++i) a.add (juce::String (i));
            l.add (std::make_unique<C> (juce::ParameterID { id, 1 }, id, a, def));
        };
        auto knob = [&] (const char* id, float def) { l.add (std::make_unique<F> (juce::ParameterID { id, 1 }, id, 0.0f, 1.0f, def)); };
        choice ("voices", 4, 2);
        choice ("spread", 3, 1);
        choice ("register", 5, 2);
        choice ("change", 4, 1);
        choice ("rhythm", 6, 1);
        choice ("sound", 6, 1);
        knob ("color", 0.38f);
        knob ("rich", 0.70f);
        knob ("humanize", 0.35f);
        knob ("swing", 0.20f);
        knob ("volume", 0.62f);
        return l;
    }

    const juce::String getName() const override                        { return "HUM"; }
    void prepareToPlay (double, int) override                          {}
    void releaseResources() override                                   {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override                { return nullptr; }
    bool hasEditor() const override                                    { return false; }
    bool acceptsMidi() const override                                  { return false; }
    bool producesMidi() const override                                 { return true; }
    double getTailLengthSeconds() const override                       { return 0.0; }
    int getNumPrograms() override                                      { return 1; }
    int getCurrentProgram() override                                   { return 0; }
    void setCurrentProgram (int) override                              {}
    const juce::String getProgramName (int) override                   { return {}; }
    void changeProgramName (int, const juce::String&) override         {}
    void getStateInformation (juce::MemoryBlock&) override             {}
    void setStateInformation (const void*, int) override               {}

    juce::AudioProcessorValueTreeState apvts;
};

// ============================================================================ barra superior
struct MockToolbar : juce::Component
{
    void paint (juce::Graphics& g) override
    {
        const float W = (float) getWidth();
        g.fillAll (col::toolbar);
        g.setColour (juce::Colours::black);
        g.fillRect (0.0f, 44.5f, W, 1.5f);
        const auto dimText = juce::Colour (0xff7d838a);

        auto button = [&] (juce::Rectangle<float> r)
        {
            g.setColour (col::tbButton);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (col::tbEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        };
        auto caption = [&] (juce::Rectangle<float> r, const juce::String& s, juce::Colour c, float size = 12.5f, float ls = 0.8f)
        {
            text (g, s, r.getCentreX(), r.getCentreY(), size, c, Anchor::middle, ls, true, false);
        };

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
        caption (preset, T ("Reggaetón · La menor", "Reggaeton · A minor"), col::tbText, 13.0f, 0.3f);
        juce::Path tri;
        tri.addTriangle (preset.getRight() - 5, preset.getBottom() - 4, preset.getRight() - 5, preset.getBottom() - 10,
                         preset.getRight() - 11, preset.getBottom() - 4);
        g.setColour (juce::Colour (0xff9aa0a6));
        g.fillPath (tri);

        const juce::Rectangle<float> live { 386, 8, 40, 30 }, sync { 432, 8, 64, 30 }, midi { 608, 8, 60, 30 };
        button (live);
        caption (live, "IN", dimText);
        button (sync);
        caption (sync, "SYNC", col::amber);
        text (g, "92 BPM", 508.0f, 23.0f, 12.5f, juce::Colour (0xffc3c7cb), Anchor::start, 0.8f, true, false);
        text (g, "DAW", 512.0f + textWidth ("92 BPM", 12.5f, 0.8f), 23.0f, 9.5f, dimText, Anchor::start, 1.0f, true, false);
        button (midi);
        caption (midi, "MIDI", col::amber);

        text (g, "ECO AUDIO  HUM", 832.0f, 23.0f, 11.0f, juce::Colour (0xff8a9097), Anchor::middle, 3.0f, true, false);

        const juce::Rectangle<float> lang { 996, 8, 76, 30 };
        button (lang);
        caption ({ 998, 8, 38, 30 }, "EN", en ? col::amber : dimText, 12.0f);
        caption ({ 1032, 8, 38, 30 }, "ES", en ? dimText : col::amber, 12.0f);
        g.setColour (juce::Colour (0xff5a6068));
        g.drawVerticalLine (1034, 15.0f, 31.0f);

        const juce::Rectangle<float> save { 1080, 8, 70, 30 }, reset { 1156, 8, 70, 30 }, more { 1232, 8, 40, 30 };
        button (save);
        caption (save, T ("GUARDAR", "SAVE"), col::tbText, en ? 12.5f : 11.0f, en ? 0.8f : 0.5f);
        button (reset);
        caption (reset, T ("REINICIAR", "RESET"), col::tbText, en ? 12.5f : 10.0f, en ? 0.8f : 0.3f);
        button (more);
        caption (more, U ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"), col::tbText, 12.5f, 0.5f);
    }
};

// ============================================================================ pantallas
void drawVoz (juce::Graphics& g, const juce::Rectangle<float>& r)
{
    windowBack (g, r);
    lcd (g, T ("TOMA 1  \xc2\xb7  8 COMPASES  \xc2\xb7  28 NOTAS  \xc2\xb7  AFINACI\xc3\x93N \xe2\x88\x92" "12 CENTS",
               "TAKE 1  \xc2\xb7  8 BARS  \xc2\xb7  28 NOTES  \xc2\xb7  TUNING \xe2\x88\x92" "12 CENTS"),
         r.getX() + 12, r.getY() + 12, col::lcd, Anchor::start, 10.5f, 1.4f);
    lcd (g, T ("MELOD\xc3\x8d" "A  \xe2\x86\x92  ACORDES", "MELODY  \xe2\x86\x92  CHORDS"),
         r.getRight() - 12, r.getY() + 12, col::lcdDim, Anchor::end, 10.5f, 1.4f);

    const int lo = 62, hi = 76;
    const float y0 = r.getY() + 26.0f, y1 = r.getBottom() - 20.0f;
    const float rowH = (y1 - y0) / (float) (hi - lo + 1);
    auto rowY = [&] (double m) { return y1 - ((float) (m - lo) + 0.5f) * rowH; };
    const float x0 = barX (r, 0), x1 = barX (r, numBars * 4.0);

    // compás del acorde elegido
    g.setColour (col::lcd.withAlpha (0.05f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (barX (r, focusBar * 4.0), y0 - 2, barX (r, focusBar * 4.0 + 4), y1 + 2));

    // filas: notas de la escala (La menor) más marcadas
    for (int m = lo; m <= hi; ++m)
    {
        const int pc = m % 12;
        const bool inScale = pc == 9 || pc == 11 || pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7;
        g.setColour (col::lcd.withAlpha (inScale ? 0.07f : 0.025f));
        g.fillRect (x0, rowY (m) - 0.5f, x1 - x0, 1.0f);
        if (pc == 9 || pc == 0 || pc == 4)
            lcd (g, noteName (m), r.getX() + 8, rowY (m), pc == 9 ? col::lcd : col::lcdDim, Anchor::start, 8.5f, 0.8f);
    }
    // compases y tiempos
    for (int b = 0; b <= numBars * 4; ++b)
    {
        const float x = barX (r, b);
        const bool bar = b % 4 == 0;
        g.setColour (col::lcd.withAlpha (bar ? 0.2f : 0.06f));
        g.fillRect (x - 0.5f, y0 - 2, 1.0f, y1 - y0 + 4);
        if (bar && b < numBars * 4)
            lcd (g, juce::String (b / 4 + 1), x + 4, r.getBottom() - 9, col::lcdDim, Anchor::start, 9.0f, 0.5f);
    }

    // la curva de tu voz (con vibrato y entradas desde abajo)
    juce::Path curve;
    bool started = false;
    for (size_t i = 0; i < std::size (melody); ++i)
    {
        const auto& n = melody[i];
        for (double t = n.beat + 0.02; t < n.beat + n.len - 0.02; t += 1.0 / 24.0)
        {
            const double u = t - n.beat, sec = u * beatS;
            double cents = -70.0 * std::exp (-u / 0.08) - 12.0;
            if (u > 0.35) cents += 18.0 * std::sin (juce::MathConstants<double>::twoPi * 5.4 * sec) * juce::jmin (1.0, (u - 0.35) / 0.4);
            const auto p = juce::Point<float> (barX (r, t), rowY (n.midi + cents / 100.0));
            if (! started) { curve.startNewSubPath (p); started = true; }
            else curve.lineTo (p);
        }
    }
    g.setColour (col::lcd.withAlpha (0.38f));
    g.strokePath (curve, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));

    // notas detectadas
    for (const auto& n : melody)
    {
        const auto rr = juce::Rectangle<float>::leftTopRightBottom (barX (r, n.beat) + 1.0f, rowY (n.midi) - rowH * 0.5f + 0.5f,
                                                                    barX (r, n.beat + n.len) - 1.0f, rowY (n.midi) + rowH * 0.5f - 0.5f);
        g.setColour (col::lcd.withAlpha (n.doubtful ? 0.25f : 0.82f));
        g.fillRoundedRectangle (rr, 1.5f);
        if (n.doubtful)
        {
            g.setColour (col::lcd.withAlpha (0.6f));
            const float dashes[] = { 2.0f, 2.0f };
            juce::Path p;
            p.addRoundedRectangle (rr, 1.5f);
            juce::Path d;
            juce::PathStrokeType (0.8f).createDashedStroke (d, p, dashes, 2);
            g.fillPath (d);
        }
    }

    // cabezal de reproducción
    const float px = barX (r, 13.25);
    g.setColour (col::inkHi.withAlpha (0.9f));
    g.fillRect (px - 0.5f, y0 - 4, 1.2f, y1 - y0 + 8);
    windowFront (g, r);
}

void lockGlyph (juce::Graphics& g, float x, float y, juce::Colour c)
{
    g.setColour (c);
    g.fillRoundedRectangle (x, y + 3.5f, 7.0f, 5.5f, 1.0f);
    juce::Path s;
    s.addCentredArc (x + 3.5f, y + 3.5f, 2.3f, 2.6f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.strokePath (s, juce::PathStrokeType (1.1f));
}

void drawChords (juce::Graphics& g, const juce::Rectangle<float>& r)
{
    windowBack (g, r);
    lcd (g, T ("ACORDE", "CHORD"), r.getX() + 8, r.getY() + 26, col::lcdDim, Anchor::start, 7.5f, 0.8f);
    lcd (g, T ("GOLPE", "HITS"), r.getX() + 8, r.getY() + 64, col::lcdDim, Anchor::start, 7.5f, 0.8f);
    lcd (g, T ("BAJO", "BASS"), r.getX() + 8, r.getY() + 79, col::lcdDim, Anchor::start, 7.5f, 0.8f);

    for (int i = 0; i < numBars; ++i)
    {
        const auto& c = chords[i];
        const bool focus = i == focusBar;
        const auto b = juce::Rectangle<float>::leftTopRightBottom (barX (r, i * 4.0) + 2, r.getY() + 7, barX (r, i * 4.0 + 4) - 2, r.getY() + 52);
        g.setColour ((focus ? col::amber : col::lcd).withAlpha (focus ? 0.12f : 0.06f));
        g.fillRoundedRectangle (b, 2.5f);
        g.setColour ((focus ? col::amber : col::lcd).withAlpha (focus ? 0.9f : 0.22f));
        g.drawRoundedRectangle (b, 2.5f, focus ? 1.4f : 1.0f);
        text (g, U (c.name), b.getCentreX(), b.getY() + 17, 15.5f, focus ? col::amber : col::lcd, Anchor::middle, 0.3f, true, false);
        text (g, U (c.roman), b.getCentreX(), b.getY() + 35, 8.5f, col::lcdDim, Anchor::middle, 0.6f, true, false);
        if (c.locked) lockGlyph (g, b.getRight() - 12, b.getY() + 4, col::lcdDim);

        // golpes (siguen tu voz) y bajo
        for (const auto& n : melody)
            if (n.beat >= i * 4.0 && n.beat < i * 4.0 + 4.0)
            {
                const double len = juce::jmin (n.len, 1.5);
                g.setColour (col::lcd.withAlpha (0.55f));
                g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (barX (r, n.beat) + 1.5f, r.getY() + 61,
                                                                                    barX (r, n.beat + len) - 1.5f, r.getY() + 67), 1.0f);
            }
        lcd (g, en ? U (c.bassEn) : U (c.bassEs), barX (r, i * 4.0) + 5, r.getY() + 79, col::lcdDim, Anchor::start, 8.5f, 0.8f);
        g.setColour (col::lcd.withAlpha (0.3f));
        g.fillRect (barX (r, i * 4.0) + 26, r.getY() + 79, barX (r, i * 4.0 + 4) - barX (r, i * 4.0) - 32, 1.0f);
    }
    windowFront (g, r);
}

void drawLibrary (juce::Graphics& g, const juce::Rectangle<float>& r)
{
    windowBack (g, r);
    const float hx = r.getX() + 12, hy = r.getY() + 13;
    const auto first = T ("GANADORAS", "HIT LIST");
    lcd (g, first, hx, hy, col::lcd, Anchor::start, 10.0f, 1.3f);
    lcd (g, U ("\xc2\xb7  ") + T ("M\xc3\x8d" "AS", "MINE"), hx + textWidth (first, 10.0f, 1.3f) + 8, hy, col::lcdDim, Anchor::start, 10.0f, 1.3f);
    lcd (g, T ("46 ENCAJAN", "46 FIT"), r.getRight() - 12, hy, col::lcdDim, Anchor::end, 9.5f, 1.2f);
    g.setColour (col::lcd.withAlpha (0.12f));
    g.fillRect (r.getX() + 8, r.getY() + 25, r.getWidth() - 16, 1.0f);

    const float rowH = 38.0f;
    for (int i = 0; i < (int) std::size (library); ++i)
    {
        const auto& p = library[i];
        const float y = r.getY() + 28 + rowH * (float) i;
        if (i == 0)
        {
            g.setColour (col::lcd.withAlpha (0.07f));
            g.fillRoundedRectangle (r.getX() + 5, y + 1, r.getWidth() - 10, rowH - 2, 2.0f);
        }
        lcd (g, juce::String (i + 1), r.getX() + 13, y + 12, i == 0 ? col::amber : col::lcdDim, Anchor::start, 10.0f, 0.5f);
        lcd (g, U (p.roman), r.getX() + 30, y + 12, col::lcd, Anchor::start, 10.5f, 0.4f);
        lcd (g, juce::String (p.fit) + "%", r.getRight() - 12, y + 12, i == 0 ? col::amber : col::lcd, Anchor::end, 10.5f, 0.6f);
        const auto names = U (p.names);
        lcd (g, names, r.getX() + 30, y + 27, col::lcdDim, Anchor::start, 8.5f, 0.6f);
        lcd (g, en ? U (p.tagEn) : U (p.tagEs), r.getX() + 38 + textWidth (names, 8.5f, 0.6f), y + 27,
             col::lcdDim.withAlpha (0.8f), Anchor::start, 7.5f, 1.0f);
        for (int d = 0; d < 5; ++d)
        {
            const float cx = r.getRight() - 46 + 8.0f * (float) d;
            g.setColour (col::lcd.withAlpha (d < p.hits ? 0.75f : 0.15f));
            g.fillEllipse (cx - 2.2f, y + 27 - 2.2f, 4.4f, 4.4f);
        }
    }
    windowFront (g, r);
}

void drawCards (juce::Graphics& g)
{
    const float gap = 11.0f, w = (cardsRect.getWidth() - 2 * gap) / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto& o = options[i];
        const bool lit = i == 0;
        const juce::Rectangle<float> c { cardsRect.getX() + (w + gap) * (float) i, cardsRect.getY(), w, cardsRect.getHeight() };
        key (g, c, {}, 11.0f, 1.0f, false, false, true);
        const auto ink = lit ? col::amber : col::ink;
        text (g, en ? U (o.kindEn) : U (o.kindEs), c.getX() + 10, c.getY() + 11, 8.5f, ink.withMultipliedAlpha (0.85f), Anchor::start, 1.3f);
        text (g, U (o.name), c.getCentreX(), c.getY() + 30, 18.0f, lit ? col::amber : col::inkHi, Anchor::middle, 0.3f);
        text (g, U (o.roman) + U ("  \xc2\xb7  ") + juce::String (o.fit) + "%", c.getCentreX(), c.getBottom() - 10, 8.5f,
              col::ink.withMultipliedAlpha (0.6f), Anchor::middle, 1.0f);
    }
}

void drawPiano (juce::Graphics& g, const juce::Rectangle<float>& r)
{
    windowBack (g, r);
    const std::vector<int> voices { 41, 57, 60, 64 };   // Fmaj7: FA2 · LA3 · DO4 · MI4
    const int sung = 69;                                // tu nota: LA4

    juce::String head = "Fmaj7   ";
    for (int v : voices) head += noteName (v, false) + "  ";
    lcd (g, head, r.getX() + 12, r.getY() + 12, col::lcd, Anchor::start, 10.5f, 1.0f);
    lcd (g, T ("+  TU NOTA: ", "+  YOUR NOTE: ") + noteName (sung, false), r.getX() + 16 + textWidth (head, 10.5f, 1.0f), r.getY() + 12,
         col::amber, Anchor::start, 10.0f, 1.0f);
    lcd (g, T ("ACORDE 2 DE 8", "CHORD 2 OF 8"), r.getRight() - 12, r.getY() + 12, col::lcdDim, Anchor::end, 9.5f, 1.2f);

    const int lo = 36, numWhite = 21;
    const float kx0 = r.getX() + 8, kx1 = r.getRight() - 8, ky0 = r.getY() + 24, ky1 = r.getBottom() - 7;
    const float ww = (kx1 - kx0) / (float) numWhite;
    static const int whitePc[] = { 0, 2, 4, 5, 7, 9, 11 };
    auto isLit = [&] (int m) { return std::find (voices.begin(), voices.end(), m) != voices.end(); };

    for (int i = 0; i < numWhite; ++i)
    {
        const int m = lo + 12 * (i / 7) + whitePc[i % 7];
        const juce::Rectangle<float> k { kx0 + ww * (float) i + 0.5f, ky0, ww - 1.0f, ky1 - ky0 };
        const bool lit = isLit (m), mine = m == sung;
        g.setColour (mine ? col::amber : lit ? col::lcd : juce::Colour (0xff2b3138));
        g.fillRoundedRectangle (k, 1.5f);
        if (lit || mine)
            text (g, noteName (m, false), k.getCentreX(), k.getBottom() - 9, 7.5f, col::window, Anchor::middle, 0.2f, true, false);
        else if (m % 12 == 0)
            text (g, noteName (m), k.getCentreX(), k.getBottom() - 9, 7.0f, col::lcdDim, Anchor::middle, 0.2f, true, false);
    }
    for (int i = 0; i < numWhite; ++i)
    {
        const int pc = whitePc[i % 7];
        if (pc == 4 || pc == 11) continue;
        const int m = lo + 12 * (i / 7) + pc + 1;
        const juce::Rectangle<float> k { kx0 + ww * ((float) i + 1.0f) - ww * 0.31f, ky0, ww * 0.62f, (ky1 - ky0) * 0.6f };
        g.setColour (isLit (m) ? col::lcd : m == sung ? col::amber : juce::Colour (0xff0b0d10));
        g.fillRoundedRectangle (k, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (k, 1.2f, 0.8f);
    }
    windowFront (g, r);
}

void drawWhy (juce::Graphics& g, const juce::Rectangle<float>& r)
{
    windowBack (g, r);
    auto s = T ("TU LA ES SU 3\xc2\xaa Y TU DO SU 5\xc2\xaa  \xc2\xb7  COMPARTE 3 NOTAS CON Am9: ENTRA SUAVE",
                "YOUR A IS ITS 3RD, YOUR C ITS 5TH  \xc2\xb7  SHARES 3 NOTES WITH Am9: A SMOOTH MOVE");
    float size = 10.5f;
    while (size > 8.0f && textWidth (s, size, 1.3f) > r.getWidth() - 24) size -= 0.25f;
    lcd (g, s, r.getCentreX(), r.getCentreY(), col::lcd, Anchor::middle, size, 1.3f);
    windowFront (g, r);
}

void sectionHead (juce::Graphics& g, const juce::String& s, float cx, float y, float left, float right)
{
    const float hw = textWidth (s, 12.0f, 1.8f) * 0.5f + 14.0f;
    label (g, s, cx, y, 0.75f, Anchor::middle, 12.0f);
    g.setColour (col::ink.withAlpha (0.22f));
    g.fillRect (left, y, cx - hw - left, 1.0f);
    g.fillRect (cx + hw, y, right - cx - hw, 1.0f);
}

// ============================================================================ la interfaz
struct HumMock : juce::Component
{
    explicit HumMock (MockProcessor& p)
        : rec (tr ("REC", "REC"), 31.0f),
          listen (tr ("ESCUCHAR", "LISTEN"), 31.0f),
          voices (p.apvts, "voices", tr ("VOCES", "VOICES"), [] {
              Knob::Style s;
              s.R = 30.0f; s.scaleR = 47.0f; s.scaleSize = 14.0f; s.lobes = 9; s.captionDy = 66.0f;
              s.scale = { "2", "3", "4", "5" }; s.scaleMedium = true; s.a0 = -105.0f; s.a1 = 105.0f;
              return s; }()),
          registro (p.apvts, "register", tr ("REGISTRO", "REGISTER"), [] {
              Knob::Style s;
              s.R = 27.0f; s.scaleR = 43.0f; s.scaleSize = 11.5f; s.lobes = 9; s.captionDy = 66.0f;
              s.scale = { U ("\xe2\x88\x92" "2"), U ("\xe2\x88\x92" "1"), "0", "+1", "+2" }; s.scaleMedium = true;
              s.a0 = -120.0f; s.a1 = 120.0f;
              s.scaleTitle = tr ("OCTAVA", "OCTAVE"); s.scaleTitleDy = -62.0f;
              return s; }()),
          change (p.apvts, "change", tr ("CAMBIO", "CHANGE"), [] {
              Knob::Style s;
              s.R = 27.0f; s.scaleR = 43.0f; s.scaleSize = 11.5f; s.lobes = 9; s.captionDy = 66.0f;
              s.scale = { "2", "1", "1/2", "1/4" }; s.scaleMedium = true; s.a0 = -110.0f; s.a1 = 110.0f;
              s.scaleTitle = tr ("COMPASES", "BARS"); s.scaleTitleDy = -62.0f;
              return s; }()),
          spread (p.apvts, "spread", labelsOf ({ { "CERRADA", "CLOSE" }, { "ABIERTA", "OPEN" }, { "AMPLIA", "WIDE" } }),
                  tr ("DISPOSICI\xc3\x93N", "SPREAD"), threeWay (54, 42, 74, 24, 62, 250)),
          rhythm (p.apvts, "rhythm", labelsOf ({ { "SOSTENIDO", "SUSTAINED" }, { "TU VOZ", "YOUR VOICE" }, { "G\xc3\x89NERO", "GENRE" },
                                                 { "ARPEGIO", "ARPEGGIO" }, { "RASGUEO", "STRUM" }, { "STABS", "STABS" } }),
                  tr ("RITMO", "RHYTHM"), rotary (54, 72, 23, 11.0f, 66, 300)),
          sound (p.apvts, "sound", labelsOf ({ { "PIANO", "PIANO" }, { "E. PIANO", "E. PIANO" }, { "PAD", "PAD" },
                                               { "CUERDAS", "STRINGS" }, { "\xc3\x93RGANO", "ORGAN" }, { "PLUCK", "PLUCK" } }),
                 tr ("SONIDO", "SOUND"), rotary (52, 70, 22, 11.0f, 66, 280)),
          volume (p.apvts, "volume", tr ("VOLUMEN", "VOLUME"), small()),
          color (p.apvts, "color", tr ("COLOR", "COLOUR"), small()),
          rich (p.apvts, "rich", tr ("RIQUEZA", "RICHNESS"), small()),
          humanize (p.apvts, "humanize", tr ("HUMANIZAR", "HUMANIZE"), small()),
          swing (p.apvts, "swing", fixedCaption ("SWING"), small())
    {
        setSize (design::W, design::H);
        addAndMakeVisible (toolbar);
        toolbar.setBounds (0, 0, design::W, 46);

        // ---- REC · ESCUCHAR · ¿QUÉ CANTAS?
        for (auto* b : { &rec, &listen })
        {
            b->lampDy = -46.0f;
            b->captionDy = 50.0f;
            addAndMakeVisible (b);
        }
        rec.symbol = [] { return 0; };
        rec.lamp = [] { return 0.0f; };
        listen.symbol = [] { return 1; };
        listen.lamp = [] { return 1.0f; };
        rec.place (104, 118);
        listen.place (192, 118);

        for (int i = 0; i < (int) modes.size(); ++i)
            addKey (modes[(size_t) i].first, modes[(size_t) i].second, { 72, 210 + 28.0f * (float) i, 152, 22 }, 10.5f, 1.4f, false, i == 0);

        // ---- VOZ: tonalidad, capas, zoom
        addKey ("TONO: LA MENOR", "KEY: A MINOR", { 330, 59, 150, 22 }, 10.0f, 1.2f);
        addKey ("AUTO", "AUTO", { 486, 59, 50, 22 }, 10.0f, 1.2f, false, true);
        addKey ("FIJAR", "LOCK", { 542, 59, 56, 22 }, 10.0f, 1.2f);
        for (int i = 0; i < 4; ++i)
            addRaw (juce::String (i + 1), { 676 + 28.0f * (float) i, 59, 26, 22 }, 11.0f, 0.0f, false, i == 0, i < 2);
        addRaw (U ("\xe2\x88\x92"), { 806, 59, 30, 22 }, 13.0f, 0.0f);
        addRaw ("+", { 838, 59, 30, 22 }, 13.0f, 0.0f);
        addKey ("TODO", "FIT", { 870, 59, 42, 22 }, 10.0f, 1.2f);

        // ---- ACORDES: arrastrar al DAW
        addKey ("ACORDES", "CHORDS", { 488, 225, 118, 22 }, 10.5f, 1.4f, true);
        addKey ("BAJO", "BASS", { 612, 225, 88, 22 }, 10.5f, 1.4f, true);
        addKey ("MELOD\xc3\x8d" "A", "MELODY", { 706, 225, 110, 22 }, 10.5f, 1.4f, true);
        addKey ("TODO", "ALL", { 822, 225, 90, 22 }, 10.5f, 1.4f, true);

        // ---- ACORDE elegido: acciones
        addKey ("FIJAR", "LOCK", { 186, 381, 54, 22 }, 10.0f, 1.2f);
        addKey ("M\xc3\x81S COMO ESTE", "MORE LIKE THIS", { 246, 381, 120, 22 }, 10.0f, 1.2f);
        addKey ("SORPR\xc3\x89NDEME", "SURPRISE ME", { 372, 381, 104, 22 }, 10.0f, 1.2f);
        addKey ("FAVORITA", "FAVOURITE", { 482, 381, 78, 22 }, 10.0f, 1.0f);

        // ---- GÉNERO
        {
            const float left = 684.0f, right = 1216.0f, gap = 6.0f, w = (right - left - 4 * gap) / 5.0f;
            for (int i = 0; i < (int) genres.size(); ++i)
            {
                const float x = left + (w + gap) * (float) (i % 5), y = 406.0f + 28.0f * (float) (i / 5);
                addKey (genres[(size_t) i].first, genres[(size_t) i].second, { x, y, w, 22 }, 10.0f, 1.0f, false, i == litGenre);
            }
        }
        color.place (744, 574);
        rich.place (900, 574);
        humanize.place (1050, 574);
        swing.place (1164, 574);

        // ---- ARREGLO · SONIDO
        voices.place (116, 794);
        spread.place (270, 812);
        registro.place (418, 800);
        change.place (538, 800);
        rhythm.place (756, 806);
        sound.place (1006, 806);
        volume.place (1170, 800);

        for (auto* c : std::initializer_list<juce::Component*> { &voices, &registro, &change, &spread, &rhythm, &sound, &volume,
                                                                 &color, &rich, &humanize, &swing })
            addAndMakeVisible (c);
    }

    static Knob::Style small()
    {
        Knob::Style s;
        s.R = 24.0f; s.scaleR = 37.0f; s.scaleSize = 9.5f; s.lobes = 9; s.captionDy = 54.0f; s.captionSize = 12.0f;
        return s;
    }

    static Caption fixedCaption (const char* s) { return [s] { return U (s); }; }

    static Selector::Style rotary (float r, float L, float w, float size, float captionDy, float boxW)
    {
        Selector::Style s;
        s.r = r; s.L = L; s.w = w; s.size = size; s.captionDy = captionDy;
        s.boxW = boxW; s.boxTop = r + 26.0f; s.boxBottom = captionDy + 16.0f;
        return s;
    }

    static Selector::Style threeWay (float r, float spread, float L, float w, float captionDy, float boxW)
    {
        auto s = rotary (r, L, w, 11.0f, captionDy, boxW);
        s.a0 = -spread; s.a1 = spread; s.three = true;
        return s;
    }

    void addRaw (const juce::String& s, juce::Rectangle<float> r, float size, float tracking, bool grip = false, bool lit = false,
                 bool enabled = true)
    {
        auto k = std::make_unique<KeyButton> ([s] { return s; }, size, tracking, grip);
        k->setBounds (juce::Rectangle<float> (r.getX(), r.getY(), r.getWidth() + 1.5f, r.getHeight() + 2.0f).toNearestInt());
        k->isLitFn = [lit] { return lit; };
        k->isEnabledFn = [enabled] { return enabled; };
        addAndMakeVisible (*k);
        keys.push_back (std::move (k));
    }

    void addKey (const char* es, const char* e, juce::Rectangle<float> r, float size, float tracking, bool grip = false, bool lit = false)
    {
        auto k = std::make_unique<KeyButton> ([es, e] { return T (es, e); }, size, tracking, grip);
        k->setBounds (juce::Rectangle<float> (r.getX(), r.getY(), r.getWidth() + 1.5f, r.getHeight() + 2.0f).toNearestInt());
        k->isLitFn = [lit] { return lit; };
        addAndMakeVisible (*k);
        keys.push_back (std::move (k));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg);
        panelUnit (g, { 0, 46, 1280, 320 }, true, true);
        panelUnit (g, { 0, 366, 620, 300 }, true, false);
        panelUnit (g, { 620, 366, 660, 300 }, false, true);
        panelUnit (g, { 0, 666, 880, 244 }, true, false);
        panelUnit (g, { 880, 666, 400, 244 }, false, true);

        // ---- unidad 1
        label (g, T ("\xc2\xbfQU\xc3\x89 CANTAS?", "WHAT ARE YOU SINGING?"), 148, 194, 0.85f, Anchor::middle, en ? 10.5f : 12.0f);
        label (g, T ("VOZ", "VOICE"), 264, 70, 1.0f, Anchor::start);
        text (g, T ("CAPA", "LAYER"), 668, 70, 10.5f, col::ink.withAlpha (0.8f), Anchor::end, 1.4f, true, true);
        label (g, T ("ACORDES", "CHORDS"), 264, 236, 1.0f, Anchor::start);
        text (g, T ("ARRASTRA AL DAW", "DRAG TO DAW"), 480, 236, 10.0f, col::ink.withAlpha (0.75f), Anchor::end, 1.4f, true, true);
        label (g, T ("PROGRESIONES", "PROGRESSIONS"), 944, 70, 1.0f, Anchor::start);
        drawVoz (g, vozRect);
        drawChords (g, chordRect);
        drawLibrary (g, libRect);

        // ---- unidad 2
        label (g, T ("ACORDE", "CHORD"), 72, 392, 1.0f, Anchor::start);
        drawCards (g);
        drawPiano (g, pianoRect);
        drawWhy (g, whyRect);
        const auto line = T ("HUM  \xc2\xb7  DE LA VOZ A LOS ACORDES  \xc2\xb7  VC-1", "HUM  \xc2\xb7  FROM VOICE TO CHORDS  \xc2\xb7  VC-1");
        emblem (g, 312.0f - textWidth (line, 10.5f, 1.4f) * 0.5f - 22.0f, 645, 6);
        text (g, line, 312, 645, 10.5f, col::ink, Anchor::middle, 1.4f, true, true);

        label (g, T ("G\xc3\x89NERO", "GENRE"), 692, 392, 1.0f, Anchor::start);
        auto sub = [&] (float cx, const char* es, const char* e)
        {
            text (g, T (es, e), cx, 645, 8.5f, col::ink.withAlpha (0.7f), Anchor::middle, 1.2f, true, true);
        };
        sub (744, "OSCURO  \xe2\x86\x92  LUMINOSO", "DARK  \xe2\x86\x92  BRIGHT");
        sub (900, "SIMPLE  \xe2\x86\x92  RICO", "SIMPLE  \xe2\x86\x92  RICH");
        sub (1050, "TIEMPO Y FUERZA", "TIMING & VELOCITY");

        // ---- unidad 3
        sectionHead (g, T ("ARREGLO", "ARRANGEMENT"), 440, 692, 72, 808);
        sectionHead (g, T ("SONIDO DE PRUEBA", "PREVIEW SOUND"), 1080, 692, 952, 1208);
    }

    MockToolbar toolbar;
    PushButton rec, listen;
    Knob voices, registro, change;
    Selector spread, rhythm, sound;
    Knob volume, color, rich, humanize, swing;
    std::vector<std::unique_ptr<KeyButton>> keys;
};
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "renders");
    out.createDirectory();
    const juce::String suffix = argc > 2 ? juce::String (argv[2]) : juce::String();

    for (int l = 0; l < 2; ++l)
    {
        en = l == 1;
        MockProcessor proc;
        HumMock ui (proc);
        const auto img = ui.createComponentSnapshot (ui.getLocalBounds(), true, 2.0f);
        const auto f = out.getChildFile ("hum" + suffix + (en ? "-en.png" : "-es.png"));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("%s\n", f.getFullPathName().toRawUTF8());
    }
    return 0;
}
