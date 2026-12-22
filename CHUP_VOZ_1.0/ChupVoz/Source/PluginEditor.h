#pragma once
#include "PluginProcessor.h"

namespace chupui
{
const juce::Colour blue (0xff1fb8ff), cyan (0xff2ef2ff), magenta (0xffff2bd6), violet (0xff8b5cff),
                   bg (0xff05040c), panel (0xff0d0b1d), text (0xfff2f0ff);
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

class WaveformView : public juce::Component
{
public:
    explicit WaveformView (ChupVozProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh();

private:
    int sampleAt (float x) const;
    float xOf (int sample) const;
    void rebuild();

    ChupVozProcessor& proc;
    std::shared_ptr<const ChupVozProcessor::Take> take;
    int version = -1;
    double viewStart = 0, viewLength = 1;
    int anchor = 0;
    bool dragged = false;
    std::vector<std::pair<float, float>> peaks;
};

class DragButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<void()> onDragOut, onSaveAs;
    void mouseDown (const juce::MouseEvent& e) override { dragging = false; TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging && e.getDistanceFromDragStart() > 6 && isEnabled())
        {
            dragging = true;
            if (onDragOut) onDragOut();
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool click = ! dragging && isEnabled() && getLocalBounds().contains (e.getPosition());
        TextButton::mouseUp (e);
        if (click && onSaveAs) onSaveAs();
    }
private:
    bool dragging = false;
};

/** Lienzo de 1254 x 1254 (las medidas del diseño); el editor lo escala. */
class Canvas : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit Canvas (ChupVozProcessor&);
    ~Canvas() override;
    void paint (juce::Graphics&) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void paintBackground (juce::Graphics&);
    void showSettings();
    void showTimeSig();
    void setParam (const char* id, float value);
    void notify (const juce::String&);

    ChupVozProcessor& proc;
    Look look;
    juce::Image background;
    WaveformView wave;

    struct Knob { juce::Slider slider; std::unique_ptr<SliderAtt> att; };
    std::array<Knob, 9> knobs;
    std::array<juce::ToggleButton, 3> toggles;
    std::array<std::unique_ptr<ButtonAtt>, 3> toggleAtts;
    juce::ComboBox repeats, rate;
    std::unique_ptr<ComboAtt> repeatsAtt, rateAtt;
    juce::TextButton captureButton { "CAPTURE" }, wordButton { "PLAY WORD" }, previewButton { "PREVIEW" },
                     sigButton, gear { "gear" };
    DragButton dragButton { "DRAG TO DAW" };
    juce::Label bpm;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    int messageTicks = 0;
    std::array<float, 56> history {};
    float meter = 0;
    juce::TooltipWindow tooltips { this, 600 };
};

class ChupVozEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChupVozEditor (ChupVozProcessor&);
    void resized() override;
private:
    ChupVozProcessor& proc;
    Canvas canvas;
};
