#pragma once

#include "fx/Effects.h"
#include "dsp/Take.h"
#include <memory>

// Render de EXHALE (fuera de tiempo real): cada región de la toma pasa por su efecto y se arma la pista
// completa (la voz con todas las regiones aplicadas).
namespace exhale
{
using fx::Buffer;

inline constexpr int maxRegions = 8;

// Los ajustes de una región (lo que muestran las perillas cuando la región está elegida)
struct RegionFx
{
    int family = 0, effect = 0;
    std::array<float, 4> k { 5.0f, 5.5f, 5.0f, 7.0f };
    int tail = 2;                  // COLA: índice de tailBars
    int pattern = 0, space = 1;
    bool withVoice = false;        // CON VOZ: el archivo de la región lleva la voz (solo envíos)
    float fadeIn = 1.5f, fadeOut = 3.0f, duck = 4.5f, mix = 7.5f;   // 0..10

    bool insert() const;
    bool sameSound (const RegionFx& o) const;   // todo menos withVoice (no cambia el render)
    bool operator== (const RegionFx& o) const   { return sameSound (o) && withVoice == o.withVoice; }
    bool operator!= (const RegionFx& o) const   { return ! (*this == o); }
};

struct Region
{
    juce::int64 start = 0, end = 0;   // muestras de la toma
    RegionFx fx;
    juce::uint32 seed = 1;            // para los efectos con azar
    juce::int64 length() const        { return end - start; }
};

// Lo que una región le hace a la pista: dentro de la región el seco se multiplica por dryGain (solo las
// inserciones) y después se suma 'add' (el efecto, o la voz procesada), que puede pasar del final.
struct RegionRender
{
    juce::int64 start = 0;            // muestra de la toma donde empieza
    int length = 0;                   // largo de la región
    bool insert = false;
    Buffer add;                       // 2 canales, >= length en las inserciones
    std::vector<float> dryGain;       // largo 'length' en las inserciones; vacío en los envíos
    double sampleRate = 48000.0;
    int tailEnd() const               { return add.getNumSamples(); }
};
using RegionRenderPtr = std::shared_ptr<const RegionRender>;

// Contexto del efecto para una región (mismo que usa el render)
fx::Context makeContext (const Region&, double sampleRate, double bpm);

RegionRender renderRegion (const inhale::Take&, const Region&, double bpm);

// La pista completa sin dar la vuelta: tan larga como la toma, o más si alguna cola pasa del final.
Buffer composeTrack (const inhale::Take&, const std::vector<RegionRenderPtr>&);
// Un tramo de esa pista (para ESCUCHAR): 'length' muestras desde 'from'.
Buffer composeRange (const inhale::Take&, const std::vector<RegionRenderPtr>&, juce::int64 from, int length);
// VUELTA: lo que pasa del final de la toma se suma al principio (como en un loop).
Buffer wrapTrack (const Buffer& linear, int takeLength);

// El archivo de una región: solo el efecto (envío sin CON VOZ) o la región con su efecto.
Buffer regionFile (const inhale::Take&, const RegionRender&, bool withVoice);

// Limitador de seguridad para los archivos (pico máximo ~ -0.3 dBFS, sin cambiar lo que está por debajo).
void safetyLimit (Buffer&, double sampleRate, float ceiling = 0.966f);
} // namespace exhale
