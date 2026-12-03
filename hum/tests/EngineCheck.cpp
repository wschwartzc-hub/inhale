// Prueba del motor de armonía de HUM en los 20 géneros: acordes que encajan, opciones, biblioteca, fijar y
// elegir, modos NOTA ALTA / BAJO / ACORDE / CAPAS, riqueza, voces, ritmos y MIDI.
//   HumEngineCheck            todas las pruebas
//   HumEngineCheck --show     además muestra lo que propone en cada género
#include "engine/Harmony.h"
#include <iostream>

using namespace hum;

namespace
{
int failures = 0;
bool show = false;

void expect (bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::cout << "FALLA: " << what << "\n"; }
}

constexpr double bpm = 100.0;

// (nota, pulsos) → notas cantadas en segundos
std::vector<SungNote> melody (std::initializer_list<std::pair<int, double>> seq, double startBeat = 0.0, int layer = 0)
{
    std::vector<SungNote> out;
    double b = startBeat;
    for (auto& [m, len] : seq)
    {
        if (m > 0)
        {
            SungNote n;
            n.midi = m;
            n.start = b * 60.0 / bpm;
            n.end = (b + len * 0.95) * 60.0 / bpm;
            n.confidence = 0.9f;
            n.layer = layer;
            out.push_back (n);
        }
        b += len;
    }
    return out;
}

const auto minorTune = melody ({ { 69, 2 }, { 72, 1 }, { 71, 1 }, { 69, 1 }, { 67, 1 }, { 64, 2 }, { 65, 2 }, { 69, 1 }, { 72, 1 },
                                 { 71, 1 }, { 69, 1 }, { 67, 2 }, { 69, 1.5 }, { 72, 0.5 }, { 76, 2 }, { 74, 2 }, { 72, 1 }, { 71, 1 },
                                 { 72, 1 }, { 71, 1 }, { 69, 1 }, { 68, 1 }, { 69, 4 } });
const auto majorTune = melody ({ { 64, 1 }, { 67, 1 }, { 72, 2 }, { 71, 1 }, { 69, 1 }, { 67, 2 }, { 65, 2 }, { 69, 2 }, { 67, 1 },
                                 { 64, 1 }, { 62, 2 }, { 64, 1 }, { 65, 1 }, { 67, 2 }, { 72, 2 }, { 71, 2 }, { 69, 1 }, { 71, 1 },
                                 { 74, 2 }, { 72, 4 } });

// Más melodías para medir si los acordes respetan lo cantado (también cantada tarde, como pasa de verdad).
const auto twinkle = melody ({ { 60, 1 }, { 60, 1 }, { 67, 1 }, { 67, 1 }, { 69, 1 }, { 69, 1 }, { 67, 2 }, { 65, 1 }, { 65, 1 },
                               { 64, 1 }, { 64, 1 }, { 62, 1 }, { 62, 1 }, { 60, 2 }, { 67, 1 }, { 67, 1 }, { 65, 1 }, { 65, 1 },
                               { 64, 1 }, { 64, 1 }, { 62, 2 }, { 67, 1 }, { 67, 1 }, { 65, 1 }, { 65, 1 }, { 64, 1 }, { 64, 1 },
                               { 62, 2 }, { 60, 4 } });
const auto lateTune = melody ({ { 64, 1 }, { 67, 1 }, { 72, 1 }, { 71, 1 }, { 69, 1 }, { 67, 1 }, { 65, 1 }, { 64, 1 }, { 62, 1 },
                                { 65, 1 }, { 69, 1 }, { 67, 1 }, { 64, 1 }, { 62, 1 }, { 60, 2 } }, 0.2);
const auto minorHook = melody ({ { 76, 1 }, { 76, 1 }, { 74, 1 }, { 72, 1 }, { 71, 2 }, { 67, 2 }, { 69, 1 }, { 69, 1 }, { 72, 1 },
                                 { 74, 1 }, { 76, 4 }, { 77, 2 }, { 76, 1 }, { 74, 1 }, { 72, 2 }, { 71, 2 }, { 69, 4 } });
