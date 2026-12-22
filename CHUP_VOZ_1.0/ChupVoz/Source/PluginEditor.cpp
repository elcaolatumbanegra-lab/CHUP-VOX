#include "PluginEditor.h"
using namespace chupui;
using juce::Graphics;
using juce::Rectangle;

namespace
{
    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }
    juce::Font font (float h, int style = juce::Font::bold) { return juce::Font (juce::FontOptions (h, style)); }

    void glow (Graphics& g, const juce::Path& p, juce::Colour c, float width = 2.0f)
    {
        for (int i = 4; i > 0; --i)
        {
            g.setColour (c.withAlpha (0.07f));
            g.strokePath (p, juce::PathStrokeType (width + (float) i * 4.0f));
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width));
    }

    void box (Graphics& g, Rectangle<float> r, float radius, juce::Colour a, juce::Colour b)
    {
        g.setGradientFill ({ panel.brighter (0.08f), r.getTopLeft(), bg, r.getBottomLeft(), false });
        g.fillRoundedRectangle (r, radius);
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        for (int i = 4; i > 0; --i)
        {
            g.setColour (a.interpolatedWith (b, 0.5f).withAlpha (0.06f));
            g.strokePath (p, juce::PathStrokeType ((float) i * 4.0f));
        }
        g.setGradientFill ({ a, r.getTopLeft(), b, r.getBottomRight(), false });
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }

    void label (Graphics& g, const juce::String& t, Rectangle<int> r, float h, juce::Justification j = juce::Justification::centred,
                juce::Colour c = text, int style = juce::Font::bold)
    {
        g.setColour (c);
        g.setFont (font (h, style));
        g.drawText (t, r, j, false);
    }
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, violet.withAlpha (0.55f));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::BubbleComponent::backgroundColourId, panel);
    setColour (juce::BubbleComponent::outlineColourId, violet);
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto colour = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = area.getCentre();
    const float R = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 7.0f;
    const float angle = a0 + pos * (a1 - a0);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, R, R, 0, a0, a1, true);
    g.setColour (colour.withAlpha (0.18f));
    g.strokePath (track, juce::PathStrokeType (6.0f));
    // Los controles bipolares (PAN) se iluminan desde el centro
    const float from = s.getMinimum() < 0 && s.getName() == "pan" ? (a0 + a1) * 0.5f : a0;
    value.addCentredArc (c.x, c.y, R, R, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    glow (g, value, colour, 5.0f);

    const float r = R - 9.0f;
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (c.x - r - 2, c.y - r + 5, 2 * r + 4, 2 * r + 4);
    g.setGradientFill ({ juce::Colour (0xff55546a), c.x, c.y - r, juce::Colour (0xff0b0a10), c.x, c.y + r, false });
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    const float t = r * 0.78f;
    g.setGradientFill ({ juce::Colour (0xff3a3947), c.x - t * 0.5f, c.y - t, juce::Colour (0xff121118), c.x + t * 0.4f, c.y + t, true });
    g.fillEllipse (c.x - t, c.y - t, 2 * t, 2 * t);
    g.setColour (juce::Colours::white);
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.5f, -r + 3, 5.0f, r * 0.45f, 2.5f);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void Look::drawToggleButton (Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (5.0f);
    const auto colour = b.findColour (juce::ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    juce::Path p;
    p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? colour.withAlpha (over ? 1.0f : 0.85f) : juce::Colour (0xff26243a));
    g.fillPath (p);
    if (on) glow (g, p, colour, 1.5f);
    const float d = r.getHeight() - 6.0f;
    g.setColour (on ? juce::Colours::white : juce::Colour (0xff8d8aa8));
    g.fillEllipse (on ? r.getRight() - d - 3 : r.getX() + 3, r.getY() + 3, d, d);
}

void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    box (g, Rectangle<float> (0, 0, (float) w, (float) h).reduced (4.0f), 12.0f, violet, blue);
    juce::Path arrow;
    const float x = (float) w - 34.0f, y = (float) h * 0.5f - 4.0f;
    arrow.startNewSubPath (x, y);
    arrow.lineTo (x + 9, y + 9);
    arrow.lineTo (x + 18, y);
    g.setColour (text);
    g.strokePath (arrow, juce::PathStrokeType (3.5f));
}

