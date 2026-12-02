#include "PluginProcessor.h"
#include "PluginEditor.h"

// Hosts identify the plug-in by these codes (VST3 class ID, AU aufx Bus1 Tnyw). They must
// never change, or saved sessions stop finding the plug-in. See bus-compressor/CMakeLists.txt.
#if defined (JucePlugin_ManufacturerCode) && defined (JucePlugin_PluginCode)
static_assert (JucePlugin_ManufacturerCode == 0x546e7977 /* 'Tnyw' */ && JucePlugin_PluginCode == 0x42757331 /* 'Bus1' */,
               "PLUGIN_MANUFACTURER_CODE / PLUGIN_CODE changed: existing sessions would no longer load");
#endif

//==============================================================================
SongsmithBusCompressorProcessor::SongsmithBusCompressorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    thresholdRaw = apvts.getRawParameterValue (BusComp::thresholdId);
    ratioRaw     = apvts.getRawParameterValue (BusComp::ratioId);
    attackRaw    = apvts.getRawParameterValue (BusComp::attackId);
    releaseRaw   = apvts.getRawParameterValue (BusComp::releaseId);
    makeupRaw    = apvts.getRawParameterValue (BusComp::makeupId);
    bypassParam  = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (BusComp::bypassId));
    outputTrimRaw = apvts.getRawParameterValue (BusComp::outputTrimId);
    autoGainRaw   = apvts.getRawParameterValue (BusComp::autoGainId);
    ditherRaw       = apvts.getRawParameterValue (BusComp::ditherId);
    oversamplingRaw = apvts.getRawParameterValue (BusComp::oversamplingId);
    jassert (outputTrimRaw && autoGainRaw && ditherRaw && oversamplingRaw);
    jassert (thresholdRaw && ratioRaw && attackRaw && releaseRaw && makeupRaw && bypassParam);

    dryBuffer.setSize (2, 512, false, true);   // resized in prepareToPlay
}

juce::AudioProcessorValueTreeState::ParameterLayout SongsmithBusCompressorProcessor::createParameterLayout()
{
    using namespace SongsmithBus;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { BusComp::thresholdId, 1 }, "Threshold",
        juce::NormalisableRange<float> (minThresholdDial, maxThresholdDial, 0.5f), BusComp::defaultThreshold,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { BusComp::ratioId, 1 }, "Ratio", BusComp::ratioNames(), BusComp::defaultRatio));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { BusComp::attackId, 1 }, "Attack", BusComp::attackNames(), BusComp::defaultAttack));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { BusComp::releaseId, 1 }, "Release", BusComp::releaseNames(), BusComp::defaultRelease));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { BusComp::makeupId, 1 }, "Make-up Gain",
        juce::NormalisableRange<float> (minMakeupDb, maxMakeupDb, 0.1f), BusComp::defaultMakeupDb,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { BusComp::bypassId, 1 }, "Bypass", false));

    // Version 2 (songsmithstudio#16): the suite's Output Trim and Auto Gain. 0 dB and off, so a session saved before sounds as it did.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { BusComp::outputTrimId, 2 }, "Output Trim", juce::NormalisableRange<float> (BusComp::minOutputTrimDb, BusComp::maxOutputTrimDb, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { BusComp::autoGainId, 2 }, "Auto Gain", false));

    // Version 3 (audio-plugins#393): Dither and Oversampling. Both Off by default, so a session saved before sounds exactly as it did.
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { BusComp::ditherId, 3 }, "Dither", BusComp::ditherNames(), BusComp::defaultDither));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { BusComp::oversamplingId, 3 }, "Oversampling", BusComp::oversamplingNames(), BusComp::defaultOversampling));

    return layout;
}

SongsmithBus::Params SongsmithBusCompressorProcessor::getEngineParams() const noexcept
{
    SongsmithBus::Params p;
    p.thresholdDial = thresholdRaw->load (std::memory_order_relaxed);
    p.ratioIndex    = juce::roundToInt (ratioRaw->load (std::memory_order_relaxed));
    p.attackIndex   = juce::roundToInt (attackRaw->load (std::memory_order_relaxed));
    p.releaseIndex  = juce::roundToInt (releaseRaw->load (std::memory_order_relaxed));
    p.makeupDb      = makeupRaw->load (std::memory_order_relaxed);
    p.autoCircuit   = circuitAutoRelease.load (std::memory_order_relaxed);   // audio-plugins#410
    return p;
}

