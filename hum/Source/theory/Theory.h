#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <optional>
#include <vector>

// Teoría musical de HUM: notas, tonalidades, calidades de acorde, cifrado y números romanos.
// Todo trabaja con clases de altura (pc = 0..11, DO = 0) salvo donde dice MIDI.
namespace hum
{
inline int pcOf (int n)                      { return ((n % 12) + 12) % 12; }

// ---------------------------------------------------------------------------------------------- notas
// Nombre de una clase de altura. Español: DO, RE, MI… (con # o b); inglés: C, D, E…
juce::String noteName (int pc, bool english, bool flats);
juce::String noteNameOct (int midi, bool english, bool flats);    // "LA4" / "A4"
juce::String letterName (int pc, bool flats);                      // cifrado americano: "A", "Bb", "F#"

// ---------------------------------------------------------------------------------------------- modos
enum class Mode { major = 0, minor, dorian, mixolydian, phrygian, lydian };
inline constexpr int numModes = 6;
const std::array<int, 7>& scaleOf (Mode);         // intervalos desde la tónica
bool minorLike (Mode);                             // tercera menor sobre la tónica
juce::String modeName (Mode, bool english);         // "MENOR" / "MINOR"

struct Key
{
    int tonic = 9;
    Mode mode = Mode::minor;
    bool operator== (const Key& o) const { return tonic == o.tonic && mode == o.mode; }
    bool operator!= (const Key& o) const { return ! (*this == o); }
};
juce::String keyName (Key, bool english);           // "LA MENOR" / "A MINOR"
bool flatsFor (Key);                                // ¿se escribe con bemoles? (FA, SIb, REm, SOLm…)
bool inScale (Key, int pc);
int degreeOf (Key, int pc);                         // 0..6 si está en la escala, -1 si no

// ---------------------------------------------------------------------------------------------- acordes
struct Quality
{
    const char* id;            // identificador estable (no cambiarlo: lo usan los presets y las pruebas)
    const char* suffix;        // lo que va después de la letra en el cifrado: "", "m", "maj7", "m9"…
    std::vector<int> iv;       // intervalos desde la fundamental (0 primero; 14 = 9ª, 17 = 11ª, 21 = 13ª)
    int richness;              // 0 tríada / sus / quinta, 1 sexta / séptima / add9, 2 novena, 3 oncena / trecena
    float brightness;          // 0 oscuro … 1 luminoso
    bool minor3, hasThird;     // tercera menor / tiene tercera
    int seventh;               // 0 sin séptima, 10 séptima menor, 11 séptima mayor, 9 séptima disminuida
    const char* es;            // "MENOR 9"
    const char* en;            // "MINOR 9"
};
const std::vector<Quality>& qualities();
int qualityIndex (const juce::String& id);          // -1 si no existe
const Quality& quality (int index);

struct Chord
{
    int root = 0;              // 0..11
    int quality = 0;           // índice en qualities()
    int bass = -1;             // clase de altura del bajo cuando no es la fundamental (-1 = fundamental)

    bool valid() const        { return quality >= 0 && quality < (int) qualities().size(); }
    int bassPc() const        { return bass >= 0 ? bass : root; }
    std::vector<int> pcs() const;               // clases de altura, la fundamental primero, sin repetir
    bool contains (int pc) const;
    bool operator== (const Chord& o) const    { return root == o.root && quality == o.quality && bassPc() == o.bassPc(); }
    bool operator!= (const Chord& o) const    { return ! (*this == o); }
};

juce::String chordSymbol (const Chord&, bool flats);                  // "Am9", "Fmaj7", "G/B"
juce::String chordLongName (const Chord&, bool english, bool flats);  // "LA MENOR 9" / "A MINOR 9"

// Igual, pero cada nota se escribe según su función en la tonalidad (bVII en DO mayor = Bb, no A#).
bool flatsForPc (Key, int pc);
juce::String chordSymbolIn (const Chord&, Key);
juce::String chordLongNameIn (const Chord&, Key, bool english);

// Qué papel tiene una nota dentro del acorde: 0 fundamental, 3 tercera, 5 quinta, 7 séptima, 9, 11, 13,
// 6 sexta, 2 / 4 en los sus; -1 si no está.
int roleOf (const Chord&, int pc);
juce::String roleName (int role, bool english);                        // "3ª" / "3RD"

// Cómo suena una nota cantada sobre un acorde: es del acorde, es una tensión que suena bien (9ª, 6ª, 11ª en menor,
// 7ª), es de paso, o hay que evitarla (un semitono encima de una nota del acorde, o el tritono de la fundamental).
enum class NoteFit { chordTone, tension, passing, avoid };
NoteFit noteFitIn (const Chord&, int pc);

// ---------------------------------------------------------------------------------------------- romanos
// Grados relativos a la escala del modo (en LA menor: i = LAm, III = DO, VI = FA, VII = SOL, V = MI mayor).
// Gramática (la usan los datos de los géneros):
//   [b|#] NUMERAL [SUFIJO] [/3 | /5 | /7 | /[b|#]NUMERAL]
//   NUMERAL: I II III IV V VI VII (mayúsculas = familia mayor, minúsculas = familia menor)
//   SUFIJO, mayúsculas: "" 7 maj7 6 9 maj9 add9 69 11 13 maj13 maj7#11 maj9#11 7#11 sus2 sus4 7sus4 9sus4
//                       7b9 7#9 7b13 + +7 5
//   SUFIJO, minúsculas: "" 7 9 11 13 6 69 add9 maj7 o o7 h7 (h7 = semidisminuido, también m7b5) sus2 sus4 5
//   Bajo: /3 /5 /7 = inversión (3ª, 5ª o 7ª del acorde en el bajo); /V, /bVII… = otra nota de la escala.
struct Roman
{
    int degree = 0;            // 0..6
    int accidental = 0;        // -1 bemol, +1 sostenido
    int quality = 0;
    int inversion = 0;         // 0, 1 (3ª), 2 (5ª), 3 (7ª)
    int bassDegree = -1;       // grado del bajo si es otra nota (-1 = no)
    int bassAccidental = 0;
};

std::optional<Roman> parseRoman (const juce::String& token, juce::String* error = nullptr);
Chord toChord (const Roman&, Key);
juce::String romanOf (const Chord&, Key);            // para mostrar: "VI maj7", "i9", "bVII", "V/3"
} // namespace hum
