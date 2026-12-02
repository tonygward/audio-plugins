#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "BusParams.h"
#include "BusPresets.h"
#include "BusEngine.h"
#include "../../shared/Source/SongsmithDiagnostics.h"
#include "../../shared/Source/SongsmithBeforeAfter.h"
#include "../../shared/Source/SongsmithHeader.h"
#include "../../shared/Source/SongsmithOutputMeter.h"
#include "../../shared/Source/SongsmithOutputStage.h"
#include "../../shared/Source/SongsmithDither.h"
#include "../../shared/Source/SongsmithLevelCapture.h"
#include "BusCalibration.h"

class SongsmithBusCompressorProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    // Saved-state format. 1 = Threshold, Ratio, Attack, Release, Make-up Gain, Bypass, and the editor's width and preset name.
    // Bump it when the meaning of saved data changes, and migrate in restoreFromValueTree().
    // 2 = adds Output Trim and Auto Gain (songsmithstudio#16): a session saved before them opens at 0 dB with Auto Gain off, as it sounded.
    // 3 = adds Dither and Oversampling (audio-plugins#393): a session saved before them opens with both Off, as it sounded.
    // 4 = Auto release as the console's two-stage network (audio-plugins#410), stored as the "autoReleaseVoicing" property: a session saved before keeps
    //     the earlier Auto release it was mixed with.
    static constexpr int stateVersion = 4;

    SongsmithBusCompressorProcessor();
    ~SongsmithBusCompressorProcessor() override;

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
    int getNumPrograms() override { return (int) BusComp::Presets::factory().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    BusComp::Presets presets { apvts };

    // Undo and Redo for what the musician changes in the window (never host automation). Message thread only.
    Songsmith::UI::Header::ParameterHistory history { *this };

    // The engine settings as the parameters now stand (read lock-free).
    SongsmithBus::Params getEngineParams() const noexcept;

    // For the meter: the deepest gain reduction (dB, positive) since the last call.
    // For the editor: the correction Auto Gain is applying right now, in dB (0 when off).
    float getAutoGainAppliedDb() const noexcept { return outputStage.getAutoGainAppliedDb(); }
    bool isAutoGainOn() const noexcept { return autoGainRaw->load (std::memory_order_relaxed) > 0.5f; }

    float takeGainReductionDb() noexcept { return gainReductionDb.exchange (0.0f, std::memory_order_relaxed); }

    // Editor state saved with the session (not automatable): window width.
    std::atomic<int> editorWidth { BusComp::EditorLayout::defaultWidth };

    // SUI-23: what leaves the plugin, per channel, for the far-right Output meter (lock-free, read by the editor).
    Songsmith::UI::OutputMeterState outputMeter;
    Songsmith::UI::OutputMeterState inputMeter;   // songsmithstudio#10: what arrives, per channel, before the compressor

    // Optional timing of processBlock for the editor's Processing Load readout (off unless the editor switches it on).
    Songsmith::Diagnostics::LoadMeter loadMeter;

    // songsmithstudio#7: the Before and After loudness shown in the footer. Fed by one scope at the top of processBlock.
    Songsmith::Loudness::BeforeAfterMeter beforeAfter;

    // audio-plugins#393: Set Levels listens to the dry input (a plain copy on the audio thread), and remembers the musician's target
    // average gain reduction with the session (positive dB; 2 dB by default). Not automatable.
    Songsmith::LevelCapture levelCapture;
    std::atomic<float> setLevelsTargetDb { BusComp::Calibration::defaultTargetDb };

    // audio-plugins#393: latency of an Oversampling setting (0 = Off, 1 = 2x, 2 = 4x), in samples, valid after prepareToPlay.
    int getOversamplingLatency (int index) const noexcept { return osLatency[(size_t) juce::jlimit (0, 2, index)]; }
    int getActiveOversamplingIndex() const noexcept { return osActive; }
    int getOversamplingIndex() const noexcept { return juce::jlimit (0, 2, juce::roundToInt (oversamplingRaw->load (std::memory_order_relaxed))); }   // the setting

    // audio-plugins#410: true = Auto release follows the console's time constants network (every new instance); false = the earlier Auto law (sessions saved
    // before). Saved as a property, not a parameter: no control on screen.
    std::atomic<bool> circuitAutoRelease { true };

    juce::ValueTree createState();
    void restoreFromValueTree (const juce::ValueTree& saved);

    static constexpr double bypassFadeSeconds = 0.02;
    static inline const juce::Identifier versionId { "stateVersion" }, uiId { "UI" }, autoVoicingId { "autoReleaseVoicing" };

private:
    juce::AudioParameterBool* bypassParam = nullptr;
    std::atomic<float>* thresholdRaw = nullptr;
    std::atomic<float>* ratioRaw = nullptr;
    std::atomic<float>* attackRaw = nullptr;
    std::atomic<float>* releaseRaw = nullptr;
    std::atomic<float>* makeupRaw = nullptr;
    std::atomic<float>* outputTrimRaw = nullptr;
    std::atomic<float>* autoGainRaw = nullptr;
    std::atomic<float>* ditherRaw = nullptr;
    std::atomic<float>* oversamplingRaw = nullptr;
    Songsmith::Dither dither;   // audio-plugins#393: the suite's final-stage dither, after Output Trim and before Bypass
    Songsmith::OutputStage outputStage;   // Auto Gain, then Output Trim, after the compressor and before Bypass (songsmithstudio#16)

    SongsmithBus::Engine engine;
    int currentProgram = 0;

    std::atomic<float> gainReductionDb { 0.0f };

    // audio-plugins#393: Oversampling. The compressor runs at 2x or 4x the host rate, through half-band polyphase IIR stages
    // with whole-sample latency, so its fast gain changes create less aliasing.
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

    // Bypass: a short linear cross-fade between the processed and the dry signal (delayed by the Oversampling latency).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassMix { 0.0f };   // 1 = fully bypassed
    juce::AudioBuffer<float> dryBuffer;

    static void pushMax (std::atomic<float>& meter, float value) noexcept
    {
        float prev = meter.load (std::memory_order_relaxed);
        while (value > prev && ! meter.compare_exchange_weak (prev, value, std::memory_order_relaxed)) {}
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithBusCompressorProcessor)
};