//==============================================================================
bool SongsmithBusCompressorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SongsmithBusCompressorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    beforeAfter.prepare (sampleRate);
    // Larger host blocks are processed in chunks of this size, so nothing is allocated later.
    dryBuffer.setSize (2, juce::jmax (512, samplesPerBlock), false, true, false);
    dryBuffer.clear();

    bypassMix.reset (sampleRate, bypassFadeSeconds);
    bypassMix.setCurrentAndTargetValue (bypassParam->get() ? 1.0f : 0.0f);

    outputStage.prepare (sampleRate);
    outputStage.setTrimImmediately (outputTrimRaw->load());
    dither.reset();
    levelCapture.prepare (sampleRate, juce::jmax (1, getTotalNumInputChannels()));   // audio-plugins#393: Set Levels

    // audio-plugins#393: one oversampler per factor, made here (never on the audio thread) and kept ready for a switch.
    baseRate = sampleRate;
    using OS = juce::dsp::Oversampling<float>;
    for (size_t k = 1; k < oversamplers.size(); ++k)
    {
        if (oversamplers[k] == nullptr)
            oversamplers[k] = std::make_unique<OS> ((size_t) SongsmithBus::Engine::maxChannels, k, OS::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[k]->initProcessing ((size_t) dryBuffer.getNumSamples());
        oversamplers[k]->reset();
        osLatency[k] = juce::roundToInt (oversamplers[k]->getLatencyInSamples());
    }
    dryRing.setSize (2, juce::jmax (osLatency[1], osLatency[2]) + 1, false, true, true);
    pathFade.reset (sampleRate, pathFadeSeconds);
    pathFade.setCurrentAndTargetValue (1.0f);
    engine.setParams (getEngineParams());
    switchPath (getOversamplingIndex());   // prepares the engine at the rate it runs at

    gainReductionDb.store (0.0f);
    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, getMainBusNumOutputChannels()), std::memory_order_relaxed);
    outputMeter.resetLatch (sampleRate);   // a new session or layout starts without a warning
    inputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, getMainBusNumInputChannels()), std::memory_order_relaxed);
    inputMeter.resetLatch (sampleRate);
    updateLatencyNow();
    startTimerHz (10);   // reports a changed latency to the host from the message thread, never the audio thread
}

SongsmithBusCompressorProcessor::~SongsmithBusCompressorProcessor()
{
    stopTimer();
}

void SongsmithBusCompressorProcessor::reset()
{
    engine.reset();
    for (size_t k = 1; k < oversamplers.size(); ++k)
        if (oversamplers[k] != nullptr)
            oversamplers[k]->reset();
    dryRing.clear();
    dryRingPos = 0;
}

void SongsmithBusCompressorProcessor::updateLatencyNow()
{
    const int latency = osLatency[(size_t) getOversamplingIndex()];
    if (getLatencySamples() != latency)
        setLatencySamples (latency);   // told to the host whenever it changes
}

// Switches the engine to the rate of an Oversampling setting. Allocation-free: only coefficients are re-derived.
void SongsmithBusCompressorProcessor::switchPath (int index) noexcept
{
    engine.prepare (baseRate * (double) (1 << index));
    engine.setParams (getEngineParams());
    if (index > 0)
        oversamplers[(size_t) index]->reset();
    dryRing.clear();
    dryRingPos = 0;
    osActive = index;
}

void SongsmithBusCompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto loadScope = loadMeter.measure (buffer.getNumSamples(), getSampleRate());
    juce::ScopedNoDenormals noDenormals;
    const Songsmith::Loudness::BeforeAfterMeter::Scope loudnessScope (beforeAfter, buffer, getTotalNumInputChannels(), getPlayHead());   // Before on entry, After on every way out

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const int numCh = juce::jmin (numIn, SongsmithBus::Engine::maxChannels);
    const int total = buffer.getNumSamples();
    const int chunk = juce::jmax (1, dryBuffer.getNumSamples());

    levelCapture.push (buffer.getArrayOfReadPointers(), numCh, total);   // Set Levels listens to the dry input; a plain copy

    bypassMix.setTargetValue (bypassParam->get() ? 1.0f : 0.0f);
    engine.setParams (getEngineParams());

    float reduction = 0.0f, blockPeak = 0.0f, inputPeak = 0.0f;
    const bool bypassedNow = bypassParam->get();
    outputStage.beginBlock (isAutoGainOn());
    dither.setDepth ((Songsmith::Dither::Depth) juce::jlimit (0, 2, juce::roundToInt (ditherRaw->load (std::memory_order_relaxed))));

    for (int pos = 0; pos < total;)
    {
        const int num = juce::jmin (chunk, total - pos);

        float* ch[SongsmithBus::Engine::maxChannels] = {};
        for (int c = 0; c < numCh; ++c)
        {
            ch[c] = buffer.getWritePointer (c, pos);
            const float arriving = buffer.getMagnitude (c, pos, num);
            inputPeak = juce::jmax (inputPeak, arriving);
            inputMeter.pushChannel (c, arriving);   // what arrives, before the compressor
        }

        // audio-plugins#393: an Oversampling change fades out, switches once silent and fades back in (no clicks, nothing allocated).
        const int wantOS = getOversamplingIndex();
        if (wantOS != osActive)
        {
            if (! pathFade.isSmoothing() && pathFade.getCurrentValue() <= 0.0f)
            {
                switchPath (wantOS);
                pathFade.setTargetValue (1.0f);
            }
            else
            {
                pathFade.setTargetValue (0.0f);
            }
        }

        // The dry signal for Bypass, delayed by the path's latency so it lines up with the processed one.
        const int latency = osLatency[(size_t) osActive];
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = dryBuffer.getWritePointer (c);
            if (latency == 0)
            {
                juce::FloatVectorOperations::copy (d, ch[c], num);
                continue;
            }
            auto* ring = dryRing.getWritePointer (c);
            const int size = dryRing.getNumSamples();
            int w = dryRingPos;
            for (int i = 0; i < num; ++i)
            {
                d[i] = ring[(w - latency + size) % size];
                ring[w] = ch[c][i];
                w = (w + 1) % size;
            }
        }
        if (latency > 0)
            dryRingPos = (dryRingPos + num) % dryRing.getNumSamples();

        // The engine always runs, even when bypassed, so un-bypassing never glitches.
        outputStage.measureInput (ch, numCh, num);   // Auto Gain compares what comes out with what went in
        if (osActive == 0)
        {
            engine.process (ch, numCh, num);
        }
        else
        {
            auto& os = *oversamplers[(size_t) osActive];
            juce::dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) num);
            auto up = os.processSamplesUp (block);
            float* upCh[SongsmithBus::Engine::maxChannels] = {};
            for (int c = 0; c < numCh; ++c)
                upCh[c] = up.getChannelPointer ((size_t) c);
            engine.process (upCh, numCh, (int) up.getNumSamples());
            os.processSamplesDown (block);
        }
        reduction = juce::jmax (reduction, engine.readMaxReductionDb());

        if (pathFade.isSmoothing() || pathFade.getTargetValue() < 1.0f)
            for (int i = 0; i < num; ++i)
            {
                const float g = pathFade.getNextValue();
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] *= g;
            }

        outputStage.process (ch, numCh, num, outputTrimRaw->load (std::memory_order_relaxed));   // Auto Gain, then Output Trim
        dither.process (ch, numCh, num);   // audio-plugins#393: last, at the host's rate, before the Bypass mix (the dry sound is never dithered)

        if (bypassMix.isSmoothing())
        {
            for (int i = 0; i < num; ++i)
            {
                const float m = bypassMix.getNextValue();
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] += (dryBuffer.getSample (c, i) - ch[c][i]) * m;
            }
        }
        else if (bypassMix.getTargetValue() > 0.0f)
        {
            for (int c = 0; c < numCh; ++c)
                juce::FloatVectorOperations::copy (ch[c], dryBuffer.getReadPointer (c), num);   // bit-exact dry
        }

        for (int c = 0; c < numCh; ++c)
        {
            const float channelPeak = buffer.getMagnitude (c, pos, num);   // after the compressor, Make-up Gain and Bypass
            blockPeak = juce::jmax (blockPeak, channelPeak);
            outputMeter.pushChannel (c, channelPeak);
        }

        pos += num;
    }

    pushMax (gainReductionDb, bypassedNow ? 0.0f : reduction);

    inputMeter.push (inputPeak);
    inputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, numIn), std::memory_order_relaxed);
    inputMeter.updateClipLatch (inputPeak, total);
    outputMeter.push (blockPeak);
    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, numOut), std::memory_order_relaxed);
    outputMeter.updateClipLatch (blockPeak, total);
}

