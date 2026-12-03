#include "Theory.h"
#include <map>

namespace hum
{
namespace
{
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    const char* esSharp[] = { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
    const char* esFlat[]  = { "DO", "REb", "RE", "MIb", "MI", "FA", "SOLb", "SOL", "LAb", "LA", "SIb", "SI" };
    const char* enSharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* enFlat[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
}

// ---------------------------------------------------------------------------------------------- notas
juce::String noteName (int pc, bool english, bool flats)
{
    pc = pcOf (pc);
    return english ? (flats ? enFlat[pc] : enSharp[pc]) : (flats ? esFlat[pc] : esSharp[pc]);
}

juce::String noteNameOct (int midi, bool english, bool flats)
{
    return noteName (midi, english, flats) + juce::String (midi / 12 - 1);
}

juce::String letterName (int pc, bool flats)
{
    pc = pcOf (pc);
    return flats ? enFlat[pc] : enSharp[pc];
}

// ---------------------------------------------------------------------------------------------- modos
const std::array<int, 7>& scaleOf (Mode m)
{
    static const std::array<int, 7> s[numModes] = {
        { 0, 2, 4, 5, 7, 9, 11 },   // mayor
        { 0, 2, 3, 5, 7, 8, 10 },   // menor
        { 0, 2, 3, 5, 7, 9, 10 },   // dórico
        { 0, 2, 4, 5, 7, 9, 10 },   // mixolidio
        { 0, 1, 3, 5, 7, 8, 10 },   // frigio
        { 0, 2, 4, 6, 7, 9, 11 },   // lidio
    };
    return s[juce::jlimit (0, numModes - 1, (int) m)];
}

bool minorLike (Mode m)
{
    return m == Mode::minor || m == Mode::dorian || m == Mode::phrygian;
}

juce::String modeName (Mode m, bool english)
{
    static const char* es[] = { "MAYOR", "MENOR", "D\xc3\x93RICO", "MIXOLIDIO", "FRIGIO", "LIDIO" };
    static const char* en[] = { "MAJOR", "MINOR", "DORIAN", "MIXOLYDIAN", "PHRYGIAN", "LYDIAN" };
    const int i = juce::jlimit (0, numModes - 1, (int) m);
    return english ? juce::String (en[i]) : U (es[i]);
}

bool flatsFor (Key k)
{
    static const int toParent[numModes] = { 0, 3, 10, 5, 8, 7 };
    const int parent = pcOf (k.tonic + toParent[(int) k.mode]);
    return parent == 5 || parent == 10 || parent == 3 || parent == 8 || parent == 1;
}

juce::String keyName (Key k, bool english)
{
    return noteName (k.tonic, english, flatsFor (k)) + " " + modeName (k.mode, english);
}

int degreeOf (Key k, int pc)
{
    const int off = pcOf (pc - k.tonic);
    const auto& s = scaleOf (k.mode);
    for (int i = 0; i < 7; ++i)
        if (s[(size_t) i] == off) return i;
    return -1;
}

bool inScale (Key k, int pc) { return degreeOf (k, pc) >= 0; }

// ---------------------------------------------------------------------------------------------- calidades
const std::vector<Quality>& qualities()
{
    static const std::vector<Quality> q = {
        //  id          sufijo      intervalos                 rico brillo  m3     3ª    7ª  español                     inglés
        { "maj",      "",         { 0, 4, 7 },                 0, 0.65f, false, true,  0, "MAYOR",                    "MAJOR" },
        { "min",      "m",        { 0, 3, 7 },                 0, 0.30f, true,  true,  0, "MENOR",                    "MINOR" },
        { "dim",      "dim",      { 0, 3, 6 },                 0, 0.10f, true,  true,  0, "DISMINUIDO",               "DIMINISHED" },
        { "aug",      "aug",      { 0, 4, 8 },                 0, 0.50f, false, true,  0, "AUMENTADO",                "AUGMENTED" },
        { "sus2",     "sus2",     { 0, 2, 7 },                 0, 0.60f, false, false, 0, "SUS 2",                    "SUS 2" },
        { "sus4",     "sus4",     { 0, 5, 7 },                 0, 0.50f, false, false, 0, "SUS 4",                    "SUS 4" },
        { "power",    "5",        { 0, 7 },                    0, 0.45f, false, false, 0, "QUINTA",                   "POWER CHORD" },
        { "maj6",     "6",        { 0, 4, 7, 9 },              1, 0.70f, false, true,  0, "MAYOR 6",                  "MAJOR 6" },
        { "min6",     "m6",       { 0, 3, 7, 9 },              1, 0.35f, true,  true,  0, "MENOR 6",                  "MINOR 6" },
        { "dom7",     "7",        { 0, 4, 7, 10 },             1, 0.50f, false, true, 10, "SÉPTIMA",                  "DOMINANT 7" },
        { "maj7",     "maj7",     { 0, 4, 7, 11 },             1, 0.78f, false, true, 11, "MAYOR 7",                  "MAJOR 7" },
        { "min7",     "m7",       { 0, 3, 7, 10 },             1, 0.38f, true,  true, 10, "MENOR 7",                  "MINOR 7" },
        { "m7b5",     "m7b5",     { 0, 3, 6, 10 },             1, 0.15f, true,  true, 10, "SEMIDISMINUIDO",           "HALF-DIMINISHED" },
        { "dim7",     "dim7",     { 0, 3, 6, 9 },              1, 0.10f, true,  true,  9, "DISMINUIDO 7",             "DIMINISHED 7" },
        { "minMaj7",  "m(maj7)",  { 0, 3, 7, 11 },             1, 0.25f, true,  true, 11, "MENOR CON 7 MAYOR",        "MINOR-MAJOR 7" },
        { "add9",     "add9",     { 0, 4, 7, 14 },             1, 0.75f, false, true,  0, "MAYOR ADD 9",              "MAJOR ADD 9" },
        { "madd9",    "m(add9)",  { 0, 3, 7, 14 },             1, 0.40f, true,  true,  0, "MENOR ADD 9",              "MINOR ADD 9" },
        { "aug7",     "7#5",      { 0, 4, 8, 10 },             1, 0.40f, false, true, 10, "SÉPTIMA CON 5ª AUMENTADA", "7 SHARP 5" },
        { "dom7sus4", "7sus4",    { 0, 5, 7, 10 },             1, 0.55f, false, false, 10, "SÉPTIMA SUS 4",           "7 SUS 4" },
        { "dom9",     "9",        { 0, 4, 7, 10, 14 },         2, 0.55f, false, true, 10, "NOVENA",                   "DOMINANT 9" },
        { "maj9",     "maj9",     { 0, 4, 7, 11, 14 },         2, 0.85f, false, true, 11, "MAYOR 9",                  "MAJOR 9" },
        { "min9",     "m9",       { 0, 3, 7, 10, 14 },         2, 0.45f, true,  true, 10, "MENOR 9",                  "MINOR 9" },
        { "six9",     "6/9",      { 0, 4, 7, 9, 14 },          2, 0.80f, false, true,  0, "MAYOR 6/9",                "MAJOR 6/9" },
        { "m69",      "m6/9",     { 0, 3, 7, 9, 14 },          2, 0.45f, true,  true,  0, "MENOR 6/9",                "MINOR 6/9" },
        { "dom9sus4", "9sus4",    { 0, 5, 7, 10, 14 },         2, 0.60f, false, false, 10, "NOVENA SUS 4",            "9 SUS 4" },
        { "dom7b9",   "7b9",      { 0, 4, 7, 10, 13 },         2, 0.25f, false, true, 10, "SÉPTIMA CON 9ª MENOR",     "7 FLAT 9" },
        { "dom7s9",   "7#9",      { 0, 4, 7, 10, 15 },         2, 0.35f, false, true, 10, "SÉPTIMA CON 9ª AUMENTADA", "7 SHARP 9" },
        { "dom7b13",  "7b13",     { 0, 4, 7, 10, 20 },         2, 0.30f, false, true, 10, "SÉPTIMA CON 13ª MENOR",    "7 FLAT 13" },
        { "maj7s11",  "maj7#11",  { 0, 4, 7, 11, 18 },         2, 0.90f, false, true, 11, "MAYOR 7 CON 11ª AUMENTADA", "MAJOR 7 SHARP 11" },
        { "dom7s11",  "7#11",     { 0, 4, 7, 10, 18 },         2, 0.60f, false, true, 10, "SÉPTIMA CON 11ª AUMENTADA", "7 SHARP 11" },
        { "dom11",    "11",       { 0, 7, 10, 14, 17 },        3, 0.55f, false, false, 10, "ONCENA",                  "DOMINANT 11" },
        { "min11",    "m11",      { 0, 3, 7, 10, 14, 17 },     3, 0.50f, true,  true, 10, "MENOR 11",                 "MINOR 11" },
        { "dom13",    "13",       { 0, 4, 7, 10, 14, 21 },     3, 0.60f, false, true, 10, "TRECENA",                  "DOMINANT 13" },
        { "maj13",    "maj13",    { 0, 4, 7, 11, 14, 21 },     3, 0.88f, false, true, 11, "MAYOR 13",                 "MAJOR 13" },
        { "min13",    "m13",      { 0, 3, 7, 10, 14, 21 },     3, 0.48f, true,  true, 10, "MENOR 13",                 "MINOR 13" },
        { "maj9s11",  "maj9#11",  { 0, 4, 7, 11, 14, 18 },     3, 0.92f, false, true, 11, "MAYOR 9 CON 11ª AUMENTADA", "MAJOR 9 SHARP 11" },
    };
    return q;
}

int qualityIndex (const juce::String& id)
{
    const auto& q = qualities();
    for (size_t i = 0; i < q.size(); ++i)
        if (id == q[i].id) return (int) i;
    return -1;
}

const Quality& quality (int index)
{
    const auto& q = qualities();
    return q[(size_t) juce::jlimit (0, (int) q.size() - 1, index)];
}

// ---------------------------------------------------------------------------------------------- acordes
std::vector<int> Chord::pcs() const
{
    std::vector<int> out;
    for (int i : hum::quality (quality).iv)
    {
        const int p = pcOf (root + i);
        if (std::find (out.begin(), out.end(), p) == out.end()) out.push_back (p);
    }
    if (bass >= 0 && std::find (out.begin(), out.end(), pcOf (bass)) == out.end())
        out.push_back (pcOf (bass));
    return out;
}

bool Chord::contains (int pc) const
{
    const auto p = pcs();
    return std::find (p.begin(), p.end(), pcOf (pc)) != p.end();
}

juce::String chordSymbol (const Chord& c, bool flats)
{
    auto s = letterName (c.root, flats) + U (quality (c.quality).suffix);
    if (c.bass >= 0 && pcOf (c.bass) != pcOf (c.root))
        s << "/" << letterName (c.bass, flats);
    return s;
}

juce::String chordLongName (const Chord& c, bool english, bool flats)
{
    auto s = noteName (c.root, english, flats) + " " + U (english ? quality (c.quality).en : quality (c.quality).es);
    if (c.bass >= 0 && pcOf (c.bass) != pcOf (c.root))
        s << (english ? " OVER " : " CON BAJO EN ") << noteName (c.bass, english, flats);
    return s;
}

int roleOf (const Chord& c, int pc)
{
    for (int i : quality (c.quality).iv)
    {
        if (pcOf (c.root + i) != pcOf (pc)) continue;
        switch (i)
        {
            case 0:  return 0;
            case 2:  return 2;
            case 3: case 4: return 3;
            case 5:  return 4;
            case 6: case 7: case 8: return 5;
            case 9:  return quality (c.quality).seventh == 9 ? 7 : 6;
            case 10: case 11: return 7;
            case 13: case 14: case 15: return 9;
            case 17: case 18: return 11;
            case 20: case 21: return 13;
            default: return -1;
        }
    }
    return -1;
}

NoteFit noteFitIn (const Chord& c, int pc)
{
    pc = pcOf (pc);
    if (c.contains (pc)) return NoteFit::chordTone;
    const auto tones = c.pcs();
    for (int t : tones)
        if (pcOf (pc - t) == 1) return NoteFit::avoid;              // b9 sobre una nota del acorde
    auto has = [&] (int iv) { return c.contains (c.root + iv); };
    const int i = pcOf (pc - c.root);
    const bool minor = has (3) && ! has (4), major = has (4);
    if (i == 6 && has (7)) return NoteFit::avoid;                    // tritono contra una quinta justa
    switch (i)
    {
        case 2:  return NoteFit::tension;                            // 9ª
        case 9:  return NoteFit::tension;                            // 6ª / 13ª
        case 5:  return minor || ! major ? NoteFit::tension : NoteFit::passing;   // 11ª
        case 11: return major && ! has (10) ? NoteFit::tension : NoteFit::passing;
        case 10: return minor ? NoteFit::tension : NoteFit::passing;
        default: return NoteFit::passing;
    }
}

juce::String roleName (int role, bool english)
{
    if (role == 0) return english ? "ROOT" : "FUNDAMENTAL";
    if (role < 0)  return {};
    if (english)
    {
        const char* suf = role == 2 ? "ND" : role == 3 ? "RD" : "TH";
        return juce::String (role) + suf;
    }
    return juce::String (role) + U ("\xc2\xaa");
}

// ---------------------------------------------------------------------------------------------- romanos
namespace
{
    void spell (int off, Mode mode, int& degree, int& acc, bool leading = false);
}

bool flatsForPc (Key k, int pc)
{
    int degree = 0, acc = 0;
    spell (pcOf (pc - k.tonic), k.mode, degree, acc);
    return acc == 0 ? flatsFor (k) : acc < 0;
}

namespace
{
    bool rootFlats (const Chord& c, Key k)
    {
        const juce::String id (quality (c.quality).id);
        if (id != "dim" && id != "dim7") return flatsForPc (k, c.root);
        int degree = 0, acc = 0;
        spell (pcOf (c.root - k.tonic), k.mode, degree, acc, true);
        return acc == 0 ? flatsFor (k) : acc < 0;
    }
}

juce::String chordSymbolIn (const Chord& c, Key k)
{
    auto s = letterName (c.root, rootFlats (c, k)) + U (quality (c.quality).suffix);
    if (c.bass >= 0 && pcOf (c.bass) != pcOf (c.root))
        s << "/" << letterName (c.bass, flatsForPc (k, c.bass));
    return s;
}

juce::String chordLongNameIn (const Chord& c, Key k, bool english)
{
    auto s = noteName (c.root, english, rootFlats (c, k)) + " " + U (english ? quality (c.quality).en : quality (c.quality).es);
    if (c.bass >= 0 && pcOf (c.bass) != pcOf (c.root))
        s << (english ? " OVER " : " CON BAJO EN ") << noteName (c.bass, english, flatsForPc (k, c.bass));
    return s;
}

namespace
{
    const std::map<juce::String, juce::String>& upperSuffixes()
    {
        static const std::map<juce::String, juce::String> m = {
            { "", "maj" }, { "7", "dom7" }, { "maj7", "maj7" }, { "6", "maj6" }, { "9", "dom9" }, { "maj9", "maj9" },
            { "add9", "add9" }, { "69", "six9" }, { "11", "dom11" }, { "13", "dom13" }, { "maj13", "maj13" },
            { "maj7#11", "maj7s11" }, { "maj9#11", "maj9s11" }, { "7#11", "dom7s11" }, { "sus2", "sus2" },
            { "sus4", "sus4" }, { "7sus4", "dom7sus4" }, { "9sus4", "dom9sus4" }, { "7b9", "dom7b9" },
            { "7#9", "dom7s9" }, { "7b13", "dom7b13" }, { "+", "aug" }, { "+7", "aug7" }, { "5", "power" },
        };
        return m;
    }

    const std::map<juce::String, juce::String>& lowerSuffixes()
    {
        static const std::map<juce::String, juce::String> m = {
            { "", "min" }, { "7", "min7" }, { "9", "min9" }, { "11", "min11" }, { "13", "min13" }, { "6", "min6" },
            { "69", "m69" }, { "add9", "madd9" }, { "maj7", "minMaj7" }, { "o", "dim" }, { "o7", "dim7" },
            { "h7", "m7b5" }, { "m7b5", "m7b5" }, { "sus2", "sus2" }, { "sus4", "sus4" }, { "5", "power" },
            { "7sus4", "dom7sus4" },
        };
        return m;
    }

    // lee [b|#] y un numeral romano desde pos; devuelve grado 0..6 o -1
    int readNumeral (const juce::String& s, int& pos, int& accidental, int& caseKind)
    {
        accidental = 0;
        if (pos < s.length() && (s[pos] == 'b' || s[pos] == '#'))
        {
            const auto next = pos + 1 < s.length() ? s[pos + 1] : 0;
            if (next == 'I' || next == 'V' || next == 'i' || next == 'v')
            {
                accidental = s[pos] == 'b' ? -1 : 1;
                ++pos;
            }
        }
        juce::String num;
        while (pos < s.length() && juce::String ("IViv").containsChar (s[pos]))
            num << juce::String::charToString (s[pos++]);
        if (num.isEmpty()) return -1;
        const bool upper = num == num.toUpperCase(), lower = num == num.toLowerCase();
        if (! upper && ! lower) return -1;
        caseKind = upper ? 1 : 0;
        static const char* names[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
        for (int i = 0; i < 7; ++i)
            if (num.toUpperCase() == names[i]) return i;
        return -1;
    }

    int intervalPc (const Chord& c, std::initializer_list<int> wanted)
    {
        for (int w : wanted)
            for (int i : quality (c.quality).iv)
                if (i == w) return pcOf (c.root + i);
        return -1;
    }

    // (grado, alteración) para un intervalo desde la tónica que no está en la escala
    // leading: el acorde resuelve hacia arriba (disminuidos de paso): se prefiere el sostenido (#i°7, no bii°7)
    void spell (int off, Mode mode, int& degree, int& acc, bool leading)
    {
        const auto& s = scaleOf (mode);
        auto idx = [&] (int o) { o = pcOf (o); for (int i = 0; i < 7; ++i) if (s[(size_t) i] == o) return i; return -1; };
        if ((degree = idx (off)) >= 0) { acc = 0; return; }
        const bool minorish = minorLike (mode);
        const int below = idx (off - 1), above = idx (off + 1);
        const bool preferFlat = leading && below >= 0 ? false : minorish ? (above == 1) : ! (above == 4 && below >= 0);
        if (preferFlat && above >= 0)      { degree = above; acc = -1; }
        else if (below >= 0)               { degree = below; acc = 1; }
        else                               { degree = juce::jmax (0, above); acc = -1; }
    }
}

std::optional<Roman> parseRoman (const juce::String& tokenIn, juce::String* error)
{
    auto fail = [&] (const juce::String& why) -> std::optional<Roman> { if (error) *error = why + ": " + tokenIn; return std::nullopt; };
    const auto token = tokenIn.trim();
    Roman r;
    int pos = 0, caseKind = 1;
    r.degree = readNumeral (token, pos, r.accidental, caseKind);
    if (r.degree < 0) return fail ("numeral");

    const int slash = token.indexOfChar (pos, '/');
    // "69" y "6/9": la barra de 6/9 no es de bajo
    juce::String suffix = slash < 0 ? token.substring (pos) : token.substring (pos, slash);
    juce::String bassPart = slash < 0 ? juce::String() : token.substring (slash + 1);
    if (suffix == "6" && bassPart == "9") { suffix = "69"; bassPart = {}; }

    const auto& table = caseKind == 1 ? upperSuffixes() : lowerSuffixes();
    const auto it = table.find (suffix);
    if (it == table.end()) return fail ("sufijo '" + suffix + "'");
    r.quality = qualityIndex (it->second);
    if (r.quality < 0) return fail ("calidad");

    if (bassPart.isNotEmpty())
    {
        if (bassPart == "3" || bassPart == "5" || bassPart == "7")
        {
            r.inversion = bassPart == "3" ? 1 : bassPart == "5" ? 2 : 3;
            const auto& q = quality (r.quality);
            if (r.inversion == 1 && ! q.hasThird) return fail ("sin 3\xc2\xaa para /3");
            if (r.inversion == 3 && q.seventh == 0) return fail ("sin 7\xc2\xaa para /7");
        }
        else
        {
            int p = 0, kind = 1;
            r.bassDegree = readNumeral (bassPart, p, r.bassAccidental, kind);
            if (r.bassDegree < 0 || p != bassPart.length()) return fail ("bajo '" + bassPart + "'");
        }
    }
    return r;
}

Chord toChord (const Roman& r, Key k)
{
    const auto& s = scaleOf (k.mode);
    Chord c;
    c.root = pcOf (k.tonic + s[(size_t) r.degree] + r.accidental);
    c.quality = r.quality;
    if (r.inversion == 1) c.bass = intervalPc (c, { 3, 4, 2, 5 });
    else if (r.inversion == 2) c.bass = intervalPc (c, { 7, 6, 8 });
    else if (r.inversion == 3) c.bass = intervalPc (c, { 10, 11, 9 });
    else if (r.bassDegree >= 0) c.bass = pcOf (k.tonic + s[(size_t) r.bassDegree] + r.bassAccidental);
    if (c.bass == c.root) c.bass = -1;
    return c;
}

juce::String romanOf (const Chord& c, Key k)
{
    static const char* upper[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const char* lower[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
    static const std::map<juce::String, const char*> shown = {
        { "maj", "" }, { "min", "" }, { "dim", "\xc2\xb0" }, { "aug", "+" }, { "sus2", "sus2" }, { "sus4", "sus4" },
        { "power", "5" }, { "maj6", "6" }, { "min6", "6" }, { "dom7", "7" }, { "maj7", " maj7" }, { "min7", "7" },
        { "m7b5", "\xc3\xb8" "7" }, { "dim7", "\xc2\xb0" "7" }, { "minMaj7", " maj7" }, { "add9", " add9" },
        { "madd9", " add9" }, { "aug7", "+7" }, { "dom7sus4", "7sus4" }, { "dom9", "9" }, { "maj9", " maj9" },
        { "min9", "9" }, { "six9", "6/9" }, { "m69", "6/9" }, { "dom9sus4", "9sus4" }, { "dom7b9", "7b9" },
        { "dom7s9", "7#9" }, { "dom7b13", "7b13" }, { "maj7s11", " maj7#11" }, { "dom7s11", "7#11" },
        { "dom11", "11" }, { "min11", "11" }, { "dom13", "13" }, { "maj13", " maj13" }, { "min13", "13" },
        { "maj9s11", " maj9#11" },
    };

    int degree = 0, acc = 0;
    const auto& q = quality (c.quality);
    const bool dimish = juce::String (q.id) == "dim" || juce::String (q.id) == "dim7";
    spell (pcOf (c.root - k.tonic), k.mode, degree, acc, dimish);
    juce::String s = acc < 0 ? "b" : acc > 0 ? "#" : "";
    s << (q.minor3 ? lower[degree] : upper[degree]);
    const auto it = shown.find (q.id);
    if (it != shown.end()) s << U (it->second);

    if (c.bass >= 0 && pcOf (c.bass) != pcOf (c.root))
    {
        const int role = roleOf (c, c.bass);
        if (role == 3 || role == 5 || role == 7) s << "/" << role;
        else
        {
            int bd = 0, ba = 0;
            spell (pcOf (c.bass - k.tonic), k.mode, bd, ba);
            s << "/" << (ba < 0 ? "b" : ba > 0 ? "#" : "") << upper[bd];
        }
    }
    return s;
}
} // namespace hum
