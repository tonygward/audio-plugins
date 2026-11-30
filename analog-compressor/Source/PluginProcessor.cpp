#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace FET;

namespace
{
    // Exactly 1.0f at 0 dB, so default settings stay bit-exact. The parameter value can come
    // back from the normalised range as a few 1e-7 dB rather than 0 (it differs by platform), so
    // anything within half a step (0.01 dB) of 0 is unity.
    float dbToGain (float db) noexcept { return std::abs (db) < 0.005f ? 1.0f : juce::Decibels::decibelsToGain (db); }
}

SongsmithAnalogCompressorProcessor::SongsmithAnalogCompressorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SongsmithAnalogCompressor", createParameterLayout())
{
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (ID::bypass));
    inputDb  = apvts.getRawParameterValue (ID::input);
    outputDb = apvts.getRawParameterValue (ID::output);
    attackKnob = apvts.getRawParameterValue (ID::attack);
    releaseKnob = apvts.getRawParameterValue (ID::release);
    ratioIndex = apvts.getRawParameterValue (ID::ratio);
    gentleRatioParam = apvts.getRawParameterValue (ID::ratioTwoToOne);
    grOffParam = apvts.getRawParameterValue (ID::grOff);
    oversamplingParam = apvts.getRawParameterValue (ID::oversampling);
    ditherParam = apvts.getRawParameterValue (ID::dither);
    autoGainParam = apvts.getRawParameterValue (ID::autoGain);
    allButtonsParam = apvts.getRawParameterValue (ID::allButtons);
    lowCutParam = apvts.getRawParameterValue (ID::detectorLowCut);
    ignoreBelowParam = apvts.getRawParameterValue (ID::ignoreBelowHz);
    modelParam = apvts.getRawParameterValue (ID::model);
    slowAttackParam = apvts.getRawParameterValue (ID::slowAttack);
    jassert (bypassParam != nullptr && inputDb != nullptr && outputDb != nullptr);
}

juce::AudioProcessorValueTreeState::ParameterLayout SongsmithAnalogCompressorProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto v = [] (const char* id) { return ParameterID { id, parameterVersion }; };

    const auto dbText = [] (float value, int) { return String (value, 1) + " dB"; };
    const auto knobText = [] (float value, int) { return String (value, 1); };

    layout.add (std::make_unique<AudioParameterFloat> (
        v (ID::input), "Input", NormalisableRange<float> (inputMinDb, inputMaxDb, 0.01f), inputDefaultDb,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    layout.add (std::make_unique<AudioParameterFloat> (
        v (ID::output), "Output", NormalisableRange<float> (outputMinDb, outputMaxDb, 0.01f), outputDefaultDb,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    layout.add (std::make_unique<AudioParameterFloat> (
        v (ID::attack), "Attack", NormalisableRange<float> (knobMin, knobMax, 0.01f), attackDefault,
        AudioParameterFloatAttributes().withStringFromValueFunction (knobText)));

    layout.add (std::make_unique<AudioParameterFloat> (
        v (ID::release), "Release", NormalisableRange<float> (knobMin, knobMax, 0.01f), releaseDefault,
        AudioParameterFloatAttributes().withStringFromValueFunction (knobText)));

    layout.add (std::make_unique<AudioParameterChoice> (v (ID::ratio), "Ratio", ratioNames(), ratioDefault));
    layout.add (std::make_unique<AudioParameterBool> (v (ID::allButtons), "All Buttons", false));
    layout.add (std::make_unique<AudioParameterBool> (v (ID::grOff), "Gain Reduction Off", false));
    layout.add (std::make_unique<AudioParameterBool> (v (ID::bypass), "Bypass", false));

    // Added in state version 7 (songsmithstudio#16). audio-plugins#370 removed Auto Gain: the parameter stays so the ID and
    // every saved session are kept, but it does nothing, is not offered for automation, and is switched off on load.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::autoGain, 7 }, "Auto Gain (no longer used)", false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));

    // Added in state version 2.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::oversampling, 2 }, "Oversampling",
                                                        oversamplingNames(), oversamplingDefault));

    // Added in state version 3. Off by default, so older sessions sound exactly as they did.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::detectorLowCut, 3 }, "Ignore Below Steps",
                                                        lowCutNames(), lowCutDefault));

    // Added in state version 4 (ACOMP-11). Off by default, so older sessions keep their saved ratio.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::ratioTwoToOne, 4 }, "Ratio 2:1", false));

    // Added in state version 5 (ACOMP-16): the continuous Ignore Below cutoff. Off by default. Named "Ignore peaks below" since audio-plugins#370.
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ID::ignoreBelowHz, 5 }, "Ignore peaks below", ignoreBelowRange(), ignoreBelowDefaultHz,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float value, int) { return ignoreBelowText (value); })
            .withValueFromStringFunction ([] (const String& text)
                                          { const float hz = ignoreBelowFromText (text); return hz < 0.0f ? 0.0f : hz; })));

    // Added in state version 6 (ACOMP-10). The model defaults to index 0, the original Rev D Blackface, so older
    // sessions and presets (which have no model) sound exactly as they did. Slow Attack is Off by default.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::model, 6 }, "Model", modelNames(), modelDefault));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::slowAttack, 6 }, "Slow Attack", false));

    // Added in state version 9 (audio-plugins#401): the suite's final-stage Dither, Off by default, so older sessions sound exactly as they did.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::dither, 9 }, "Dither",
                                                        Songsmith::ConfigRow::ditherNames(), Songsmith::ConfigRow::defaultDither));

    return layout;
}

