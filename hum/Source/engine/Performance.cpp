#include "Harmony.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <random>

// Ritmo: de los acordes con sus voces a notas MIDI (sostenido, tu voz, el del género, arpegio, rasgueo, stabs),
// con humanizado y swing. Y el archivo MIDI.
namespace hum
{
namespace
{
    struct Out
    {
        std::vector<NoteEvent>& ev;
        void add (int track, int midi, double s, double e, float v)
        {
            if (e - s < 0.01 || midi < 0 || midi > 127) return;
            ev.push_back ({ track, midi, s, e, juce::jlimit (0.05f, 1.0f, v) });
        }
        void chord (const std::vector<int>& v, double s, double e, float vel, double strum = 0.0, bool up = false)
        {
            for (size_t k = 0; k < v.size(); ++k)
            {
                const size_t idx = up ? v.size() - 1 - k : k;
                add (NoteEvent::chords, v[idx], s + strum * (double) k, e, vel * (up ? 0.85f : 1.0f) * (1.0f - 0.03f * (float) k));
            }
        }
    };

    int fifthOf (const Chord& c)
    {
        for (int iv : quality (c.quality).iv) if (iv >= 6 && iv <= 8) return pcOf (c.root + iv);
        return pcOf (c.root + 7);
    }
    int thirdOf (const Chord& c)
    {
        for (int iv : quality (c.quality).iv) if (iv >= 2 && iv <= 5) return pcOf (c.root + iv);
        return c.root;
    }
    int seventhOf (const Chord& c)
    {
        for (int iv : quality (c.quality).iv) if (iv >= 9 && iv <= 11) return pcOf (c.root + iv);
        return -1;
    }
}

std::vector<NoteEvent> Harmonizer::performance() const
{
    std::vector<NoteEvent> ev;
    Out out { ev };
    const int n = numSlots();
    if (n == 0) return ev;

    const auto& g = genre (set.genre);
    const auto* def = g.def;
    const double bar = grd.beatsPerBar;
    const double origin = slots.front().start;              // los patrones se alinean al primer tramo
    const double secToBeat = grd.bpm / 60.0;
    const int rhythm = juce::jlimit (0, 5, set.rhythm);
    const auto& groove = g.grooves[(size_t) juce::jlimit (0, (int) g.grooves.size() - 1, set.groove)];
    const double step = bar / 16.0;

    auto bassPitch = [&] (int pc, int octaveUp = 0) { return def->bassLow + pcOf (pc - def->bassLow) + 12 * octaveUp; };

    // nota de bajo anticipada (N) que sigue sonando sobre la barra hasta el próximo golpe del tramo siguiente
    double carryOn = -1;
    int carryMidi = -1;

    for (int i = 0; i < n; ++i)
    {
        const auto& sl = slots[(size_t) i];
        const auto& c = chosenChords[(size_t) i];
        const auto& v = voicings[(size_t) i];
        const int root = c.root;
        const int bassNote = basses[(size_t) i];
        const int nextBass = basses[(size_t) juce::jmin (n - 1, i + 1)];
        const double s0 = sl.start, s1 = sl.end;

        // ------------------------------------------------------------ bajo sostenido (para los ritmos sin patrón de bajo)
        auto sustainedBass = [&] { out.add (NoteEvent::bass, bassNote, s0, s1, 0.85f); };

        // ------------------------------------------------------------ patrón del género (acordes y bajo)
        auto playGroove = [&] (bool chordsToo, bool stabs)
        {
            const int steps = groove.steps;
            const int first = (int) std::ceil ((s0 - origin) / step - 1e-6), last = (int) std::ceil ((s1 - origin) / step - 1e-6);
            double chordOn = -1, bassOn = carryOn;
            float chordVel = 0.8f;
            int bassMidi = carryOn >= 0 ? carryMidi : bassNote;
            bool anticipating = false;
            carryOn = -1;
            auto closeChord = [&] (double t) { if (chordOn >= 0) out.chord (v, chordOn, t, chordVel); chordOn = -1; };
            auto closeBass = [&] (double t) { if (bassOn >= 0) out.add (NoteEvent::bass, bassMidi, bassOn, t, 0.9f); bassOn = -1; };
            for (int k = first; k < last; ++k)
            {
                const double t = origin + k * step;
                const int j = ((k % steps) + steps) % steps;
                const bool atStart = k == first;
                if (chordsToo)
                {
                    const auto ch = groove.chords[j];
                    if (ch == 'X' || ch == 'x' || (atStart && ch == '-'))
                    {
                        closeChord (t);
                        chordOn = t;
                        chordVel = ch == 'X' ? 1.0f : 0.78f;
                        if (stabs) { out.chord (v, t, t + juce::jmin (step * 1.5, 0.3), chordVel); chordOn = -1; }
                    }
                    else if (ch == '.') closeChord (t);
                }
                const auto b = groove.bass[j];
                // N y A miran al acorde siguiente solo en el último compás antes del cambio; antes, a este mismo
                const bool nearChange = i + 1 < n && s1 - t <= bar + 1e-6;
                const int target = nearChange ? nextBass : bassNote;
                if (b == '.') closeBass (t);
                else if (b != '-' || (atStart && bassOn < 0))
                {
                    closeBass (t);
                    int m = bassNote;
                    anticipating = false;
                    switch (b)
                    {
                        case 'F': m = bassPitch (fifthOf (c)); break;
                        case 'O': m = bassNote + 12; break;
                        case '3': m = bassPitch (thirdOf (c)); break;
                        case '7': { const int s = seventhOf (c); m = s >= 0 ? bassPitch (s) : bassNote + 12; break; }
                        case 'N': m = target; anticipating = nearChange; break;
                        case 'A': m = target > bassNote ? target - 1 : target + 1; break;
                        default: m = bassNote; break;
                    }
                    bassMidi = m;
                    bassOn = t;
                }
            }
            closeChord (s1);
            if (anticipating && bassOn >= 0) { carryOn = bassOn; carryMidi = bassMidi; }   // la liga el tramo siguiente
            else closeBass (s1);
        };

        switch (rhythm)
        {
            case 0:     // sostenido
                out.chord (v, s0, s1, 0.8f);
                sustainedBass();
                break;

            case 1:     // tu voz: un golpe en cada nota que cantaste
            {
                std::vector<double> hits { s0 };
                for (auto& nt : sl.notes)
                    if (nt.start > s0 + 0.01 && nt.start < s1 - 0.25 && nt.start - hits.back() >= 0.5)
                        hits.push_back (std::round (nt.start * 4.0) / 4.0);
                for (size_t h = 0; h < hits.size(); ++h)
                {
                    const double e = h + 1 < hits.size() ? hits[h + 1] : s1;
                    const bool strong = std::abs (std::fmod (hits[h] - origin, 1.0)) < 0.01;
                    out.chord (v, hits[h], e, strong ? 0.85f : 0.7f);
                }
                sustainedBass();
                break;
            }

            case 2:     // el del género
                playGroove (true, false);
                break;

            case 3:     // arpegio
            {
                const double st = grd.bpm < 100 ? 0.25 : 0.5;
                std::vector<int> order;
                for (size_t k = 0; k < v.size(); ++k) order.push_back ((int) k);
                for (int k = (int) v.size() - 2; k >= 1; --k) order.push_back (k);
                int idx = 0;
                for (double t = s0; t < s1 - 1e-6; t += st, ++idx)
                {
                    const bool beat = std::abs (std::fmod (t - origin, 1.0)) < 0.01;
                    out.add (NoteEvent::chords, v[(size_t) order[(size_t) idx % order.size()]], t, juce::jmin (s1, t + st * 2.0),
                             beat ? 0.8f : 0.62f);
                }
                sustainedBass();
                break;
            }

            case 4:     // rasgueo: abajo, abajo-arriba, arriba-abajo-arriba (en corcheas)
            {
                static const char pattern[] = "D.DU.UDU";
                const double strum = 0.012 * secToBeat;
                double on = -1;
                bool up = false;
                for (double t = s0; t < s1 - 1e-6; t += 0.5)
                {
                    const int j = ((int) std::lround ((t - origin) / 0.5) % 8 + 8) % 8;
                    const char ch = std::abs (t - s0) < 1e-9 && pattern[j] == '.' ? 'D' : pattern[j];
                    if (ch == '.') continue;
                    if (on >= 0) out.chord (v, on, t, up ? 0.6f : 0.85f, strum, up);
                    on = t;
                    up = ch == 'U';
                }
                if (on >= 0) out.chord (v, on, s1, up ? 0.6f : 0.85f, strum, up);
                // bajo: fundamental en el 1 y quinta en el 3
                for (double t = s0; t < s1 - 1e-6; t += bar / 2.0)
                {
                    const bool half = std::abs (std::fmod (t - origin, bar)) > 0.01;
                    out.add (NoteEvent::bass, half ? bassPitch (fifthOf (c)) : bassNote, t, juce::jmin (s1, t + bar / 2.0), 0.85f);
                }
                break;
            }

            default:    // stabs
                playGroove (true, true);
                break;
        }
        juce::ignoreUnused (root);
    }
    if (carryOn >= 0) out.add (NoteEvent::bass, carryMidi, carryOn, slots.back().end, 0.9f);

    // ------------------------------------------------------------ melodía (lo que cantaste, en semicorcheas)
    for (auto& nt : notes)
    {
        double s = std::round (grd.beatOf (nt.start) * 4.0) / 4.0, e = std::round (grd.beatOf (nt.end) * 4.0) / 4.0;
        if (e <= s) e = s + 0.25;
        out.add (NoteEvent::melody, nt.midi, s, e, nt.velocity);
    }

    // ------------------------------------------------------------ swing (semicorcheas o corcheas a contratiempo)
    if (set.swing > 0.001f)
    {
        bool sixteenths = false;
        for (auto& e : ev)
            if (e.track != NoteEvent::melody && std::abs (std::fmod (e.start - origin + 8.0, 0.5) - 0.25) < 0.02) sixteenths = true;
        const double grid = sixteenths ? 0.25 : 0.5, shift = set.swing * (sixteenths ? 1.0 / 12.0 : 1.0 / 6.0);
        auto swung = [&] (double t)
        {
            const double r = std::fmod (t - origin + 64.0, grid * 2.0);
            return std::abs (r - grid) < 0.02 ? t + shift : t;
        };
        for (auto& e : ev)
        {
            if (e.track == NoteEvent::melody) continue;
            const double ns = swung (e.start), ne = swung (e.end);
            e.start = ns;
            e.end = juce::jmax (ns + 0.05, ne);
        }
    }

    // ------------------------------------------------------------ humanizado (siempre igual para la misma toma)
    if (set.humanize > 0.001f)
    {
        std::mt19937 rng (12345u + (unsigned) n * 31u);
        std::normal_distribution<double> gauss (0.0, 1.0);
        const double timing = set.humanize * 0.012 * secToBeat;      // segundos → pulsos
        for (auto& e : ev)
        {
            if (e.track == NoteEvent::melody) continue;
            const double d = juce::jlimit (-2.5, 2.5, gauss (rng)) * timing;
            const double first = slots.front().start;
            e.start = juce::jmax (first, e.start + d + (e.track == NoteEvent::chords ? std::abs (gauss (rng)) * timing * 0.4 : 0.0));
            e.end = juce::jmax (e.start + 0.03, e.end + d * 0.5);
            e.velocity = juce::jlimit (0.05f, 1.0f, e.velocity * (1.0f + (float) (gauss (rng) * 0.1 * set.humanize)));
        }
    }
    std::stable_sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    return ev;
}

// ---------------------------------------------------------------------------------------------- MIDI
juce::MemoryBlock writeMidi (const std::vector<NoteEvent>& ev, const std::vector<int>& tracks, double bpm, int beatsPerBar,
                             double fromBeat, const juce::String& name)
{
    constexpr int ppq = 960;
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);

    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0);
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (1.0, bpm))), 0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (beatsPerBar, 4), 0);
    meta.addEvent (juce::MidiMessage::endOfTrack(), 0);
    file.addTrack (meta);

    static const char* names[] = { "HUM chords", "HUM bass", "HUM melody" };
    for (int t : tracks)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, names[juce::jlimit (0, 2, t)]), 0);
        const int ch = t + 1;
        double lastTick = 0;
        for (auto& e : ev)
        {
            if (e.track != t) continue;
            const double on = juce::jmax (0.0, (e.start - fromBeat) * ppq), off = juce::jmax (on + 1.0, (e.end - fromBeat) * ppq);
            const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (e.velocity * 127.0f));
            seq.addEvent (juce::MidiMessage::noteOn (ch, e.midi, vel), std::round (on));
            seq.addEvent (juce::MidiMessage::noteOff (ch, e.midi), std::round (off) - 1.0);
            lastTick = juce::jmax (lastTick, off);
        }
        seq.updateMatchedPairs();
        seq.addEvent (juce::MidiMessage::endOfTrack(), lastTick);
        seq.sort();
        file.addTrack (seq);
    }
    juce::MemoryOutputStream mo;
    file.writeTo (mo, 1);
    return mo.getMemoryBlock();
}
} // namespace hum
