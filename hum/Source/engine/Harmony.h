#pragma once

#include "analysis/Notes.h"
#include "genres/Genre.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <map>
#include <optional>

// Motor de armonía de HUM: de las notas cantadas a una progresión de acordes del género, con 3 opciones por
// tramo, la biblioteca ordenada por encaje, las voces enlazadas y el ritmo. Todo en tiempos de pulso (beats).
namespace hum
{
enum class SingMode { melody = 0, top, bass, chord, layers };

// Compases del DAW.
struct Grid
{
    double bpm = 120.0;
    int beatsPerBar = 4;
    double startBeat = 0.0;        // pulso del DAW en el que empieza la toma (0 si no se sabe)

    double beatOf (double sec) const   { return startBeat + sec * bpm / 60.0; }
    double secOf (double beat) const   { return (beat - startBeat) * 60.0 / bpm; }
};

// Valores de los controles que usa el motor.
struct Settings
{
    int genre = 0;
    SingMode mode = SingMode::melody;
    std::optional<Key> fixedKey;   // FIJAR / elegida a mano; si no, la detectada
    float color = 0.5f;            // 0 oscuro … 1 luminoso
    float richness = 0.4f;         // 0 tríadas … 1 oncenas / trecenas
    float humanize = 0.3f;
    float swing = 0.0f;
    int voices = 4;                // 2..5
    int spread = 1;                // 0 cerrada, 1 abierta, 2 amplia
    int octave = 0;                // −2..+2
    int change = 1;                // 0 = 2 compases, 1 = 1, 2 = 1/2, 3 = 1/4
    int rhythm = 0;                // 0 sostenido, 1 tu voz, 2 género, 3 arpegio, 4 rasgueo, 5 stabs
    int groove = 0;                // cuál de los ritmos del género
};

// ---------------------------------------------------------------------------------------------- color y riqueza
enum class Family { major, dominant, minor, minMaj, halfDim, dim7, sus, aug, power };

struct Ladder
{
    Family family = Family::major;
    int level = 0;                 // 0 tríada … 3 oncena / trecena
};

Ladder ladderOf (const Chord&, Key);
// Pone el acorde en la riqueza pedida (nivel 0..3), con la variante que pide el color (0..1).
Chord atLevel (const Chord&, Key, int level, float color);
// Todas las variantes del mismo acorde en un nivel (para buscar la que contiene una nota).
std::vector<Chord> variantsAt (const Chord&, Key, int level);
// Nivel que corresponde a un acorde escrito en el género (native) con la perilla RIQUEZA en knob.
int levelFor (int native, float knob, float genreDefault);
// Qué tan "de color" es un acorde en la tonalidad: riqueza, fuera de la escala, inversión, alteraciones.
float colorfulness (const Chord&, Key);
float brightnessOf (const Chord&);

// ---------------------------------------------------------------------------------------------- tramos y opciones
struct SlotNote
{
    int midi = 60;
    double start = 0, end = 0;     // pulsos absolutos
    float weight = 1;              // peso en el tramo (duración, tiempo fuerte, seguridad)
    int layer = 0;
    bool anchor = false;           // nota que manda (arriba, bajo o el tarareo del modo ACORDE)
};

struct Slot
{
    double start = 0, end = 0;     // pulsos absolutos
    std::vector<SlotNote> notes;
    int anchor = -1;               // nota MIDI que manda (-1 = ninguna)
    float evidence = 0;            // cuánto se cantó (suma de pesos)
};

enum class OptionKind { safe = 0, color, bold };

struct ChordOption
{
    Chord chord;
    float fit = 0;                 // 0..1 encaje con lo cantado
    int percent = 0;               // para mostrar
    OptionKind kind = OptionKind::safe;
};

struct LibraryMatch
{
    const Progression* progression = nullptr;   // nullptr = de MÍAS
    int favourite = -1;                          // índice en las favoritas
    std::vector<Chord> chords;                   // en la tonalidad, ya con color y riqueza
    int percent = 0;
    int hits = 3;
    int tag = 0;
    bool minor = false;
};

// Una progresión guardada por el usuario (MÍAS).
struct Favourite
{
    bool minor = false;
    std::vector<Chord> chords;     // en tónica 0
    int genre = 0;
};

// Evento de nota para tocar o exportar.
struct NoteEvent
{
    enum Track { chords = 0, bass, melody };
    int track = chords;
    int midi = 60;
    double start = 0, end = 0;     // pulsos absolutos
    float velocity = 0.8f;
};

// ---------------------------------------------------------------------------------------------- motor
class Harmonizer
{
public:
    // Notas cantadas (todas las capas) en segundos de la toma, y los compases.
    void setNotes (std::vector<SungNote>, const Grid&);
    void setSettings (const Settings&);
    const Settings& settings() const             { return set; }
    const Grid& grid() const                     { return grd; }

