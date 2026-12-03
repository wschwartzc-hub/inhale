#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace hum
{
// Un preset de fábrica: un género con sus valores iniciales y algunos cambios. Lo que no aparece toma el valor del
// género (voces, disposición, cambio, ritmo, sonido, color, riqueza, humanizar, swing) o el de siempre (registro 0).
struct FactoryPreset
{
    const char* name;
    const char* genre;                                   // id del género ("pop", "reggaeton"…)
    std::vector<std::pair<const char*, float>> values;   // id de parámetro → valor (las listas por índice)
};

const std::vector<FactoryPreset>& factoryPresets();
} // namespace hum
