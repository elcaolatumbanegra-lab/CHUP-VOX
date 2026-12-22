#include "Engine.h"

namespace chup
{
double intervalSamples (double bpm, int rateIndex, double sr)
{
    return 4.0 * 60.0 / juce::jlimit (20.0, 400.0, bpm) * kRates[juce::jlimit (0, 8, rateIndex)] * sr;
}

std::vector<Segment> detectSegments (const Buffer& b, double sr)
{
    std::vector<Segment> out;
    const int n = b.getNumSamples(), hop = juce::jmax (1, (int) (0.01 * sr));
    if (n < hop) return out;

    std::vector<float> env;
    for (int p = 0; p < n; p += hop)
    {
        float e = 0;
        const int len = juce::jmin (hop, n - p);
        for (int c = 0; c < b.getNumChannels(); ++c)
            e = juce::jmax (e, b.getRMSLevel (c, p, len));
        env.push_back (e);
    }

    auto sorted = env;
    std::sort (sorted.begin(), sorted.end());
    const float floorLevel = sorted[sorted.size() / 10];
    const float top = sorted[(sorted.size() - 1) * 98 / 100];
    const float peak = sorted.back();
    if (peak < 0.002f) return out;                                   // silencio

    // El umbral queda sobre el ruido, pero nunca tan alto que borre una voz sin pausas
    const float thr = juce::jmax (0.001f, juce::jmin (juce::jmax (floorLevel * 3.0f, top * 0.08f), peak * 0.5f));

    int start = -1;
    for (size_t i = 0; i <= env.size(); ++i)
    {
        const bool on = i < env.size() && env[i] > thr;
        if (on && start < 0) start = (int) i;
        if (! on && start >= 0)
        {
            Segment s { juce::jmax (0, start * hop - hop), juce::jmin (n, (int) i * hop + hop) };
            // Ajuste fino: el fragmento empieza 2 ms antes del primer sonido real,
            // para que las repeticiones entren a tiempo
            for (int k = s.start; k < s.end; ++k)
            {
                float a = 0;
                for (int c = 0; c < b.getNumChannels(); ++c) a = juce::jmax (a, std::abs (b.getSample (c, k)));
                if (a > thr) { s.start = juce::jmax (s.start, k - (int) (0.002 * sr)); break; }
            }
            if (! out.empty() && s.start - out.back().end < (int) (0.06 * sr))
                out.back().end = s.end;                              // une huecos cortos
            else
                out.push_back (s);
            start = -1;
        }
    }

    out.erase (std::remove_if (out.begin(), out.end(),
                               [sr] (const Segment& s) { return s.end - s.start < (int) (0.06 * sr); }),
               out.end());
    return out;
}

Buffer extract (const Buffer& take, double takeRate, int start, int end, double targetRate)
{
    start = juce::jlimit (0, take.getNumSamples(), start);
    end = juce::jlimit (start, take.getNumSamples(), end);
    const int inLen = end - start;
    if (inLen <= 0 || take.getNumChannels() == 0) return {};

    const double ratio = takeRate / targetRate;
    const int outLen = juce::jmax (1, (int) std::llround (inLen / ratio));
    Buffer out (2, outLen);

    for (int c = 0; c < 2; ++c)
    {
        const float* src = take.getReadPointer (juce::jmin (c, take.getNumChannels() - 1)) + start;
        if (std::abs (ratio - 1.0) < 1.0e-9)
        {
            out.copyFrom (c, 0, src, juce::jmin (inLen, outLen));
            continue;
        }
        juce::WindowedSincInterpolator interp;
        const int latency = (int) std::llround (interp.getBaseLatency() / ratio);
        std::vector<float> in ((size_t) (inLen + 512), 0.0f), tmp ((size_t) (outLen + latency), 0.0f);
        std::copy (src, src + inLen, in.begin());
        interp.process (ratio, in.data(), tmp.data(), outLen + latency, (int) in.size(), 0);
        out.copyFrom (c, 0, tmp.data() + latency, outLen);
    }
    return out;
}

namespace
{
    float raised (int i, int len) { return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) len); }

    void fadeEdges (Buffer& b, int fadeIn, int fadeOut)
    {
        const int n = b.getNumSamples();
        fadeIn = juce::jmin (fadeIn, n / 2);
        fadeOut = juce::jmin (fadeOut, n / 2);
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            auto* d = b.getWritePointer (c);
            for (int i = 0; i < fadeIn; ++i)  d[i] *= raised (i, fadeIn);
            for (int i = 0; i < fadeOut; ++i) d[n - 1 - i] *= raised (i, fadeOut);
        }
    }

    void phone (Buffer& b, double sr, float tone, float mix)
    {
        using C = juce::dsp::IIR::Coefficients<float>;
        const float centre = 700.0f * std::pow (2600.0f / 700.0f, tone);
        const float nyq = (float) sr * 0.45f;
        const auto hp = C::makeHighPass (sr, centre / 2.6f);
        const auto lp = C::makeLowPass (sr, juce::jmin (nyq, centre * 2.1f));
        const auto pk = C::makePeakFilter (sr, centre, 1.1f, 2.0f);

        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            juce::dsp::IIR::Filter<float> f1 (hp), f2 (hp), f3 (lp), f4 (lp), f5 (pk);
            auto* d = b.getWritePointer (c);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                float w = f5.processSample (f4.processSample (f3.processSample (f2.processSample (f1.processSample (d[i])))));
                w = std::tanh (w * 1.6f) / 1.3f;                      // leve saturación de línea
                d[i] += mix * (w - d[i]);
            }
        }
    }

    void chorus (Buffer& b, double sr, float depth, float mix)
    {
        const int n = b.getNumSamples();
        Buffer dry;
        dry.makeCopyOf (b);
        const float twoPi = juce::MathConstants<float>::twoPi;
        for (int c = 0; c < 2; ++c)
        {
            const float* in = dry.getReadPointer (c);
            auto* out = b.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                float wet = 0;
                for (int v = 0; v < 2; ++v)
                {
                    const float base = v == 0 ? 11.0f : 17.0f, hz = v == 0 ? 0.83f : 1.31f;
                    const float phase = twoPi * (hz * (float) i / (float) sr + 0.25f * (float) c + 0.4f * (float) v);
                    const float pos = (float) i - (float) sr * 0.001f * (base + 6.0f * depth * std::sin (phase));
                    if (pos >= 0)
                    {
                        const int a = (int) pos;
                        const float f = pos - (float) a;
                        wet += in[a] + f * (in[juce::jmin (a + 1, n - 1)] - in[a]);
                    }
                }
                out[i] = in[i] * (1.0f - 0.45f * mix) + wet * 0.45f * mix;
            }
        }
    }

    // Reverb inversa: invertir -> reverberar -> volver a invertir
    Buffer backverbSwell (const Buffer& word, double sr, float size)
    {
        const int pre = (int) ((0.25 + 1.75 * size) * sr);
        const int wl = juce::jmin (word.getNumSamples(), (int) (2.0 * sr));
        const int total = pre + wl;

        Buffer r (2, total);
        r.clear();
        for (int c = 0; c < 2; ++c)
        {
            r.copyFrom (c, 0, word, c, 0, wl);
            r.reverse (c, 0, wl);
        }

        juce::Reverb verb;
        verb.setSampleRate (sr);
        juce::Reverb::Parameters p;
        p.roomSize = 0.6f + 0.35f * size;
        p.damping = 0.35f;
        p.wetLevel = 1.0f;
        p.dryLevel = 0.0f;
        p.width = 1.0f;
        verb.setParameters (p);
        verb.reset();
        verb.processStereo (r.getWritePointer (0), r.getWritePointer (1), total);
        r.reverse (0, total);

        // La subida termina justo donde entra la primera repetición (+30 ms de cruce)
        const int cross = juce::jmin (wl, (int) (0.03 * sr));
        Buffer swell (2, pre + cross);
        for (int c = 0; c < 2; ++c)
            swell.copyFrom (c, 0, r, c, 0, pre + cross);
        fadeEdges (swell, (int) (0.05 * sr), cross);

        const float m = swell.getMagnitude (0, swell.getNumSamples());
        const float target = word.getMagnitude (0, wl) * 0.9f;
        if (m > 1.0e-6f) swell.applyGain (target / m);
        return swell;
    }
}

