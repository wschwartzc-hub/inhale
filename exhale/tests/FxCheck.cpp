// Prueba rápida de los efectos de EXHALE: corre cada efecto con varias perillas, espacios, ritmos y largos de
// región, y revisa que el resultado sea válido (sin NaN, con sonido, del largo correcto, a tiempo).
//
//   ExhaleFxCheck                      todos los efectos
//   ExhaleFxCheck --family 1           solo una familia (0..8)
//   ExhaleFxCheck --effect 1 3         solo un efecto (familia, efecto)
//   ExhaleFxCheck --wav carpeta        además guarda un WAV por efecto (voz de prueba + efecto) para escucharlo
//
// Sale con código 1 si algo falla. Las advertencias (volumen, tiempo) no hacen fallar.
#include <juce_audio_formats/juce_audio_formats.h>
#include "fx/Effects.h"
#include "fx/ExDsp.h"
#include "Catalog.h"
#include <chrono>
#include <cstdio>

using namespace exhale;
using fx::Buffer;

namespace
{
// Una "palabra" de prueba: vocal con tono que sube y baja (pulsos glotales por formantes) y una consonante.
Buffer testWord (double sr, double seconds, juce::uint32 seed = 1)
{
    const int n = juce::jmax (1, (int) (seconds * sr));
    Buffer b (2, n);
    b.clear();
    juce::Random rng ((juce::int64) seed);
    dsp::Svf f1, f2, f3;
    f1.set (700, 6, sr); f2.set (1200, 8, sr); f3.set (2600, 10, sr);
    double phase = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, u = (double) i / n;
        const double f0 = 180.0 + 40.0 * std::sin (dsp::pi * u) + 10.0 * std::sin (dsp::twoPi * 5.0 * t);
        phase += f0 / sr;
        float pulse = 0.0f;
        if (phase >= 1.0) { phase -= 1.0; pulse = 1.0f; }
        float x = f1.bp (pulse) * 1.0f + f2.bp (pulse) * 0.6f + f3.bp (pulse) * 0.3f;
        // consonante al inicio (ruido)
        if (t < 0.04) x += (rng.nextFloat() * 2.0f - 1.0f) * 0.15f * (float) (1.0 - t / 0.04);
        const float env = (float) juce::jmin (1.0, t / 0.01) * (float) juce::jmin (1.0, (seconds - t) / 0.05);
        x *= env;
        b.setSample (0, i, x);
        b.setSample (1, i, x * 0.97f);
    }
    b.applyGain (0.5f / juce::jmax (1.0e-6f, dsp::peak (b)));
    return b;
}

struct Stats { int fails = 0, warns = 0, runs = 0; double worstMs = 0.0; };

bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        const float* x = b.getReadPointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (x[i])) return false;
    }
    return true;
}

juce::String name (int f, int e)
{
    const auto& fam = catalog()[(size_t) f];
    return juce::String::fromUTF8 (fam.name.en) + " / " + juce::String::fromUTF8 (fam.fx[(size_t) e].name.en);
}

void check (int f, int e, const Buffer& in, const fx::Context& ctx, const juce::String& what, Stats& st, bool strictLevel)
{
    const bool send = catalog()[(size_t) f].fx[(size_t) e].kind == Kind::send;
    const auto t0 = std::chrono::steady_clock::now();
    Buffer out = fx::process (f, e, in, ctx);
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    ++st.runs;
    st.worstMs = juce::jmax (st.worstMs, ms);

    auto fail = [&] (const juce::String& m) { ++st.fails; std::printf ("FAIL  %s  [%s]  %s\n", name (f, e).toRawUTF8(), what.toRawUTF8(), m.toRawUTF8()); };
    auto warn = [&] (const juce::String& m) { ++st.warns; std::printf ("warn  %s  [%s]  %s\n", name (f, e).toRawUTF8(), what.toRawUTF8(), m.toRawUTF8()); };

    const int n = in.getNumSamples();
    const int maxLen = n + ctx.tailSamples() + ctx.samples (0.5);
    if (out.getNumChannels() != 2) { fail ("salida sin 2 canales"); return; }
    if (out.getNumSamples() < 1 || out.getNumSamples() > maxLen)
        fail ("largo " + juce::String (out.getNumSamples()) + " (entrada " + juce::String (n) + ", máximo " + juce::String (maxLen) + ")");
    if (! finite (out)) { fail ("NaN o infinito"); return; }
    const float pk = dsp::peak (out), inPk = dsp::peak (in);
    if (pk > 16.0f * juce::jmax (inPk, 0.05f)) fail ("pico enorme " + juce::String (pk, 2));
    if (pk < 1.0e-4f && inPk > 0.01f) warn ("salida en silencio");
    if (ms > 1500.0) warn ("lento: " + juce::String (ms, 0) + " ms");
    if (! send && strictLevel && inPk > 0.01f)
    {
        const float a = dsp::rms (in), b = dsp::rms (out, 0, juce::jmin (n, out.getNumSamples()));
        const float db = 20.0f * std::log10 (juce::jmax (1.0e-6f, b) / juce::jmax (1.0e-6f, a));
        if (std::abs (db) > 6.0f) warn ("volumen " + juce::String (db, 1) + " dB respecto a la entrada");
    }
}

