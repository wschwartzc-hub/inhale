#include "Take.h"
#include <cmath>

namespace inhale
{
std::vector<Word> detectWords (const juce::AudioBuffer<float>& audio, double sr)
{
    std::vector<Word> words;
    const int len = audio.getNumSamples();
    const int nch = juce::jmin (2, audio.getNumChannels());
    if (len < 64 || nch == 0) return words;

    const int hop = juce::jmax (16, (int) std::round (sr * 0.005));     // 5 ms
    const int nFrames = len / hop;
    if (nFrames < 4) return words;

    auto sample = [&] (int i)
    {
        float v = 0;
        for (int c = 0; c < nch; ++c) v += audio.getSample (c, i);
        return v / (float) nch;
    };

    // envolvente RMS en dB (ventana de 10 ms centrada)
    std::vector<float> env ((size_t) nFrames);
    float peakDb = -120.0f;
    for (int f = 0; f < nFrames; ++f)
    {
        const int a = juce::jmax (0, f * hop - hop / 2), b = juce::jmin (len, f * hop + hop + hop / 2);
        double sum = 0;
        for (int i = a; i < b; ++i) { const float s = sample (i); sum += (double) s * s; }
        const float rms = (float) std::sqrt (sum / juce::jmax (1, b - a));
        env[(size_t) f] = juce::Decibels::gainToDecibels (rms, -120.0f);
        peakDb = juce::jmax (peakDb, env[(size_t) f]);
    }
    if (peakDb < -62.0f) return words;

    const float openTh  = juce::jmax (peakDb - 30.0f, -56.0f);
    const float closeTh = juce::jmax (peakDb - 40.0f, -64.0f);
    const float riseTh  = peakDb - 26.0f;
    const int holdFrames = (int) std::round (0.06 * sr / hop);        // 60 ms de silencio cierra la palabra
    const int minGapFrames = (int) std::round (0.15 * sr / hop);      // 150 ms entre inicios dentro de una frase

    auto refineOnset = [&] (int f)
    {
        // retrocede hasta el valle anterior (máximo 40 ms)
        int m = f;
        for (int k = 0; k < 8 && m > 0 && env[(size_t) m - 1] < env[(size_t) m]; ++k) --m;
        // primer punto donde la señal pasa el 8 % del pico de los siguientes 40 ms
        const int from = m * hop, to = juce::jmin (len, f * hop + (int) (0.04 * sr));
        float pk = 0;
        for (int i = from; i < to; ++i) pk = juce::jmax (pk, std::abs (sample (i)));
        for (int i = from; i < to; ++i)
            if (std::abs (sample (i)) > 0.08f * pk)
                return (juce::int64) juce::jmax (0, i - (int) (0.002 * sr));
        return (juce::int64) from;
    };

    bool open = false;
    int below = 0, lastOnset = -1000000;
    Word cur;
    for (int f = 0; f < nFrames; ++f)
    {
        const float e = env[(size_t) f];
        if (! open)
        {
            if (e > openTh)
            {
                open = true; below = 0; lastOnset = f;
                cur.start = refineOnset (f);
            }
            continue;
        }

        if (e < closeTh)
        {
            if (++below >= holdFrames)
            {
                cur.end = (juce::int64) (f - below + 1) * hop;
                if (cur.end - cur.start > (juce::int64) (0.04 * sr)) words.push_back (cur);
                open = false;
            }
            continue;
        }
        below = 0;

        // un golpe fuerte dentro de la frase también es un inicio
        if (f - lastOnset >= minGapFrames && f >= 8 && e > riseTh)
        {
            float mn = e;
            int mi = f;
            for (int k = 1; k <= 8; ++k)
                if (env[(size_t) (f - k)] < mn) { mn = env[(size_t) (f - k)]; mi = f - k; }
            if (e - mn > 10.0f && mi > lastOnset + 2)
            {
                cur.end = (juce::int64) mi * hop;
                if (cur.end - cur.start > (juce::int64) (0.04 * sr)) words.push_back (cur);
                cur.start = refineOnset (f);
                lastOnset = f;
            }
        }
    }
    if (open)
    {
        cur.end = len;
        if (cur.end - cur.start > (juce::int64) (0.04 * sr)) words.push_back (cur);
    }

    // orden y sin solapes
    for (size_t i = 1; i < words.size(); ++i)
        words[i].start = juce::jmax (words[i].start, words[i - 1].start + 1);
    for (size_t i = 0; i + 1 < words.size(); ++i)
        words[i].end = juce::jmin (words[i].end, words[i + 1].start);
    return words;
}

void Take::analyse()
{
    words = detectWords (audio, sampleRate);
    const int len = audio.getNumSamples();
    peaks.assign ((size_t) (len / peakBlock + 1), 0.0f);
    for (int c = 0; c < audio.getNumChannels(); ++c)
    {
        const float* x = audio.getReadPointer (c);
        for (int i = 0; i < len; ++i)
        {
            auto& p = peaks[(size_t) (i / peakBlock)];
            p = juce::jmax (p, std::abs (x[i]));
        }
    }
}

juce::int64 Take::wordEnd (int i) const
{
    if (i < 0 || i >= (int) words.size()) return 0;
    const auto& w = words[(size_t) i];
    const auto minLen = (juce::int64) (0.08 * sampleRate), maxLen = (juce::int64) (1.5 * sampleRate);
    return juce::jlimit (juce::jmin (w.start + minLen, length()), juce::jmin (w.start + maxLen, length()), w.end);
}

// ---------------------------------------------------------------------------------------------
void Recorder::arm (double sampleRate, double maxSeconds)
{
    st.store (idle);
    sr = sampleRate;
    const int maxSamples = (int) (maxSeconds * sr);
    buf.setSize (2, maxSamples, false, false, true);
    peaks.assign ((size_t) (maxSamples / Take::peakBlock + 2), 0.0f);
    count.store (0);
    runningPeak = 0.0f;
    stopRequested.store (false);
    waitPlay.store (false);
    startSec = -1.0;
    st.store (armed);
}

void Recorder::stop()
{
    if (st.load() == armed) { st.store (idle); return; }
    stopRequested.store (true);
}

void Recorder::cancel()
{
    st.store (idle);
    count.store (0);
}

std::unique_ptr<Take> Recorder::collect()
{
    if (st.load() != finished) return {};
    const auto n = (int) count.load();
    st.store (idle);
    if (n < (int) (0.1 * sr)) return {};

    auto t = std::make_unique<Take>();
    t->audio.setSize (2, n);
    for (int c = 0; c < 2; ++c) t->audio.copyFrom (c, 0, buf, c, 0, n);
    t->sampleRate = sr;
    t->timelineSec = startSec;
    t->name = "TAKE " + juce::Time::getCurrentTime().formatted ("%H:%M");
    t->analyse();
    buf.setSize (2, 0);   // libera la memoria
    return t;
}

void Recorder::process (const juce::AudioBuffer<float>& in, int numSamples,
                        bool hasTransport, bool hostPlaying, juce::int64 timeSamples)
{
    int s = st.load (std::memory_order_acquire);
    if (s == armed)
    {
        if (hasTransport && ! hostPlaying) { waitPlay.store (true); return; }   // espera a que el DAW toque
        waitPlay.store (false);
        hadTransport = hasTransport && hostPlaying;
        startSec = hadTransport ? (double) timeSamples / sr : -1.0;
        expectedTime = timeSamples;
        st.store (recording);
        s = recording;
    }
    if (s != recording) return;

    auto finish = [&] { st.store (finished, std::memory_order_release); };

    if (stopRequested.load()) { finish(); return; }
    if (hadTransport && (! hasTransport || ! hostPlaying || std::abs (timeSamples - expectedTime) > 2))
    {
        finish();   // el DAW se detuvo o saltó (loop): la toma termina aquí
        return;
    }

    const auto have = count.load (std::memory_order_relaxed);
    const int max = buf.getNumSamples();
    const int n = (int) juce::jmin ((juce::int64) numSamples, (juce::int64) max - have);
    const int inCh = in.getNumChannels();
    if (n > 0 && inCh > 0)
    {
        for (int c = 0; c < 2; ++c)
            buf.copyFrom (c, (int) have, in, juce::jmin (c, inCh - 1), 0, n);

        for (int i = 0; i < n; ++i)
        {
            const auto idx = have + i;
            const float v = juce::jmax (std::abs (buf.getSample (0, (int) idx)), std::abs (buf.getSample (1, (int) idx)));
            runningPeak = juce::jmax (runningPeak, v);
            if ((idx + 1) % Take::peakBlock == 0)
            {
                peaks[(size_t) (idx / Take::peakBlock)] = runningPeak;
                runningPeak = 0.0f;
            }
        }
        count.store (have + n, std::memory_order_release);
    }
    expectedTime = timeSamples + numSamples;
    if (have + n >= max) finish();
}
} // namespace inhale
