#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout ModeTrackProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto num = [&l] (const char* id, const char* name, float lo, float hi, float def,
                     const char* unit, float centre = 0.0f, bool useCentre = false)
    {
        juce::NormalisableRange<float> r (lo, hi, 0.01f);
        if (useCentre) r.setSkewForCentre (centre);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
               juce::AudioParameterFloatAttributes().withLabel (unit)
                   .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })));
    };
    auto flag = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    auto pick = [&l] (const char* id, const char* name, juce::StringArray items, int def)
    { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def)); };

    num ("input", "Input", -24, 24, 0, "dB");
    num ("threshold", "Threshold", -50, 0, -18, "dB");
    num ("ratio", "Ratio", 1, 20, 4, ":1", 4, true);
    num ("output", "Output", -24, 24, 0, "dB");
    num ("mix", "Mix", 0, 100, 100, "%");
    num ("drive", "Drive", 0, 100, 25, "%");
    pick ("model", "Model", { "VCA", "FET", "Optical", "Tube" }, 0);
    flag ("saturation", "Saturation", true);
    pick ("mode", "Mode", { "Compress", "Limit" }, 0);
    num ("attack", "Attack", 0.1f, 100, 10, "ms", 10, true);
    num ("release", "Release", 20, 2000, 150, "ms", 200, true);
    num ("character", "Character", 0, 100, 40, "%");
    num ("schpf", "SC HPF", 20, 300, 20, "Hz", 90, true);
    flag ("link", "Stereo Link", true);
    flag ("autogain", "Auto Gain", false);
    flag ("safe", "Peak Guard", false);
    pick ("oversampling", "Oversampling", { "Off", "2x", "4x" }, 0);
    flag ("bypass", "Bypass", false);
    return l;
}

ModeTrackProcessor::ModeTrackProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "ModeTrackComp", createLayout())
{
    slots[0] = apvts.copyState();
    slots[1] = apvts.copyState();
}

bool ModeTrackProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto out = b.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == b.getMainInputChannelSet();
}

void ModeTrackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    const int channels = juce::jmax (1, getTotalNumOutputChannels());

    for (int i = 0; i < 2; ++i)
    {
        os[i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) channels, (size_t) (i + 1),
                    juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os[i]->initProcessing ((size_t) maxBlock);
    }

    dry.setSize (channels, maxBlock);
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, (juce::uint32) channels });
    bypassMix.reset (sampleRate, 0.01);
    bypassMix.setCurrentAndTargetValue (p ("bypass") > 0.5f ? 1.0f : 0.0f);

    osIndex = -1;
    selectOversampling ((int) p ("oversampling"));
    setLatencySamples (latency.load());
}

void ModeTrackProcessor::selectOversampling (int index)
{
    if (index == osIndex) return;
    osIndex = index;
    engine.prepare (baseRate * (1 << index));
    int lat = 0;
    if (index > 0)
    {
        os[index - 1]->reset();
        lat = juce::roundToInt (os[index - 1]->getLatencyInSamples());
    }
    dryDelay.reset();
    dryDelay.setDelay ((float) lat);
    latency = lat;
}

void ModeTrackProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Bypass del host: conserva la latencia declarada
    for (int c = 0; c < juce::jmin (buffer.getNumChannels(), dry.getNumChannels()); ++c)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            dryDelay.pushSample (c, buffer.getSample (c, i));
            buffer.setSample (c, i, dryDelay.popSample (c));
        }
}

void ModeTrackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (buffer.getNumChannels(), dry.getNumChannels());
    const int total = buffer.getNumSamples();
    if (channels == 0 || total == 0) return;

    const int wanted = (int) p ("oversampling");
    if (wanted != osIndex) { selectOversampling (wanted); triggerAsyncUpdate(); }

    mt::Settings s;
    s.inputDb = p ("input");       s.thresholdDb = p ("threshold"); s.ratio = p ("ratio");
    s.outputDb = p ("output");     s.mix = p ("mix") * 0.01f;       s.drive = p ("drive") * 0.01f;
    s.model = (int) p ("model");   s.saturation = p ("saturation") > 0.5f;
    s.limit = p ("mode") > 0.5f;   s.attackMs = p ("attack");       s.releaseMs = p ("release");
    s.character = p ("character") * 0.01f;                          s.scHpfHz = p ("schpf");
    s.link = p ("link") > 0.5f;    s.autoGain = p ("autogain") > 0.5f;
    engine.setSettings (s);

    const bool safe = p ("safe") > 0.5f;
    bypassMix.setTargetValue (p ("bypass") > 0.5f ? 1.0f : 0.0f);
    mt::Meters m;

    for (int start = 0; start < total; start += maxBlock)   // admite bloques mayores de lo anunciado
    {
        const int n = juce::jmin (maxBlock, total - start);

        for (int c = 0; c < channels; ++c)
        {
            const float* in = buffer.getReadPointer (c, start);
            float* d = dry.getWritePointer (c);
            for (int i = 0; i < n; ++i) { dryDelay.pushSample (c, in[i]); d[i] = dryDelay.popSample (c); }
        }

        const bool fullyBypassed = ! bypassMix.isSmoothing() && bypassMix.getTargetValue() >= 1.0f;
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) channels, (size_t) start, (size_t) n);

        if (! fullyBypassed)
        {
            if (osIndex == 0)
                engine.process (block.getChannelPointer (0), channels > 1 ? block.getChannelPointer (1) : nullptr, n, m);
            else
            {
                auto up = os[osIndex - 1]->processSamplesUp (block);
                engine.process (up.getChannelPointer (0), channels > 1 ? up.getChannelPointer (1) : nullptr,
                                (int) up.getNumSamples(), m);
                os[osIndex - 1]->processSamplesDown (block);
            }
        }

        for (int i = 0; i < n; ++i)
        {
            const float b = bypassMix.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                float wet = block.getSample (c, i);
                if (safe) wet = mt::safeClip (wet);
                block.setSample (c, i, wet + b * (dry.getSample (c, i) - wet));
            }
        }
    }

    const float count = (float) total * (float) channels * (float) (1 << osIndex);
    meterIn  = m.inPower  > 0 ? 10.0f * std::log10 (m.inPower / count + 1.0e-12f) : -90.0f;
    meterOut = m.outPower > 0 ? 10.0f * std::log10 (m.outPower / count + 1.0e-12f) : -90.0f;
    meterGr  = m.maxGrDb;
}

void ModeTrackProcessor::setParam (const juce::String& id, float value)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    }
}

void ModeTrackProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, mt::numPresets)) return;
    program = i;
    const auto& f = mt::factoryPresets[i];
    undo.beginNewTransaction (f.name);
    const std::pair<const char*, float> values[] = {
        { "input", f.input }, { "threshold", f.threshold }, { "ratio", f.ratio }, { "output", f.output },
        { "mix", f.mix }, { "drive", f.drive }, { "model", (float) f.model }, { "saturation", f.sat ? 1.f : 0.f },
        { "mode", f.limit ? 1.f : 0.f }, { "attack", f.attack }, { "release", f.release },
        { "character", f.character }, { "schpf", f.schpf }, { "autogain", 0.f } };
    for (const auto& [id, v] : values) setParam (id, v);
}

// Aplica un estado parametro a parametro para que Undo y la automatizacion lo vean
void ModeTrackProcessor::applyState (const juce::ValueTree& tree)
{
    for (const auto& child : tree)
    {
        const auto id = child.getProperty ("id").toString();
        if (id != "bypass" && child.hasProperty ("value"))
            setParam (id, (float) child.getProperty ("value"));
    }
}

void ModeTrackProcessor::switchAB()
{
    slots[abSlot] = apvts.copyState();
    abSlot = 1 - abSlot;
    undo.beginNewTransaction ("A/B");
    applyState (slots[abSlot]);
}

bool ModeTrackProcessor::savePreset (const juce::File& file)
{
    auto xml = apvts.copyState().createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool ModeTrackProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType().toString())) return false;
    undo.beginNewTransaction ("Load preset");
    applyState (juce::ValueTree::fromXml (*xml));
    return true;
}

void ModeTrackProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    slots[abSlot] = apvts.copyState();
    juce::ValueTree root ("ModeTrackSession");
    root.setProperty ("ab", abSlot, nullptr);
    root.setProperty ("width", editorWidth, nullptr);
    root.setProperty ("meterOut", meterShowsOutput, nullptr);
    root.setProperty ("program", program, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (slots[0].createCopy(), nullptr);
    root.appendChild (slots[1].createCopy(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void ModeTrackProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("ModeTrackSession") || root.getNumChildren() < 3) return;
    abSlot = juce::jlimit (0, 1, (int) root.getProperty ("ab", 0));
    editorWidth = root.getProperty ("width", 900);
    meterShowsOutput = root.getProperty ("meterOut", false);
    program = juce::jlimit (0, mt::numPresets - 1, (int) root.getProperty ("program", 0));
    apvts.replaceState (root.getChild (0).createCopy());
    slots[0] = root.getChild (1).createCopy();
    slots[1] = root.getChild (2).createCopy();
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* ModeTrackProcessor::createEditor() { return new ModeTrackEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModeTrackProcessor(); }