juce::Font Look::getComboBoxFont (juce::ComboBox&) { return font (32.0f); }
juce::Font Look::getPopupMenuFont() { return font (17.0f, juce::Font::plain); }
void Look::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (10, 2, c.getWidth() - 44, c.getHeight() - 4);
    l.setFont (getComboBoxFont (c));
    l.setJustificationType (juce::Justification::centred);
}

void Look::drawButtonBackground (Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    if (b.getName() == "gear") return;
    const auto r = b.getLocalBounds().toFloat().reduced (5.0f);
    const bool hot = b.getToggleState();
    if (b.getName() == "CAPTURE")
    {
        juce::Path p;
        p.addRoundedRectangle (r, 14.0f);
        g.setGradientFill ({ hot ? juce::Colour (0xffff2b5e) : magenta.brighter (over ? 0.3f : 0.1f), r.getTopLeft(),
                             hot ? juce::Colour (0xffb0003a) : violet, r.getBottomLeft(), false });
        g.fillPath (p);
        glow (g, p, hot ? juce::Colour (0xffff5c84) : magenta, 2.0f);
    }
    else
    {
        box (g, r, 14.0f, hot ? magenta : violet, hot ? magenta : blue);
        if (over || down || hot)
        {
            g.setColour ((hot ? magenta : blue).withAlpha (down ? 0.35f : 0.18f));
            g.fillRoundedRectangle (r, 14.0f);
        }
    }
}

void Look::drawButtonText (Graphics& g, juce::TextButton& b, bool, bool)
{
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    const auto r = b.getLocalBounds().toFloat();
    const auto name = b.getName();

    if (name == "gear")
    {
        juce::Path p;
        const auto c = r.getCentre();
        p.addStar (c, 9, 25.0f, 32.0f);
        p.addEllipse (c.x - 11, c.y - 11, 22, 22);
        p.setUsingNonZeroWinding (false);
        g.setColour (text);
        g.fillPath (p);
        return;
    }
    if (name == "sig")
    {
        label (g, b.getButtonText(), b.getLocalBounds(), 34.0f);
        return;
    }

    const auto t = b.getButtonText();
    g.setFont (font (28.0f));
    const float tw = juce::GlyphArrangement::getStringWidth (font (28.0f), t);
    const float x = r.getCentreX() - (tw + 42.0f) * 0.5f, cy = r.getCentreY();
    const bool capture = name == "CAPTURE";
    g.setColour ((capture && ! b.getToggleState() ? juce::Colour (0xff12001a) : text).withAlpha (alpha));

    juce::Path icon;
    if (capture && ! b.getToggleState())      icon.addEllipse (x, cy - 14, 28, 28);
    else if (capture || t == "STOP")          icon.addRectangle (x + 2, cy - 11, 22, 22);
    else if (name == "DRAG TO DAW")
    {
        icon.addRectangle (x + 10, cy - 16, 5, 18);
        icon.addTriangle (x + 2, cy - 2, x + 23, cy - 2, x + 12.5f, cy + 10);
        icon.addRectangle (x, cy + 13, 26, 4);
    }
    else                                      icon.addTriangle (x + 2, cy - 14, x + 2, cy + 14, x + 26, cy);
    g.fillPath (icon);
    g.drawText (t, Rectangle<float> (x + 40, 0, tw + 8, r.getHeight()), juce::Justification::centredLeft, false);
}

//==============================================================================
float WaveformView::xOf (int s) const   { return (float) ((s - viewStart) / viewLength * getWidth()); }
int WaveformView::sampleAt (float x) const
{
    const int n = take != nullptr ? take->audio.getNumSamples() : 0;
    return juce::jlimit (0, n, (int) (viewStart + x / (float) getWidth() * viewLength));
}

void WaveformView::refresh()
{
    if (version != proc.getTakeVersion())
    {
        version = proc.getTakeVersion();
        take = proc.getTake();
        viewStart = 0;
        viewLength = take != nullptr ? take->audio.getNumSamples() : 1;
        rebuild();
    }
    repaint();
}

void WaveformView::rebuild()
{
    peaks.assign ((size_t) juce::jmax (0, getWidth()), { 0.0f, 0.0f });
    if (take == nullptr) return;
    const int n = take->audio.getNumSamples();
    float top = juce::jmax (0.05f, take->audio.getMagnitude (0, n));
    for (size_t x = 0; x < peaks.size(); ++x)
    {
        const int a = sampleAt ((float) x), b = juce::jmin (n, juce::jmax (a + 1, sampleAt ((float) x + 1)));
        if (a >= n) continue;
        const auto range = take->audio.findMinMax (0, a, b - a).getUnionWith (take->audio.findMinMax (1, a, b - a));
        peaks[x] = { range.getStart() / top, range.getEnd() / top };
    }
}