const auto syncoTune = melody ({ { 0, 0.5 }, { 67, 1 }, { 69, 0.5 }, { 72, 1.5 }, { 69, 0.5 }, { 0, 0.5 }, { 67, 1 }, { 64, 1.5 },
                                 { 62, 0.5 }, { 64, 1 }, { 0, 0.5 }, { 65, 1 }, { 64, 0.5 }, { 62, 1.5 }, { 60, 0.5 }, { 62, 1 },
                                 { 0, 0.5 }, { 67, 1 }, { 69, 0.5 }, { 72, 1.5 }, { 74, 0.5 }, { 76, 2 }, { 74, 1 }, { 72, 3 } });

Settings defaultsFor (int g)
{
    const auto* d = genre (g).def;
    Settings s;
    s.genre = g;
    s.color = d->color;
    s.richness = d->richness;
    s.humanize = d->humanize;
    s.swing = d->swing;
    s.voices = d->voices;
    s.spread = d->spread;
    s.change = d->change;
    s.rhythm = d->rhythm;
    return s;
}

float meanFit (const Harmonizer& h)
{
    double sum = 0, w = 0;
    for (int i = 0; i < h.numSlots(); ++i)
    {
        const auto& sl = h.slot (i);
        if (sl.evidence <= 0) continue;
        // encaje del acorde elegido
        float f = -2.0f;
        for (auto& o : h.optionsAt (i)) if (o.chord == h.chordAt (i)) f = o.fit;
        if (f < -1.5f)
        {
            double s = 0, ww = 0;
            for (auto& n : sl.notes) { s += n.weight * (h.chordAt (i).contains (n.midi) ? 1.0 : 0.3); ww += n.weight; }
            f = (float) (s / ww);
        }
        sum += f * sl.evidence;
        w += sl.evidence;
    }
    return w > 0 ? (float) (sum / w) : 0.0f;
}

// Lo que se canta y no está en el acorde: peso (duración y tiempo fuerte) de las notas que chocan, y cuántas notas
// largas en tiempo fuerte quedan fuera (eso se oye mal siempre).
struct Clash { float ratio = 0; int strong = 0, avoid = 0; };
Clash clashOf (const Harmonizer& h)
{
    Clash c;
    double bad = 0, all = 0;
    const int bpb = h.grid().beatsPerBar;
    for (int i = 0; i < h.numSlots(); ++i)
        for (auto& n : h.slot (i).notes)
        {
            const double a = juce::jmax (n.start, h.slot (i).start), b = juce::jmin (n.end, h.slot (i).end);
            if (b - a < 0.2) continue;
            const double pos = std::fmod (n.start - h.grid().startBeat + 1000.0 * bpb, (double) bpb);
            const bool strongBeat = std::abs (pos - std::round (pos)) < 0.3 && ((int) std::round (pos) % 2 == 0 || bpb == 3);
            const double w = (b - a) * (strongBeat ? 1.5 : 1.0);
            all += w;
            const auto nf = noteFitIn (h.chordAt (i), n.midi);
            if (nf == NoteFit::avoid || nf == NoteFit::passing)
            {
                bad += w;
                if (strongBeat && b - a >= 0.9) ++c.strong;
            }
            if (nf == NoteFit::avoid && b - a >= 0.9) ++c.avoid;
        }
    c.ratio = all > 0 ? (float) (bad / all) : 0.0f;
    return c;
}

juce::String progressionText (const Harmonizer& h)
{
    juce::String s;
    for (int i = 0; i < h.numSlots(); ++i) s << chordSymbolIn (h.chordAt (i), h.key()) << " ";
    return s.trimEnd();
}