FET::Calibration::Settings SongsmithAnalogCompressorProcessor::getCalibrationSettings() const
{
    FET::Calibration::Settings s;
    s.ratioIndex = isGentleRatioOn() ? FET::Engine::gentleRatioIndex
                                     : juce::jlimit (0, FET::numRatios - 1, (int) ratioIndex->load());
    s.allButtons = isAllButtonsOn();
    s.attackKnob = attackKnob->load();
    s.releaseKnob = releaseKnob->load();
    // The slider's value (the window follows old six-step automation within a tenth of a second).
    s.ignoreBelowHz = ignoreBelowSnap (ignoreBelowParam->load());
    s.colour = colourEnabled;
    s.model = getModelIndex();
    s.slowAttack = isSlowAttackOn();
    return s;
}

float SongsmithAnalogCompressorProcessor::currentIgnoreBelowHz() noexcept
{
    const float legacy = lowCutParam->load();
    const float hz = ignoreBelowParam->load();

    if (detectorResync.exchange (false))
    {
        seenLegacy = legacy;
        seenIgnoreBelow = hz;
        legacyWins = false;
    }
    else
    {
        if (legacy != seenLegacy)   // old automation or an old preset moved the six-step choice
        {
            seenLegacy = legacy;
            legacyWins = true;
            legacySyncHz.store (ignoreBelowFromLegacyIndex ((int) legacy), std::memory_order_relaxed);
            legacySyncFromHz.store (seenIgnoreBelow, std::memory_order_relaxed);   // before any slider move in this block
            legacySyncPending.store (true, std::memory_order_release);
        }
        if (hz != seenIgnoreBelow)  // the new control moved (in the same block as the old one, the new one wins)
        {
            seenIgnoreBelow = hz;
            legacyWins = false;
        }
    }
    return legacyWins ? ignoreBelowFromLegacyIndex ((int) legacy) : ignoreBelowSnap (hz);
}

// Old automation moved the six-step choice, but the slider has moved since (the newest change wins): do not
// copy the old cutoff over it, and do not save it in its place.
bool SongsmithAnalogCompressorProcessor::legacySyncStillApplies() const noexcept
{
    return std::abs (ignoreBelowParam->load() - legacySyncFromHz.load (std::memory_order_relaxed)) < 0.5f;
}

