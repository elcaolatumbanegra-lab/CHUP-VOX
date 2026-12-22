#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout ChupVozProcessor::layout()
{
    APVTS::ParameterLayout l;
    auto pid = [] (const char* id) { return juce::ParameterID { id, 1 }; };
    auto pct = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (pid (id), name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
               juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                   [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; })));
    };
    auto toggle = [&] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (pid (id), name, def)); };

    juce::StringArray repeats, rates;
    for (int r : chup::kRepeats) repeats.add (juce::String (r));
    for (auto* r : chup::kRateNames) rates.add (r);

    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("repeats"), "Repeats", repeats, 2));
    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("rate"), "Rate", rates, 4));
    pct ("fadein", "Fade In", 0.0f);
    l.add (std::make_unique<juce::AudioParameterFloat> (pid ("pan"), "Pan", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
           {
               const int p = juce::roundToInt (std::abs (v) * 100.0f);
               return p == 0 ? juce::String ("C") : juce::String (p) + (v < 0 ? " L" : " R");
           })));
    l.add (std::make_unique<juce::AudioParameterFloat> (pid ("output"), "Output", juce::NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction (
               [] (float v, int) { return juce::String (v, 1) + " dB"; })));
    toggle ("chorusOn", "Chorus On", false);  pct ("chorusDepth", "Chorus Depth", 0.5f); pct ("chorusMix", "Chorus Mix", 0.5f);
    toggle ("phoneOn", "Phone On", false);    pct ("phoneTone", "Phone Tone", 0.5f);     pct ("phoneMix", "Phone Mix", 1.0f);
    toggle ("backOn", "Backverb On", false);  pct ("backSize", "Backverb Size", 0.4f);   pct ("backMix", "Backverb Mix", 0.5f);
    toggle ("manualBpm", "Manual BPM", false);
    l.add (std::make_unique<juce::AudioParameterFloat> (pid ("bpm"), "BPM", juce::NormalisableRange<float> (40.0f, 300.0f, 0.01f), 120.0f));
    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("timesig"), "Time Sig",
           juce::StringArray { "Auto", "4/4", "3/4", "2/4", "6/8", "5/4", "7/8" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("quantize"), "Quantize",
           juce::StringArray { "Off", "Rate", "Beat", "Bar" }, 2));
    toggle ("muteDry", "Mute Dry", true);
    toggle ("trigger", "Trigger", false);
    return l;
}

ChupVozProcessor::ChupVozProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("CHUP VOZ render"),
      params (*this, nullptr, "CHUPVOZ", layout())
{
    for (auto& p : livePeaks) p = 0.0f;
    startThread();
}

ChupVozProcessor::~ChupVozProcessor() { stopThread (4000); }

bool ChupVozProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void ChupVozProcessor::prepareToPlay (double sr, int)
{
    // Una captura terminada y aún sin procesar se conserva antes de reasignar
    if (capture.load() == Capture::finishing) finishCapture();
    {
        std::lock_guard<std::mutex> lock (captureMutex);
        hostRate = sr;
        captureBuffer.setSize (2, (int) (kMaxCaptureSeconds * sr));
        captureBuffer.clear();
        capture = Capture::idle;
        captured = 0;
    }
    gainL.reset (sr, 0.02);
    gainR.reset (sr, 0.02);
    dryGain.reset (sr, 0.005);
    dryGain.setCurrentAndTargetValue (1.0f);
    float l, r;
    chup::panGains (value ("pan"), l, r);
    const float g = juce::Decibels::decibelsToGain (value ("output"));
    gainL.setCurrentAndTargetValue (l * g);
    gainR.setCurrentAndTargetValue (r * g);
    voice.stop();
    old.stop();
    command = 0;
    playing = 0;
    lastTrigger = value ("trigger") > 0.5f;   // no disparar solo al abrir el proyecto
    wasHostPlaying = false;
    renderIfNeeded();
}

void ChupVozProcessor::releaseResources()
{
    voice.stop();
    old.stop();
    playing = 0;
}

