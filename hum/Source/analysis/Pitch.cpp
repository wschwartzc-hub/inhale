#include "Pitch.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace hum
{
namespace
{
    constexpr double fs = 16000.0;                 // se analiza a 16 kHz
    constexpr int hop = 160;                       // 10 ms
    constexpr int W = 640;                         // ventana de 40 ms
    constexpr float minHz = 55.0f, maxHz = 1100.0f;
    constexpr int tauMin = (int) (fs / maxHz);     // 14
    constexpr int tauMax = (int) (fs / minHz) + 1; // 291
    constexpr int fftOrder = 11;                   // 2048 ≥ W + tauMax + W
    constexpr int fftSize = 1 << fftOrder;

    // Rejilla del Viterbi: 20 cents por casilla de LA1 a RE6.
    constexpr float binLow = 33.0f, binStep = 0.2f;
    constexpr int numBins = 266;
    constexpr int maxJump = 15;                    // hasta 3 semitonos por cuadro
    constexpr int numThresholds = 100;

    float binMidi (int b) { return binLow + binStep * (float) b; }

    // Remuestrea a 16 kHz (paso bajo de 8º orden + Lagrange).
    std::vector<float> toAnalysisRate (const float* in, int n, double sr)
    {
        std::vector<float> src (in, in + n);
        if (sr > fs * 1.02)
        {
            static const double qs[] = { 0.5098, 0.6013, 0.9000, 2.5629 };
            for (double q : qs)
            {
                juce::IIRFilter f;
                f.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 6500.0, q));
                f.processSamples (src.data(), n);
            }
        }
        const double ratio = sr / fs;
        const int outN = (int) std::floor ((double) n / ratio);
        std::vector<float> out ((size_t) juce::jmax (0, outN));
        if (outN > 0)
        {
            juce::LagrangeInterpolator li;
            li.process (ratio, src.data(), out.data(), outN, n, 0);
        }
        return out;
    }

    // Distribución beta de los umbrales de YIN (media 0.15), como en pYIN.
    const std::array<float, numThresholds>& thresholdPrior()
    {
        static const auto prior = []
        {
            std::array<float, numThresholds> p {};
            const double a = 2.0, b = 11.333;
            double sum = 0;
            for (int i = 0; i < numThresholds; ++i)
            {
                const double x = (i + 0.5) / numThresholds;
                p[(size_t) i] = (float) (std::pow (x, a - 1) * std::pow (1 - x, b - 1));
                sum += p[(size_t) i];
            }
            for (auto& v : p) v = (float) (v / sum);
            return p;
        }();
        return prior;
    }

    struct Candidate { float midi; float prob; };
}

PitchTrack trackPitch (const juce::AudioBuffer<float>& buffer, double sampleRate, const std::atomic<bool>* cancel)
{
    const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
    std::vector<float> mono ((size_t) n, 0.0f);
    for (int c = 0; c < ch; ++c)
        juce::FloatVectorOperations::addWithMultiply (mono.data(), buffer.getReadPointer (c), 1.0f / (float) juce::jmax (1, ch), n);
    return trackPitch (mono.data(), n, sampleRate, cancel);
}