// The window shows `ignoreBelowHz`. When the old six-step parameter was automated instead, copy its cutoff across
// so the slider follows; the audio thread has already used it, so nothing waits for this.
void SongsmithAnalogCompressorProcessor::syncIgnoreBelowFromLegacy()
{
    if (! legacySyncPending.exchange (false, std::memory_order_acquire) || ! legacySyncStillApplies())
        return;
    auto* p = apvts.getParameter (ID::ignoreBelowHz);
    const float hz = legacySyncHz.load (std::memory_order_relaxed);
    if (std::abs (ignoreBelowParam->load() - hz) < 0.5f)
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (hz));
    p->endChangeGesture();
}

//==============================================================================
bool SongsmithAnalogCompressorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;

    return out == layouts.getMainInputChannelSet();
}

SongsmithAnalogCompressorProcessor::~SongsmithAnalogCompressorProcessor()
{
    stopTimer();
}

void SongsmithAnalogCompressorProcessor::updateLatencyNow()
{
    const int latency = osLatency[(size_t) getOversamplingIndex()];
    if (getLatencySamples() != latency)
        setLatencySamples (latency);
}

void SongsmithAnalogCompressorProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    beforeAfter.prepare (sampleRate);
    baseRate = sampleRate;
    const int numCh = juce::jmax (1, getTotalNumOutputChannels());

    // All buffers are sized for one chunk now; processBlock splits host blocks into chunks,
    // so nothing allocates later whatever block size the host sends.
    using OS = juce::dsp::Oversampling<float>;
    for (size_t k = 1; k < oversamplers.size(); ++k)
    {
        if (oversamplers[k] == nullptr)
            oversamplers[k] = std::make_unique<OS> ((size_t) FET::Engine::maxChannels, k, OS::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[k]->initProcessing ((size_t) chunkSize);
        oversamplers[k]->reset();
        osLatency[k] = juce::roundToInt (oversamplers[k]->getLatencyInSamples());
    }

    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, numCh), std::memory_order_relaxed);
    outputMeter.resetLatch (sampleRate);   // a new session or layout starts without a warning
    calibrationCapture.prepare (sampleRate, numCh);
    gains.assign ((size_t) chunkSize * 4, 1.0f);
    dry.setSize (numCh, chunkSize, false, true, true);
    dryRing.setSize (numCh, juce::jmax (osLatency[1], osLatency[2]) + 1, false, true, true);
    dryRing.clear();
    dryRingPos = 0;

    inputGain.reset (sampleRate, gainSmoothingSeconds);
    bypassMix.reset (sampleRate, bypassFadeSeconds);
    pathFade.reset (sampleRate, pathFadeSeconds);
    inputGain.setCurrentAndTargetValue (dbToGain (inputDb->load()));
    outputGain.setCurrentAndTargetValue (dbToGain (outputDb->load()));
    bypassMix.setCurrentAndTargetValue (bypassParam->get() ? 1.0f : 0.0f);
    pathFade.setCurrentAndTargetValue (1.0f);

    switchPath (getOversamplingIndex());
    engine.reset();
    dither.reset();

    updateLatencyNow();
    startTimerHz (10);
}

void SongsmithAnalogCompressorProcessor::switchPath (int index) noexcept
{
    const double rate = baseRate * (1 << index);
    engine.prepare (rate);          // no allocation: times are in seconds, coefficients re-derive
    outputStage.prepare (rate);
    const float current = outputGain.getCurrentValue();
    outputGain.reset (rate, gainSmoothingSeconds);
    outputGain.setCurrentAndTargetValue (current);
    const float factor = fetFactor.getTargetValue();
    fetFactor.reset (rate, gainSmoothingSeconds);
    fetFactor.setCurrentAndTargetValue (factor);
    if (index > 0)
        oversamplers[(size_t) index]->reset();
    dryRing.clear();
    dryRingPos = 0;
    osActive = index;
}

void SongsmithAnalogCompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto loadScope = loadMeter.measure (buffer.getNumSamples(), getSampleRate());
    juce::ScopedNoDenormals noDenormals;
    const Songsmith::Loudness::BeforeAfterMeter::Scope loudnessScope (beforeAfter, buffer, getTotalNumInputChannels(), getPlayHead());   // Before on entry, After on every way out

    const int numCh = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels(), FET::Engine::maxChannels);
    const int n = buffer.getNumSamples();

    for (int c = numCh; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);

    if (n == 0 || numCh == 0)
        return;

    {
        // Set Levels: copy what arrives (before any Input drive) while the editor is listening.
        const float* in[FET::Engine::maxChannels] = {};
        for (int c = 0; c < numCh; ++c)
            in[c] = buffer.getReadPointer (c);
        calibrationCapture.push (in, numCh, n);
    }

    inputGain.setTargetValue (dbToGain (inputDb->load()));
    outputGain.setTargetValue (dbToGain (outputDb->load()));
    bypassMix.setTargetValue (bypassParam->get() ? 1.0f : 0.0f);

    // The Songsmith 2:1 switch takes over from the four hardware ratios while it is on.
    engine.setRatioIndex (isGentleRatioOn() ? FET::Engine::gentleRatioIndex
                                            : juce::jlimit (0, FET::numRatios - 1, (int) ratioIndex->load()));
    engine.setAttackKnob (attackKnob->load());
    engine.setReleaseKnob (releaseKnob->load());
    engine.setGainReductionEnabled (grOffParam->load() < 0.5f);
    engine.setAllButtons (isAllButtonsOn());
    engine.setVoicing (getModelIndex(), isSlowAttackOn());   // the model's threshold, knee and timing
    engine.setDetectorLowCutHz (currentIgnoreBelowHz());   // detector only; the audio path is never filtered
    // The model's harmonic colour. The factor is smoothed, so switching model during playback does not click.
    fetFactor.setTargetValue ((isAllButtonsOn() ? FET::FetCell::allButtonsFactor : 1.0f) * FET::voicingFor (getModelIndex()).colourScale);
    dither.setDepth ((Songsmith::Dither::Depth) juce::jlimit (0, 2, juce::roundToInt (ditherParam->load (std::memory_order_relaxed))));

    for (int pos = 0; pos < n; pos += chunkSize)
    {
        const int num = juce::jmin (chunkSize, n - pos);
        float* ch[FET::Engine::maxChannels] = {};
        for (int c = 0; c < numCh; ++c)
            ch[c] = buffer.getWritePointer (c, pos);
        processChunk (ch, numCh, num);
    }

    // Output level for the meter (after bypass, so the +4/+8 modes show what leaves the plugin).
    float ms = 0.0f, blockPeak = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float rms = buffer.getRMSLevel (c, 0, n);
        ms = juce::jmax (ms, rms * rms);
        const float channelPeak = buffer.getMagnitude (c, 0, n);   // SUI-23: peak of what leaves the plugin
        blockPeak = juce::jmax (blockPeak, channelPeak);
        outputMeter.pushChannel (c, channelPeak);
    }
    outputMeter.push (blockPeak);
    outputMeter.channels.store (juce::jlimit (1, (int) Songsmith::UI::OutputMeterState::maxChannels, getTotalNumOutputChannels()), std::memory_order_relaxed);
    outputMeter.updateClipLatch (blockPeak, n);
    float prevMs = outputMs.load (std::memory_order_relaxed);
    while (ms > prevMs && ! outputMs.compare_exchange_weak (prevMs, ms, std::memory_order_relaxed)) {}
}