void WaveformView::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(), mid = h * 0.5f;
    g.setColour (blue.withAlpha (0.12f));
    for (int i = 1; i < 24; ++i) g.fillRect (w * (float) i / 24.0f, 6.0f, 1.0f, h - 12.0f);
    g.setColour (cyan.withAlpha (0.6f));
    g.fillRect (0.0f, mid, w, 1.5f);

    const auto state = proc.getCaptureState();
    if (state != ChupVozProcessor::Capture::idle)
    {
        const float step = w / (float) ChupVozProcessor::kLivePeaks;
        g.setColour (magenta);
        for (int i = 0; i < ChupVozProcessor::kLivePeaks; ++i)
        {
            const float a = juce::jmin (1.0f, proc.livePeaks[(size_t) i].load()) * (mid - 8);
            g.fillRect (step * (float) i, mid - a, juce::jmax (1.0f, step - 0.5f), 2 * a);
        }
        label (g, state == ChupVozProcessor::Capture::armed
                      ? u ("ARMADO: dale PLAY al DAW o habla (esperando audio del plugin)")
                      : u ("GRABANDO ") + juce::String (proc.getCaptureSeconds(), 1) + u (" s / 30 s — pulsa CAPTURE para terminar"),
               getLocalBounds().removeFromTop (34), 22.0f);
        return;
    }
    if (take == nullptr)
    {
        label (g, u ("Pulsa CAPTURE y reproduce tu pista vocal"), getLocalBounds().withTrimmedBottom (getHeight() / 2), 30.0f);
        return;
    }

    const auto sel = proc.getSelection();
    const float x0 = xOf (sel.start), x1 = xOf (sel.end);
    g.setColour (violet.withAlpha (0.28f));
    g.fillRect (x0, 0.0f, x1 - x0, h);

    for (const auto& s : take->segments)
    {
        g.setColour (blue.withAlpha (0.55f));
        g.fillRoundedRectangle (xOf (s.start), h - 7.0f, juce::jmax (2.0f, xOf (s.end) - xOf (s.start) - 2), 5.0f, 2.0f);
    }

    int seg = 0;
    for (size_t x = 0; x < peaks.size(); ++x)
    {
        const int s = sampleAt ((float) x);
        while (seg < (int) take->segments.size() && take->segments[(size_t) seg].end < s) ++seg;
        const auto colour = (seg % 2 == 0) ? cyan : magenta;
        const float top = mid - peaks[x].second * (mid - 12), bottom = mid - peaks[x].first * (mid - 12);
        g.setColour (colour.withAlpha ((float) x >= x0 && (float) x <= x1 ? 1.0f : 0.55f));
        g.fillRect ((float) x, top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    for (float x : { x0, x1 })
    {
        g.setColour (juce::Colours::white);
        g.fillRect (x - 1.5f, 0.0f, 3.0f, h);
        g.fillRoundedRectangle (x - 7.0f, 0.0f, 14.0f, 18.0f, 4.0f);
    }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragged = false;
    if (take == nullptr) return;
    const auto sel = proc.getSelection();
    const float x = (float) e.x;
    const float d0 = std::abs (x - xOf (sel.start)), d1 = std::abs (x - xOf (sel.end));
    if (juce::jmin (d0, d1) < 12.0f) anchor = d0 < d1 ? sel.end : sel.start;   // mover un borde
    else                             anchor = sampleAt (x);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (take == nullptr || (! dragged && e.getDistanceFromDragStart() < 3)) return;
    dragged = true;
    proc.setSelection (anchor, sampleAt ((float) e.x));
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (take == nullptr || dragged) return;
    const int s = sampleAt ((float) e.x);
    for (const auto& seg : take->segments)
        if (s >= seg.start && s <= seg.end) { proc.setSelection (seg.start, seg.end); break; }
    repaint();
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    const auto sel = proc.getSelection();
    const bool edge = take != nullptr && juce::jmin (std::abs ((float) e.x - xOf (sel.start)), std::abs ((float) e.x - xOf (sel.end))) < 12.0f;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::IBeamCursor);
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent&)
{
    if (take == nullptr) return;
    viewStart = 0;
    viewLength = take->audio.getNumSamples();
    rebuild();
    repaint();
}