void render (const Buffer& word, double sr, const Settings& s, Rendered& out)
{
    out = {};
    out.sampleRate = sr;
    out.bpm = s.bpm;
    const int wordLen = word.getNumSamples();
    if (wordLen <= 0) return;

    out.word.makeCopyOf (word);
    fadeEdges (out.word, (int) (0.003 * sr), (int) (0.005 * sr));

    const int repeats = kRepeats[juce::jlimit (0, 6, s.repeatsIndex)];
    const double step = intervalSamples (s.bpm, s.rateIndex, sr);
    const int total = (int) std::llround (step * repeats);
    const int tail = (int) (0.12 * sr);

    Buffer st (2, total + tail);
    st.clear();
    for (int k = 0; k < repeats; ++k)
    {
        // Redondeo sobre la posición absoluta: sin deriva acumulada
        const int a = (int) std::llround (step * k), b = (int) std::llround (step * (k + 1));
        const int len = juce::jmin (b - a, wordLen);
        const int fi = juce::jmax (1, juce::jmin ((int) (0.002 * sr), len / 8));
        const int fo = juce::jmax (1, juce::jmin ((int) (0.005 * sr), len / 4));
        for (int c = 0; c < 2; ++c)
        {
            const float* src = word.getReadPointer (c);
            auto* dst = st.getWritePointer (c) + a;
            for (int i = 0; i < len; ++i)
            {
                float g = 1.0f;
                if (i < fi) g = raised (i, fi);
                if (i >= len - fo) g *= raised (len - 1 - i, fo);
                dst[i] = src[i] * g;
            }
        }
    }

    const int rise = (int) (juce::jlimit (0.0f, 1.0f, s.fadeIn) * (float) total);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < rise; ++i)
            st.getWritePointer (c)[i] *= 0.03f + 0.97f * (float) i / (float) rise;

    Buffer swell;
    if (s.backOn && s.backMix > 0.0f)
    {
        swell = backverbSwell (word, sr, juce::jlimit (0.0f, 1.0f, s.backSize));
        swell.applyGain (s.backMix);
        out.preroll = (int) ((0.25 + 1.75 * juce::jlimit (0.0f, 1.0f, s.backSize)) * sr);
    }

    out.fx.setSize (2, out.preroll + st.getNumSamples());
    out.fx.clear();
    for (int c = 0; c < 2; ++c)
    {
        out.fx.copyFrom (c, out.preroll, st, c, 0, st.getNumSamples());
        if (swell.getNumSamples() > 0)
            out.fx.addFrom (c, 0, swell, c, 0, juce::jmin (swell.getNumSamples(), out.fx.getNumSamples()));
    }

    if (s.phoneOn)  phone (out.fx, sr, s.phoneTone, s.phoneMix);
    if (s.chorusOn) chorus (out.fx, sr, s.chorusDepth, s.chorusMix);
    fadeEdges (out.fx, (int) (0.001 * sr), (int) (0.01 * sr));
    out.stutterLength = total;
}
}
