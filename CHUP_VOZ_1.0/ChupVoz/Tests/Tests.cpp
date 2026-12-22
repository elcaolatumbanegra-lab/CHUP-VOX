#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <cstdlib>
#include <new>

// Cuenta reservas de memoria del hilo actual mientras se procesa audio
static thread_local bool countAllocs = false;
static thread_local int allocs = 0;
void* operator new (std::size_t n) { if (countAllocs) ++allocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

static int failures = 0, checks = 0;
#define CHECK(c, msg) do { ++checks; if (! (c)) { ++failures; std::printf ("FALLO: %s (línea %d)\n", std::string (msg).c_str(), __LINE__); } } while (0)

struct Head : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0, sr = 48000;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        p.setIsPlaying (playing);
        return p;
    }
};

static void set (ChupVozProcessor& p, const char* id, float v)
{
    auto* q = p.params.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

// Tres "palabras" (ráfagas de tono) separadas por silencios
static chup::Buffer voiceLike (double sr)
{
    chup::Buffer b (2, (int) (2.0 * sr));
    b.clear();
    for (int w = 0; w < 3; ++w)
        for (int i = 0; i < (int) (0.3 * sr); ++i)
        {
            const float env = juce::jmin (1.0f, (float) i / (float) (0.005 * sr));
            const float v = env * 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * (220.0 * (w + 1)) * i / sr);
            for (int c = 0; c < 2; ++c) b.setSample (c, (int) ((0.2 + 0.6 * w) * sr) + i, v);
        }
    return b;
}

static void run (ChupVozProcessor& p, chup::Buffer& io, Head& head, int block, juce::MidiBuffer* firstMidi = nullptr)
{
    for (int at = 0; at < io.getNumSamples(); at += block)
    {
        const int n = juce::jmin (block, io.getNumSamples() - at);
        chup::Buffer view (io.getArrayOfWritePointers(), 2, at, n);
        juce::MidiBuffer midi;
        if (firstMidi != nullptr && at == 0) midi = *firstMidi;
        countAllocs = true;
        p.processBlock (view, midi);
        countAllocs = false;
        head.ppq += n * head.bpm / 60.0 / head.sr;
    }
}

static void capture (ChupVozProcessor& p, Head& head, double sr, int block)
{
    auto input = voiceLike (sr);
    p.toggleCapture();
    run (p, input, head, block);
    p.toggleCapture();
    chup::Buffer extra (2, block);
    extra.clear();
    run (p, extra, head, block);
    p.finishCaptureNow();
    for (int i = 0; i < 200 && p.getTake() == nullptr; ++i) juce::Thread::sleep (5);
    p.renderNow();
}

static bool finite (const chup::Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float maxStep (const chup::Buffer& b)
{
    float m = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 1; i < b.getNumSamples(); ++i)
            m = juce::jmax (m, std::abs (b.getSample (c, i) - b.getSample (c, i - 1)));
    return m;
}