void SongsmithAnalogCompressorProcessor::processChunk (float* const* ch, int numCh, int num) noexcept
{
    // Oversampling change: fade out, switch once silent, fade back in (no clicks, no alloc).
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

    // Dry signal for the bypass fade, delayed by the path latency so both line up.
    const int latency = osLatency[(size_t) osActive];
    for (int c = 0; c < numCh; ++c)
    {
        auto* d = dry.getWritePointer (c);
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


    // Input drive at the base rate (linear, so it commutes with the oversampler).
    if (inputGain.isSmoothing() || inputGain.getTargetValue() != 1.0f)
        for (int i = 0; i < num; ++i)
        {
            const float g = inputGain.getNextValue();
            for (int c = 0; c < numCh; ++c)
                ch[c][i] *= g;
        }

    if (osActive == 0)
    {
        runCore (ch, numCh, num);
    }
    else
    {
        auto& os = *oversamplers[(size_t) osActive];
        juce::dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) num);
        auto up = os.processSamplesUp (block);
        float* upCh[FET::Engine::maxChannels] = {};
        for (int c = 0; c < numCh; ++c)
            upCh[c] = up.getChannelPointer ((size_t) c);
        runCore (upCh, numCh, (int) up.getNumSamples());
        os.processSamplesDown (block);
    }

    if (pathFade.isSmoothing() || pathFade.getTargetValue() < 1.0f)
        for (int i = 0; i < num; ++i)
        {
            const float g = pathFade.getNextValue();
            for (int c = 0; c < numCh; ++c)
                ch[c][i] *= g;
        }

    dither.process (ch, numCh, num);   // audio-plugins#401: last, at the host's rate, before the Bypass mix

    // Bypass. The engine has run either way (ACOMP-18), so un-bypassing continues from the gain
    // reduction the current audio implies instead of a value frozen when bypass engaged, as in
    // Songsmith EQ and Songsmith Maximiser. Fully bypassed: the delayed dry signal, bit-exact.
    if (! bypassMix.isSmoothing() && bypassMix.getTargetValue() >= 1.0f)
    {
        for (int c = 0; c < numCh; ++c)
            juce::FloatVectorOperations::copy (ch[c], dry.getReadPointer (c), num);
    }
    else if (bypassMix.isSmoothing() || bypassMix.getTargetValue() > 0.0f)
        for (int i = 0; i < num; ++i)
        {
            const float m = bypassMix.getNextValue();
            for (int c = 0; c < numCh; ++c)
                ch[c][i] = ch[c][i] * (1.0f - m) + dry.getSample (c, i) * m;
        }
}

// Engine (gain cell + feedback detector), FET colour, Output trim, Class A output stage:
// the hardware order (UG p. 7 Fig. 1), at the running (possibly oversampled) rate.
void SongsmithAnalogCompressorProcessor::runCore (float* const* ch, int numCh, int num) noexcept
{
    engine.process (ch, numCh, num, gains.data());

    const bool colour = colourEnabled;
    const bool trim = outputGain.isSmoothing() || outputGain.getTargetValue() != 1.0f;

    if (! colour && ! trim)
        return;   // clean engine at unity: bit-exact below the threshold

    for (int i = 0; i < num; ++i)
    {
        const float g = trim ? outputGain.getNextValue() : 1.0f;
        const float factor = fetFactor.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            float y = ch[c][i];
            if (colour)
                y = FET::FetCell::process (y, gains[(size_t) i], factor);
            y *= g;   // the Output control drives the output amplifier (UG p. 7)
            if (colour)
                y = outputStage.processSample (c, y);
            ch[c][i] = y;
        }
    }
}

void SongsmithAnalogCompressorProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    currentProgram = index;
    presets.loadFactory (index);
}

const juce::String SongsmithAnalogCompressorProcessor::getProgramName (int index)
{
    const auto& list = FET::Presets::factory();
    return index >= 0 && index < (int) list.size() ? juce::String (list[(size_t) index].name) : juce::String();
}

