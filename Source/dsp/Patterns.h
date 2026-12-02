#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace inhale
{
// Un golpe del ritmo dentro del swell.
struct Hit
{
    double step = 0.0;   // posición en dieciseisavos desde el inicio del swell (puede ser fraccionaria)
    int lane = -1;       // -1 = centro / estéreo, 0 = izquierda, 1 = derecha
    float level = 1.0f;  // crece hacia la palabra
    int parent = 0;      // paso de 1/16 al que pertenece (las subdivisiones del ROLL comparten padre)
    int sub = 0, numSubs = 1;
};

struct RhythmSettings
{
    int pattern = 0;
    int space = 1;
    juce::uint16 userL = 0, userR = 0;   // patrón propio: un bit por paso, carril izquierdo / derecho
    juce::uint32 randomSeed = 1;
    double lengthSteps = 16.0;           // duración del swell en dieciseisavos
    bool stutter = false;
    float roll = 5.0f;                   // 0..10
};

// Posiciones del patrón dentro de un compás (en dieciseisavos, 0..16). Vacío = SMOOTH.
std::vector<double> patternSteps (int pattern, juce::uint16 userL, juce::uint16 userR, juce::uint32 seed);

// Golpes del swell: el patrón se alinea para que el compás termine justo en la palabra.
// Devuelve vacío si el patrón es SMOOTH y no hay stutter.
std::vector<Hit> computeHits (const RhythmSettings&);

// Cuántas subdivisiones mete el ROLL en el golpe que está a 'fromEnd' golpes de la palabra.
int rollDivisions (float roll, int fromEnd);

// Convierte el patrón actual en máscaras de pasos (para pasar a PROPIO al editar un paso).
void patternToMasks (const RhythmSettings&, juce::uint16& maskL, juce::uint16& maskR);
} // namespace inhale
