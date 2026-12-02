#include "Params.h"
#include "I18n.h"

namespace inhale
{
double lengthBars (int i)
{
    static const double v[numLengths] = { 1.0 / 16.0, 1.0 / 8.0, 0.25, 0.5, 1.0, 2.0 };
    return v[juce::jlimit (0, numLengths - 1, i)];
}

juce::String lengthLabel (int i)
{
    static const char* v[numLengths] = { "1/16", "1/8", "1/4", "1/2", "1", "2" };
    return v[juce::jlimit (0, numLengths - 1, i)];
}

double sliceBeats (int i)
{
    static const double v[numSlices] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
    return v[juce::jlimit (0, numSlices - 1, i)];
}

juce::String sliceLabel (int i)
{
    static const char* v[numSlices] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
    return v[juce::jlimit (0, numSlices - 1, i)];
}

namespace
{
    // RATE 0..10 → 11 divisiones musicales, de la más rápida a la más lenta
    const double rateBeats[numRateDivisions] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5,
                                                 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0 };
    const char* rateLabels[numRateDivisions] = { "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8",
                                                 "1/4T", "1/8D", "1/4", "1/4D", "1/2" };
    int rateIndex (float rate) { return juce::jlimit (0, numRateDivisions - 1, juce::roundToInt (rate)); }
}

double rateDivisionBeats (float rate)        { return rateBeats[rateIndex (rate)]; }
juce::String rateDivisionLabel (float rate)  { return rateLabels[rateIndex (rate)]; }

juce::String modeName (int m)
{
    switch (m)
    {
        case modeClassic: return T ("CLÁSICO", "CLASSIC");
        case modeEcho:    return T ("ECO", "ECHO");
        case modeShimmer: return "SHIMMER";
        case modeTape:    return T ("CINTA", "TAPE");
        case modeGrain:   return T ("GRANO", "GRAIN");
        case modeVacuum:  return T ("VACÍO", "VACUUM");
        case modeDub:     return "DUB";
        case modeGate:    return "GATE";
        case modeReverse: return T ("REVERSA", "REVERSE");
        case modeCloud:   return T ("NUBE", "CLOUD");
        case modeRiser:   return "RISER";
        case modeLofi:    return "LO-FI";
        default:          return {};
    }
}

juce::String modeDescription (int m)
{
    switch (m)
    {
        case modeClassic: return T ("REVERB EN REVERSA — EL SWELL QUE SE METE EN LA PALABRA",
                                    "REVERSE REVERB — THE BIG SWELL THAT SUCKS INTO THE WORD");
        case modeEcho:    return T ("ECOS EN REVERSA — REPETICIONES QUE VUELAN HACIA LA PALABRA",
                                    "REVERSE ECHOES — REPEATS THAT FLY BACKWARDS INTO THE WORD");
        case modeShimmer: return T ("REVERB UNA OCTAVA ARRIBA — UN HALO QUE SUBE A LA PALABRA",
                                    "OCTAVE-UP REVERB — A BRIGHT HALO THAT RISES INTO THE WORD");
        case modeTape:    return T ("CINTA — SWELL SATURADO QUE SE TAMBALEA",
                                    "WARPED TAPE — A WOBBLY, SATURATED SWELL");
        case modeGrain:   return T ("NUBE GRANULAR — GRANOS QUE SE JUNTAN EN LA PALABRA",
                                    "GRANULAR CLOUD — TINY GRAINS THAT GATHER INTO THE WORD");
        case modeVacuum:  return T ("VACÍO — UNA INHALACIÓN FILTRADA QUE SE ABRE EN LA PALABRA",
                                    "VACUUM — A FILTERED INHALE THAT OPENS ON THE WORD");
        case modeDub:     return T ("ECOS DUB — REPETICIONES OSCURAS Y SATURADAS CON RESORTE",
                                    "DUB ECHOES — DARK, SATURATED REPEATS WITH A SPRING");
        case modeGate:    return T ("SWELL CON GATE — LA REVERB CORTADA A TIEMPO",
                                    "GATED SWELL — THE REVERB CHOPPED IN TIME");
        case modeReverse: return T ("VOZ EN REVERSA — LA MISMA PALABRA AL REVÉS",
                                    "REVERSE VOCAL — THE WORD ITSELF PLAYED BACKWARDS");
        case modeCloud:   return T ("NUBE — UN COLCHÓN ENORME QUE SE MUEVE LENTO",
                                    "CLOUD — A HUGE, SLOW-MOVING WASH");
        case modeRiser:   return T ("RISER — AFINACIÓN Y RUIDO QUE SUBEN A LA PALABRA",
                                    "RISER — PITCH AND NOISE THAT CLIMB INTO THE WORD");
        case modeLofi:    return T ("LO-FI — SWELL TRITURADO, COMO POR TELÉFONO",
                                    "LO-FI — A BITCRUSHED, TELEPHONE-THIN SWELL");
        default:          return {};
    }
}