void writeWav (const juce::File& file, const Buffer& b, double sr)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return;
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace

int main (int argc, char* argv[])
{
    int onlyF = -1, onlyE = -1;
    juce::File wavDir;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--family" && i + 1 < argc) onlyF = juce::String (argv[++i]).getIntValue();
        else if (a == "--effect" && i + 2 < argc) { onlyF = juce::String (argv[++i]).getIntValue(); onlyE = juce::String (argv[++i]).getIntValue(); }
        else if (a == "--wav" && i + 1 < argc) wavDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[++i]);
    }
    if (wavDir != juce::File()) wavDir.createDirectory();

    Stats st;
    for (const int rate : { 48000, 44100 })
    {
        const double sr = rate;
        const bool main = rate == 48000;
        const Buffer word = testWord (sr, 0.6), tiny = testWord (sr, 0.02, 2), longWord = testWord (sr, 2.5, 3);
        Buffer silence (2, (int) (0.3 * sr));
        silence.clear();
        for (int f = 0; f < numFamilies; ++f)
        {
            if (onlyF >= 0 && f != onlyF) continue;
            for (int e = 0; e < 8; ++e)
            {
                if (onlyE >= 0 && e != onlyE) continue;
                const auto inf = fx::info (f, e);
                fx::Context ctx;
                ctx.sampleRate = sr;
                ctx.k = inf.defaults;
                ctx.tailSeconds = 4.0;

                check (f, e, word, ctx, "valores de fábrica", st, true);
                if (main && wavDir != juce::File())
                {
                    Buffer out = fx::process (f, e, word, ctx);
                    const bool send = catalog()[(size_t) f].fx[(size_t) e].kind == Kind::send;
                    const float g = send ? dsp::peak (word) / juce::jmax (1.0e-6f, dsp::peak (out)) * 0.7f : 1.0f;
                    Buffer mix (2, juce::jmax (word.getNumSamples(), out.getNumSamples()) + (int) (0.2 * sr));
                    mix.clear();
                    if (send) dsp::addFrom (mix, 0, word, 0, word.getNumSamples(), 1.0f, 1.0f);
                    dsp::addFrom (mix, 0, out, 0, out.getNumSamples(), g, g);
                    writeWav (wavDir.getChildFile (juce::String::formatted ("%d%d ", f, e) + name (f, e).replaceCharacter ('/', '-') + ".wav"), mix, sr);
                }
                if (! main) continue;

                for (int space = 0; space < 3; ++space)
                    for (int pat : { 0, 7, 10 })
                    {
                        if (pat != 0 && ! inf.usesPattern) continue;
                        auto c = ctx; c.space = space; c.pattern = pat; c.seed = 7;
                        check (f, e, word, c, "espacio " + juce::String (space) + " patrón " + juce::String (pat), st, false);
                    }
                for (float v : { 0.0f, 10.0f })
                {
                    auto c = ctx; c.k = { v, v, v, v };
                    check (f, e, word, c, "perillas en " + juce::String (v, 0), st, false);
                }
                juce::Random rng (42 + f * 8 + e);
                for (int r = 0; r < 3; ++r)
                {
                    auto c = ctx;
                    for (auto& k : c.k) k = rng.nextFloat() * 10.0f;
                    c.bpm = 70.0 + rng.nextFloat() * 110.0;
                    c.tailSeconds = 0.5 + rng.nextFloat() * 8.0;
                    check (f, e, word, c, "azar " + juce::String (r), st, false);
                }
                { auto c = ctx; c.tailSeconds = 16.0; c.bpm = 60.0; check (f, e, word, c, "cola larga", st, false); }
                check (f, e, tiny, ctx, "región de 20 ms", st, false);
                check (f, e, longWord, ctx, "región de 2.5 s", st, false);
                {
                    Buffer one (2, 1); one.clear();
                    check (f, e, one, ctx, "una muestra", st, false);
                    check (f, e, silence, ctx, "silencio", st, false);
                }
            }
        }
    }
    std::printf ("\n%d corridas, %d fallas, %d advertencias, la más lenta %.0f ms\n", st.runs, st.fails, st.warns, st.worstMs);
    return st.fails > 0 ? 1 : 0;
}
