#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>

class ChupVozProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    static constexpr double kMaxCaptureSeconds = 30.0;

    struct Take
    {
        chup::Buffer audio;
        double sampleRate = 44100.0;
        std::vector<chup::Segment> segments;
    };

    enum class Capture { idle, armed, recording, finishing };

    ChupVozProcessor();
    ~ChupVozProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CHUP VOZ"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- API para la interfaz (hilo de mensajes) ----
    void toggleCapture();
    Capture getCaptureState() const { return capture.load(); }
    double getCaptureSeconds() const { return captured.load() / hostRate.load(); }
    std::shared_ptr<const Take> getTake() const;
    int getTakeVersion() const { return takeVersion.load(); }
    void setSelection (int start, int end);
    chup::Segment getSelection() const;
    void playWord()  { command = command == 1 || playing.load() == 1 ? 3 : 1; }
    void preview()   { command = command == 2 || playing.load() == 2 ? 3 : 2; }
    int getPlaying() const { return playing.load(); }
    double getEffectiveBpm() const { return effectiveBpm.load(); }
    void getTimeSig (int& num, int& den) const;
    bool exportWav (const juce::File&);
    juce::File makeExportFile() const;
    void renderNow() { renderIfNeeded(); }
    void finishCaptureNow() { finishCapture(); }   // para pruebas

    juce::AudioProcessorValueTreeState params;
    std::atomic<float> inputLevel { 0 }, outputLevel { 0 };
    static constexpr int kLivePeaks = 600;
    std::array<std::atomic<float>, kLivePeaks> livePeaks;
    std::atomic<int> editorSize { 760 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    float value (const char* id) const { return params.getRawParameterValue (id)->load(); }
    chup::Settings settings() const;
    void run() override;
    void finishCapture();
    void renderIfNeeded();
    void setTake (std::shared_ptr<Take>, bool selectFirst);
    void startVoice (int kind);
    void scheduleTrigger (int offset, bool hostPlaying, double ppq, double barStart, int num, int den);

    // captura
    chup::Buffer captureBuffer;
    std::mutex captureMutex;
    std::atomic<Capture> capture { Capture::idle };
    std::atomic<int> captured { 0 };
    std::atomic<double> hostRate { 44100.0 };

    // toma y selección (nunca se tocan en el hilo de audio)
    mutable std::mutex takeMutex;
    std::shared_ptr<const Take> take;
    chup::Segment selection;
    std::atomic<int> takeVersion { 0 }, selectionVersion { 0 };

    // render -> audio
    std::mutex renderMutex;
    chup::Settings lastSettings;
    int lastTake = -1, lastSelection = -1;
    double lastRate = 0;
    std::vector<std::shared_ptr<const chup::Rendered>> pool;   // dueño: evita liberar en audio
    juce::SpinLock publishLock;
    std::shared_ptr<const chup::Rendered> published;

    struct Voice
    {
        std::shared_ptr<const chup::Rendered> data;
        int pos = 0, kind = 0, delay = 0;
        float gain = 0, target = 0;
        void stop() { data.reset(); kind = 0; delay = 0; gain = target = 0; }
    };
    Voice voice, old;

    std::atomic<int> command { 0 }, playing { 0 };
    std::atomic<double> effectiveBpm { 120.0 };
    std::atomic<int> hostNum { 4 }, hostDen { 4 };
    bool lastTrigger = false, wasHostPlaying = false;
    juce::SmoothedValue<float> gainL, gainR, dryGain;

    mutable std::mutex blobMutex;
    juce::String blobCache;
    int blobVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChupVozProcessor)
};
