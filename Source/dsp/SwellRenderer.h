#pragma once

#include "Take.h"
#include "Patterns.h"
#include "../Params.h"

namespace inhale
{
// Todo lo que define cómo suena el swell.
struct SwellSettings
{
    int mode = modeClassic, pattern = patSmooth, space = spaceWide, lengthIndex = 4;
    float size = 5.0f, tone = 5.5f, rate = 5.0f, width = 7.0f;
    juce::uint16 userL = 0, userR = 0;
    juce::uint32 randomSeed = 1;
    bool stutter = false;
    int slice = 2, pitch = 0, source = srcWord;
    float roll = 5.0f, gate = 5.0f;
    double bpm = 120.0;

    double lengthSeconds() const     { return lengthBars (lengthIndex) * 4.0 * 60.0 / bpm; }
    double stepSeconds() const       { return 60.0 / bpm / 4.0; }
    double lengthSteps() const       { return lengthBars (lengthIndex) * 16.0; }
    RhythmSettings rhythm() const;
    bool operator== (const SwellSettings&) const = default;
};

// El swell ya hecho: termina exactamente donde empieza la palabra.
struct Swell
{
    juce::AudioBuffer<float> audio;   // 2 canales
    std::vector<Hit> hits;            // golpes usados (para dibujar)
    double sampleRate = 48000.0;
    double stepSamples = 0.0;
    int wordIndex = -1;
    juce::int64 onset = 0;            // inicio de la palabra dentro de la toma
};

Swell renderSwell (const Take& take, int wordIndex, const SwellSettings&);
} // namespace inhale
