#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include "OptParams.h"
#include "OptPresets.h"
#include "OpticalEngine.h"
#include "../../shared/Source/SongsmithDiagnostics.h"
#include "../../shared/Source/SongsmithBeforeAfter.h"
#include "../../shared/Source/SongsmithHeader.h"
#include "../../shared/Source/SongsmithDither.h"
#include "../../shared/Source/SongsmithLevelCapture.h"
#include "../../shared/Source/SongsmithOutputMeter.h"
#include "../../shared/Source/SongsmithOutputStage.h"

class SongsmithOpticalLevellerProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    // Saved-state format. 1 = Peak Reduction, Gain, Compress or Limit, Bypass, and the editor's width, meter and preset name.
    // 2 = adds Oversampling (a session saved as 1 loads with Off, as it always sounded).
    // Bump it when the meaning of saved data changes, and migrate in restoreFromValueTree().
    static constexpr int stateVersion = 7;   // 7: Limit Response (audio-plugins#421); a session saved before opens flat, as it sounded; 6: the LA-2A side chain (audio-plugins#409), stored as the "sideChainVoicing" property; a session saved before keeps the feed-forward side chain, as it sounded; 5: Dither (audio-plugins#386); a session saved before opens with Dither off, as it sounded; 4: the model (songsmithstudio#22); a session saved before opens as Silver, as it sounded; 3: Output Trim and Auto Gain (songsmithstudio#16); a session saved before them opens at 0 dB with Auto Gain off, as it sounded

    SongsmithOpticalLevellerProcessor();
    ~SongsmithOpticalLevellerProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    // Latency of an Oversampling setting (0 = Off, 1 = 2x, 2 = 4x), in samples, valid after prepareToPlay.
    int getOversamplingLatency (int index) const noexcept { return osLatency[(size_t) juce::jlimit (0, 2, index)]; }
    int getActiveOversamplingIndex() const noexcept { return osActive; }
    int getOversamplingIndex() const noexcept { return juce::jlimit (0, 2, (int) oversamplingRaw->load()); }   // the setting
    void reset() override { engine.reset(); }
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
    int getNumPrograms() override { return (int) Opt::Presets::factory().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    Opt::Presets presets { apvts };

    // Undo and Redo for what the musician changes in the window (never host automation). Message thread only.
    Songsmith::UI::Header::ParameterHistory history { *this };

    // The engine settings as the parameters now stand (read lock-free).
    SongsmithOptical::Params getEngineParams() const noexcept;

    // For the meter: the deepest gain reduction (dB, positive) and the loudest block RMS (dBFS, loudest channel) since the last call.
    float takeGainReductionDb() noexcept { return gainReductionDb.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputRmsDb() noexcept
    {
        const float ms = outputMs.exchange (0.0f, std::memory_order_relaxed);
        return ms > 1.0e-15f ? 10.0f * std::log10 (ms) : -150.0f;
    }

    // Editor state saved with the session (not automatable): window width and meter mode.
    std::atomic<int> editorWidth { Opt::EditorLayout::defaultWidth };
    std::atomic<int> meterMode { 0 };   // 0 = Gain Reduction, 1 = Output

    // SUI-23: what leaves the plugin, per channel, for the far-right Output meter (lock-free, read by the editor).
    Songsmith::UI::OutputMeterState outputMeter;

    // Optional timing of processBlock for the editor's Processing Load readout (off unless the editor switches it on).
    Songsmith::Diagnostics::LoadMeter loadMeter;

    // songsmithstudio#7: the Before and After loudness shown in the footer. Fed by one scope at the top of processBlock.
    Songsmith::Loudness::BeforeAfterMeter beforeAfter;

    // Set Levels: the audio thread only copies the incoming sound into this; the editor analyses it afterwards.
    Songsmith::LevelCapture levelCapture;

    juce::ValueTree createState();
    void restoreFromValueTree (const juce::ValueTree& saved);

    static constexpr double bypassFadeSeconds = 0.02;
    // For the editor: the correction Auto Gain is applying right now, in dB (0 when off).
    float getAutoGainAppliedDb() const noexcept { return outputStage.getAutoGainAppliedDb(); }
    float getLimitResponse() const noexcept { return limitResponseRaw->load (std::memory_order_relaxed) * 0.01f; }   // audio-plugins#421: 0 (flat) to 1
    bool isAutoGainOn() const noexcept { return autoGainRaw->load (std::memory_order_relaxed) > 0.5f; }

    static inline const juce::Identifier versionId { "stateVersion" }, uiId { "UI" };

    // audio-plugins#409: true runs the Silver and Grey models with the LA-2A's own side chain (see docs/engine.md). New
    // instances use it; a session saved before version 6 loads with it off and sounds exactly as it did. Saved as the
    // state property "sideChainVoicing" ("circuit" or "classic"). Not an automatable parameter, and no control on screen.
    std::atomic<bool> circuitSideChain { true };
    static inline const juce::Identifier voicingId { "sideChainVoicing" };

private:
    juce::AudioParameterBool* bypassParam = nullptr;
    std::atomic<float>* peakReductionRaw = nullptr;
    std::atomic<float>* gainRaw = nullptr;
    std::atomic<float>* modeRaw = nullptr;
    std::atomic<float>* modelRaw = nullptr;
    std::atomic<float>* oversamplingRaw = nullptr;
    std::atomic<float>* outputTrimRaw = nullptr;
    std::atomic<float>* autoGainRaw = nullptr;
    std::atomic<float>* ditherRaw = nullptr;
    std::atomic<float>* limitResponseRaw = nullptr;   // audio-plugins#421
    Songsmith::Dither dither;   // audio-plugins#386: the suite's final-stage dither, after Output Trim and before Bypass
    Songsmith::OutputStage outputStage;   // Auto Gain, then Output Trim, after the leveller and before Bypass (songsmithstudio#16)

    // Oversampling: the engine runs at 2x or 4x the host rate. Half-band polyphase IIR stages, with whole-sample latency.
    void switchPath (int index) noexcept;
    void updateLatencyNow();
    void timerCallback() override { updateLatencyNow(); }
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;   // [1] = 2x, [2] = 4x
    std::array<int, 3> osLatency { 0, 0, 0 };
    int osActive = 0;
    double baseRate = 44100.0;
    juce::AudioBuffer<float> dryRing;   // the dry signal delayed by the latency, for Bypass
    int dryRingPos = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> pathFade { 1.0f };   // fades out and back in around a switch
    static constexpr double pathFadeSeconds = 0.01;

    SongsmithOptical::Engine engine;
    int currentProgram = 0;

    std::atomic<float> gainReductionDb { 0.0f }, outputMs { 0.0f };

    // Bypass: a short linear cross-fade between the processed and the dry signal (delayed by the Oversampling latency).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassMix { 0.0f };   // 1 = fully bypassed
    juce::AudioBuffer<float> dryBuffer;

    static void pushMax (std::atomic<float>& meter, float value) noexcept
    {
        float prev = meter.load (std::memory_order_relaxed);
        while (value > prev && ! meter.compare_exchange_weak (prev, value, std::memory_order_relaxed)) {}
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithOpticalLevellerProcessor)
};
