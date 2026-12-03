#include "HumParams.h"
#include "I18n.h"
#include "genres/Genre.h"

namespace hum
{
using inhale::T;

juce::String singModeName (int m)
{
    switch (juce::jlimit (0, numSingModes - 1, m))
    {
        case 0:  return T ("MELODÍA", "MELODY");
        case 1:  return T ("NOTA ALTA", "TOP NOTE");
        case 2:  return T ("BAJO", "BASS");
        case 3:  return T ("ACORDE", "CHORD");
        default: return T ("CAPAS", "LAYERS");
    }
}

juce::String rhythmName (int r)
{
    switch (juce::jlimit (0, numRhythms - 1, r))
    {
        case 0:  return T ("SOSTENIDO", "SUSTAINED");
        case 1:  return T ("TU VOZ", "YOUR VOICE");
        case 2:  return T ("GÉNERO", "GENRE");
        case 3:  return T ("ARPEGIO", "ARPEGGIO");
        case 4:  return T ("RASGUEO", "STRUM");
        default: return "STABS";
    }
}

juce::String soundName (int s)
{
    switch (juce::jlimit (0, numSounds - 1, s))
    {
        case 0:  return "PIANO";
        case 1:  return "E. PIANO";
        case 2:  return "PAD";
        case 3:  return T ("CUERDAS", "STRINGS");
        case 4:  return T ("ÓRGANO", "ORGAN");
        default: return "PLUCK";
    }
}

juce::String spreadName (int s)
{
    switch (juce::jlimit (0, numSpreads - 1, s))
    {
        case 0:  return T ("CERRADA", "CLOSE");
        case 1:  return T ("ABIERTA", "OPEN");
        default: return T ("AMPLIA", "WIDE");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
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
    StringArray genres;
    for (int i = 0; i < numGenres(); ++i) genres.add (String::fromUTF8 (genre (i).def->en));
    const auto& pop = *genre (0).def;

    choice (pid::genre, "Genre", genres, 0);
    choice (pid::mode, "What You Sing", { "Melody", "Top Note", "Bass", "Chord", "Layers" }, 0);
    choice (pid::voices, "Voices", { "2", "3", "4", "5" }, jlimit (0, 3, pop.voices - 2));
    choice (pid::spread, "Spread", { "Close", "Open", "Wide" }, pop.spread);
    choice (pid::reg, "Register", { "-2", "-1", "0", "+1", "+2" }, 2);
    choice (pid::change, "Chord Change", { "2 bars", "1 bar", "1/2 bar", "1/4 bar" }, pop.change);
    choice (pid::rhythm, "Rhythm", { "Sustained", "Your Voice", "Genre", "Arpeggio", "Strum", "Stabs" }, pop.rhythm);
    choice (pid::sound, "Preview Sound", { "Piano", "E. Piano", "Pad", "Strings", "Organ", "Pluck" }, pop.sound);

    knob (pid::color, "Colour", pop.color * 10.0f);
    knob (pid::rich, "Richness", pop.richness * 10.0f);
    knob (pid::humanize, "Humanize", pop.humanize * 10.0f);
    knob (pid::swing, "Swing", pop.swing * 10.0f);
    knob (pid::volume, "Preview Volume", 6.2f);

    toggle (pid::live, "Play In Timeline", true);
    toggle (pid::midi, "MIDI Out", false);
    toggle (pid::sync, "Host Tempo", true);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::bpm, 1 }, "Tempo",
                    NormalisableRange<float> (40.0f, 240.0f, 0.01f), 120.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (
                        [] (float v, int) { return String (v, 1) + " BPM"; })));
    return layout;
}
} // namespace hum
