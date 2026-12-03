#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace inhale
{
// Idioma de la interfaz. Es global (todas las ventanas del plugin cambian juntas)
// y se recuerda en la configuración del usuario.
enum class Lang { es = 0, en = 1 };

Lang lang();
void setLang (Lang newLang);
int  langVersion();                      // cambia cada vez que cambia el idioma
inline bool english() { return lang() == Lang::en; }

// Texto en el idioma actual (las dos versiones en UTF-8).
juce::String T (const char* es, const char* en);

// Mayúsculas que también sirven para las vocales con acento y la ñ (toUpperCase depende del locale).
juce::String upper (const juce::String&);

// Archivo de configuración del usuario (idioma, tamaño de ventana...).
juce::PropertiesFile::Options appSettings();
} // namespace inhale
