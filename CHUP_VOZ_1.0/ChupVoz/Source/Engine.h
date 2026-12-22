// CHUP VOZ - motor DSP (independiente de la interfaz)
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace chup
{
using Buffer = juce::AudioBuffer<float>;

inline constexpr int    kRepeats[]  = { 2, 3, 4, 6, 8, 12, 16 };
// Fracción de redonda de cada división (T = tresillo)
inline constexpr double kRates[]    = { 1.0/2, 1.0/4, 1.0/8, 1.0/16, 1.0/32, 1.0/64, 1.0/12, 1.0/24, 1.0/48 };
inline const char* const kRateNames[] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/8T", "1/16T", "1/32T" };

struct Segment { int start = 0, end = 0; };

struct Settings
{
    int repeatsIndex = 2, rateIndex = 4;
    float fadeIn = 0.0f;                    // 0..1 de la duración del stutter
    bool chorusOn = false;  float chorusDepth = 0.5f, chorusMix = 0.5f;
    bool phoneOn = false;   float phoneTone = 0.5f,   phoneMix = 1.0f;
    bool backOn = false;    float backSize = 0.4f,    backMix = 0.5f;
    double bpm = 120.0;

    bool operator== (const Settings& o) const
    {
        return repeatsIndex == o.repeatsIndex && rateIndex == o.rateIndex && fadeIn == o.fadeIn
            && chorusOn == o.chorusOn && chorusDepth == o.chorusDepth && chorusMix == o.chorusMix
            && phoneOn == o.phoneOn && phoneTone == o.phoneTone && phoneMix == o.phoneMix
            && backOn == o.backOn && backSize == o.backSize && backMix == o.backMix && bpm == o.bpm;
    }
};

struct Rendered
{
    Buffer word;          // fragmento original
    Buffer fx;            // efecto completo (pan y salida se aplican al reproducir)
    int preroll = 0;      // muestras antes de la 1ª repetición (subida del Backverb)
    int stutterLength = 0;
    double sampleRate = 44100.0, bpm = 120.0;
};

/** Duración de una repetición en muestras (bpm = negras por minuto). */
double intervalSamples (double bpm, int rateIndex, double sampleRate);

/** Detecta fragmentos separados por silencios. */
std::vector<Segment> detectSegments (const Buffer&, double sampleRate);

/** Copia [start,end) de la toma, en estéreo, a la frecuencia de destino. */
Buffer extract (const Buffer& take, double takeRate, int start, int end, double targetRate);

/** Genera el efecto. No usar en el hilo de audio. */
void render (const Buffer& word, double sampleRate, const Settings&, Rendered& out);

/** Ganancias de balance: centro = 1/1. */
inline void panGains (float pan, float& l, float& r)
{
    l = pan > 0 ? std::cos (pan * juce::MathConstants<float>::halfPi) : 1.0f;
    r = pan < 0 ? std::cos (-pan * juce::MathConstants<float>::halfPi) : 1.0f;
}

/** Limitador suave: transparente por debajo de 0.9, techo 0.98. */
inline float softLimit (float x)
{
    const float a = std::abs (x);
    if (a <= 0.9f) return x;
    return std::copysign (0.9f + 0.08f * std::tanh ((a - 0.9f) / 0.08f), x);
}
}
