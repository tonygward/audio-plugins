#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>

// audio-plugins#401: the suite's Oversampling path, shared so every plugin that offers Oversampling switches the same way.
// It follows the Bus Compressor's (audio-plugins#393), which follows the Passive EQ's and the Optical Leveller's:
//
//   - Off, 2x or 4x: JUCE half-band polyphase IIR stages, made in prepare() (never on the audio thread) and kept ready.
//   - A change of setting fades the processed sound out over 10 ms, switches once it is silent (the engine is prepared at the
//     new rate and the oversampler reset) and fades back in. No clicks, nothing allocated on the audio thread.
//   - The dry signal handed back for Bypass is delayed by the path's latency, so the Bypass cross-fade lines up.
//   - The latency of each setting is known after prepare(); the plugin reports it to the host (from the message thread).
//
// Off runs the engine directly on the host's samples, exactly as a plugin without this path would.
namespace Songsmith
{
    class OversamplingPath
    {
    public:
        static constexpr int maxChannels = 2;
        static constexpr int numSettings = 3;   // 0 = Off, 1 = 2x, 2 = 4x
        static constexpr double fadeSeconds = 0.01;

        // Allocates. maxBlock is the largest number of host samples process() is given at once.
        void prepare (double sampleRate, int maxBlock)
        {
            using OS = juce::dsp::Oversampling<float>;
            hostRate = sampleRate;
            for (size_t k = 1; k < (size_t) numSettings; ++k)
            {
                if (oversamplers[k] == nullptr)
                    oversamplers[k] = std::make_unique<OS> ((size_t) maxChannels, k, OS::filterHalfBandPolyphaseIIR, true, true);
                oversamplers[k]->initProcessing ((size_t) juce::jmax (1, maxBlock));
                oversamplers[k]->reset();
                latency[k] = juce::roundToInt (oversamplers[k]->getLatencyInSamples());
            }
            ring.setSize (maxChannels, juce::jmax (latency[1], latency[2]) + 1, false, true, false);
            ring.clear();
            ringPos = 0;
            fade.reset (sampleRate, fadeSeconds);
            fade.setCurrentAndTargetValue (1.0f);
            active = -1;   // the first process() prepares the engine for the setting in use
        }

        void reset() noexcept
        {
            for (size_t k = 1; k < (size_t) numSettings; ++k)
                if (oversamplers[k] != nullptr)
                    oversamplers[k]->reset();
            ring.clear();
            ringPos = 0;
        }

        static int clampSetting (int index) noexcept       { return juce::jlimit (0, numSettings - 1, index); }
        int latencyFor (int index) const noexcept          { return latency[(size_t) clampSetting (index)]; }
        int getActive() const noexcept                     { return juce::jmax (0, active); }
        double rateFor (int index) const noexcept          { return hostRate * (double) (1 << clampSetting (index)); }

        // One chunk of num host samples (num <= maxBlock), in place.
        //   want:    the Oversampling setting asked for (0, 1 or 2).
        //   dryOut:  receives the input, delayed by the active latency (for Bypass); may be nullptr.
        //   prepareEngine (double rate): called when the path switches (and on first use), to prepare the engine at that rate.
        //   run (float* const* channels, int numChannels, int numSamples): processes at the running rate.
        template <typename PrepareEngine, typename Run>
        void process (float* const* ch, int numCh, int num, int want, float* const* dryOut, PrepareEngine&& prepareEngine, Run&& run)
        {
            numCh = juce::jmin (numCh, maxChannels);
            want = clampSetting (want);

            if (active < 0)
            {
                switchTo (want, prepareEngine);
            }
            else if (want != active)
            {
                if (! fade.isSmoothing() && fade.getCurrentValue() <= 0.0f)
                {
                    switchTo (want, prepareEngine);
                    fade.setTargetValue (1.0f);
                }
                else
                {
                    fade.setTargetValue (0.0f);
                }
            }

            const int delay = latency[(size_t) active];
            if (dryOut != nullptr)
            {
                for (int c = 0; c < numCh; ++c)
                {
                    if (delay == 0)
                    {
                        juce::FloatVectorOperations::copy (dryOut[c], ch[c], num);
                        continue;
                    }
                    auto* r = ring.getWritePointer (c);
                    const int size = ring.getNumSamples();
                    int w = ringPos;
                    for (int i = 0; i < num; ++i)
                    {
                        dryOut[c][i] = r[(w - delay + size) % size];
                        r[w] = ch[c][i];
                        w = (w + 1) % size;
                    }
                }
                if (delay > 0)
                    ringPos = (ringPos + num) % ring.getNumSamples();
            }

            if (active == 0)
            {
                run (ch, numCh, num);
            }
            else
            {
                auto& os = *oversamplers[(size_t) active];
                juce::dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) num);
                auto up = os.processSamplesUp (block);
                float* upCh[maxChannels] = {};
                for (int c = 0; c < numCh; ++c)
                    upCh[c] = up.getChannelPointer ((size_t) c);
                run (upCh, numCh, (int) up.getNumSamples());
                os.processSamplesDown (block);
            }

            if (fade.isSmoothing() || fade.getTargetValue() < 1.0f)
                for (int i = 0; i < num; ++i)
                {
                    const float g = fade.getNextValue();
                    for (int c = 0; c < numCh; ++c)
                        ch[c][i] *= g;
                }
        }

    private:
        template <typename PrepareEngine>
        void switchTo (int index, PrepareEngine& prepareEngine)
        {
            prepareEngine (rateFor (index));
            if (index > 0)
                oversamplers[(size_t) index]->reset();
            ring.clear();
            ringPos = 0;
            active = index;
        }

        double hostRate = 44100.0;
        std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, numSettings> oversamplers;   // [1] = 2x, [2] = 4x
        std::array<int, numSettings> latency {};
        juce::AudioBuffer<float> ring;
        int ringPos = 0;
        int active = -1;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> fade { 1.0f };
    };
}
