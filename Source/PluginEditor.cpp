#include "PluginEditor.h"

namespace
{
const juce::Colour ivory (0xffd9d0b8), amber (0xffff9a26), chassis (0xff191817), ink (0xff241708);
juce::Font serif (float h, int style = juce::Font::bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), h, style));
}
constexpr float minPos = -0.82f, sweep = 1.64f;   // radianes de la aguja

void screw (juce::Graphics& g, float x, float y, float angle)
{
    g.setColour (juce::Colours::black); g.fillEllipse (x - 11, y - 10, 22, 22);
    g.setGradientFill ({ juce::Colour (0xffc9c6bd), x - 8, y - 8, juce::Colour (0xff4a4844), x + 8, y + 8, false });
    g.fillEllipse (x - 9, y - 9, 18, 18);
    juce::Path slot; slot.addRectangle (x - 7, y - 1.5f, 14, 3);
    g.setColour (juce::Colour (0xff1c1b19)); g.fillPath (slot, juce::AffineTransform::rotation (angle, x, y));
}
}

HardwareLook::HardwareLook()
{
    setColour (juce::TextButton::textColourOffId, ivory);
    setColour (juce::TextButton::textColourOnId, amber);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0e0d0c));
    setColour (juce::ComboBox::textColourId, amber);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff6d685c));
    setColour (juce::ComboBox::arrowColourId, ivory);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff151412));
    setColour (juce::PopupMenu::textColourId, ivory);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff5a3a12));
    setColour (juce::Slider::textBoxTextColourId, amber);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

juce::Font HardwareLook::getTextButtonFont (juce::TextButton&, int) { return serif (13.0f); }
juce::Font HardwareLook::getComboBoxFont (juce::ComboBox&) { return serif (14.0f); }

void HardwareLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState() || down;
    g.setGradientFill ({ juce::Colour (on ? 0xff161513 : 0xff4a4741), 0, r.getY(),
                         juce::Colour (on ? 0xff2b2925 : 0xff1f1e1b), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (over ? ivory : juce::Colour (0xff6d685c));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    if (b.getClickingTogglesState())
    {
        g.setColour (b.getToggleState() ? amber : juce::Colour (0xff3a2a16));
        g.fillEllipse (r.getX() + 5, r.getCentreY() - 3, 6, 6);
    }
}

void HardwareLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                     float pos, float a0, float a1, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float cx = area.getCentreX(), cy = area.getCentreY();
    const float R = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float angle = a0 + pos * (a1 - a0);

    g.setColour (ivory.withAlpha (0.75f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (float) i / 10.0f * (a1 - a0);
        g.drawLine (cx + std::sin (a) * R * 0.86f, cy - std::cos (a) * R * 0.86f,
                    cx + std::sin (a) * R * 0.98f, cy - std::cos (a) * R * 0.98f, 1.2f);
    }

    const float r = R * 0.78f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (cx - r + 3, cy - r + 6, 2 * r, 2 * r);
    g.setGradientFill ({ juce::Colour (0xff55524c), cx - r, cy - r, juce::Colour (0xff0d0c0b), cx + r, cy + r, false });
    g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);

    const float c = r * 0.76f;   // tapa de metal cepillado
    juce::ColourGradient brushed (juce::Colour (0xffd6d3cb), cx - c, cy - c, juce::Colour (0xff77736b), cx + c, cy + c, false);
    brushed.addColour (0.45, juce::Colour (0xffa29e95));
    brushed.addColour (0.62, juce::Colour (0xffc4c0b7));
    g.setGradientFill (brushed);
    g.fillEllipse (cx - c, cy - c, 2 * c, 2 * c);
    for (float k = c - 2.0f; k > 2.0f; k -= 2.5f)
    {
        g.setColour (((int) k % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.09f));
        g.drawEllipse (cx - k, cy - k, 2 * k, 2 * k, 0.8f);
    }
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.2f, -r * 0.96f, 4.4f, r * 0.55f, 2.0f);
    g.setColour (juce::Colour (0xff12100d));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
}

void VuMeter::set (float target, const juce::String& newCaption, bool reductionScale)
{
    target = juce::jlimit (-0.02f, 1.04f, target);
    const float oldPos = pos;
    vel += (target - pos) * 0.20f;    // aguja: segundo orden amortiguado
    vel *= 0.55f;
    pos = juce::jlimit (-0.03f, 1.05f, pos + vel);
    if (std::abs (pos - oldPos) > 0.0004f || caption != newCaption || isGr != reductionScale)
    {
        caption = newCaption; isGr = reductionScale;
        repaint();
    }
}

void VuMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill ({ juce::Colour (0xff77736a), 0, 0, juce::Colour (0xff1c1b18), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 8.0f);
    auto face = r.reduced (8.0f);
    g.setGradientFill ({ juce::Colour (0xffffd37a), face.getCentreX(), face.getBottom(),
                         juce::Colour (0xffb8701c), face.getX(), face.getY(), true });
    g.fillRoundedRectangle (face, 4.0f);

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (face.toNearestInt());
    const float cx = face.getCentreX(), cy = face.getBottom() + 22.0f, R = face.getHeight() * 0.90f;
    auto point = [cx, cy] (float p, float rad)
    {
        const float a = minPos + p * sweep;
        return juce::Point<float> (cx + std::sin (a) * rad, cy - std::cos (a) * rad);
    };

    g.setFont (serif (12.0f));
    const int in[]  = { -40, -30, -20, -14, -10, -6, -3, 0 };
    const int red[] = { 20, 16, 12, 8, 6, 4, 2, 0 };
    for (int i = 0; i < 8; ++i)
    {
        const float p = isGr ? 1.0f - (float) red[i] / 20.0f : ((float) in[i] + 40.0f) / 40.0f;
        g.setColour (! isGr && in[i] >= -3 ? juce::Colour (0xff9c1d0c) : ink);
        g.drawLine ({ point (p, R), point (p, R + 11) }, 1.6f);
        const auto t = point (p, R + 22);
        g.drawText (juce::String (isGr ? red[i] : in[i]), juce::Rectangle<float> (30, 14).withCentre (t),
                    juce::Justification::centred);
    }
    juce::Path arc;
    arc.addCentredArc (cx, cy, R, R, 0, minPos, minPos + sweep, true);
    g.setColour (ink); g.strokePath (arc, juce::PathStrokeType (1.4f));

    g.setFont (serif (14.0f));
    g.drawText (caption, face.withTrimmedTop (face.getHeight() * 0.55f), juce::Justification::centred);

    g.setColour (juce::Colour (0xff1a0d04));
    g.drawLine ({ point (pos, 20.0f), point (pos, R + 8) }, 2.0f);
    g.fillEllipse (cx - 30, cy - 34, 60, 30);
}

LeverSwitch::LeverSwitch (juce::RangedAudioParameter& param, juce::UndoManager& um, juce::String t, juce::StringArray p)
    : undo (um), title (std::move (t)), positions (std::move (p)),
      attachment (param, [this] (float v) { index = juce::roundToInt (v); repaint(); }, &um)
{
    attachment.sendInitialUpdate();
    setTooltip ("Clic: siguiente posicion. Clic derecho: anterior.");
}

void LeverSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int n = positions.size();
    undo.beginNewTransaction (title);
    attachment.setValueAsCompleteGesture ((float) ((index + (e.mods.isPopupMenu() ? n - 1 : 1)) % n));
}

void LeverSwitch::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f, cy = 48.0f;
    g.setColour (amber.withAlpha (index > 0 || positions.size() > 2 ? 1.0f : 0.2f));
    g.fillEllipse (cx - 5, 2, 10, 10);
    g.setColour (amber.withAlpha (0.22f));
    if (index > 0 || positions.size() > 2) g.fillEllipse (cx - 9, -2, 18, 18);

    g.setGradientFill ({ juce::Colour (0xffb9b6ae), cx - 18, cy - 18, juce::Colour (0xff35332f), cx + 18, cy + 18, false });
    g.fillEllipse (cx - 18, cy - 18, 36, 36);
    const float t = (float) index / (float) juce::jmax (1, positions.size() - 1);
    const juce::Point<float> tip (cx, cy + 22.0f - 44.0f * t);
    g.setColour (juce::Colour (0xff6f6b64)); g.drawLine ({ { cx, cy }, tip }, 9.0f);
    g.setGradientFill ({ juce::Colours::white, tip.x - 7, tip.y - 7, juce::Colour (0xff605c55), tip.x + 7, tip.y + 7, false });
    g.fillEllipse (tip.x - 9, tip.y - 9, 18, 18);

    g.setColour (amber); g.setFont (serif (13.0f));
    g.drawText (positions[index], 0, 78, getWidth(), 16, juce::Justification::centred);
    g.setColour (ivory);
    g.drawText (title, 0, 94, getWidth(), 16, juce::Justification::centred);
}

