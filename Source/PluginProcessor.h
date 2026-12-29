#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/CompressorEngine.h"
#include "Presets.h"

class ModeTrackProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    ModeTrackProcessor();
    ~ModeTrackProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ModeTrack Comp"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    int getNumPrograms() override { return mt::numPresets; }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    {
        return juce::isPositiveAndBelow (i, mt::numPresets) ? mt::factoryPresets[i].name : "";
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Acciones de la interfaz (hilo de mensajes)
    void switchAB();
    void copyABToOther() { slots[1 - abSlot] = apvts.copyState(); }
    void applyState (const juce::ValueTree&);
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterIn { -90.0f }, meterOut { -90.0f }, meterGr { 0.0f };
    int abSlot = 0, editorWidth = 900;
    bool meterShowsOutput = false;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float value);
    void handleAsyncUpdate() override { setLatencySamples (latency.load()); }
    void selectOversampling (int index);
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    mt::CompressorEngine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> os[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1024 };
    juce::AudioBuffer<float> dry;
    juce::SmoothedValue<float> bypassMix;
    juce::ValueTree slots[2];
    std::atomic<int> latency { 0 };
    double baseRate = 44100.0;
    int osIndex = -1, maxBlock = 512, program = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModeTrackProcessor)
};