//==============================================================================
juce::AudioProcessorEditor* SongsmithAnalogCompressorProcessor::createEditor()
{
    return new SongsmithAnalogCompressorEditor (*this);
}

void SongsmithAnalogCompressorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty (versionId, stateVersion, nullptr);

    // Old automation moved the six-step choice but the slider has not caught up yet: save what is playing.
    if (legacySyncPending.load (std::memory_order_acquire) && legacySyncStillApplies())
    {
        auto child = state.getChildWithProperty ("id", ID::ignoreBelowHz);
        if (child.isValid())
            child.setProperty ("value", legacySyncHz.load (std::memory_order_relaxed), nullptr);
    }

    juce::ValueTree ui (uiId);
    ui.setProperty ("uiScale", uiScale.load(), nullptr);
    if (editorWidth.load() > 0)
        ui.setProperty ("editorWidth", editorWidth.load(), nullptr);
    ui.setProperty ("meterMode", meterMode.load(), nullptr);
    ui.setProperty ("preset", presets.currentName, nullptr);
    ui.setProperty ("presetHint", presets.currentHint, nullptr);
    state.appendChild (ui, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SongsmithAnalogCompressorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            restoreFromValueTree (juce::ValueTree::fromXml (*xml));
}

void SongsmithAnalogCompressorProcessor::restoreFromValueTree (const juce::ValueTree& saved)
{
    // Rebuild a complete parameter tree: saved values where present, defaults otherwise
    // (APVTS would otherwise leave missing parameters at their *current* values). Newer
    // versions can migrate here, keyed on saved.getProperty (versionId).
    juce::ValueTree fresh (apvts.state.getType());

    for (auto* p : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr)
            continue;

        float value = rp->convertFrom0to1 (rp->getDefaultValue());
        const auto child = saved.getChildWithProperty ("id", rp->paramID);

        if (child.isValid() && child.hasProperty ("value"))
            value = rp->getNormalisableRange().snapToLegalValue ((float) child.getProperty ("value"));

        // Migration to state version 5 (ACOMP-16): older sessions have no `ignoreBelowHz`, only the six-step
        // `detectorLowCut`. Its choice index means exactly one cutoff (Off, 60, 80, 100, 150, 200 Hz).
        if (rp->paramID == ID::ignoreBelowHz && (int) saved.getProperty (versionId, 1) < 5)
        {
            const auto legacy = saved.getChildWithProperty ("id", ID::detectorLowCut);
            value = ignoreBelowFromLegacyIndex (legacy.isValid() ? juce::roundToInt ((float) legacy.getProperty ("value", 0.0f)) : lowCutDefault);
        }

        // State version 8 (audio-plugins#370): Auto Gain was removed. A session saved with it on loads with it off, so no
        // hidden automatic gain is left; the parameter does nothing either way.
        if (rp->paramID == ID::autoGain)
            value = 0.0f;

        fresh.appendChild (juce::ValueTree ("PARAM", { { "id", rp->paramID }, { "value", value } }), nullptr);
    }

    apvts.replaceState (fresh);
    legacySyncPending.store (false);
    detectorResync.store (true);   // the loaded values are the baseline, not a change by old automation
    history.clear();   // a loaded session starts with a clean Undo history

    const auto ui = saved.getChildWithName (uiId);
    uiScale.store (FET::snapUiScale ((float) ui.getProperty ("uiScale", 1.0f)));
    // Sessions saved before drag-resizing have no width: they reopen at their saved interface size.
    editorWidth.store (ui.hasProperty ("editorWidth") ? FET::constrainEditorWidth ((int) ui.getProperty ("editorWidth"))
                                                      : 0);
    meterMode.store (juce::jlimit (0, 2, (int) ui.getProperty ("meterMode", 0)));
    presets.currentName = ui.getProperty ("preset", juce::String()).toString();
    presets.currentHint = ui.getProperty ("presetHint", juce::String()).toString();
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SongsmithAnalogCompressorProcessor();
}
