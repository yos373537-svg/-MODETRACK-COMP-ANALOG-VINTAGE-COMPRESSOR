#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

struct HardwareLook : juce::LookAndFeel_V4
{
    HardwareLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

class VuMeter : public juce::Component
{
public:
    void set (float targetPosition, const juce::String& newCaption, bool reductionScale);
    void paint (juce::Graphics&) override;
private:
    float pos = 0, vel = 0;
    bool isGr = false;
    juce::String caption;
};

// Palanca metalica de 2 o 4 posiciones ligada a un parametro
class LeverSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    LeverSwitch (juce::RangedAudioParameter&, juce::UndoManager&, juce::String title, juce::StringArray positions);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::UndoManager& undo;
    juce::String title;
    juce::StringArray positions;
    int index = 0;
    juce::ParameterAttachment attachment;
};

// Todo se dibuja en 900 x 660 y se escala de forma uniforme
class Panel : public juce::Component, private juce::Timer
{
public:
    explicit Panel (ModeTrackProcessor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (int)> onSizeRequest;
    static constexpr int baseW = 900, baseH = 660;

private:
    struct Knob { juce::Slider slider; juce::Label name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void timerCallback() override;
    void chooseFile (bool saving);

    ModeTrackProcessor& proc;
    HardwareLook look;
    Knob knobs[10];
    std::unique_ptr<LeverSwitch> levers[3];
    VuMeter inMeter, outMeter;
    juce::ComboBox presets, oversampling;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;
    juce::TextButton save { "Save" }, load { "Load" }, undoB { "Undo" }, redoB { "Redo" }, ab { "A" },
                     copyAB { "Copy" }, sizeS { "S" }, sizeM { "M" }, sizeL { "L" }, meterSel;
    juce::TextButton link { "Stereo link" }, autoGain { "Auto gain" }, safe { "Peak guard" }, bypass { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt, autoAtt, safeAtt, bypassAtt;
    std::unique_ptr<juce::FileChooser> chooser;
    float grHeld = 0;
};

class ModeTrackEditor : public juce::AudioProcessorEditor
{
public:
    explicit ModeTrackEditor (ModeTrackProcessor&);
    void resized() override;
private:
    ModeTrackProcessor& proc;
    Panel panel;
    juce::TooltipWindow tooltips { this };
};
