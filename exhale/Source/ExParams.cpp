#include "ExParams.h"
#include "Catalog.h"
#include "I18n.h"

namespace exhale
{
using inhale::T;

namespace
{
    juce::String tx (const Text& t) { return t.empty() ? juce::String() : T (t.es, t.en); }
    const Effect& fxOf (int f, int e)
    {
        return catalog()[(size_t) juce::jlimit (0, numFamilies - 1, f)].fx[(size_t) juce::jlimit (0, 7, e)];
    }
}

double tailBars (int i)
{
    static const double v[numTails] = { 0.5, 1.0, 2.0, 4.0, 8.0 };
    return v[juce::jlimit (0, numTails - 1, i)];
}

juce::String tailLabel (int i, bool shortForm)
{
    static const char* v[numTails] = { "1/2", "1", "2", "4", "8" };
    i = juce::jlimit (0, numTails - 1, i);
    if (shortForm) return v[i];
    return juce::String (v[i]) + (i <= 1 ? T (" COMPÁS", " BAR") : T (" COMPASES", " BARS"));
}

juce::String patternName (int p)
{
    switch (p)
    {
        case 0:  return T ("LIBRE", "FREE");
        case 1:  return T ("PAREJO", "EVEN");
        case 2:  return T ("PUNTILLO", "DOTTED");
        case 3:  return T ("TRESILLO", "TRIPLET");
        case 4:  return "SWING";
        case 5:  return T ("3-3-2", "TRESILLO");
        case 6:  return "CLAVE";
        case 7:  return "DEMBOW";
        case 8:  return T ("GALOPE", "GALLOP");
        case 9:  return T ("FRENA", "DECEL");
        case 10: return T ("AZAR", "RANDOM");
        default: return {};
    }
}

juce::String spaceName (int s)
{
    switch (s)
    {
        case 0:  return "MONO";
        case 1:  return T ("ANCHO", "WIDE");
        case 2:  return "PING-PONG";
        default: return {};
    }
}

juce::String familyName (int f)                  { return tx (catalog()[(size_t) juce::jlimit (0, numFamilies - 1, f)].name); }
juce::String effectName (int f, int e)           { return tx (fxOf (f, e).name); }
juce::String effectDescription (int f, int e)    { return tx (fxOf (f, e).desc); }
juce::String knobName (int f, int e, int k)      { return tx (fxOf (f, e).knobs[(size_t) juce::jlimit (0, 3, k)]); }
bool isInsert (int f, int e)                     { return fxOf (f, e).kind == Kind::insert; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const std::atomic<int>* currentFamily)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [&] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                        NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
                        AudioParameterFloatAttributes().withStringFromValueFunction (
                            [] (float v, int) { return String (v, 1); })));
    };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto toggle = [&] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    // Nombres en inglés para el DAW (no cambian con el idioma de la interfaz)
    StringArray families;
    for (auto& f : catalog()) families.add (String::fromUTF8 (f.name.en));
    choice (pid::family, "Family", families, 0);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::effect, 1 }, "Effect",
                    StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }, 0,
                    AudioParameterChoiceAttributes().withStringFromValueFunction (
                        [currentFamily] (int i, int)
                        {
                            const int f = currentFamily != nullptr ? currentFamily->load() : 0;
                            return String::fromUTF8 (catalog()[(size_t) jlimit (0, numFamilies - 1, f)]
                                                         .fx[(size_t) jlimit (0, 7, i)].name.en);
                        })));

    knob (pid::k1, "Knob 1", 5.0f);
    knob (pid::k2, "Knob 2", 5.5f);
    knob (pid::k3, "Knob 3", 5.0f);
    knob (pid::k4, "Knob 4", 7.0f);

    choice (pid::tail, "Tail", { "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" }, 2);
    choice (pid::pattern, "Pattern", { "Free", "Even", "Dotted", "Triplet", "Swing", "Tresillo",
                                       "Clave", "Dembow", "Gallop", "Decel", "Random" }, 0);
    choice (pid::space, "Space", { "Mono", "Wide", "Ping-Pong" }, 1);
    toggle (pid::withVoice, "With Voice", false);

    knob (pid::fadeIn, "Fade In", 1.5f);
    knob (pid::fadeOut, "Fade Out", 3.0f);
    knob (pid::duck, "Duck", 4.5f);
    knob (pid::mix, "Mix", sendMixDefault);

    toggle (pid::wrap, "Wrap Tails", true);
    toggle (pid::live, "Play In Timeline", true);
    toggle (pid::sync, "Host Tempo", true);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::bpm, 1 }, "Tempo",
                    NormalisableRange<float> (40.0f, 240.0f, 0.01f), 120.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (
                        [] (float v, int) { return String (v, 1) + " BPM"; })));
    return layout;
}
} // namespace exhale