void checkGenre (int g, const std::vector<SungNote>& tune, const juce::String& label)
{
    Harmonizer h;
    auto s = defaultsFor (g);
    h.setSettings (s);
    h.setNotes (tune, { bpm, 4, 0.0 });
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    h.solve();
    const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
    const auto name = genre (g).name (true) + " " + label;

    expect (h.numSlots() >= 6, name + ": tramos");
    const float fit = meanFit (h);
    expect (fit >= 0.6f, name + ": encaje medio " + juce::String (fit, 2));
    expect (ms < 80.0, name + ": tarda " + juce::String (ms, 1) + " ms");
    for (int i = 0; i < h.numSlots(); ++i)
    {
        expect (h.chordAt (i).valid(), name + ": acorde invalido");
        const auto& v = h.voicingAt (i);
        expect ((int) v.size() >= juce::jmin (s.voices, (int) h.chordAt (i).pcs().size()) && (int) v.size() <= s.voices,
                name + ": voces " + juce::String ((int) v.size()));
        for (int m : v) expect (m >= 28 && m <= 100, name + ": nota fuera de rango " + juce::String (m));
        expect (std::is_sorted (v.begin(), v.end()), name + ": voces sin ordenar");
        for (int m : v) expect (h.chordAt (i).contains (m), name + ": voz que no es del acorde");
        const int b = h.bassAt (i);
        expect (pcOf (b) == h.chordAt (i).bassPc() && b >= genre (g).def->bassLow && b < genre (g).def->bassLow + 12, name + ": bajo");
        const auto& op = h.optionsAt (i);
        expect (op[0].chord != op[1].chord || op[1].chord != op[2].chord, name + ": opciones iguales");
    }
    expect (! h.library().empty(), name + ": biblioteca vacia");
    for (size_t k = 1; k < h.library().size(); ++k)
        expect (h.library()[k - 1].percent >= h.library()[k].percent, name + ": biblioteca sin ordenar");

    // todos los ritmos
    for (int r = 0; r < 6; ++r)
    {
        s.rhythm = r;
        h.setSettings (s);
        h.solve();
        const auto ev = h.performance();
        int chords = 0, bass = 0, mel = 0;
        for (auto& e : ev)
        {
            expect (e.end > e.start && e.velocity > 0 && e.velocity <= 1, name + ": evento invalido ritmo " + juce::String (r));
            (e.track == NoteEvent::chords ? chords : e.track == NoteEvent::bass ? bass : mel)++;
        }
        expect (chords >= h.numSlots() && bass >= 1 && mel == (int) tune.size(), name + ": ritmo " + juce::String (r) + " sin notas");
        if (r == 2)
        {
            const auto midi = writeMidi (ev, { 0, 1, 2 }, bpm, 4, h.firstBeat(), "HUM");
            juce::MemoryInputStream in (midi, false);
            juce::MidiFile f;
            expect (f.readFrom (in) && f.getNumTracks() == 4, name + ": MIDI");
            int ons = 0;
            for (int t = 1; t < f.getNumTracks(); ++t)
                for (auto* e : *f.getTrack (t)) if (e->message.isNoteOn()) ++ons;
            expect (ons == chords + bass + mel, name + ": notas en el MIDI " + juce::String (ons) + " de " + juce::String (chords + bass + mel));
        }
    }

    if (show)
    {
        h.setSettings (defaultsFor (g));
        h.solve();
        std::cout << "  " << name.paddedRight (' ', 20) << keyName (h.key(), false).paddedRight (' ', 12) << " encaje "
                  << juce::String (fit, 2) << "  " << progressionText (h) << "\n";
    }
}