static int firstSound (const chup::Buffer& b)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > 1.0e-4f) return i;
    return -1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    // --- tiempos musicales
    CHECK (std::abs (chup::intervalSamples (120, 1, 48000) - 24000) < 1e-6, "1/4 a 120");
    CHECK (std::abs (chup::intervalSamples (120, 0, 48000) - 48000) < 1e-6, "1/2 a 120");
    CHECK (std::abs (chup::intervalSamples (120, 6, 48000) - 8000) < 1e-6, "1/8T a 120");

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto in = voiceLike (sr);
        const auto seg = chup::detectSegments (in, sr);
        CHECK (seg.size() == 3, "detecta 3 palabras");
        if (seg.size() != 3) continue;
        CHECK (std::abs (seg[1].start / sr - 0.8) < 0.03, "inicio de la 2a palabra");

        const auto word = chup::extract (in, sr, seg[0].start, seg[0].end, sr);
        // todas las combinaciones
        for (int rep = 0; rep < 7; ++rep)
            for (int rate = 0; rate < 9; ++rate)
            {
                chup::Settings s;
                s.repeatsIndex = rep; s.rateIndex = rate; s.bpm = 137.0;
                chup::Rendered r;
                chup::render (word, sr, s, r);
                const auto expected = std::llround (chup::intervalSamples (137.0, rate, sr) * chup::kRepeats[rep]);
                CHECK (r.stutterLength == expected, "duración exacta");
                CHECK (finite (r.fx), "sin NaN");
                CHECK (maxStep (r.fx) < 0.08f * (float) (44100.0 / sr) + 0.03f, "sin saltos bruscos (clics)");
            }

        chup::Settings all;
        all.chorusOn = all.phoneOn = all.backOn = true;
        all.backSize = 1.0f; all.backMix = 1.0f; all.fadeIn = 1.0f;
        chup::Rendered r;
        chup::render (word, sr, all, r);
        CHECK (finite (r.fx), "efectos sin NaN");
        CHECK (r.preroll == (int) (2.0 * sr), "preroll del backverb");
        all.phoneOn = false;      // el filtro Phone atenúa mucho el tono grave de prueba
        chup::render (word, sr, all, r);
        CHECK (r.fx.getMagnitude (0, 0, r.preroll) > 0.05f, "el backverb suena antes");
        CHECK (r.fx.getRMSLevel (0, r.preroll - (int) (0.3 * sr), (int) (0.25 * sr))
                 > 2.0f * r.fx.getRMSLevel (0, 0, (int) (0.25 * sr)), "el backverb crece");
    }

    // --- cada efecto cambia el sonido
    {
        const auto word = chup::extract (voiceLike (48000), 48000, 9600, 24000, 48000);
        chup::Settings dry;
        chup::Rendered a, b;
        chup::render (word, 48000, dry, a);
        auto differs = [&] (chup::Settings s)
        {
            chup::render (word, 48000, s, b);
            if (b.fx.getNumSamples() != a.fx.getNumSamples()) return true;
            float d = 0;
            for (int i = 0; i < a.fx.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.fx.getSample (0, i) - b.fx.getSample (0, i)));
            return d > 0.02f;
        };
        auto s = dry; s.chorusOn = true; CHECK (differs (s), "chorus actúa");
        s = dry; s.phoneOn = true;       CHECK (differs (s), "phone actúa");
        s = dry; s.backOn = true;        CHECK (differs (s), "backverb actúa");
        s = dry; s.fadeIn = 1.0f;        CHECK (differs (s), "fade in actúa");
    }

    // --- procesador completo
    for (int block : { 16, 64, 441, 512, 2048 })
    {
        const double sr = 48000;
        ChupVozProcessor p;
        Head head;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);

        auto pass = voiceLike (sr);
        const auto original = pass;
        run (p, pass, head, block);
        bool same = true;
        for (int i = 0; i < pass.getNumSamples(); ++i) same = same && pass.getSample (0, i) == original.getSample (0, i);
        CHECK (same, "en reposo la señal pasa intacta");

        capture (p, head, sr, block);
        CHECK (p.getTake() != nullptr, "captura");
        if (p.getTake() == nullptr) continue;
        CHECK (p.getTake()->segments.size() == 3, "segmentos en la toma");

        // disparo MIDI fuera de la cuadrícula: debe caer en el siguiente tiempo
        allocs = 0;
        head.ppq = 8.3;
        chup::Buffer out (2, 96000);
        out.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 3);
        run (p, out, head, block, &midi);
        const int expected = (int) std::llround ((9.0 - 8.3) * 24000);
        const int got = firstSound (out);
        CHECK (got >= expected && got < expected + 100, "cuantizado al tiempo: " + std::to_string (got) + " vs " + std::to_string (expected));
        CHECK (maxStep (out) < 0.1f, "reproducción sin clics");

        // parámetros cambiando en plena reproducción
        set (p, "backOn", 0);
        p.preview();
        for (int k = 0; k < 40; ++k)
        {
            set (p, "pan", (k % 2) ? 1.0f : -1.0f);
            set (p, "output", (k % 3) ? 12.0f : -24.0f);
            chup::Buffer chunk (2, block);
            chunk.clear();
            run (p, chunk, head, block);
            CHECK (finite (chunk) && chunk.getMagnitude (0, block) <= 0.981f, "salida limitada");
        }
        CHECK (allocs == 0, "sin reservas de memoria en el hilo de audio: " + std::to_string (allocs));

        // guardar / recuperar
        set (p, "rate", 7); set (p, "repeats", 5); set (p, "phoneOn", 1);
        p.setSelection (40000, 45000);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        ChupVozProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK ((int) q.params.getRawParameterValue ("rate")->load() == 7, "recupera rate");
        CHECK ((int) q.params.getRawParameterValue ("repeats")->load() == 5, "recupera repeats");
        CHECK (q.getTake() != nullptr && q.getSelection().start == 40000 && q.getSelection().end == 45000, "recupera la toma y la selección");

        // exportación WAV
        set (p, "backOn", 1);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("chup_test.wav");
        CHECK (p.exportWav (file), "exporta");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (file.createInputStream().release(), true));
        CHECK (rd != nullptr && rd->numChannels == 2 && rd->bitsPerSample == 24 && rd->sampleRate == sr, "formato WAV 24 bits estéreo");
        rd.reset();
        file.deleteFile();

        // cambio de frecuencia de muestreo con la toma ya hecha
        p.releaseResources();
        p.prepareToPlay (96000, block);
        head.sr = 96000;
        p.preview();
        chup::Buffer hi (2, 96000);
        hi.clear();
        run (p, hi, head, block);
        CHECK (finite (hi) && hi.getMagnitude (0, hi.getNumSamples()) > 0.01f, "suena tras cambiar a 96 kHz");
        head.sr = 48000;
    }

    // --- imagen de la interfaz
    if (argc > 1)
    {
        ChupVozProcessor p;
        Head head;
        head.sr = 48000;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (2, 2, 48000, 512);
        p.prepareToPlay (48000, 512);
        capture (p, head, 48000, 512);
        set (p, "chorusOn", 1); set (p, "phoneOn", 1); set (p, "backOn", 1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1000, 1000);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File out (argv[1]);
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    std::printf ("%d comprobaciones, %d fallos\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
