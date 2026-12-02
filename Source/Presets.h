#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace inhale
{
// Un preset de fábrica: nombre y valores (en unidades del parámetro; las listas van por índice).
struct FactoryPreset
{
    const char* name;
    const char* descriptionEs;
    const char* descriptionEn;
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<FactoryPreset>& factoryPresets();
} // namespace inhale