Panel::Panel (ModeTrackProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    const char* ids[]   = { "input", "threshold", "ratio", "output", "mix", "drive", "attack", "release", "character", "schpf" };
    const char* names[] = { "INPUT", "THRESHOLD", "RATIO", "OUTPUT", "MIX", "DRIVE", "ATTACK", "RELEASE", "CHARACTER", "SC HPF" };
    for (int i = 0; i < 10; ++i)
    {
        auto& k = knobs[i];
        auto* param = proc.apvts.getParameter (ids[i]);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
        k.slider.textFromValueFunction = [param] (double v) { return juce::String (v, 1) + " " + param->getLabel(); };
        k.slider.updateText();
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        k.slider.onDragStart = [this] { proc.undo.beginNewTransaction(); };
        k.name.setText (names[i], juce::dontSendNotification);
        k.name.setFont (serif (i < 4 ? 17.0f : 13.0f));
        k.name.setJustificationType (juce::Justification::centred);
        k.name.setColour (juce::Label::textColourId, ivory);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.name);
    }

    auto lever = [this] (const char* id, const char* title, juce::StringArray pos)
    { return std::make_unique<LeverSwitch> (*proc.apvts.getParameter (id), proc.undo, title, std::move (pos)); };
    levers[0] = lever ("model", "MODEL", { "VCA", "FET", "OPTICAL", "TUBE" });
    levers[1] = lever ("saturation", "SATURATION", { "OFF", "ON" });
    levers[2] = lever ("mode", "MODE", { "COMPRESS", "LIMIT" });
    for (auto& l : levers) addAndMakeVisible (*l);

    for (int i = 0; i < mt::numPresets; ++i) presets.addItem (mt::factoryPresets[i].name, i + 1);
    presets.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presets.onChange = [this] { proc.setCurrentProgram (presets.getSelectedId() - 1); };
    oversampling.addItemList ({ "OS Off", "OS 2x", "OS 4x" }, 1);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "oversampling", oversampling);

    for (juce::Component* c : std::initializer_list<juce::Component*> { &inMeter, &outMeter, &presets, &oversampling,
             &save, &load, &undoB, &redoB, &ab, &copyAB, &sizeS, &sizeM, &sizeL, &meterSel, &link, &autoGain, &safe, &bypass })
        addAndMakeVisible (c);

    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    for (auto* b : { &link, &autoGain, &safe, &bypass }) b->setClickingTogglesState (true);
    linkAtt = std::make_unique<BA> (proc.apvts, "link", link);
    autoAtt = std::make_unique<BA> (proc.apvts, "autogain", autoGain);
    safeAtt = std::make_unique<BA> (proc.apvts, "safe", safe);
    bypassAtt = std::make_unique<BA> (proc.apvts, "bypass", bypass);

    save.onClick = [this] { chooseFile (true); };
    load.onClick = [this] { chooseFile (false); };
    undoB.onClick = [this] { proc.undo.undo(); };
    redoB.onClick = [this] { proc.undo.redo(); };
    ab.onClick = [this] { proc.switchAB(); ab.setButtonText (proc.abSlot == 0 ? "A" : "B"); };
    ab.setButtonText (proc.abSlot == 0 ? "A" : "B");
    copyAB.onClick = [this] { proc.copyABToOther(); };
    copyAB.setTooltip ("Copia los ajustes actuales a la otra memoria A/B");
    meterSel.onClick = [this] { proc.meterShowsOutput = ! proc.meterShowsOutput; };
    meterSel.setTooltip ("Medidor derecho: reduccion de ganancia o salida");
    sizeS.onClick = [this] { if (onSizeRequest) onSizeRequest (675); };
    sizeM.onClick = [this] { if (onSizeRequest) onSizeRequest (900); };
    sizeL.onClick = [this] { if (onSizeRequest) onSizeRequest (1350); };

    sendLookAndFeelChange();
    setSize (baseW, baseH);
    startTimerHz (30);
}

Panel::~Panel() { stopTimer(); setLookAndFeel (nullptr); }

void Panel::chooseFile (bool saving)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ModeTrack Comp");
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar preset" : "Cargar preset", dir, "*.mtpreset");
    const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
        | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                  : juce::FileBrowserComponent::openMode);
    chooser->launchAsync (chooserFlags, [this, saving] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        const bool ok = saving ? proc.savePreset (f.withFileExtension ("mtpreset")) : proc.loadPreset (f);
        if (! ok)
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("ModeTrack Comp")
                .withMessage (saving ? "No se pudo guardar el preset." : "El archivo no es un preset valido.")
                .withButton ("OK").withAssociatedComponent (this), nullptr);
    });
}