void WaveformView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (take == nullptr) return;
    const double n = take->audio.getNumSamples();
    if (e.mods.isShiftDown() || std::abs (wheel.deltaX) > std::abs (wheel.deltaY))
        viewStart -= (wheel.deltaX + wheel.deltaY) * viewLength * 0.5;
    else
    {
        const double at = sampleAt ((float) e.x), frac = e.x / (double) getWidth();
        viewLength = juce::jlimit (juce::jmin (n, take->sampleRate * 0.05), n, viewLength * std::pow (0.6, (double) wheel.deltaY * 2.0));
        viewStart = at - frac * viewLength;
    }
    viewStart = juce::jlimit (0.0, n - viewLength, viewStart);
    rebuild();
    repaint();
}

//==============================================================================
Canvas::Canvas (ChupVozProcessor& p) : proc (p), wave (p)
{
    setLookAndFeel (&look);
    setOpaque (true);

    wave.setBounds (118, 262, 1086, 232);
    addAndMakeVisible (wave);

    struct K { const char* id; int cx, cy, size; juce::Colour colour; const char* tip; };
    const K specs[] = {
        { "fadein", 692, 742, 138, blue,    "FADE IN" },
        { "pan",    909, 742, 138, magenta, "PAN" },
        { "output", 1115, 742, 138, blue,   "OUTPUT" },
        { "chorusDepth", 147, 984, 120, magenta, "DEPTH" },
        { "chorusMix",   327, 984, 120, violet,  "MIX" },
        { "phoneTone",   550, 984, 120, blue,    "TONE" },
        { "phoneMix",    727, 984, 120, cyan,    "MIX" },
        { "backSize",    950, 984, 120, magenta, "SIZE" },
        { "backMix",    1120, 984, 120, magenta, "MIX" } };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& s = knobs[i].slider;
        const auto& k = specs[i];
        s.setName (k.id);
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::rotarySliderFillColourId, k.colour);
        s.setBounds (k.cx - k.size / 2, k.cy - k.size / 2, k.size, k.size);
        s.setPopupDisplayEnabled (true, false, this);
        addAndMakeVisible (s);
        knobs[i].att = std::make_unique<SliderAtt> (proc.params, k.id, s);
        auto* param = proc.params.getParameter (k.id);
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }

    const char* ids[] = { "chorusOn", "phoneOn", "backOn" };
    const int tx[] = { 322, 716, 1116 };
    const juce::Colour tc[] = { magenta, blue, magenta };
    for (size_t i = 0; i < 3; ++i)
    {
        toggles[i].setBounds (tx[i], 870, 82, 48);
        toggles[i].setColour (juce::ToggleButton::tickColourId, tc[i]);
        addAndMakeVisible (toggles[i]);
        toggleAtts[i] = std::make_unique<ButtonAtt> (proc.params, ids[i], toggles[i]);
    }

    int id = 1;
    for (int r : chup::kRepeats) repeats.addItem (juce::String (r), id++);
    id = 1;
    for (auto* r : chup::kRateNames) rate.addItem (r, id++);
    repeats.setBounds (73, 702, 216, 72);
    rate.setBounds (312, 702, 220, 72);
    addAndMakeVisible (repeats);
    addAndMakeVisible (rate);
    repeatsAtt = std::make_unique<ComboAtt> (proc.params, "repeats", repeats);
    rateAtt = std::make_unique<ComboAtt> (proc.params, "rate", rate);

    auto button = [this] (juce::TextButton& b, const juce::String& name, Rectangle<int> r, const juce::String& tip)
    {
        b.setName (name);
        b.setBounds (r);
        b.setTooltip (tip);
        b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (b);
    };
    button (captureButton, "CAPTURE", { 40, 522, 305, 78 }, u ("Graba la entrada (máx. 30 s). Púlsalo otra vez para terminar."));
    button (wordButton, "PLAY WORD", { 361, 522, 290, 78 }, u ("Escucha el fragmento original seleccionado."));
    button (previewButton, "PREVIEW", { 664, 522, 261, 78 }, u ("Escucha el efecto completo."));
    button (dragButton, "DRAG TO DAW", { 936, 522, 282, 78 }, u ("Arrastra el WAV a una pista, o haz clic para guardarlo."));
    button (sigButton, "sig", { 1012, 98, 124, 68 }, u ("Compás"));
    button (gear, "gear", { 1148, 82, 80, 90 }, u ("Ajustes"));

    captureButton.onClick = [this] { proc.toggleCapture(); };
    wordButton.onClick = [this] { proc.playWord(); };
    previewButton.onClick = [this] { proc.preview(); };
    sigButton.onClick = [this] { showTimeSig(); };
    gear.onClick = [this] { showSettings(); };

    dragButton.onDragOut = [this]
    {
        const auto file = proc.makeExportFile();
        if (proc.exportWav (file))
            performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &dragButton);
        else
            notify (u ("No se pudo crear el WAV"));
    };
    dragButton.onSaveAs = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (u ("Guardar WAV de CHUP VOZ"), proc.makeExportFile(), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  notify (proc.exportWav (f.withFileExtension ("wav")) ? u ("WAV guardado: ") + f.getFileName()
                                                                                       : u ("No se pudo guardar el WAV"));
                              });
    };

    bpm.setBounds (878, 104, 118, 56);
    bpm.setJustificationType (juce::Justification::centred);
    bpm.setFont (font (36.0f));
    bpm.setColour (juce::Label::textColourId, cyan);
    bpm.setEditable (true);
    bpm.setTooltip (u ("Clic para escribir un BPM manual. Déjalo vacío para volver al del DAW."));
    bpm.onTextChange = [this]
    {
        const float v = bpm.getText().replaceCharacter (',', '.').getFloatValue();
        if (v > 0)
        {
            setParam ("bpm", juce::jlimit (40.0f, 300.0f, v));
            setParam ("manualBpm", 1.0f);
        }
        else
            setParam ("manualBpm", 0.0f);
    };
    addAndMakeVisible (bpm);

    setSize (1254, 1254);
    startTimerHz (30);
}

