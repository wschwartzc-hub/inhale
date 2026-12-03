#pragma once

#include <array>

// Catálogo de efectos de EXHALE: 9 familias x 8 efectos. Nombres cortos para la serigrafía (ES / EN),
// qué hace cada una de las 4 perillas del efecto y una línea de descripción.
namespace exhale
{
struct Text
{
    const char* es = nullptr;
    const char* en = nullptr;
    bool empty() const { return es == nullptr; }
};

// envío: el efecto se suma a la voz y deja cola. inserción: cambia la voz misma (siempre CON VOZ).
enum class Kind { send, insert };

struct Effect
{
    Text name;
    Kind kind;
    std::array<Text, 4> knobs;
    Text desc;
};

struct Family
{
    Text name;
    Text blurb;
    std::array<Effect, 8> fx;
};

inline constexpr int numFamilies = 9;
const std::array<Family, numFamilies>& catalog();
} // namespace exhale
