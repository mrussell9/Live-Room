#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

/** A second audio device, listened to beside the band's interface: an e-drum module that also sends its own
    sound over USB, for one. It has its own clock, so its samples cannot simply be handed on: they are kept in
    a short queue and read out a hair faster or slower, as the two clocks drift, so that the queue stays about
    as full as it started (a few milliseconds). The band's interface is never touched by any of this: if the
    second device stops, its channels fall silent and everything else plays on.

    open/close and the names are for the message thread; read() is called by the main device's audio thread.
*/
class SecondInput final : private juce::AudioIODeviceCallback
{
public:
    static constexpr int maxChannels = 8;

    SecondInput()   { for (auto& r : ring) r.assign ((size_t) ringSize, 0.0f); }
    ~SecondInput() override   { close(); }

    /** every audio device with inputs (the caller leaves out the one it uses itself) */
    juce::StringArray available()
    {
        prepareManager();

        if (auto* type = manager.getCurrentDeviceTypeObject())
        {
            type->scanForDevices();
            return type->getDeviceNames (true);
        }

        return {};
    }

    /** opens the device for listening only; an empty string when it worked, else what went wrong */
    juce::String open (const juce::String& name)
    {
        close();
        prepareManager();

        juce::AudioDeviceManager::AudioDeviceSetup setup;
        setup.inputDeviceName = name;
        setup.outputDeviceName = {};
        setup.useDefaultInputChannels = true;
        setup.useDefaultOutputChannels = false;
        setup.bufferSize = 64;

        auto error = manager.initialise (maxChannels, 0, nullptr, false, {}, &setup);

        if (error.isEmpty() && (manager.getCurrentAudioDevice() == nullptr || manager.getAudioDeviceSetup().inputDeviceName != name))
            error = name + " could not be opened";

        if (error.isNotEmpty())
        {
            manager.closeAudioDevice();
            return error;
        }

        openName = name;
        manager.addAudioCallback (this);
        return {};
    }

    void close()
    {
        manager.removeAudioCallback (this);
        manager.closeAudioDevice();
        openName.clear();
        channelCount.store (0);
        streaming.store (false);
    }

    bool isOpen() const                 { return openName.isNotEmpty() && manager.getCurrentAudioDevice() != nullptr; }
    juce::String name() const           { return openName; }
    int channels() const                { return channelCount.load(); }
    juce::int64 framesHeard() const     { return written.load(); }
    double sampleRate() const           { return sourceRate.load(); }
    int resyncs() const                 { return resyncCount.load(); }      // times the queue ran dry or over, and was started again
    float queueMs() const               { return queueMsNow.load(); }       // how full the queue is kept, about
    float takePeak (int channel)        { return juce::isPositiveAndBelow (channel, maxChannels) ? peaks[(size_t) channel].exchange (0.0f) : 0.0f; }

    /** Fills dest[0..numDest) with the next n samples of the device's channels, at the main device's rate.
        Silence while it is closed, has stopped, or is still filling its queue. */
    void read (float* const* dest, int numDest, int n, double mainRate)
    {
        for (int ch = 0; ch < numDest; ++ch)
            juce::FloatVectorOperations::clear (dest[ch], n);

        const auto rate = sourceRate.load (std::memory_order_relaxed);

        if (! streaming.load (std::memory_order_relaxed) || rate <= 0.0 || mainRate <= 0.0 || n <= 0)
        {
            primed = false;
            return;
        }

        const auto have = written.load (std::memory_order_acquire);
        const auto block = (double) juce::jmax (16, sourceBlock.load (std::memory_order_relaxed));
        const auto nominal = rate / mainRate;
        const auto need = nominal * n + 4.0;

        // The queue is kept one of the device's own blocks full (they arrive a block at a time), and a little more.
        const auto target = block + need + 32.0;

        if (! primed)
        {
            if ((double) have < target + 2.0)
                return;   // still filling

            readPos = (double) have - target;
            smoothed = target;
            primed = true;
        }

        auto fill = (double) have - readPos;

        if (fill < need || fill > target * 4.0 + 2048.0)
        {
            // ran dry (the device stopped, or stalled) or far too full: silence now, and start again when it has filled
            primed = false;
            resyncCount.fetch_add (1, std::memory_order_relaxed);
            return;
        }

        // How full it is swings by a block as blocks arrive; only the slow trend is the clocks drifting.
        smoothed += (fill - smoothed) * 0.002;
        const auto step = nominal * (1.0 + juce::jlimit (-0.004, 0.004, (smoothed - target) / target * 0.02));
        queueMsNow.store ((float) (smoothed / rate * 1000.0), std::memory_order_relaxed);

        const auto count = juce::jmin (numDest, channelCount.load (std::memory_order_relaxed), (int) maxChannels);
        auto pos = readPos;

        for (int i = 0; i < n; ++i)
        {
            const auto whole = (juce::int64) pos;
            const auto t = (float) (pos - (double) whole);
            const auto i0 = (size_t) ((whole - 1) & ringMask), i1 = (size_t) (whole & ringMask),
                       i2 = (size_t) ((whole + 1) & ringMask), i3 = (size_t) ((whole + 2) & ringMask);

            for (int ch = 0; ch < count; ++ch)
            {
                const auto& r = ring[(size_t) ch];
                const auto a = r[i0], b = r[i1], c = r[i2], d = r[i3];   // (a smooth curve through four samples)
                dest[ch][i] = b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
            }

            pos += step;
        }

        readPos = pos;
    }