void ChupVozProcessor::getTimeSig (int& num, int& den) const
{
    static const int sigs[][2] = { { 4, 4 }, { 4, 4 }, { 3, 4 }, { 2, 4 }, { 6, 8 }, { 5, 4 }, { 7, 8 } };
    const int i = juce::jlimit (0, 6, (int) value ("timesig"));
    num = i == 0 ? hostNum.load() : sigs[i][0];
    den = i == 0 ? hostDen.load() : sigs[i][1];
}

chup::Settings ChupVozProcessor::settings() const
{
    chup::Settings s;
    s.repeatsIndex = (int) value ("repeats");
    s.rateIndex = (int) value ("rate");
    s.fadeIn = value ("fadein");
    s.chorusOn = value ("chorusOn") > 0.5f;  s.chorusDepth = value ("chorusDepth");  s.chorusMix = value ("chorusMix");
    s.phoneOn = value ("phoneOn") > 0.5f;    s.phoneTone = value ("phoneTone");      s.phoneMix = value ("phoneMix");
    s.backOn = value ("backOn") > 0.5f;      s.backSize = value ("backSize");        s.backMix = value ("backMix");
    s.bpm = value ("manualBpm") > 0.5f ? (double) value ("bpm") : effectiveBpm.load();
    return s;
}

void ChupVozProcessor::toggleCapture()
{
    auto expected = Capture::idle;
    if (capture.compare_exchange_strong (expected, Capture::armed)) return;
    expected = Capture::armed;
    if (capture.compare_exchange_strong (expected, Capture::idle)) return;
    expected = Capture::recording;
    capture.compare_exchange_strong (expected, Capture::finishing);
}

void ChupVozProcessor::finishCapture()
{
    std::shared_ptr<Take> t;
    {
        std::lock_guard<std::mutex> lock (captureMutex);
        if (capture.load() != Capture::finishing) return;
        const int n = juce::jmin (captured.load(), captureBuffer.getNumSamples());
        if (n > (int) (0.05 * hostRate.load()))
        {
            t = std::make_shared<Take>();
            t->sampleRate = hostRate.load();
            t->audio.setSize (2, n);
            for (int c = 0; c < 2; ++c) t->audio.copyFrom (c, 0, captureBuffer, c, 0, n);
        }
        capture = Capture::idle;
    }
    if (t != nullptr)
    {
        t->segments = chup::detectSegments (t->audio, t->sampleRate);
        setTake (std::move (t), true);
    }
}

void ChupVozProcessor::setTake (std::shared_ptr<Take> t, bool selectFirst)
{
    std::lock_guard<std::mutex> lock (takeMutex);
    if (selectFirst)
        selection = t->segments.empty() ? chup::Segment { 0, t->audio.getNumSamples() } : t->segments.front();
    take = std::move (t);
    ++takeVersion;
    ++selectionVersion;
}

std::shared_ptr<const ChupVozProcessor::Take> ChupVozProcessor::getTake() const
{
    std::lock_guard<std::mutex> lock (takeMutex);
    return take;
}

chup::Segment ChupVozProcessor::getSelection() const
{
    std::lock_guard<std::mutex> lock (takeMutex);
    return selection;
}

void ChupVozProcessor::setSelection (int start, int end)
{
    std::lock_guard<std::mutex> lock (takeMutex);
    if (take == nullptr) return;
    const int n = take->audio.getNumSamples();
    const int minLen = juce::jmin (n, (int) (0.01 * take->sampleRate));
    if (end < start) std::swap (start, end);
    start = juce::jlimit (0, n - minLen, start);
    end = juce::jlimit (start + minLen, n, end);
    if (start != selection.start || end != selection.end)
    {
        selection = { start, end };
        ++selectionVersion;
    }
}