Canvas::~Canvas()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Canvas::setParam (const char* id, float v)
{
    if (auto* p = proc.params.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void Canvas::notify (const juce::String& m)
{
    message = m;
    messageTicks = 120;
}

void Canvas::showTimeSig()
{
    juce::PopupMenu m;
    const int current = (int) proc.params.getRawParameterValue ("timesig")->load();
    const char* names[] = { "Auto (DAW)", "4/4", "3/4", "2/4", "6/8", "5/4", "7/8" };
    for (int i = 0; i < 7; ++i) m.addItem (i + 1, names[i], true, i == current);
    juce::Component::SafePointer<Canvas> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sigButton),
                     [safe] (int r) { if (safe != nullptr && r > 0) safe->setParam ("timesig", (float) (r - 1)); });
}

void Canvas::showSettings()
{
    auto on = [this] (const char* id) { return proc.params.getRawParameterValue (id)->load(); };
    juce::PopupMenu m;
    m.addSectionHeader (u ("Disparo por MIDI / automatización: cuantizar a"));
    const char* q[] = { "Sin cuantizar", "Rate", "Tiempo (beat)", "Compás" };
    for (int i = 0; i < 4; ++i) m.addItem (10 + i, u (q[i]), true, (int) on ("quantize") == i);
    m.addSeparator();
    m.addItem (1, u ("Silenciar la entrada mientras suena"), true, on ("muteDry") > 0.5f);
    m.addItem (2, u ("Usar el BPM del DAW"), true, on ("manualBpm") < 0.5f);
    m.addSeparator();
    m.addItem (3, u ("Abrir carpeta de WAV exportados"));
    juce::Component::SafePointer<Canvas> safe (this);
    const float mute = on ("muteDry"), manual = on ("manualBpm");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gear), [safe, mute, manual] (int r)
    {
        if (safe == nullptr) return;
        if (r >= 10) safe->setParam ("quantize", (float) (r - 10));
        if (r == 1) safe->setParam ("muteDry", mute > 0.5f ? 0.0f : 1.0f);
        if (r == 2) safe->setParam ("manualBpm", manual > 0.5f ? 0.0f : 1.0f);
        if (r == 3) safe->proc.makeExportFile().getParentDirectory().startAsProcess();
    });
}