void featureTests()
{
    std::cout << "\n== Funciones\n";
    const int pop = genreIndex ("pop");
    Harmonizer h;
    auto s = defaultsFor (pop);
    h.setSettings (s);
    h.setNotes (minorTune, { bpm, 4, 0.0 });
    h.solve();
    expect (h.key() == Key { 9, Mode::minor }, "tono de la melodia menor: " + keyName (h.key(), false));
    std::cout << "  pop:      " << progressionText (h) << "\n";
    if (show)
        for (int i = 0; i < h.numSlots(); ++i)
        {
            juce::String v;
            for (int m : h.voicingAt (i)) v << noteNameOct (m, true, false) << " ";
            std::cout << "            " << chordSymbolIn (h.chordAt (i), h.key()).paddedRight (' ', 10) << v
                      << " / bajo " << noteNameOct (h.bassAt (i), true, false) << "   opciones: "
                      << chordSymbolIn (h.optionsAt (i)[0].chord, h.key()) << " " << h.optionsAt (i)[0].percent << "%, "
                      << chordSymbolIn (h.optionsAt (i)[1].chord, h.key()) << " " << h.optionsAt (i)[1].percent << "%, "
                      << chordSymbolIn (h.optionsAt (i)[2].chord, h.key()) << " " << h.optionsAt (i)[2].percent << "%\n";
        }
    for (int i = 0; i < 3; ++i) std::cout << "            " << h.explain (i, false) << "\n";

    // elegir un acorde: se queda y los vecinos se reajustan
    const auto alt = h.optionsAt (2)[2].chord;
    h.choose (2, alt);
    h.solve();
    expect (h.chordAt (2) == alt, "elegir un acorde");
    std::cout << "  elegido:  " << progressionText (h) << "\n";

    // fijar sobrevive al cambio de género
    h.lock (2, true);
    auto s2 = defaultsFor (genreIndex ("jazz"));
    h.setSettings (s2);
    h.solve();
    expect (h.chordAt (2) == alt && h.isLocked (2), "fijado sobrevive al cambio de genero");
    h.lock (2, false);
    h.setSettings (s);
    h.solve();

    // biblioteca: aplicar la primera
    const auto first = h.library().front();
    h.applyLibrary (0);
    h.solve();
    bool same = true;
    for (int i = 0; i < h.numSlots(); ++i) same = same && h.chordAt (i).root == first.chords[(size_t) i % first.chords.size()].root;
    expect (same, "aplicar progresion de la biblioteca");
    std::cout << "  biblioteca (" << h.libraryFits() << " encajan): " << first.percent << "%  " << progressionText (h) << "\n";
    h.clearChoices();

    // sorpréndeme da otro acorde
    juce::Random rnd (3);
    h.solve();
    const auto before = h.chordAt (4);
    expect (h.surprise (4, rnd), "sorprendeme");
    h.solve();
    expect (h.chordAt (4) != before, "sorprendeme cambia el acorde");
    h.clearChoices();

    // riqueza: 0 = tríadas, 1 = casi todo con 9ª o más
    s.richness = 0.0f;
    h.setSettings (s);
    h.solve();
    int triads = 0;
    for (int i = 0; i < h.numSlots(); ++i) if (ladderOf (h.chordAt (i), h.key()).level == 0) ++triads;
    expect (triads == h.numSlots(), "riqueza 0: " + juce::String (triads) + " triadas de " + juce::String (h.numSlots()));
    std::cout << "  riqueza 0: " << progressionText (h) << "\n";
    s.richness = 1.0f;
    h.setSettings (s);
    h.solve();
    int rich = 0;
    for (int i = 0; i < h.numSlots(); ++i) if (ladderOf (h.chordAt (i), h.key()).level >= 2) ++rich;
    expect (rich * 3 >= h.numSlots() * 2, "riqueza 1: " + juce::String (rich) + " ricos de " + juce::String (h.numSlots()));
    std::cout << "  riqueza 1: " << progressionText (h) << "\n";
    s.richness = defaultsFor (pop).richness;

    // cambio cada 1/2 compás: el doble de tramos
    const int perBar = h.numSlots();
    s.change = 2;
    h.setSettings (s);
    h.solve();
    expect (h.numSlots() >= perBar * 2 - 1, "cambio 1/2 compas");
    s.change = 1;

    // NOTA ALTA: tu nota arriba del acorde
    s.mode = SingMode::top;
    h.setSettings (s);
    h.solve();
    int topOk = 0, withAnchor = 0;
    for (int i = 0; i < h.numSlots(); ++i)
    {
        const auto& sl = h.slot (i);
        if (sl.anchor < 0) continue;
        ++withAnchor;
        if (! h.voicingAt (i).empty() && pcOf (h.voicingAt (i).back()) == pcOf (sl.anchor)) ++topOk;
    }
    expect (topOk == withAnchor, "nota alta arriba: " + juce::String (topOk) + " de " + juce::String (withAnchor));
    std::cout << "  nota alta: " << progressionText (h) << "\n";

    // BAJO: canta el bajo
    s.mode = SingMode::bass;
    h.setSettings (s);
    h.setNotes (melody ({ { 45, 4 }, { 41, 4 }, { 48, 4 }, { 43, 4 }, { 45, 2 }, { 40, 2 }, { 41, 4 }, { 38, 2 }, { 40, 2 }, { 45, 4 } }), { bpm, 4, 0.0 });
    h.solve();
    int bassOk = 0;
    for (int i = 0; i < h.numSlots(); ++i) if (pcOf (h.bassAt (i)) == pcOf (h.slot (i).anchor)) ++bassOk;
    expect (bassOk == h.numSlots(), "bajo cantado: " + juce::String (bassOk) + " de " + juce::String (h.numSlots()));
    std::cout << "  bajo:      " << progressionText (h) << "\n";

    // ACORDE: un tarareo largo = un acorde con 3 opciones que lo contienen
    s.mode = SingMode::chord;
    h.setSettings (s);
    h.setNotes (melody ({ { 64, 8 } }), { bpm, 4, 0.0 });
    h.solve();
    expect (h.numSlots() == 1, "acorde: un tramo");
    if (h.numSlots() == 1)
    {
        juce::String o;
        for (auto& op : h.optionsAt (0))
        {
            expect (op.chord.contains (64), "acorde: opcion sin la nota cantada");
            o << chordSymbolIn (op.chord, h.key()) << " (" << op.percent << "%) ";
        }
        std::cout << "  acorde MI: " << o << "\n";
    }
    h.setNotes (melody ({ { 64, 4 }, { 65, 4 }, { 67, 4 }, { 64, 4 } }), { bpm, 4, 0.0 });
    h.solve();
    expect (h.numSlots() == 4, "acorde: cuatro tarareos, cuatro acordes");
    std::cout << "  acordes:   " << progressionText (h) << "\n";

    // CAPAS: tres voces cantadas por separado → el acorde que las contiene
    s.mode = SingMode::layers;
    h.setSettings (s);
    auto layers = melody ({ { 60, 4 }, { 60, 4 }, { 59, 4 }, { 60, 4 } }, 0.0, 0);
    for (auto& n : melody ({ { 64, 4 }, { 65, 4 }, { 62, 4 }, { 64, 4 } }, 0.0, 1)) layers.push_back (n);
    for (auto& n : melody ({ { 67, 4 }, { 69, 4 }, { 67, 4 }, { 67, 4 } }, 0.0, 2)) layers.push_back (n);
    h.setNotes (layers, { bpm, 4, 0.0 });
    h.solve();
    const char* expected[] = { "C", "F", "G", "C" };
    for (int i = 0; i < juce::jmin (4, h.numSlots()); ++i)
    {
        const auto c = h.chordAt (i);
        expect (c.contains (h.slot (i).notes[0].midi) && c.contains (h.slot (i).notes[1].midi) && c.contains (h.slot (i).notes[2].midi),
                juce::String ("capas: el acorde ") + chordSymbolIn (c, h.key()) + " no contiene las 3 voces (esperado " + expected[i] + ")");
    }
    std::cout << "  capas:     " << progressionText (h) << "\n";

    // una toma larga (64 compases, un acorde cada 1/4 de compás): sigue siendo rápido
    {
        std::vector<SungNote> longTune;
        for (int r = 0; r < 8; ++r)
            for (auto n : majorTune) { n.start += r * 32.0 * 60.0 / bpm; n.end += r * 32.0 * 60.0 / bpm; longTune.push_back (n); }
        auto sl = s;
        sl.mode = SingMode::melody;
        sl.change = 3;
        h.setSettings (sl);
        h.setNotes (longTune, { bpm, 4, 0.0 });
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        h.solve();
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        const auto perf = h.performance();
        const auto msPerf = juce::Time::getMillisecondCounterHiRes() - t1;
        std::cout << "  toma larga: " << h.numSlots() << " tramos en " << juce::String (ms, 1) << " ms (+ "
                  << juce::String (msPerf, 1) << " ms el ritmo)\n";
        expect (h.numSlots() >= 250 && ms < 250.0 && msPerf < 100.0, "toma larga: " + juce::String (ms, 1) + " ms");
    }

    // la toma empieza a mitad de canción (compás 9): los tramos caen en los compases del DAW
    s.mode = SingMode::melody;
    h.setSettings (s);
    h.setNotes (minorTune, { bpm, 4, 32.0 + 1.0 });       // empieza en el tiempo 2 del compás 9
    h.solve();
    expect (std::abs (std::fmod (h.firstBeat(), 4.0)) < 1e-6, "tramos alineados al compas: " + juce::String (h.firstBeat()));
}
} // namespace

