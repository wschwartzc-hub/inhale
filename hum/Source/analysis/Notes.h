#pragma once

#include "Pitch.h"
#include "theory/Theory.h"

// De la curva de altura a notas: afinación general, segmentación que ignora el vibrato y las entradas desde
// abajo, separación de notas repetidas por la energía, y tonalidad.
namespace hum
{
struct SungNote
{
    double start = 0, end = 0;     // segundos desde el inicio de la toma
    int midi = 60;                 // nota, ya corregida la afinación general
    float cents = 0;               // desviación media respecto a esa nota
    float confidence = 1;          // 0..1 (baja = se dibuja punteada)
    float velocity = 0.8f;         // 0..1, de la energía
    int layer = 0;                 // capa (modo CAPAS)

    double length() const { return end - start; }
};

struct NoteOptions
{
    double minNote = 0.07;         // nota más corta (s)
    float changePenalty = 2.6f;    // cuánto cuesta cambiar de nota (más = menos notas)
    double maxScoop = 0.14;        // entrada desde abajo o desde arriba que se absorbe en la nota siguiente (s)
    bool splitRepeats = true;      // separa la misma nota cantada dos veces (por la energía)
};

struct Transcription
{
    std::vector<SungNote> notes;
    float tuningCents = 0;         // afinación general que se corrigió (+ = cantaste alto)
};

Transcription transcribe (const PitchTrack&, const NoteOptions& = {});

// ---------------------------------------------------------------------------------------------- tonalidad
struct KeyGuess
{
    Key key;
    float score = 0;               // correlación con el perfil (−1..1, más sesgos)
};

struct KeyResult
{
    Key key;
    float confidence = 0;          // 0..1
    std::vector<KeyGuess> ranking; // de mejor a peor (las 72 tonalidades)
};

// minorPrior: 0..1 (el del género). allowModes: también dórico, mixolidio, frigio y lidio.
KeyResult findKey (const std::vector<SungNote>&, float minorPrior = 0.5f, bool allowModes = true);
} // namespace hum
