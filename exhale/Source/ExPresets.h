#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace exhale
{
// Un preset de fábrica: un efecto con sus ajustes. Lo que no aparece toma el valor por defecto del efecto
// (perillas) o del tipo de efecto (ENTRADA, SALIDA, DUCK, MEZCLA).
struct FactoryPreset
{
    const char* name;
    int family, effect;
    std::vector<std::pair<const char*, float>> values;   // id de parámetro → valor (las listas por índice)
};

const std::vector<FactoryPreset>& factoryPresets();
} // namespace exhale
