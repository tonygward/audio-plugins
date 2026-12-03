#include "PluginProcessor.h"
#include "PluginEditor.h"

// Hosts identify the plug-in by these codes (VST3 class ID, AU aufx Cmp1 Tnyw). They must
// never change, or saved sessions stop finding the plug-in. See compressor/CMakeLists.txt.
#if defined (JucePlugin_ManufacturerCode) && defined (JucePlugin_PluginCode)
static_assert (JucePlugin_ManufacturerCode == 0x546e7977 /* 'Tnyw' */ && JucePlugin_PluginCode == 0x436d7031 /* 'Cmp1' */,
               "PLUGIN_MANUFACTURER_CODE / PLUGIN_CODE changed: existing sessions would no longer load");
#endif

namespace
{
    const juce::Identifier versionId ("version");
    const juce::Identifier uiId ("UI");
}

//==============================================================================
SongsmithCompressorAudioProcessor::SongsmithCompressorAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    thresholdRaw = apvts.getRawParameterValue (Comp::thresholdId);
    ratioRaw     = apvts.getRawParameterValue (Comp::ratioId);
    attackRaw    = apvts.getRawParameterValue (Comp::attackId);
    releaseRaw   = apvts.getRawParameterValue (Comp::releaseId);
    kneeRaw      = apvts.getRawParameterValue (Comp::kneeId);
    makeupRaw    = apvts.getRawParameterValue (Comp::makeupId);
    mixRaw       = apvts.getRawParameterValue (Comp::mixId);
    autoMakeupParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (Comp::autoMakeupId));
    bypassParam     = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (Comp::bypassId));
    warmthParam     = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (Comp::warmthId));
    warmthModelParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (Comp::warmthModelId));
    outputTrimRaw = apvts.getRawParameterValue (Comp::outputTrimId);
    autoGainRaw   = apvts.getRawParameterValue (Comp::autoGainId);
    jassert (outputTrimRaw && autoGainRaw);
    ditherRaw       = apvts.getRawParameterValue (Comp::ditherId);
    oversamplingRaw = apvts.getRawParameterValue (Comp::oversamplingId);
    jassert (ditherRaw && oversamplingRaw);
    jassert (thresholdRaw && ratioRaw && attackRaw && releaseRaw && kneeRaw && makeupRaw && mixRaw && autoMakeupParam && warmthParam && warmthModelParam && bypassParam);
    apvts.addParameterListener (Comp::warmthModelId, &modelListener);

    dryBuffer.setSize (2, 512, false, true);   // resized in prepareToPlay
}

SongsmithCompressorAudioProcessor::~SongsmithCompressorAudioProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout SongsmithCompressorAudioProcessor::createParameterLayout()
{
    using namespace SongsmithComp;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::thresholdId, 1 }, "Threshold",
        juce::NormalisableRange<float> (minThresholdDb, maxThresholdDb, 0.1f), Comp::defaultThresholdDb,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::ratioId, 1 }, "Ratio", Comp::ratioRange(), Comp::defaultRatio,
        juce::AudioParameterFloatAttributes().withLabel (":1")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::attackId, 1 }, "Attack", Comp::logRange (minAttackMs, maxAttackMs, 0.01f), Comp::defaultAttackMs,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::releaseId, 1 }, "Release", Comp::logRange (minReleaseMs, maxReleaseMs, 0.1f), Comp::defaultReleaseMs,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::kneeId, 1 }, "Knee",
        juce::NormalisableRange<float> (minKneeDb, maxKneeDb, 0.1f), Comp::defaultKneeDb,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::makeupId, 1 }, "Makeup Gain",
        juce::NormalisableRange<float> (minMakeupDb, maxMakeupDb, 0.1f), Comp::defaultMakeupDb,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { Comp::autoMakeupId, 1 }, "Auto Makeup", Comp::defaultAutoMakeup));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::mixId, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), Comp::defaultMixPercent,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { Comp::bypassId, 1 }, "Bypass", false));

    // Version 2: Analog Warmth, off by default so version-1 sessions sound the same.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { Comp::warmthId, 2 }, "Analog Warmth", false));

    // Version 3 (songsmithstudio#14): which Analog Warmth. Black is the default; a session saved before this keeps the original sound (see restoreFromValueTree).
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { Comp::warmthModelId, 3 }, "Analog Warmth Model", Comp::warmthModelNames(), Comp::defaultWarmthModel));

    // Version 4 (songsmithstudio#16): the suite's Output Trim and Auto Gain. 0 dB and off, so a session saved before sounds as it did.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { Comp::outputTrimId, 4 }, "Output Trim", juce::NormalisableRange<float> (Comp::minOutputTrimDb, Comp::maxOutputTrimDb, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { Comp::autoGainId, 4 }, "Auto Gain", false));

    // Version 5 (audio-plugins#401): Dither and Oversampling, both Off by default, so a session saved before sounds exactly as it did.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { Comp::ditherId, 5 }, "Dither",
                                                              Songsmith::ConfigRow::ditherNames(), Songsmith::ConfigRow::defaultDither));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { Comp::oversamplingId, 5 }, "Oversampling",
                                                              Songsmith::ConfigRow::oversamplingNames(), Songsmith::ConfigRow::defaultOversampling));

    return layout;
}

