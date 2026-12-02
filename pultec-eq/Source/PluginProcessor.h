#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PeqParams.h"
#include "PeqPresets.h"
#include "PassiveEngine.h"
#include "../../shared/Source/SongsmithDiagnostics.h"
#include "../../shared/Source/SongsmithBeforeAfter.h"
#include "../../shared/Source/SongsmithHeader.h"
#include "../../shared/Source/SongsmithOutputMeter.h"
#include "../../shared/Source/SongsmithOutputStage.h"
#include "../../shared/Source/SongsmithDither.h"
#include "../../shared/Source/SongsmithConfigRow.h"

class SongsmithPassiveEQProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    // Saved-state format. 1 = the three frequency switches, the four amounts, the bandwidth, Bypass, and the editor's
    // width and preset name. Bump it when the meaning of saved data changes, and migrate in restoreFromValueTree().
    static constexpr int stateVersion = 9;   // 2: PEQ-04 added the EQ Mode and its controls (older sessions load as Tone Shaper)
                                              // 4: songsmithstudio#16 added Output Trim and Auto Gain (older sessions load at 0 dB with Auto Gain off)
                                              // 3: PEQ-05 added 150 and 500 Hz High-Pass and 3 kHz Low-Pass steps (version 2 filter positions are remapped)
                                              // 5: audio-plugins#376 added Oversampling (older sessions load with it Off, as they always sounded)
                                              // 6: audio-plugins#397 moved the switches to the original units' positions
                                              // 7: audio-plugins#401 added Dither (older sessions load with it Off, as they sounded)
                                              // 8: PEQ-07 (audio-plugins#408): the Tone Shaper voicing. New sessions use the EQP-1A circuit;
                                              //    sessions saved at version 7 or earlier load with the classic curves, as they sounded
                                              // 9: PEQ-08 (audio-plugins#416): the Frequency Filter voicing. New sessions use the HLF-3C's own 18 dB per octave shape;
                                              //    sessions saved at version 8 or earlier load with the 12 dB per octave filters, as they sounded

    SongsmithPassiveEQProcessor();
    ~SongsmithPassiveEQProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // The host's program list is the factory starting points.
    int getNumPrograms() override { return (int) Peq::Presets::factory().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    Peq::Presets presets { apvts };

    // Undo and Redo for what the musician changes in the window (never host automation). Message thread only.
    Songsmith::UI::Header::ParameterHistory history { *this };

    // The engine settings as the parameters now stand (read lock-free).
    SongsmithPassive::Params getEngineParams() const noexcept;

    // Editor state saved with the session (not automatable): window width.
    std::atomic<int> editorWidth { Peq::EditorLayout::defaultWidth };

    // PEQ-07: true = the Tone Shaper is the EQP-1A circuit (every new instance); false = the classic curves (sessions saved
    // before state version 8). Saved with the session; not a host parameter, and presets never change it.
    std::atomic<bool> circuitToneShaper { true };
    // PEQ-08: true = the Frequency Filter has the HLF-3C's third-order (18 dB per octave) shape (every new instance); false = the classic 12 dB per octave filters
    // (sessions saved before). Stored in the saved state as a property, like the Tone Shaper voicing: not a parameter, no control on screen.
    std::atomic<bool> circuitFilter { true };

    // The output level for the editor's stereo meter: each channel's peak after all the processing and Bypass, read once by the
    // editor (the same shared meter as Songsmith EQ and Songsmith Compressor). Written lock-free from the audio thread.
    Songsmith::UI::OutputMeterState outputMeter;

    // Optional timing of processBlock for the editor's Processing Load readout (off unless the editor switches it on).
    Songsmith::Diagnostics::LoadMeter loadMeter;

    // songsmithstudio#7: the Before and After loudness shown in the footer. Fed by one scope at the top of processBlock.
    Songsmith::Loudness::BeforeAfterMeter beforeAfter;

    juce::ValueTree createState();
    void restoreFromValueTree (const juce::ValueTree& saved);

    // For the editor: the correction Auto Gain is applying right now, in dB (0 when off).
    float getAutoGainAppliedDb() const noexcept { return outputStage.getAutoGainAppliedDb(); }
    bool isAutoGainOn() const noexcept { return autoGainRaw->load (std::memory_order_relaxed) > 0.5f; }

    // audio-plugins#376: latency of an Oversampling setting (0 = Off, 1 = 2x, 2 = 4x), in samples, valid after prepareToPlay.
    int getOversamplingLatency (int index) const noexcept { return osLatency[(size_t) juce::jlimit (0, 2, index)]; }
    int getActiveOversamplingIndex() const noexcept { return osActive; }
    int getOversamplingIndex() const noexcept { return juce::jlimit (0, 2, juce::roundToInt (oversamplingRaw->load (std::memory_order_relaxed))); }   // the setting

    static constexpr double bypassFadeSeconds = 0.02;
    static inline const juce::Identifier versionId { "stateVersion" }, uiId { "UI" }, voicingId { "toneShaperVoicing" }, filterVoicingId { "frequencyFilterVoicing" };

private:
    juce::AudioParameterBool* bypassParam = nullptr;
    std::atomic<float>* lowFrequencyRaw = nullptr;
    std::atomic<float>* lowBoostRaw = nullptr;
    std::atomic<float>* lowCutRaw = nullptr;
    std::atomic<float>* highBoostFrequencyRaw = nullptr;
    std::atomic<float>* highBoostRaw = nullptr;
    std::atomic<float>* highBandwidthRaw = nullptr;
    std::atomic<float>* highCutFrequencyRaw = nullptr;
    std::atomic<float>* highCutRaw = nullptr;
    std::atomic<float>* modeRaw = nullptr;
    std::atomic<float>* midLowFrequencyRaw = nullptr;
    std::atomic<float>* midLowBoostRaw = nullptr;
    std::atomic<float>* midDipFrequencyRaw = nullptr;
    std::atomic<float>* midDipRaw = nullptr;
    std::atomic<float>* midHighFrequencyRaw = nullptr;
    std::atomic<float>* midHighBoostRaw = nullptr;
    std::atomic<float>* highPassRaw = nullptr;
    std::atomic<float>* lowPassRaw = nullptr;
    std::atomic<float>* outputTrimRaw = nullptr;
    std::atomic<float>* autoGainRaw = nullptr;
    std::atomic<float>* oversamplingRaw = nullptr;
    Songsmith::OutputStage outputStage;   // Auto Gain, then Output Trim, after the equaliser (songsmithstudio#16)

    SongsmithPassive::Engine engine;
    int currentProgram = 0;

    // audio-plugins#376: Oversampling. The equaliser runs at 2x or 4x the host rate, through half-band polyphase IIR stages
    // with whole-sample latency, so boosts and cuts near the top of the range keep their shape.
    void switchPath (int index) noexcept;
    void updateLatencyNow();
    void timerCallback() override { updateLatencyNow(); }
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;   // [1] = 2x, [2] = 4x
    std::array<int, 3> osLatency { 0, 0, 0 };
    int osActive = 0;
    double baseRate = 44100.0;
    juce::AudioBuffer<float> dryRing;   // the dry signal delayed by the latency, for Bypass
    std::atomic<float>* ditherRaw = nullptr;   // audio-plugins#401
    Songsmith::Dither dither;                  // audio-plugins#401: last, at the host's rate, before Bypass (the dry sound is never dithered)
    int dryRingPos = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> pathFade { 1.0f };   // fades out and back in around a switch
    static constexpr double pathFadeSeconds = 0.01;

    // Bypass: a short linear cross-fade between the processed and the dry signal (delayed by the Oversampling latency).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassMix { 0.0f };   // 1 = fully bypassed
    juce::AudioBuffer<float> dryBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithPassiveEQProcessor)
};
