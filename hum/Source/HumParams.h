#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Parámetros de HUM: el género, qué cantas, el arreglo (voces, disposición, registro, cambio, ritmo), el color y
// la riqueza, el sonido de prueba, IN, MIDI y el tempo. La toma, los acordes elegidos y el tono van en el estado.
namespace hum
{
namespace pid
{
    // no cambiarlos: los proyectos guardados dependen de ellos
    inline constexpr const char* genre    = "genre";
    inline constexpr const char* mode     = "mode";
    inline constexpr const char* voices   = "voices";
    inline constexpr const char* spread   = "spread";
    inline constexpr const char* reg      = "register";
    inline constexpr const char* change   = "change";
    inline constexpr const char* rhythm   = "rhythm";
    inline constexpr const char* sound    = "sound";
    inline constexpr const char* color    = "color";
    inline constexpr const char* rich     = "rich";
    inline constexpr const char* humanize = "humanize";
    inline constexpr const char* swing    = "swing";
    inline constexpr const char* volume   = "volume";
    inline constexpr const char* live     = "live";
    inline constexpr const char* midi     = "midi";
    inline constexpr const char* sync     = "sync";
    inline constexpr const char* bpm      = "bpm";

    // los que no cambian los acordes (no hace falta volver a calcular la armonía)
    inline bool isPlaybackOnly (const juce::String& id)
    {
        return id == volume || id == sound || id == live || id == midi;
    }
    // los que no son del arreglo (no los guarda un preset)
    inline bool isGlobal (const juce::String& id)
    {
        return id == live || id == midi || id == sync || id == bpm || id == volume || id == mode;
    }
}

inline constexpr int numSingModes = 5;     // MELODÍA, NOTA ALTA, BAJO, ACORDE, CAPAS
inline constexpr int numRhythms = 6;    // SOSTENIDO, TU VOZ, GÉNERO, ARPEGIO, RASGUEO, STABS
inline constexpr int numSounds = 6;     // PIANO, E. PIANO, PAD, CUERDAS, ÓRGANO, PLUCK
inline constexpr int numSpreads = 3;    // CERRADA, ABIERTA, AMPLIA
inline constexpr int maxLayers = 4;

juce::String singModeName (int mode);
juce::String rhythmName (int rhythm);
juce::String soundName (int sound);
juce::String spreadName (int spread);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace hum