    // Vuelve a calcular todo (tramos, tonalidad, acordes, opciones, biblioteca, voces).
    void solve();

    // ------------------------------------------------------------------ resultado
    Key key() const                              { return curKey; }
    const KeyResult& detectedKey() const         { return detected; }
    int numSlots() const                         { return (int) slots.size(); }
    const Slot& slot (int i) const               { return slots[(size_t) i]; }
    const Chord& chordAt (int i) const           { return chosenChords[(size_t) i]; }
    const std::array<ChordOption, 3>& optionsAt (int i) const { return options[(size_t) i]; }
    bool isLocked (int i) const                  { return locks[(size_t) i].has_value(); }
    bool isUserChoice (int i) const              { return picks[(size_t) i].has_value(); }
    const std::vector<int>& voicingAt (int i) const { return voicings[(size_t) i]; }
    int bassAt (int i) const                     { return basses[(size_t) i]; }
    const std::vector<LibraryMatch>& library() const { return lib; }
    int libraryFits() const;                      // cuántas encajan (≥ 70 %)
    const std::vector<SungNote>& sungNotes() const { return notes; }
    double firstBeat() const;                     // inicio del primer tramo
    double lastBeat() const;                      // fin del último tramo

    // Por qué funciona el acorde del tramo, en una línea.
    juce::String explain (int slot, bool english) const;

    // ------------------------------------------------------------------ acciones (después llamar a solve())
    void choose (int slot, const Chord&);         // el usuario elige un acorde (los vecinos se reajustan)
    void lock (int slot, bool shouldLock);        // FIJAR: no cambia aunque cambies género, color o la toma
    void clearChoices();                          // olvida lo elegido (no lo fijado)
    void applyLibrary (int index);                // pone una progresión de la biblioteca sobre los tramos
    void moreLikeThis (int slot);                 // las siguientes propuestas se inclinan a este color
    void clearStyle()                            { style.reset(); }
    bool surprise (int slot, juce::Random&);      // otro acorde que también encaje

    void setFavourites (std::vector<Favourite> f) { favourites = std::move (f); }
    const std::vector<Favourite>& getFavourites() const { return favourites; }
    Favourite favouriteFromCurrent() const;       // la progresión actual, para MÍAS

    // Lo elegido y lo fijado, por pulso de inicio del tramo (para guardarlo con el proyecto).
    const std::map<double, Chord>& pickedChoices() const { return pickedAt; }
    const std::map<double, Chord>& lockedChoices() const { return lockedAt; }
    void restoreChoices (std::map<double, Chord> picked, std::map<double, Chord> locked)
    {
        pickedAt = std::move (picked);
        lockedAt = std::move (locked);
    }

    // ------------------------------------------------------------------ ritmo y MIDI
    std::vector<NoteEvent> performance() const;   // acordes, bajo y melodía con el ritmo elegido

private:
    struct Candidate
    {
        Chord chord;
        float prior = 0.1f;        // peso del género / de la escala
        int vocab = -1;            // índice en el vocabulario del género (para las transiciones)
        float fit = 0.5f;
        float local = 0;
    };
    struct Style { int level; float colorful; float bright; };

    void buildSlots();
    void pickKey();
    std::vector<Candidate> candidatesFor (int slotIndex) const;
    float fitOf (const Chord&, const Slot&) const;
    float transition (const Candidate& a, const Candidate& b) const;
    Chord finish (const Chord& raw, const Slot&, int native) const;   // riqueza + color + nota del tramo
    void viterbi();
    void rankLibrary();
    void voice();

    std::vector<SungNote> notes;
    Grid grd;
    Settings set;
    KeyResult detected;
    Key curKey;

    std::vector<Slot> slots;
    std::vector<std::vector<Candidate>> cands;
    std::vector<Chord> chosenChords;
    std::vector<std::array<ChordOption, 3>> options;
    std::vector<std::optional<Chord>> picks, locks;
    std::map<double, Chord> pickedAt, lockedAt;       // por pulso de inicio del tramo (sobreviven a otra toma)
    std::vector<std::vector<int>> voicings;
    std::vector<int> basses;
    std::vector<LibraryMatch> lib;
    std::vector<Favourite> favourites;
    std::optional<Style> style;
};

// ---------------------------------------------------------------------------------------------- MIDI
// Archivo MIDI (formato 1) con las pistas pedidas, empezando en el compás del primer tramo.
juce::MemoryBlock writeMidi (const std::vector<NoteEvent>&, const std::vector<int>& tracks, double bpm, int beatsPerBar,
                             double fromBeat, const juce::String& name);
} // namespace hum
