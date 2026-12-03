#include "I18n.h"
#include <atomic>

namespace inhale
{
// Cada plugin guarda su configuración en su carpeta (EXHALE define ECO_APP_NAME en su CMake).
#ifndef ECO_APP_NAME
 #define ECO_APP_NAME "INHALE"
#endif

juce::PropertiesFile::Options appSettings()
{
    juce::PropertiesFile::Options o;
    o.applicationName     = ECO_APP_NAME;
    o.filenameSuffix      = ".settings";
    o.folderName          = "ECO Audio/" ECO_APP_NAME;
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat       = juce::PropertiesFile::storeAsXML;
    o.processLock         = nullptr;
    return o;
}

namespace
{
    std::atomic<int> current { -1 };
    std::atomic<int> version { 0 };

    int loadInitial()
    {
       #if INHALE_TESTS
        return 1;   // las pruebas usan inglés salvo que pidan otra cosa
       #else
        juce::PropertiesFile props (appSettings());
        const auto saved = props.getValue ("language");
        if (saved == "es") return 0;
        if (saved == "en") return 1;

        // primera vez: el idioma del sistema (español → español, cualquier otro → inglés)
        const auto sys = juce::SystemStats::getUserLanguage() + juce::SystemStats::getDisplayLanguage();
        return sys.startsWithIgnoreCase ("es") ? 0 : 1;
       #endif
    }
}

Lang lang()
{
    int v = current.load();
    if (v < 0)
    {
        v = loadInitial();
        current.store (v);
    }
    return v == 1 ? Lang::en : Lang::es;
}

void setLang (Lang l)
{
    if (lang() == l) return;
    current.store (l == Lang::en ? 1 : 0);
    ++version;

   #if ! INHALE_TESTS
    juce::PropertiesFile props (appSettings());
    props.setValue ("language", l == Lang::en ? "en" : "es");
    props.saveIfNeeded();
   #endif
}

int langVersion() { return version.load(); }

juce::String T (const char* es, const char* en)
{
    return juce::String::fromUTF8 (english() ? en : es);
}

juce::String upper (const juce::String& s)
{
    juce::String out;
    out.preallocateBytes (s.getNumBytesAsUTF8() + 4);
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
    {
        auto c = p.getAndAdvance();
        if (c >= 'a' && c <= 'z')                       c -= 32;
        else if (c >= 0xe0 && c <= 0xfe && c != 0xf7)   c -= 32;    // à..þ (latín 1)
        else if (c > 127)                               c = juce::CharacterFunctions::toUpperCase (c);
        out += c;
    }
    return out;
}
} // namespace inhale