void Panel::timerCallback()
{
    const float gr = proc.meterGr.load();
    grHeld = gr > grHeld ? gr : grHeld * 0.7f + gr * 0.3f;
    inMeter.set ((proc.meterIn.load() + 40.0f) / 40.0f, "INPUT  dBFS", false);
    if (proc.meterShowsOutput) outMeter.set ((proc.meterOut.load() + 40.0f) / 40.0f, "OUTPUT  dBFS", false);
    else                       outMeter.set (1.0f - grHeld / 20.0f, "GAIN REDUCTION  dB", true);
    meterSel.setButtonText (proc.meterShowsOutput ? "Meter: out" : "Meter: GR");
}

void Panel::paint (juce::Graphics& g)
{
    g.fillAll (chassis);
    juce::Random rnd (7);   // textura de metal envejecido, siempre igual
    for (int i = 0; i < 5000; ++i)
    {
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (rnd.nextFloat() * 0.07f));
        g.fillRect ((float) rnd.nextInt (baseW), (float) rnd.nextInt (baseH), 4.0f + rnd.nextFloat() * 30.0f, 1.0f);
    }
    g.setColour (juce::Colour (0xff77736a)); g.drawRect (getLocalBounds(), 2);
    g.setColour (juce::Colours::black);      g.drawRect (getLocalBounds().reduced (3), 2);
    screw (g, 22, 22, 0.5f); screw (g, baseW - 22, 22, 2.1f);
    screw (g, 22, baseH - 22, 1.3f); screw (g, baseW - 22, baseH - 22, 2.8f);

    g.setColour (ivory);
    g.setFont (serif (38.0f));
    g.drawText ("ModeTrack Comp", 0, 8, baseW, 42, juce::Justification::centred);
    g.setFont (serif (12.0f, juce::Font::italic));
    g.drawText ("Professional Analog Compressor Emulation", 0, 48, baseW, 16, juce::Justification::centred);

    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (44, 558, baseW - 88, 2);
    g.setColour (ivory.withAlpha (0.2f));                g.fillRect (44, 560, baseW - 88, 1);
}

void Panel::resized()
{
    int x = 40;
    auto bar = [&x] (juce::Component& c, int w) { c.setBounds (x, 70, w, 26); x += w + 6; };
    bar (presets, 210); bar (save, 54); bar (load, 54); bar (undoB, 54); bar (redoB, 54);
    bar (ab, 36); bar (copyAB, 52); bar (bypass, 86); bar (sizeS, 28); bar (sizeM, 28); bar (sizeL, 28);

    inMeter.setBounds (50, 106, 350, 170);
    outMeter.setBounds (500, 106, 350, 170);
    meterSel.setBounds (408, 178, 84, 26);

    auto knob = [this] (int i, int cx, int y, int w, int h)
    {
        knobs[i].name.setBounds (cx - 70, y, 140, 18);
        knobs[i].slider.setBounds (cx - w / 2, y + 17, w, h);
    };
    for (int i = 0; i < 4; ++i) knob (i, 135 + i * 210, 284, 140, 132);
    knob (4, 135, 440, 100, 100);
    knob (5, 765, 440, 100, 100);
    for (int i = 0; i < 3; ++i) levers[i]->setBounds (270 + i * 130, 440, 100, 112);
    for (int i = 0; i < 4; ++i) knob (6 + i, 110 + i * 100, 566, 90, 70);
    link.setBounds (500, 582, 110, 26);  autoGain.setBounds (620, 582, 110, 26);
    safe.setBounds (500, 616, 110, 26);  oversampling.setBounds (620, 616, 110, 26);
}

ModeTrackEditor::ModeTrackEditor (ModeTrackProcessor& p) : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    const int w = juce::jlimit (630, 1800, proc.editorWidth);   // se lee antes de cualquier resized()
    setResizable (true, true);
    setResizeLimits (630, 462, 1800, 1320);
    getConstrainer()->setFixedAspectRatio ((double) Panel::baseW / Panel::baseH);
    panel.onSizeRequest = [this] (int width) { setSize (width, juce::roundToInt (width * (double) Panel::baseH / Panel::baseW)); };
    panel.onSizeRequest (w);
}

void ModeTrackEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / Panel::baseW, (float) getHeight() / Panel::baseH);
    panel.setTransform (juce::AffineTransform::scale (scale));
    if (getWidth() >= 630) proc.editorWidth = getWidth();
}
