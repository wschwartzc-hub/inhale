#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace inhale
{
// ---------------------------------------------------------------------------------------------
// Identificadores de parámetros (no cambiarlos: los proyectos guardados dependen de ellos)
namespace pid
{
    inline constexpr const char* length  = "length";
    inline constexpr const char* mode    = "mode";
    inline constexpr const char* size    = "size";
    inline constexpr const char* tone    = "tone";
    inline constexpr const char* rate    = "rate";
    inline constexpr const char* width   = "width";
    inline constexpr const char* pattern = "pattern";
    inline constexpr const char* space   = "space";
    inline constexpr const char* stutter = "stutter";
    inline constexpr const char* slice   = "slice";
    inline constexpr const char* roll    = "roll";
    inline constexpr const char* pitch   = "pitch";
    inline constexpr const char* gate    = "gate";
    inline constexpr const char* source  = "source";
    inline constexpr const char* live    = "live";
    inline constexpr const char* sync    = "sync";
    inline constexpr const char* bpm     = "bpm";
}

enum Mode    { modeClassic, modeEcho, modeShimmer, modeTape, modeGrain, modeVacuum,
               modeDub, modeGate, modeReverse, modeCloud, modeRiser, modeLofi, numModes };
enum Pattern { patSmooth, patEven, patDotted, patTriplet, patSwing, patTresillo, patClave,
               patDembow, patGallop, patAccel, patRandom, patUser, numPatterns };
enum Space   { spaceMono, spaceWide, spacePingPong, numSpaces };
enum Source  { srcWord, srcSwell, srcBoth, numSources };

inline constexpr int numLengths = 6;   // 1/16, 1/8, 1/4, 1/2, 1, 2 compases
inline constexpr int numSlices  = 5;   // 1/4, 1/8, 1/16, 1/32, 1/64
inline constexpr int numRateDivisions = 11;

double lengthBars (int index);              // en compases de 4/4
juce::String lengthLabel (int index);       // "1/16" ... "2"
double sliceBeats (int index);              // en negras
juce::String sliceLabel (int index);
double rateDivisionBeats (float rate);      // RATE 0..10 → división (negras)
juce::String rateDivisionLabel (float rate);

// Nombres que se muestran (en el idioma actual)
juce::String modeName (int mode);
juce::String modeDescription (int mode);
juce::String patternName (int pattern);
juce::String spaceName (int space);
juce::String sourceName (int source);
bool modeUsesRate (int mode);
juce::String rateMeaning (int mode);        // qué hace RATE en ese modo

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace inhale