void Canvas::timerCallback()
{
    const bool recording = proc.getCaptureState() != ChupVozProcessor::Capture::idle;
    captureButton.setToggleState (recording, juce::dontSendNotification);
    captureButton.setButtonText (recording ? "STOP" : "CAPTURE");
    const bool has = proc.getTake() != nullptr;
    for (juce::TextButton* b : { &wordButton, &previewButton, static_cast<juce::TextButton*> (&dragButton) })
        b->setEnabled (has);
    const int playing = proc.getPlaying();
    wordButton.setButtonText (playing == 1 ? "STOP" : "PLAY WORD");
    previewButton.setButtonText (playing == 2 ? "STOP" : "PREVIEW");
    wordButton.setToggleState (playing == 1, juce::dontSendNotification);
    previewButton.setToggleState (playing == 2, juce::dontSendNotification);

    if (! bpm.isBeingEdited())
        bpm.setText (juce::String (std::round (proc.getEffectiveBpm() * 10.0) / 10.0), juce::dontSendNotification);
    int num, den;
    proc.getTimeSig (num, den);
    sigButton.setButtonText (juce::String (num) + "/" + juce::String (den));

    meter = juce::jmax (proc.inputLevel.load(), meter * 0.85f);
    std::rotate (history.begin(), history.begin() + 1, history.end());
    history.back() = juce::jmax (proc.outputLevel.load(), history[history.size() - 2] * 0.6f);
    if (messageTicks > 0) --messageTicks;

    wave.refresh();
    repaint (0, 195, 1254, 310);
    repaint (850, 40, 310, 140);
    repaint (300, 1092, 660, 130);
}

void Canvas::paintBackground (Graphics& g)
{
    g.fillAll (bg);
    // textura de rejilla
    g.setColour (juce::Colour (0xff17132a));
    for (int y = 6; y < 1254; y += 14)
        for (int x = 6 + (y / 14 % 2) * 7; x < 1254; x += 14)
            g.fillEllipse ((float) x, (float) y, 4.0f, 4.0f);

    box (g, { 16, 14, 1222, 1226 }, 46.0f, magenta, blue);
    box (g, { 36, 252, 1180, 252 }, 24.0f, violet, blue);
    box (g, { 34, 626, 1188, 182 }, 34.0f, magenta, violet);
    box (g, { 42, 857, 378, 228 }, 22.0f, violet, blue);
    box (g, { 442, 854, 374, 230 }, 22.0f, blue, cyan);
    box (g, { 838, 855, 374, 228 }, 22.0f, violet, magenta);

    // micrófono (dibujo propio)
    juce::Path mic;
    mic.addRoundedRectangle (66, 32, 76, 112, 38);
    g.setGradientFill ({ magenta, 66, 32, blue, 142, 144, false });
    g.fillPath (mic);
    g.setColour (bg.withAlpha (0.55f));
    for (int y = 48; y < 100; y += 13) g.fillRect (68, y, 72, 4);
    glow (g, mic, cyan, 2.0f);
    juce::Path stand;
    stand.addCentredArc (104, 108, 52, 52, 0, 1.6f, 4.68f, true);
    stand.startNewSubPath (104, 160);
    stand.lineTo (104, 188);
    glow (g, stand, blue, 6.0f);

    // título
    juce::GlyphArrangement ga;
    ga.addFittedText (font (118.0f, juce::Font::bold | juce::Font::italic), "CHUP VOZ", 184, 34, 660, 140,
                      juce::Justification::centredLeft, 1, 0.7f);
    juce::Path title;
    ga.createPath (title);
    title.applyTransform (title.getTransformToScaleToFit (188, 55, 650, 98, false));
    g.setColour (juce::Colours::black);
    g.fillPath (title, juce::AffineTransform::translation (6, 8));
    glow (g, title, violet, 8.0f);
    juce::ColourGradient chrome (juce::Colours::white, 0, 55, magenta, 0, 153, false);
    chrome.addColour (0.45, juce::Colour (0xffd8e6ff));
    chrome.addColour (0.62, blue);
    g.setGradientFill (chrome);
    g.fillPath (title);

    label (g, "BPM", { 876, 66, 122, 30 }, 21.0f);
    label (g, "TIME SIG", { 1012, 66, 124, 30 }, 21.0f);
    box (g, { 878, 102, 118, 60 }, 14.0f, blue, cyan);
    box (g, { 1014, 102, 120, 60 }, 14.0f, violet, magenta);
    box (g, { 1148, 82, 80, 90 }, 18.0f, violet, blue);

    label (g, "SOURCE", { 62, 208, 110, 34 }, 24.0f, juce::Justification::centredLeft);
    box (g, { 184, 206, 420, 38 }, 18.0f, violet, blue);

    // cabeceras de sección
    auto header = [&g] (const juce::String& t, int y)
    {
        label (g, t, { 76, y, 190, 36 }, 32.0f, juce::Justification::centredLeft, text, juce::Font::bold | juce::Font::italic);
        g.setColour (magenta);
        for (int i = 0; i < 4; ++i)
        {
            juce::Path s;
            const float x = 256.0f + (float) i * 28.0f, fy = (float) y + 9;
            s.addQuadrilateral (x + 14, fy, x + 28, fy, x + 14, fy + 18, x, fy + 18);
            g.fillPath (s);
        }
    };
    header ("STUTTER", 620);
    header ("EFFECTS", 817);

    g.setColour (violet);
    g.fillRect (563, 648, 3, 150);
    label (g, "REPEATS", { 73, 668, 216, 30 }, 23.0f);
    label (g, "RATE", { 312, 668, 220, 30 }, 23.0f);
    label (g, "FADE IN", { 620, 644, 144, 28 }, 23.0f);
    label (g, "PAN", { 837, 644, 144, 28 }, 23.0f);
    label (g, "OUTPUT", { 1043, 644, 144, 28 }, 23.0f);

    label (g, "CHORUS", { 92, 876, 200, 36 }, 30.0f, juce::Justification::centredLeft);
    label (g, "PHONE", { 490, 873, 200, 36 }, 30.0f, juce::Justification::centredLeft);
    label (g, "BACKVERB", { 886, 874, 220, 36 }, 30.0f, juce::Justification::centredLeft);
    const char* names[] = { "DEPTH", "MIX", "TONE", "MIX", "SIZE", "MIX" };
    const int cx[] = { 147, 327, 550, 727, 950, 1120 };
    for (int i = 0; i < 6; ++i) label (g, names[i], { cx[i] - 60, 1042, 120, 28 }, 21.0f);
}