// Para afinar el motor: cuánto choca lo cantado con los acordes, en todos los géneros y melodías.
struct BenchResult { double clash = 0; int strong = 0, avoid = 0, notHome = 0; };
static BenchResult bench (const juce::String& only, bool print)
{
    struct T { const char* name; const std::vector<SungNote>* tune; };
    const T tunes[] = { { "menor", &minorTune }, { "mayor", &majorTune }, { "estrellita", &twinkle }, { "tarde", &lateTune },
                        { "gancho", &minorHook }, { "sincopa", &syncoTune } };
    double total = 0;
    int strong = 0, avoid = 0, count = 0, notHome = 0;
    for (int g = 0; g < numGenres(); ++g)
    {
        if (only.isNotEmpty() && juce::String (genre (g).def->id) != only) continue;
        for (auto& t : tunes)
        {
            Harmonizer h;
            h.setSettings (defaultsFor (g));
            h.setNotes (*t.tune, { bpm, 4, 0.0 });
            h.solve();
            const auto c = clashOf (h);
            total += c.ratio;
            strong += c.strong;
            avoid += c.avoid;
            ++count;
            // las melodías terminan en la tónica: el último acorde también
            if (h.numSlots() > 0 && h.chordAt (h.numSlots() - 1).root != h.key().tonic) ++notHome;
            if (print) std::cout << "  " << (genre (g).name (true) + " " + t.name).paddedRight (' ', 22) << juce::String (c.ratio, 2) << "  "
                      << juce::String (c.strong) << " " << juce::String (c.avoid) << "   " << progressionText (h) << "\n";
        }
    }
    BenchResult r { total / juce::jmax (1, count), strong, avoid, notHome };
    std::cout << "  choque medio " << juce::String (r.clash, 3) << ", notas largas fuera " << strong
              << ", notas largas a evitar " << avoid << ", finales fuera de casa " << notHome << "\n";
    return r;
}