PitchTrack trackPitch (const float* samples, int numSamples, double sampleRate, const std::atomic<bool>* cancel)
{
    PitchTrack out;
    if (samples == nullptr || numSamples <= 0 || sampleRate <= 0) return out;

    // Señal a 16 kHz con W/2 ceros delante: así el cuadro i queda centrado en i · 10 ms.
    auto x16 = toAnalysisRate (samples, numSamples, sampleRate);
    std::vector<float> x ((size_t) (W / 2), 0.0f);
    x.insert (x.end(), x16.begin(), x16.end());
    x.resize (x.size() + (size_t) (W + tauMax + hop), 0.0f);

    const int frames = (int) x16.size() / hop + 1;
    out.midi.assign ((size_t) frames, 0.0f);
    out.prob.assign ((size_t) frames, 0.0f);
    out.db.assign ((size_t) frames, -120.0f);

    juce::dsp::FFT fft (fftOrder);
    std::vector<float> a ((size_t) fftSize * 2), b ((size_t) fftSize * 2), cum ((size_t) (W + tauMax + 1));
    std::vector<float> d ((size_t) tauMax + 1), dn ((size_t) tauMax + 1);
    std::vector<std::vector<Candidate>> cands ((size_t) frames);
    const auto& prior = thresholdPrior();

    // ------------------------------------------------------------------ 1. YIN probabilístico por cuadro
    float peakDb = -120.0f;
    for (int f = 0; f < frames; ++f)
    {
        if (cancel != nullptr && cancel->load()) return out;
        const float* fr = x.data() + (size_t) f * hop;

        // nivel (ventana centrada de 20 ms)
        double e = 0;
        for (int j = W / 2 - 160; j < W / 2 + 160; ++j) e += (double) fr[j] * fr[j];
        const float db = (float) (10.0 * std::log10 (e / 320.0 + 1e-12));
        out.db[(size_t) f] = db;
        peakDb = juce::jmax (peakDb, db);

        // autocorrelación por FFT: r(τ) = Σ_{j<W} x[j] · x[j+τ]
        std::fill (a.begin(), a.end(), 0.0f);
        std::fill (b.begin(), b.end(), 0.0f);
        std::copy (fr, fr + W + tauMax, a.begin());
        std::copy (fr, fr + W, b.begin());
        fft.performRealOnlyForwardTransform (a.data(), true);
        fft.performRealOnlyForwardTransform (b.data(), true);
        for (int k = 0; k <= fftSize / 2; ++k)
        {
            const float ar = a[(size_t) (2 * k)], ai = a[(size_t) (2 * k + 1)];
            const float br = b[(size_t) (2 * k)], bi = b[(size_t) (2 * k + 1)];
            a[(size_t) (2 * k)] = ar * br + ai * bi;       // A · conj(B)
            a[(size_t) (2 * k + 1)] = ai * br - ar * bi;
        }
        fft.performRealOnlyInverseTransform (a.data());

        cum[0] = 0;
        for (int j = 0; j < W + tauMax; ++j) cum[(size_t) j + 1] = cum[(size_t) j] + fr[j] * fr[j];
        const float e0 = cum[(size_t) W];
        if (e0 < 1e-9f) continue;

        // diferencia y diferencia normalizada acumulada (CMNDF)
        d[0] = 0; dn[0] = 1;
        double running = 0;
        for (int t = 1; t <= tauMax; ++t)
        {
            const float et = cum[(size_t) (t + W)] - cum[(size_t) t];
            d[(size_t) t] = juce::jmax (0.0f, e0 + et - 2.0f * a[(size_t) t]);
            running += d[(size_t) t];
            dn[(size_t) t] = running > 0 ? (float) ((double) d[(size_t) t] * t / running) : 1.0f;
        }

        // cada umbral elige el primer valle bajo el umbral; se suma su probabilidad a priori
        auto& c = cands[(size_t) f];
        auto addCandidate = [&] (int t, float p)
        {
            // interpolación parabólica del valle
            float tt = (float) t;
            if (t > 1 && t < tauMax)
            {
                const float y0 = dn[(size_t) t - 1], y1 = dn[(size_t) t], y2 = dn[(size_t) t + 1];
                const float den = y0 - 2 * y1 + y2;
                if (std::abs (den) > 1e-9f) tt += juce::jlimit (-0.5f, 0.5f, 0.5f * (y0 - y2) / den);
            }
            const float m = hzToMidi ((float) fs / tt);
            for (auto& k : c)
                if (std::abs (k.midi - m) < 0.01f) { k.prob += p; return; }
            c.push_back ({ m, p });
        };

        int globalMin = tauMin;
        for (int t = tauMin; t <= tauMax; ++t)
            if (dn[(size_t) t] < dn[(size_t) globalMin]) globalMin = t;

        for (int i = 0; i < numThresholds; ++i)
        {
            const float thr = (float) (i + 1) / numThresholds;
            int found = -1;
            for (int t = tauMin; t < tauMax; ++t)
            {
                if (dn[(size_t) t] < thr)
                {
                    while (t + 1 < tauMax && dn[(size_t) t + 1] < dn[(size_t) t]) ++t;
                    found = t;
                    break;
                }
            }
            if (found >= 0) addCandidate (found, prior[(size_t) i]);
            else            addCandidate (globalMin, prior[(size_t) i] * 0.01f);
        }
    }

    // ------------------------------------------------------------------ 2. Viterbi: altura y voz/silencio
    // Estados: [0, numBins) con voz, [numBins, 2·numBins) sin voz (recuerdan la altura para no saltar).
    const float gateDb = juce::jmax (-60.0f, peakDb - 45.0f);
    constexpr float stay = 0.99f, swap = 0.01f;
    std::array<float, maxJump * 2 + 1> jumpW {};
    {
        float s = 0;
        for (int k = -maxJump; k <= maxJump; ++k) s += (jumpW[(size_t) (k + maxJump)] = (float) (maxJump + 1 - std::abs (k)));
        for (auto& w : jumpW) w = std::log (w / s);
    }
    const float logStay = std::log (stay), logSwap = std::log (swap);

    std::vector<float> score ((size_t) numBins * 2), next ((size_t) numBins * 2), obs ((size_t) numBins * 2);
    std::vector<int16_t> back ((size_t) frames * numBins * 2);

    auto observe = [&] (int f)
    {
        std::fill (obs.begin(), obs.end(), 0.0f);
        float voicedSum = 0;
        if (out.db[(size_t) f] > gateDb)
        {
            for (auto& c : cands[(size_t) f])
            {
                const int bin = juce::roundToInt ((c.midi - binLow) / binStep);
                if (bin < 0 || bin >= numBins) continue;
                const float p = juce::jmin (1.0f, c.prob);
                obs[(size_t) bin] += p * 0.5f;
                voicedSum += p * 0.5f;
            }
        }
        const float unv = (1.0f - juce::jmin (1.0f, voicedSum)) / (float) numBins;
        for (int bin = 0; bin < numBins; ++bin)
        {
            obs[(size_t) bin] = std::log (obs[(size_t) bin] + 1e-7f);
            obs[(size_t) (bin + numBins)] = std::log (unv + 1e-7f);
        }
    };

    observe (0);
    for (int s = 0; s < numBins * 2; ++s) score[(size_t) s] = obs[(size_t) s] - std::log ((float) numBins * 2);

    for (int f = 1; f < frames; ++f)
    {
        if (cancel != nullptr && cancel->load()) return out;
        observe (f);
        int16_t* bk = back.data() + (size_t) f * numBins * 2;
        for (int bin = 0; bin < numBins; ++bin)
        {
            float bestV = -1e30f, bestU = -1e30f;
            int argV = bin, argU = bin + numBins;
            const int lo = juce::jmax (0, bin - maxJump), hi = juce::jmin (numBins - 1, bin + maxJump);
            for (int p = lo; p <= hi; ++p)
            {
                const float jw = jumpW[(size_t) (p - bin + maxJump)];
                const float fromV = score[(size_t) p] + jw, fromU = score[(size_t) (p + numBins)] + jw;
                // hacia "con voz"
                if (fromV + logStay > bestV) { bestV = fromV + logStay; argV = p; }
                if (fromU + logSwap > bestV) { bestV = fromU + logSwap; argV = p + numBins; }
                // hacia "sin voz"
                if (fromU + logStay > bestU) { bestU = fromU + logStay; argU = p + numBins; }
                if (fromV + logSwap > bestU) { bestU = fromV + logSwap; argU = p; }
            }
            next[(size_t) bin] = bestV + obs[(size_t) bin];
            next[(size_t) (bin + numBins)] = bestU + obs[(size_t) (bin + numBins)];
            bk[bin] = (int16_t) argV;
            bk[bin + numBins] = (int16_t) argU;
        }
        // normaliza para no perder precisión
        const float mx = *std::max_element (next.begin(), next.end());
        for (int s = 0; s < numBins * 2; ++s) score[(size_t) s] = next[(size_t) s] - mx;
    }

    int state = (int) (std::max_element (score.begin(), score.end()) - score.begin());
    for (int f = frames - 1; f >= 0; --f)
    {
        if (state < numBins)
        {
            // altura fina: el candidato más cercano a la casilla del camino
            const float centre = binMidi (state);
            float best = centre, dist = 0.6f, p = 0;
            for (auto& c : cands[(size_t) f])
            {
                if (std::abs (c.midi - centre) < dist) { dist = std::abs (c.midi - centre); best = c.midi; }
                p += c.prob;
            }
            out.midi[(size_t) f] = best;
            out.prob[(size_t) f] = juce::jlimit (0.0f, 1.0f, p);
        }
        if (f > 0) state = back[(size_t) f * numBins * 2 + (size_t) state];
    }
    return out;
}
} // namespace hum