void Canvas::paint (Graphics& g)
{
    if (background.isNull())
    {
        background = juce::Image (juce::Image::ARGB, 1254, 1254, true);
        Graphics bgg (background);
        paintBackground (bgg);
    }
    g.drawImageAt (background, 0, 0);

    // información de la toma / avisos
    juce::String info = u ("Sin captura");
    if (messageTicks > 0) info = message;
    else if (auto t = proc.getTake())
    {
        const auto sel = proc.getSelection();
        info = juce::String (t->audio.getNumSamples() / t->sampleRate, 1) + " s TAKE   |   WORD "
             + juce::String (juce::roundToInt ((sel.end - sel.start) / t->sampleRate * 1000.0)) + " ms";
    }
    label (g, info, { 194, 208, 400, 34 }, 19.0f);
    if (proc.params.getRawParameterValue ("manualBpm")->load() > 0.5f)
        label (g, "MANUAL", { 878, 166, 118, 20 }, 15.0f, juce::Justification::centred, magenta);
    else
        label (g, "DAW", { 878, 166, 118, 20 }, 15.0f, juce::Justification::centred, blue);

    // medidor de entrada
    const float db = juce::Decibels::gainToDecibels (meter, -48.0f);
    const int lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f) * 14.0f);
    for (int i = 0; i < 14; ++i)
    {
        g.setColour (i < lit ? (i > 11 ? magenta : cyan) : blue.withAlpha (0.18f));
        g.fillRect (66, 472 - i * 15, 30, 11);
    }

    // barras animadas según la salida
    for (size_t i = 0; i < history.size(); ++i)
    {
        const float x = 318.0f + (float) i * 11.0f;
        const float shape = 0.35f + 0.65f * std::sin (juce::MathConstants<float>::pi * ((float) i + 0.5f) / (float) history.size());
        const float h = 6.0f + juce::jmin (1.0f, history[i]) * 100.0f * shape;
        g.setGradientFill ({ cyan, x, 1215.0f - h, magenta.withAlpha (0.6f), x, 1215.0f, false });
        g.fillRect (x, 1215.0f - h, 7.0f, h);
    }
}

//==============================================================================
ChupVozEditor::ChupVozEditor (ChupVozProcessor& p) : AudioProcessorEditor (p), proc (p), canvas (p)
{
    addAndMakeVisible (canvas);
    const int s = proc.editorSize.load();
    setResizable (true, true);
    setResizeLimits (500, 500, 1254, 1254);
    getConstrainer()->setFixedAspectRatio (1.0);
    setSize (s, s);
}

void ChupVozEditor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1254.0f));
    proc.editorSize = getWidth();
}