void ChupVozProcessor::renderIfNeeded()
{
    std::lock_guard<std::mutex> lock (renderMutex);
    std::shared_ptr<const Take> t;
    chup::Segment sel;
    int tv, sv;
    {
        std::lock_guard<std::mutex> tl (takeMutex);
        t = take;
        sel = selection;
        tv = takeVersion.load();
        sv = selectionVersion.load();
    }
    const auto s = settings();
    const double sr = hostRate.load();

    // Libera renders que ya nadie usa (nunca en el hilo de audio)
    pool.erase (std::remove_if (pool.begin(), pool.end(), [] (auto& p) { return p.use_count() == 1; }), pool.end());

    if (t == nullptr || (tv == lastTake && sv == lastSelection && sr == lastRate && s == lastSettings))
        return;

    auto r = std::make_shared<chup::Rendered>();
    chup::render (chup::extract (t->audio, t->sampleRate, sel.start, sel.end, sr), sr, s, *r);
    pool.push_back (r);
    {
        const juce::SpinLock::ScopedLockType sl (publishLock);
        published = r;
    }
    lastTake = tv;
    lastSelection = sv;
    lastRate = sr;
    lastSettings = s;
}

void ChupVozProcessor::run()
{
    while (! threadShouldExit())
    {
        if (capture.load() == Capture::finishing) finishCapture();
        renderIfNeeded();
        wait (15);
    }
}

void ChupVozProcessor::startVoice (int kind)
{
    std::shared_ptr<const chup::Rendered> r;
    {
        const juce::SpinLock::ScopedTryLockType sl (publishLock);
        if (sl.isLocked()) r = published;
    }
    if (r == nullptr) return;
    if (voice.data != nullptr && voice.delay == 0)
    {
        old = voice;                 // cruce corto al redisparar
        old.target = 0.0f;
    }
    voice.data = std::move (r);
    voice.kind = kind;
    voice.pos = 0;
    voice.delay = 0;
    voice.gain = 1.0f;           // el audio generado ya trae sus fundidos
    voice.target = 1.0f;
}

// MIDI o automatización: la 1ª repetición cae en la cuadrícula
void ChupVozProcessor::scheduleTrigger (int offset, bool hostPlaying, double ppq, double barStart, int num, int den)
{
    startVoice (2);
    if (voice.data == nullptr || voice.kind != 2) return;
    voice.delay = offset;

    const int q = (int) value ("quantize");
    if (! hostPlaying || q == 0) return;

    const double bpm = voice.data->bpm, sr = hostRate.load();
    const double spq = 60.0 / bpm * sr;                               // muestras por negra
    const double grid = q == 1 ? 4.0 * chup::kRates[(int) value ("rate")]
                      : q == 2 ? 4.0 / den
                               : num * 4.0 / den;
    const double now = ppq + offset / spq;
    const double earliest = now + voice.data->preroll / spq;
    const double origin = q == 1 ? 0.0 : barStart;
    const double target = origin + std::ceil ((earliest - origin) / grid - 1.0e-6) * grid;
    voice.delay = offset + juce::jmax (0, (int) std::llround ((target - now) * spq) - voice.data->preroll);
}

void ChupVozProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;
    if (getTotalNumInputChannels() < 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    bool hostPlaying = false;
    double ppq = 0, barStart = 0, bpm = effectiveBpm.load();
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature()) { hostNum = ts->numerator; hostDen = ts->denominator; }
            if (auto p = pos->getPpqPosition()) { ppq = *p; hostPlaying = pos->getIsPlaying(); }
            if (auto p = pos->getPpqPositionOfLastBarStart()) barStart = *p;
        }
    effectiveBpm = value ("manualBpm") > 0.5f ? (double) value ("bpm") : bpm;

    // En exportación offline el hilo de render puede ir detrás: se hace aquí
    if (isNonRealtime()) renderIfNeeded();

    inputLevel = buffer.getMagnitude (0, n);

    // ---- captura (antes de alterar el audio) ----
    auto state = capture.load();
    if (state == Capture::armed && capture.compare_exchange_strong (state, Capture::recording))
    {
        captured = 0;
        for (auto& p : livePeaks) p = 0.0f;
        state = Capture::recording;
    }
    if (state == Capture::recording)
    {
        const int at = captured.load(), cap = captureBuffer.getNumSamples();
        const int count = juce::jmin (n, cap - at);
        if (count > 0)
        {
            for (int c = 0; c < 2; ++c) captureBuffer.copyFrom (c, at, buffer, c, 0, count);
            const int bin = juce::jlimit (0, kLivePeaks - 1, (int) ((juce::int64) at * kLivePeaks / juce::jmax (1, cap)));
            livePeaks[(size_t) bin] = juce::jmax (livePeaks[(size_t) bin].load(), buffer.getMagnitude (0, count));
            captured = at + count;
        }
        if (at + count >= cap) capture.compare_exchange_strong (state, Capture::finishing);
    }

    // ---- órdenes de la interfaz ----
    const int cmd = command.exchange (0);
    if (cmd == 1 || cmd == 2) startVoice (cmd);
    else if (cmd == 3) { voice.target = 0.0f; voice.delay = 0; }

    // Si el transporte se detiene, se cancela un disparo pendiente
    if (wasHostPlaying && ! hostPlaying && voice.delay > 0) voice.stop();
    wasHostPlaying = hostPlaying;

    // ---- disparos ----
    int num, den;
    getTimeSig (num, den);
    const bool trig = value ("trigger") > 0.5f;
    if (trig && ! lastTrigger) scheduleTrigger (0, hostPlaying, ppq, barStart, num, den);
    lastTrigger = trig;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) scheduleTrigger (meta.samplePosition, hostPlaying, ppq, barStart, num, den);
    }

    // ---- reproducción ----
    float l, r;
    chup::panGains (value ("pan"), l, r);
    const float g = juce::Decibels::decibelsToGain (value ("output"));
    gainL.setTargetValue (l * g);
    gainR.setTargetValue (r * g);
    const bool muteDry = value ("muteDry") > 0.5f;
    const float fadeStep = 1.0f / (float) (0.005 * hostRate.load());

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float gl = gainL.getNextValue(), gr = gainR.getNextValue();
        float wl = 0, wr = 0;
        bool sounding = false;
        for (Voice* v : { &voice, &old })
        {
            if (v->data == nullptr) continue;
            if (v->delay > 0) { --v->delay; continue; }
            const auto& src = v->kind == 1 ? v->data->word : v->data->fx;
            if (v->pos >= src.getNumSamples()) { v->stop(); continue; }
            v->gain += juce::jlimit (-fadeStep, fadeStep, v->target - v->gain);
            if (v->gain <= 0.0f && v->target <= 0.0f) { v->stop(); continue; }
            float a = src.getSample (0, v->pos) * v->gain, b = src.getSample (1, v->pos) * v->gain;
            if (v->kind == 2) { a *= gl; b *= gr; }
            wl += a;
            wr += b;
            ++v->pos;
            sounding = true;
        }
        dryGain.setTargetValue (sounding && muteDry ? 0.0f : 1.0f);
        const float d = dryGain.getNextValue();
        if (sounding) { wl = chup::softLimit (wl); wr = chup::softLimit (wr); }
        L[i] = L[i] * d + wl;
        R[i] = R[i] * d + wr;
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
    }
    outputLevel = peak;
    playing = voice.data != nullptr && voice.target > 0.0f ? voice.kind : 0;
}

juce::File ChupVozProcessor::makeExportFile() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CHUP VOZ");
    dir.createDirectory();
    return dir.getNonexistentChildFile ("CHUPVOZ_" + juce::String (juce::roundToInt (settings().bpm)) + "bpm_"
                                        + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S"), ".wav", false);
}