//==============================================================================
void SongsmithBusCompressorProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    currentProgram = index;
    presets.loadFactory (index);
}

const juce::String SongsmithBusCompressorProcessor::getProgramName (int index)
{
    const auto& list = BusComp::Presets::factory();
    return index >= 0 && index < (int) list.size() ? juce::String (list[(size_t) index].name) : juce::String();
}

juce::AudioProcessorEditor* SongsmithBusCompressorProcessor::createEditor()
{
    return new SongsmithBusCompressorEditor (*this);
}

juce::ValueTree SongsmithBusCompressorProcessor::createState()
{
    auto state = apvts.copyState();
    state.setProperty (versionId, stateVersion, nullptr);
    state.setProperty (autoVoicingId, circuitAutoRelease.load() ? "circuit" : "classic", nullptr);   // audio-plugins#410

    juce::ValueTree ui (uiId);
    ui.setProperty ("editorWidth", editorWidth.load(), nullptr);
    ui.setProperty ("preset", presets.currentName, nullptr);
    ui.setProperty ("presetHint", presets.currentHint, nullptr);
    ui.setProperty ("setLevelsTarget", setLevelsTargetDb.load(), nullptr);   // audio-plugins#393
    state.appendChild (ui, nullptr);
    return state;
}

void SongsmithBusCompressorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SongsmithBusCompressorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            restoreFromValueTree (juce::ValueTree::fromXml (*xml));
}

void SongsmithBusCompressorProcessor::restoreFromValueTree (const juce::ValueTree& saved)
{
    // Rebuild a complete parameter tree: saved values where present, defaults otherwise. (APVTS would
    // otherwise leave missing parameters at their current values.) A state from a newer version keeps
    // the parameters this version knows, by ID, and ignores the rest.
    juce::ValueTree fresh (apvts.state.getType());

    for (auto* p : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr)
            continue;

        float value = rp->convertFrom0to1 (rp->getDefaultValue());
        const auto child = saved.getChildWithProperty ("id", rp->paramID);
        if (child.isValid() && child.hasProperty ("value"))
        {
            const float v = (float) child.getProperty ("value");
            if (std::isfinite (v))
                value = rp->getNormalisableRange().snapToLegalValue (v);
        }
        fresh.appendChild (juce::ValueTree ("PARAM", { { "id", rp->paramID }, { "value", value } }), nullptr);
    }

    // audio-plugins#410: a session saved before version 4 keeps the Auto release it was mixed with.
    const int savedVersion = (int) saved.getProperty (versionId, 0);
    circuitAutoRelease.store (savedVersion >= 4 ? saved.getProperty (autoVoicingId, "circuit").toString() != "classic" : false);

    apvts.replaceState (fresh);
    history.clear();   // a loaded session starts with a clean Undo history

    const auto ui = saved.getChildWithName (uiId);
    editorWidth.store (BusComp::EditorLayout::constrainWidth (ui.isValid() ? (int) ui.getProperty ("editorWidth", BusComp::EditorLayout::defaultWidth)
                                                                       : BusComp::EditorLayout::defaultWidth));
    presets.currentName = ui.isValid() ? ui.getProperty ("preset", juce::String()).toString() : juce::String();
    presets.currentHint = ui.isValid() ? ui.getProperty ("presetHint", juce::String()).toString() : juce::String();
    {   // audio-plugins#393: the Set Levels target; 2 dB when the session has none or it is damaged.
        const float t = ui.isValid() ? (float) ui.getProperty ("setLevelsTarget", BusComp::Calibration::defaultTargetDb) : BusComp::Calibration::defaultTargetDb;
        setLevelsTargetDb.store (std::isfinite (t) ? juce::jlimit (BusComp::Calibration::minTargetDb, BusComp::Calibration::maxTargetDb, t)
                                                   : BusComp::Calibration::defaultTargetDb);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SongsmithBusCompressorProcessor();
}