int main (int argc, char** argv)
{
    show = argc > 1 && juce::String (argv[1]) == "--show";
    if (argc > 1 && juce::String (argv[1]) == "--bench")
    {
        bench (argc > 2 ? juce::String (argv[2]) : juce::String(), true);
        return 0;
    }
    std::cout << "== Generos\n";
    for (int g = 0; g < numGenres(); ++g)
    {
        checkGenre (g, minorTune, "menor");
        checkGenre (g, majorTune, "mayor");
    }
    featureTests();

    // que lo cantado mande: 6 melodías × 20 géneros (umbral con margen sobre lo medido al afinar: 15 notas a evitar)
    std::cout << "\n== Melodia contra acordes\n";
    const auto b = bench ({}, false);
    expect (b.avoid <= 22, "notas largas a evitar: " + juce::String (b.avoid));
    expect (b.strong <= 8, "notas largas en tiempo fuerte fuera del acorde: " + juce::String (b.strong));
    expect (b.notHome == 0, "finales fuera de la tonica: " + juce::String (b.notHome));
    expect (b.clash < 0.02, "choque medio " + juce::String (b.clash, 3));
    std::cout << "\n" << (failures == 0 ? juce::String ("OK") : juce::String (failures) + " fallas") << "\n";
    return failures == 0 ? 0 : 1;
}
