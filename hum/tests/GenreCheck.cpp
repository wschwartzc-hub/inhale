// Comprobación de la teoría y de la biblioteca de géneros de HUM.
//   HumGenreCheck                 todo (sale con error si algo falla)
//   HumGenreCheck --genre pop     solo un género (sin el mínimo de 1000 de toda la biblioteca)
//   HumGenreCheck --dump pop A    lista el vocabulario y las progresiones de un género con tónica LA
#include "theory/Theory.h"
#include "genres/Genre.h"
#include <iostream>

using namespace hum;

namespace
{
int failures = 0;

void expect (bool ok, const juce::String& what)
{
    if (! ok)
    {
        ++failures;
        std::cout << "FALLA: " << what << "\n";
    }
}

juce::String sym (const char* roman, Key k)
{
    juce::String why;
    const auto r = parseRoman (roman, &why);
    if (! r) return "ERROR " + why;
    return chordSymbolIn (toChord (*r, k), k);
}

void theoryTests()
{
    const Key aMinor { 9, Mode::minor }, cMajor { 0, Mode::major }, fMajor { 5, Mode::major }, eMinor { 4, Mode::minor };
    struct Case { const char* roman; Key key; const char* expected; };
    const Case cases[] = {
        { "i", aMinor, "Am" },            { "VI", aMinor, "F" },            { "III", aMinor, "C" },
        { "VII", aMinor, "G" },           { "V", aMinor, "E" },             { "V7", aMinor, "E7" },
        { "i9", aMinor, "Am9" },          { "VImaj7", aMinor, "Fmaj7" },    { "iv7", aMinor, "Dm7" },
        { "iih7", aMinor, "Bm7b5" },      { "#viio7", aMinor, "G#dim7" },   { "bII", aMinor, "Bb" },
        { "I", cMajor, "C" },             { "V/3", cMajor, "G/B" },         { "IV/V", cMajor, "F/G" },
        { "bVII", cMajor, "Bb" },         { "bVI", cMajor, "Ab" },          { "bIII", cMajor, "Eb" },
        { "#ivh7", cMajor, "F#m7b5" },    { "II7", cMajor, "D7" },          { "iii7", cMajor, "Em7" },
        { "I6/9", cMajor, "C6/9" },       { "I69", cMajor, "C6/9" },        { "Imaj7/3", cMajor, "Cmaj7/E" },
        { "V7/7", cMajor, "G7/F" },       { "V13", cMajor, "G13" },         { "ii11", cMajor, "Dm11" },
        { "IVmaj9#11", cMajor, "Fmaj9#11" }, { "V7b9", cMajor, "G7b9" },    { "Vsus4", cMajor, "Gsus4" },
        { "V7sus4", cMajor, "G7sus4" },   { "I5", cMajor, "C5" },           { "V+", cMajor, "Gaug" },
        { "iv", cMajor, "Fm" },           { "ivmaj7", cMajor, "Fm(maj7)" }, { "viio", cMajor, "Bdim" },
        { "I", fMajor, "F" },             { "IV", fMajor, "Bb" },           { "vi", eMinor, "Cm" },
        { "VI", eMinor, "C" },            { "ii", eMinor, "F#m" },          { "I/5", cMajor, "C/G" },
        { "#io7", cMajor, "C#dim7" },     { "#ivo7", cMajor, "F#dim7" },    { "bII7", aMinor, "Bb7" },
    };
    for (auto& c : cases)
        expect (sym (c.roman, c.key) == c.expected,
                juce::String (c.roman) + " en " + keyName (c.key, true) + " = " + sym (c.roman, c.key) + " (esperado " + c.expected + ")");

    // Lo que no es válido se rechaza
    for (auto bad : { "", "X", "IIII", "Iq", "vmaj9", "I/9", "Isus2/3", "Vx", "iV" })
        expect (! parseRoman (bad).has_value(), juce::String ("acepta '") + bad + "'");

    // romanOf vuelve al número romano
    struct Back { const char* roman; Key key; const char* shown; };
    const Back back[] = {
        { "i9", aMinor, "i9" }, { "VImaj7", aMinor, "VI maj7" }, { "bVII", cMajor, "bVII" }, { "V/3", cMajor, "V/3" },
        { "IV/V", cMajor, "IV/V" }, { "#io7", cMajor, "#i\xc2\xb0" "7" }, { "#viio7", aMinor, "#vii\xc2\xb0" "7" }, { "V7", aMinor, "V7" }, { "iih7", aMinor, "ii\xc3\xb8" "7" },
    };
    for (auto& b : back)
    {
        const auto r = parseRoman (b.roman);
        const auto shown = r ? romanOf (toChord (*r, b.key), b.key) : juce::String ("ERROR");
        expect (shown == juce::String::fromUTF8 (b.shown), juce::String (b.roman) + " se muestra como " + shown);
    }

    // Nombres y papeles
    expect (keyName (aMinor, false) == "LA MENOR", "nombre de LA MENOR");
    expect (keyName ({ 10, Mode::major }, true) == "Bb MAJOR", "nombre de Bb MAJOR");
    expect (noteName (10, false, true) == "SIb", "SIb");
    const Chord am9 { 9, qualityIndex ("min9"), -1 };
    expect (roleOf (am9, 11) == 9 && roleOf (am9, 0) == 3 && roleOf (am9, 4) == 5 && roleOf (am9, 7) == 7 && roleOf (am9, 9) == 0,
            "papeles de Am9");
    expect (roleOf (am9, 2) == -1, "RE no está en Am9");
    for (auto& q : qualities())
    {
        expect (q.iv.size() >= 2 && q.iv[0] == 0, juce::String ("intervalos de ") + q.id);
        expect (qualityIndex (q.id) >= 0, juce::String ("id de ") + q.id);
    }
}

void dump (const juce::String& id, const juce::String& tonicName)
{
    const int gi = genreIndex (id);
    if (gi < 0) { std::cout << "no existe el genero " << id << "\n"; ++failures; return; }
    int tonic = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (letterName (pc, false) == tonicName || letterName (pc, true) == tonicName) tonic = pc;

    const auto& g = genre (gi);
    for (int m = 0; m < 2; ++m)
    {
        const Key key { tonic, m == 0 ? Mode::major : Mode::minor };
        std::cout << "\n== " << g.name (false) << " en " << keyName (key, false) << "\nvocabulario:";
        for (auto& v : g.vocab[m])
        {
            Chord c = v.chord;
            c.root = pcOf (c.root + tonic);
            if (c.bass >= 0) c.bass = pcOf (c.bass + tonic);
            std::cout << " " << chordSymbolIn (c, key) << "(" << juce::roundToInt (v.weight * 10) << ")";
        }
        std::cout << "\n";
        for (auto& p : g.progressions)
        {
            if (p.minor != (m == 1)) continue;
            juce::String romans, chords;
            for (size_t i = 0; i < p.chords.size(); ++i)
            {
                Chord c = p.chords[i];
                c.root = pcOf (c.root + tonic);
                if (c.bass >= 0) c.bass = pcOf (c.bass + tonic);
                romans << romanOf (c, key) << (i + 1 < p.chords.size() ? " - " : "");
                chords << chordSymbolIn (c, key) << (i + 1 < p.chords.size() ? " " : "");
            }
            std::cout << "  " << juce::String::repeatedString ("*", p.hits).paddedRight (' ', 6) << romans.paddedRight (' ', 44)
                      << chords.paddedRight (' ', 40) << tagIds()[(size_t) p.tag].es << "\n";
        }
    }
}
} // namespace