bool ChupVozProcessor::exportWav (const juce::File& file)
{
    renderIfNeeded();
    std::shared_ptr<const chup::Rendered> r;
    {
        const juce::SpinLock::ScopedLockType sl (publishLock);
        r = published;
    }
    if (r == nullptr || r->fx.getNumSamples() == 0) return false;

    // La subida del Backverb se rellena hasta tiempos completos:
    // al soltar el WAV en la cuadrícula, la 1ª repetición cae en un tiempo.
    const double beat = 60.0 / r->bpm * r->sampleRate;
    const int lead = r->preroll > 0 ? (int) std::llround (std::ceil (r->preroll / beat) * beat) - r->preroll : 0;

    chup::Buffer out (2, lead + r->fx.getNumSamples());
    out.clear();
    float l, rr;
    chup::panGains (value ("pan"), l, rr);
    const float g = juce::Decibels::decibelsToGain (value ("output"));
    for (int c = 0; c < 2; ++c)
    {
        out.copyFrom (c, lead, r->fx, c, 0, r->fx.getNumSamples());
        out.applyGain (c, 0, out.getNumSamples(), g * (c == 0 ? l : rr));
        auto* d = out.getWritePointer (c);
        for (int i = 0; i < out.getNumSamples(); ++i) d[i] = chup::softLimit (d[i]);
    }

    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr) return false;
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                   .withSampleRate (r->sampleRate)
                                                   .withNumChannels (2)
                                                   .withBitsPerSample (24));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
}

void ChupVozProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    std::shared_ptr<const Take> t;
    chup::Segment sel;
    int version;
    {
        std::lock_guard<std::mutex> lock (takeMutex);
        t = take;
        sel = selection;
        version = takeVersion.load();
    }
    state.setProperty ("editorSize", editorSize.load(), nullptr);
    if (t != nullptr)
    {
        std::lock_guard<std::mutex> lock (blobMutex);
        const float scale = juce::jmax (1.0f, t->audio.getMagnitude (0, t->audio.getNumSamples()));
        if (blobVersion != version)
        {
            chup::Buffer copy;
            copy.makeCopyOf (t->audio);
            copy.applyGain (1.0f / scale);
            juce::MemoryBlock flac;
            {
                std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (flac, false);
                juce::FlacAudioFormat format;
                if (auto w = format.createWriterFor (stream, juce::AudioFormatWriterOptions()
                        .withSampleRate (t->sampleRate).withNumChannels (2).withBitsPerSample (24)))
                    w->writeFromAudioSampleBuffer (copy, 0, copy.getNumSamples());
            }
            blobCache = flac.toBase64Encoding();
            blobVersion = version;
        }
        state.setProperty ("take", blobCache, nullptr);
        state.setProperty ("takeScale", scale, nullptr);
        state.setProperty ("takeRate", t->sampleRate, nullptr);   // FLAC no admite todas las frecuencias
        state.setProperty ("selStart", sel.start, nullptr);
        state.setProperty ("selEnd", sel.end, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ChupVozProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);

    std::shared_ptr<Take> t;
    juce::MemoryBlock flac;
    if (state.hasProperty ("take") && flac.fromBase64Encoding (state["take"].toString()))
    {
        juce::FlacAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> reader (
            format.createReaderFor (new juce::MemoryInputStream (flac, true), true));
        if (reader != nullptr && reader->lengthInSamples > 0 && reader->lengthInSamples < 200000000)
        {
            t = std::make_shared<Take>();
            t->sampleRate = (double) state.getProperty ("takeRate", reader->sampleRate);
            t->audio.setSize (2, (int) reader->lengthInSamples);
            reader->read (&t->audio, 0, t->audio.getNumSamples(), 0, true, true);
            t->audio.applyGain ((float) state.getProperty ("takeScale", 1.0));
            t->segments = chup::detectSegments (t->audio, t->sampleRate);
        }
    }
    const int selStart = state.getProperty ("selStart", 0), selEnd = state.getProperty ("selEnd", 0);
    editorSize = juce::jlimit (500, 1254, (int) state.getProperty ("editorSize", 760));
    for (auto* name : { "take", "takeScale", "takeRate", "selStart", "selEnd", "editorSize" })
        state.removeProperty (name, nullptr);
    params.replaceState (state);

    if (t != nullptr)
    {
        setTake (std::move (t), true);
        setSelection (selStart, selEnd);
    }
    else
    {
        std::lock_guard<std::mutex> lock (takeMutex);
        take.reset();
        selection = {};
        ++takeVersion;
        const juce::SpinLock::ScopedLockType sl (publishLock);
        published.reset();
    }
    renderIfNeeded();
}

juce::AudioProcessorEditor* ChupVozProcessor::createEditor() { return new ChupVozEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChupVozProcessor(); }