juce::String patternName (int p)
{
    switch (p)
    {
        case patSmooth:   return T ("SUAVE", "SMOOTH");
        case patEven:     return T ("PAREJO", "EVEN");
        case patDotted:   return T ("PUNTILLO", "DOTTED");
        case patTriplet:  return T ("TRESILLO", "TRIPLET");
        case patSwing:    return "SWING";
        case patTresillo: return T ("3-3-2", "TRESILLO");
        case patClave:    return "CLAVE";
        case patDembow:   return "DEMBOW";
        case patGallop:   return T ("GALOPE", "GALLOP");
        case patAccel:    return T ("ACELERA", "ACCEL");
        case patRandom:   return T ("AZAR", "RANDOM");
        case patUser:     return T ("PROPIO", "USER");
        default:          return {};
    }
}

juce::String spaceName (int s)
{
    switch (s)
    {
        case spaceMono:     return "MONO";
        case spaceWide:     return T ("ANCHO", "WIDE");
        case spacePingPong: return "PING-PONG";
        default:            return {};
    }
}

juce::String sourceName (int s)
{
    switch (s)
    {
        case srcWord:  return T ("PALABRA", "WORD");
        case srcSwell: return "SWELL";
        case srcBoth:  return T ("AMBOS", "BOTH");
        default:       return {};
    }
}

bool modeUsesRate (int m)
{
    return m == modeEcho || m == modeTape || m == modeGrain || m == modeDub || m == modeGate
        || m == modeCloud || m == modeRiser || m == modeLofi;
}

juce::String rateMeaning (int m)
{
    switch (m)
    {
        case modeEcho:
        case modeDub:   return T ("RATE = DISTANCIA ENTRE ECOS (EN SUAVE)", "RATE = ECHO SPACING (IN SMOOTH)");
        case modeTape:  return T ("RATE = BAMBOLEO", "RATE = WOW");
        case modeGrain: return T ("RATE = DENSIDAD", "RATE = DENSITY");
        case modeGate:  return T ("RATE = VELOCIDAD DEL GATE (EN SUAVE)", "RATE = GATE SPEED (IN SMOOTH)");
        case modeCloud: return T ("RATE = MOVIMIENTO", "RATE = MOTION");
        case modeRiser: return T ("RATE = CUÁNTO SUBE LA AFINACIÓN", "RATE = PITCH RISE");
        case modeLofi:  return T ("RATE = TRITURADO", "RATE = CRUSH");
        default:        return {};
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

    choice (pid::length, "Length", { "1/16 bar", "1/8 bar", "1/4 bar", "1/2 bar", "1 bar", "2 bars" }, 4);
    choice (pid::mode, "Mode", { "Classic", "Echo", "Shimmer", "Tape", "Grain", "Vacuum",
                                 "Dub", "Gate", "Reverse", "Cloud", "Riser", "Lo-Fi" }, modeClassic);
    knob (pid::size,  "Size",  5.0f);
    knob (pid::tone,  "Tone",  5.5f);
    knob (pid::rate,  "Rate",  5.0f);
    knob (pid::width, "Width", 7.0f);

    choice (pid::pattern, "Pattern", { "Smooth", "Even", "Dotted", "Triplet", "Swing", "Tresillo",
                                       "Clave", "Dembow", "Gallop", "Accel", "Random", "User" }, patSmooth);
    choice (pid::space, "Space", { "Mono", "Wide", "Ping-Pong" }, spaceWide);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::stutter, 1 }, "Stutter", false));
    choice (pid::slice, "Slice", { "1/4", "1/8", "1/16", "1/32", "1/64" }, 2);
    knob (pid::roll, "Roll", 5.0f);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::pitch, 1 }, "Pitch", -12, 12, 0,
                    AudioParameterIntAttributes().withStringFromValueFunction (
                        [] (int v, int) { return (v > 0 ? "+" : "") + String (v) + " st"; })));
    knob (pid::gate, "Gate", 5.0f);
    choice (pid::source, "Source", { "Word", "Swell", "Both" }, srcWord);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::live, 1 }, "Play In Timeline", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::sync, 1 }, "Host Tempo", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::bpm, 1 }, "Tempo",
                    NormalisableRange<float> (40.0f, 240.0f, 0.01f), 120.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (
                        [] (float v, int) { return String (v, 1) + " BPM"; })));
    return layout;
}
} // namespace inhale
