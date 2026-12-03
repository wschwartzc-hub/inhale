#pragma once

#include "theory/Theory.h"
#include <vector>

// Datos de los géneros de HUM: qué acordes usa cada uno, sus progresiones ganadoras, sus ritmos y cómo se
// colocan las voces. Los datos (genres/data/*.cpp) están escritos por nosotros, en números romanos, y se
// comprueban con HumGenreCheck (ver tests/GenreCheck.cpp).
namespace hum
{
// ---------------------------------------------------------------------------------------------- datos escritos
// Una progresión de la biblioteca.
//   mode:   'M' = relativa a la escala mayor de la tónica, 'm' = relativa a la menor natural.
//   chords: números romanos separados por espacios (gramática en Theory.h); cada uno dura una unidad de
//           CAMBIO (normalmente un compás). Para alargar un acorde se repite: "i i VI VII".
//           Entre 2 y 8 acordes.
//   tag:    carácter, uno de los ids de tagIds() ("hit", "epic", "dark"…).
//   hits:   cuánto se usa en éxitos del género, 1 (poco) … 5 (en todas partes).
struct ProgDef
{
    char mode;
    const char* chords;
    const char* tag;
    int hits;
};

// Un ritmo del género (lo usa RITMO = GÉNERO). 16 pasos = 1 compás de semicorcheas, 32 = 2 compases.
//   chords: X golpe fuerte, x golpe, - sigue sonando, . silencio.
//   bass:   R fundamental, F quinta, O fundamental una octava arriba, 3 tercera, 7 séptima,
//           A nota de paso (un semitono hacia el bajo del acorde siguiente), N bajo del acorde siguiente
//           (anticipación, como el tumbao: queda ligada sobre la barra si el ritmo empieza con '-'), - sigue,
//           . silencio. A y N miran al acorde siguiente solo en el último compás antes del cambio.
struct GrooveDef
{
    const char* chords;
    const char* bass;
};

struct GenreDef
{
    const char* id;                 // estable: lo guardan los presets ("pop", "reggaeton"…)
    const char* es;                 // nombre en la interfaz (UTF-8)
    const char* en;

    float minor;                    // 0..1: con qué frecuencia el género está en menor (desempata el tono)

    // Acordes que usa el género con su peso 1..10, en romanos: "I:10 V:9 vi:9 IV:10 IVmaj7:4".
    // vocabMajor es relativo a la escala mayor; vocabMinor a la menor natural.
    const char* vocabMajor;
    const char* vocabMinor;

    std::vector<ProgDef> progressions;
    std::vector<GrooveDef> grooves;

    // Valores iniciales de los controles al elegir el género.
    float color;                    // 0 oscuro … 1 luminoso
    float richness;                 // 0 tríadas … 1 oncenas / trecenas
    float humanize;                 // 0..1
    float swing;                    // 0..1
    int voices;                     // 2..5
    int spread;                     // 0 cerrada, 1 abierta, 2 amplia
    int center;                     // nota MIDI alrededor de la que se coloca el acorde (60 = DO central)
    int bassLow;                    // nota MIDI más grave del bajo (36 = DO1… el bajo va de bassLow a bassLow + 11)
    int change;                     // 0 = 2 compases por acorde, 1 = 1, 2 = 1/2, 3 = 1/4
    int rhythm;                     // 0 sostenido, 1 tu voz, 2 género, 3 arpegio, 4 rasgueo, 5 stabs
    int sound;                      // 0 piano, 1 e. piano, 2 pad, 3 cuerdas, 4 órgano, 5 pluck
    int bpmLow, bpmHigh;            // tempo típico (informativo)
};

// Carácter de una progresión.
struct TagInfo
{
    const char* id;
    const char* es;
    const char* en;
};
const std::vector<TagInfo>& tagIds();
int tagIndex (const juce::String& id);              // -1 si no existe

// ---------------------------------------------------------------------------------------------- forma de uso
struct WeightedChord
{
    Chord chord;                    // relativo a DO (tónica 0): se transporta sumando la tónica
    Roman roman;
    float weight;                   // 0..1
    bool fromLibrary = false;       // no está en el vocabulario: entró porque lo usa una progresión
};

struct Progression
{
    bool minor = false;
    std::vector<Roman> romans;
    std::vector<Chord> chords;      // en tónica 0 (DO mayor o DO menor): se transporta sumando la tónica
    int tag = 0;
    int hits = 3;
    int genre = 0;
};

struct Groove
{
    juce::String chords, bass;      // ya validados, 16 o 32 pasos
    int steps = 16;
};

// Género listo para el motor (se construye una vez a partir de GenreDef).
struct Genre
{
    const GenreDef* def = nullptr;
    int index = 0;
    std::vector<WeightedChord> vocab[2];         // [0] mayor, [1] menor; tónica 0
    std::vector<Progression> progressions;
    std::vector<Groove> grooves;

    // Transiciones aprendidas de las progresiones del género (y de su vocabulario): probabilidad de pasar de
    // un acorde a otro, con suavizado. Índices = posición en vocab[modo].
    std::vector<std::vector<float>> transition[2];
    int findVocab (bool minor, const Chord&) const;   // -1 si no está

    juce::String name (bool english) const;
};

int numGenres();
const Genre& genre (int index);
int genreIndex (const juce::String& id);             // -1 si no existe
int totalProgressions();

// Comprueba todos los datos. Devuelve una línea por problema (vacío = todo bien).
juce::StringArray validateGenres();
} // namespace hum