SongsmithComp::Params SongsmithCompressorAudioProcessor::getEngineParams() const noexcept
{
    SongsmithComp::Params p;
    p.thresholdDb = thresholdRaw->load (std::memory_order_relaxed);
    p.ratio       = ratioRaw->load (std::memory_order_relaxed);
    p.attackMs    = attackRaw->load (std::memory_order_relaxed);
    p.releaseMs   = releaseRaw->load (std::memory_order_relaxed);
    p.kneeDb      = kneeRaw->load (std::memory_order_relaxed);
    p.makeupDb    = makeupRaw->load (std::memory_order_relaxed);
    p.autoMakeup  = autoMakeupParam->get();
    p.warmth      = warmthParam->get();
    p.warmthModel = classicWarmth.load (std::memory_order_relaxed) ? -1 : warmthModelParam->getIndex();
    p.mix         = mixRaw->load (std::memory_order_relaxed) * 0.01f;
    return p;
}

//==============================================================================
bool SongsmithCompressorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SongsmithCompressorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    beforeAfter.prepare (sampleRate);
    levelCapture.prepare (sampleRate, juce::jmax (1, getTotalNumInputChannels()));   // audio-plugins#435: allocated here, never in processBlock
    // Larger host blocks are processed in chunks of this size, so nothing is allocated later.
    dryBuffer.setSize (2, juce::jmax (512, samplesPerBlock), false, true, false);
    dryBuffer.clear();

    bypassMix.reset (sampleRate, bypassFadeSeconds);
    bypassMix.setCurrentAndTargetValue (bypassParam->get() ? 1.0f : 0.0f);

    outputStage.prepare (sampleRate);
    outputStage.setTrimImmediately (outputTrimRaw->load());
    engine.prepare (sampleRate);
    engine.setParams (getEngineParams());
    engine.reset();
    dither.reset();
    oversampling.prepare (sampleRate, dryBuffer.getNumSamples());   // audio-plugins#401: the first block prepares the engine at the rate it runs at

    columnLength = juce::jmax (1, juce::roundToInt (sampleRate * Comp::graphColumnSeconds));
    columnRemaining = columnLength;
    columnIn = columnOut = columnReduction = 0.0f;
    graphFifo.clear();
    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, getMainBusNumOutputChannels()), std::memory_order_relaxed);
    outputMeter.resetLatch (sampleRate);   // a new session or layout starts without a warning

    updateLatencyNow();
    startTimerHz (10);   // reports a changed latency to the host from the message thread, never the audio thread
}

void SongsmithCompressorAudioProcessor::updateLatencyNow()
{
    const int latency = oversampling.latencyFor (getOversamplingIndex());
    if (getLatencySamples() != latency)
        setLatencySamples (latency);   // told to the host whenever it changes
}

void SongsmithCompressorAudioProcessor::reset()
{
    engine.reset();
    oversampling.reset();
}

void SongsmithCompressorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto loadScope = loadMeter.measure (buffer.getNumSamples(), getSampleRate());
    juce::ScopedNoDenormals noDenormals;
    const Songsmith::Loudness::BeforeAfterMeter::Scope loudnessScope (beforeAfter, buffer, getTotalNumInputChannels(), getPlayHead());   // Before on entry, After on every way out

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const int numCh = juce::jmin (numIn, SongsmithComp::Engine::maxChannels);
    const int total = buffer.getNumSamples();
    const int chunk = juce::jmax (1, dryBuffer.getNumSamples());
    levelCapture.push (buffer.getArrayOfReadPointers(), numCh, total);   // audio-plugins#435: Set Levels listens to the dry input; a plain copy

    bypassMix.setTargetValue (bypassParam->get() ? 1.0f : 0.0f);
    engine.setParams (getEngineParams());

    float blockPeak = 0.0f, reduction = 0.0f;
    const bool bypassedNow = bypassParam->get();
    outputStage.beginBlock (isAutoGainOn());
    dither.setDepth ((Songsmith::Dither::Depth) juce::jlimit (0, 2, juce::roundToInt (ditherRaw->load (std::memory_order_relaxed))));
    const int wantOversampling = getOversamplingIndex();
    const auto params = getEngineParams();

    for (int pos = 0; pos < total;)
    {
        // Chunks also end where a 10 ms graph column ends, so every column covers exactly the same time at any block size.
        const int num = juce::jmin (chunk, total - pos, columnRemaining);
        float inPeak = 0.0f;

        float* ch[SongsmithComp::Engine::maxChannels] = {};
        float* dry[SongsmithComp::Engine::maxChannels] = {};
        for (int c = 0; c < numCh; ++c)
        {
            ch[c] = buffer.getWritePointer (c, pos);
            dry[c] = dryBuffer.getWritePointer (c);
            inPeak = juce::jmax (inPeak, buffer.getMagnitude (c, pos, num));
        }

        // The engine always runs, even when bypassed, so un-bypassing never glitches. audio-plugins#401: at the Oversampling
        // setting's rate; the dry signal for Bypass comes back delayed by that setting's latency.
        outputStage.measureInput (ch, numCh, num);   // Auto Gain compares what comes out with what went in
        oversampling.process (ch, numCh, num, wantOversampling, dry,
                              [this, &params] (double rate) { engine.prepare (rate); engine.setParams (params); },
                              [this] (float* const* c, int n, int s) { engine.process (c, n, s); });
        outputStage.process (ch, numCh, num, outputTrimRaw->load (std::memory_order_relaxed));   // Auto Gain, then Output Trim
        dither.process (ch, numCh, num);   // audio-plugins#401: last, at the host's rate, before the Bypass mix
        const float chunkReduction = engine.readMeters().gainReductionDb;
        reduction = juce::jmax (reduction, chunkReduction);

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

        float outPeak = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float channelPeak = buffer.getMagnitude (c, pos, num);
            outPeak = juce::jmax (outPeak, channelPeak);
            outputMeter.pushChannel (c, channelPeak);
        }
        blockPeak = juce::jmax (blockPeak, outPeak);

        // Fill the graph column; when it is full, hand it to the editor.
        columnIn = juce::jmax (columnIn, inPeak);
        columnOut = juce::jmax (columnOut, outPeak);
        columnReduction = juce::jmax (columnReduction, bypassedNow ? 0.0f : chunkReduction);
        columnRemaining -= num;
        if (columnRemaining <= 0)
        {
            graphFifo.push ({ juce::Decibels::gainToDecibels (columnIn, -120.0f), juce::Decibels::gainToDecibels (columnOut, -120.0f),
                              columnReduction, bypassedNow });
            columnIn = columnOut = columnReduction = 0.0f;
            columnRemaining = columnLength;
        }

        pos += num;
    }

    outputMeter.push (blockPeak);
    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, numOut), std::memory_order_relaxed);
    outputMeter.updateClipLatch (blockPeak, total);
    pushPeak (gainReductionDb, bypassedNow ? 0.0f : reduction);
}

//==============================================================================
juce::AudioProcessorEditor* SongsmithCompressorAudioProcessor::createEditor()
{
    return new SongsmithCompressorAudioProcessorEditor (*this);
}

juce::ValueTree SongsmithCompressorAudioProcessor::createState()
{
    auto state = apvts.copyState();
    state.setProperty (versionId, stateVersion, nullptr);

    juce::ValueTree ui (uiId);
    ui.setProperty ("editorWidth", editorWidth.load(), nullptr);
    ui.setProperty ("panelX", panelX.load(), nullptr);
    ui.setProperty ("panelY", panelY.load(), nullptr);
    ui.setProperty ("warmthClassic", classicWarmth.load(), nullptr);
    ui.setProperty ("preset", presets.currentName, nullptr);   // audio-plugins#402
    ui.setProperty ("presetHint", presets.currentHint, nullptr);
    state.appendChild (ui, nullptr);
    return state;
}

void SongsmithCompressorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SongsmithCompressorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            restoreFromValueTree (juce::ValueTree::fromXml (*xml));
}

void SongsmithCompressorAudioProcessor::restoreFromValueTree (const juce::ValueTree& saved)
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

    restoring = true;
    apvts.replaceState (fresh);
    restoring = false;
    history.clear();   // a loaded session starts with a clean Undo history

    const auto ui = saved.getChildWithName (uiId);
    // Where the floating panel sits (added with COMP-02; older sessions open with it at its default place).
    auto fraction = [&] (const char* name, float fallback)
    {
        const float v = ui.isValid() ? (float) ui.getProperty (name, fallback) : fallback;
        return std::isfinite (v) ? juce::jlimit (0.0f, 1.0f, v) : fallback;
    };
    panelX.store (fraction ("panelX", 0.03f));
    presets.currentName = ui.isValid() ? ui.getProperty ("preset", juce::String()).toString() : juce::String();   // audio-plugins#402
    presets.currentHint = ui.isValid() ? ui.getProperty ("presetHint", juce::String()).toString() : juce::String();
    panelY.store (fraction ("panelY", 1.0f));

    // A session saved before the models existed has no model in it: its Analog Warmth keeps the original sound until the musician chooses a model.
    // A newer session says so itself.
    const bool savedHasModel = saved.getChildWithProperty ("id", Comp::warmthModelId).isValid();
    classicWarmth.store (savedHasModel ? (ui.isValid() && (bool) ui.getProperty ("warmthClassic", false)) : true);

    editorWidth.store (Comp::EditorLayout::constrainWidth (ui.isValid() ? (int) ui.getProperty ("editorWidth", Comp::EditorLayout::defaultWidth)
                                                                        : Comp::EditorLayout::defaultWidth));
}

void SongsmithCompressorAudioProcessor::chooseLook (int look)
{
    look = juce::jlimit (0, Songsmith::AnalogModels::numModels, look);
    history.runStep ("model", [this, look]
    {
        auto setWarmth = [this] (bool on)
        {
            warmthParam->beginChangeGesture();
            warmthParam->setValueNotifyingHost (on ? 1.0f : 0.0f);
            warmthParam->endChangeGesture();
        };
        if (look == 0)
        {
            setWarmth (false);   // Clean: the model the musician had stays chosen, so switching back brings it back
            return;
        }
        chooseWarmthModel (look - 1);
        setWarmth (true);
    });
}

void SongsmithCompressorAudioProcessor::chooseWarmthModel (int index)
{
    index = juce::jlimit (0, Songsmith::AnalogModels::numModels - 1, index);
    classicWarmth.store (false);   // choosing a model, even the one already selected, replaces the classic sound
    auto* p = apvts.getParameter (Comp::warmthModelId);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
    p->endChangeGesture();
}

void SongsmithCompressorAudioProcessor::applyPreset (int index)
{
    const auto& presets = Comp::getPresets();
    if (index < 0 || index >= (int) presets.size())
        return;

    const auto& preset = presets[(size_t) index];
    auto set = [this] (const char* id, float value)
    {
        auto* param = apvts.getParameter (id);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    };

    set (Comp::thresholdId, preset.thresholdDb);
    set (Comp::ratioId, preset.ratio);
    set (Comp::attackId, preset.attackMs);
    set (Comp::releaseId, preset.releaseMs);
    set (Comp::kneeId, preset.kneeDb);
    set (Comp::makeupId, preset.makeupDb);
    set (Comp::autoMakeupId, preset.autoMakeup ? 1.0f : 0.0f);
    set (Comp::mixId, preset.mixPercent);
    set (Comp::warmthId, 0.0f);   // every preset is the clean compressor; Analog Warmth is the musician's choice
    this->presets.currentName = preset.name;   // audio-plugins#402: shown in the preset menu and saved with the session
    this->presets.currentHint = preset.hint;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SongsmithCompressorAudioProcessor();
}