int main (int argc, char** argv)
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (juce::String::fromUTF8 (argv[i]));

    theoryTests();

    if (args[0] == "--dump")
    {
        dump (args[1], args[2].isNotEmpty() ? args[2] : juce::String ("C"));
        return failures == 0 ? 0 : 1;
    }

    const auto only = args[0] == "--genre" ? args[1] : juce::String();
    auto errors = validateGenres();
    for (auto& e : errors)
    {
        if (only.isNotEmpty() && ! e.startsWith (only + ":")) continue;
        expect (false, e);
    }

    std::cout << "\nBiblioteca:\n";
    for (int i = 0; i < numGenres(); ++i)
    {
        const auto& g = genre (i);
        if (only.isNotEmpty() && only != g.def->id) continue;
        int maj = 0, min = 0, outside = 0;
        for (auto& p : g.progressions) (p.minor ? min : maj)++;
        for (int m = 0; m < 2; ++m)
            for (auto& v : g.vocab[m])
                if (v.fromLibrary) ++outside;
        std::cout << "  " << g.name (true).paddedRight (' ', 12) << juce::String ((int) g.progressions.size()).paddedLeft (' ', 4)
                  << " progresiones (" << maj << " mayor, " << min << " menor), vocabulario " << g.vocab[0].size() << " + "
                  << g.vocab[1].size() << ", ritmos " << g.grooves.size()
                  << (outside > 0 ? ", " + juce::String (outside) + " acordes de la biblioteca fuera del vocabulario" : juce::String()) << "\n";
    }
    std::cout << "  total " << totalProgressions() << " progresiones\n\n";
    std::cout << (failures == 0 ? "OK\n" : juce::String (failures) + " fallas\n");
    return failures == 0 ? 0 : 1;
}
