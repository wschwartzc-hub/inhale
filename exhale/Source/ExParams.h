#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

// Parámetros de EXHALE. Casi todos son los de la región elegida (la que se ve y se edita): al elegir otra
// región, el procesador carga sus valores en estos parámetros. VUELTA, IN, SYNC y BPM son de todo el plugin.
namespace exhale
{
namespace pid
{
    // no cambiarlos: los proyectos guardados dependen de ellos
    inline constexpr const char* family    = "family";
    inline constexpr const char* effect    = "effect";
    inline constexpr const char* k1        = "k1";
    inline constexpr const char* k2        = "k2";
    inline constexpr const char* k3        = "k3";
    inline constexpr const char* k4        = "k4";
    inline constexpr const char* tail      = "tail";
    inline constexpr const char* pattern   = "pattern";
    inline constexpr const char* space     = "space";
    inline constexpr const char* withVoice = "withVoice";
    inline constexpr const char* fadeIn    = "fadeIn";
    inline constexpr const char* fadeOut   = "fadeOut";
    inline constexpr const char* duck      = "duck";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* wrap      = "wrap";
    inline constexpr const char* live      = "live";
    inline constexpr const char* sync      = "sync";
    inline constexpr const char* bpm       = "bpm";

    inline constexpr const char* knobs[4] = { k1, k2, k3, k4 };
    // los que no son de la región
    inline bool isGlobal (const juce::String& id) { return id == wrap || id == live || id == sync || id == bpm; }
}

inline constexpr int numPatterns = 11;   // LIBRE, PAREJO, PUNTILLO, TRESILLO, SWING, 3-3-2, CLAVE, DEMBOW, GALOPE, FRENA, AZAR
inline constexpr int patRandom = 10;
inline constexpr int numTails = 5;       // 1/2, 1, 2, 4, 8 compases
inline constexpr int numSpaces = 3;      // MONO, ANCHO, PING-PONG

double tailBars (int index);
juce::String tailLabel (int index, bool shortForm = false);   // "2 COMPASES" / "2"
juce::String patternName (int pattern);
juce::String spaceName (int space);
juce::String familyName (int family);
juce::String effectName (int family, int effect);
juce::String effectDescription (int family, int effect);
juce::String knobName (int family, int effect, int knob);     // vacío = esa perilla no se usa
bool isInsert (int family, int effect);

// Valores por defecto de los ajustes de envío según el tipo de efecto
inline constexpr float sendMixDefault = 7.5f, insertMixDefault = 10.0f;

// currentFamily: para que el DAW muestre el nombre del efecto según la familia elegida
juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const std::atomic<int>* currentFamily);
} // namespace exhale