    /** test aid: takes the place of the device, as if `n` more samples of each channel had arrived at `rate` */
    void feedForTest (const float* const* data, int numChannels, int n, double rate)
    {
        sourceRate.store (rate);
        sourceBlock.store (n);
        channelCount.store (juce::jmin (numChannels, (int) maxChannels));
        push (data, numChannels, n);
        streaming.store (true);
    }

private:
    void prepareManager()
    {
        if (manager.getAvailableDeviceTypes().isEmpty())
            return;

        if (manager.getCurrentAudioDeviceType().isEmpty())
            manager.setCurrentAudioDeviceType ("CoreAudio", false);
    }

    void push (const float* const* data, int numChannels, int n)
    {
        const auto at = written.load (std::memory_order_relaxed);
        const auto count = juce::jmin (numChannels, (int) maxChannels);

        for (int ch = 0; ch < count; ++ch)
        {
            auto& r = ring[(size_t) ch];
            auto loudest = 0.0f;

            if (data[ch] == nullptr)
            {
                for (int i = 0; i < n; ++i)
                    r[(size_t) ((at + i) & ringMask)] = 0.0f;

                continue;
            }

            for (int i = 0; i < n; ++i)
            {
                const auto v = data[ch][i];
                r[(size_t) ((at + i) & ringMask)] = v;
                loudest = juce::jmax (loudest, std::abs (v));
            }

            if (loudest > peaks[(size_t) ch].load (std::memory_order_relaxed))
                peaks[(size_t) ch].store (loudest, std::memory_order_relaxed);
        }

        written.store (at + n, std::memory_order_release);
    }

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        for (int ch = 0; ch < numOut; ++ch)
            if (out[ch] != nullptr)
                juce::FloatVectorOperations::clear (out[ch], n);

        sourceBlock.store (n, std::memory_order_relaxed);
        push (in, numIn, n);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* device) override
    {
        sourceRate.store (device->getCurrentSampleRate());
        sourceBlock.store (device->getCurrentBufferSizeSamples());
        channelCount.store (juce::jmin ((int) maxChannels, device->getActiveInputChannels().countNumberOfSetBits()));
        streaming.store (true);
    }

    void audioDeviceStopped() override   { streaming.store (false); }

    static constexpr int ringSize = 1 << 15;
    static constexpr juce::int64 ringMask = ringSize - 1;

    juce::AudioDeviceManager manager;
    juce::String openName;
    std::array<std::vector<float>, maxChannels> ring;
    std::array<std::atomic<float>, maxChannels> peaks {};
    std::atomic<juce::int64> written { 0 };
    std::atomic<double> sourceRate { 0.0 };
    std::atomic<int> sourceBlock { 64 }, channelCount { 0 }, resyncCount { 0 };
    std::atomic<bool> streaming { false };
    std::atomic<float> queueMsNow { 0.0f };

    // the reader's own (the main device's audio thread)
    double readPos = 0.0, smoothed = 0.0;
    bool primed = false;
};

/** The second device's channels, as a source in the graph the band plays through. */
class SecondInputNode final : public juce::AudioProcessor
{
public:
    explicit SecondInputNode (SecondInput& s)
        : AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::discreteChannels (SecondInput::maxChannels), true)), source (s) {}

    const juce::String getName() const override                 { return "Second input"; }
    void prepareToPlay (double rate, int) override              { mainRate = rate; }
    void releaseResources() override                            {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        source.read (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples(), mainRate);
    }
    double getTailLengthSeconds() const override                { return 0.0; }
    bool acceptsMidi() const override                           { return false; }
    bool producesMidi() const override                          { return false; }
    juce::AudioProcessorEditor* createEditor() override         { return nullptr; }
    bool hasEditor() const override                             { return false; }
    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}
    void getStateInformation (juce::MemoryBlock&) override      {}
    void setStateInformation (const void*, int) override        {}

private:
    SecondInput& source;
    double mainRate = 48000.0;
};
