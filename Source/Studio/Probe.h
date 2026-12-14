#pragma once

#include <JuceHeader.h>

/** A test aid for comparing one build of Live Room with another on the same machine: it stands between the
    audio device and whatever the build's own audio callback is, and does exactly the same in every build.
    Only used in a test copy (LIVEROOM_DATA_DIR set) started with LIVEROOM_PROBE=<file to write figures to>.

      - times every device block and counts those that took longer than they last
      - nothing reaches the speakers
      - LIVEROOM_PROBE_SIGNAL=1    a 220 Hz tone in place of every device input
      - LIVEROOM_PROBE_NOTES=1     a drum note to every instrument plugin four times a second
      - LIVEROOM_PROBE_PLAY=<ms>   presses the band's play button that long after launch
      - LIVEROOM_PROBE_CAPTURE=<wav>   keeps the first ten seconds of output from the block in which the
                                   transport started; the tone then starts with the block after it, so two builds
                                   given the same band produce files that can be compared sample by sample
*/
class LiveProbe final : public AudioIODeviceCallback,
                        private Timer
{
public:
    LiveProbe (AudioIODeviceCallback& innerCallback, AudioDeviceManager& manager, std::atomic<int64>& transportSamples,
               std::function<void (int)> playNoteIn, std::function<void()> pressPlayIn)
        : inner (innerCallback), deviceManager (manager), samples (transportSamples),
          playNote (std::move (playNoteIn)), pressPlay (std::move (pressPlayIn))
    {
        const auto env = [] (const char* name) { return SystemStats::getEnvironmentVariable (name, {}); };
        statsFile = File (env ("LIVEROOM_PROBE"));
        signal = env ("LIVEROOM_PROBE_SIGNAL").isNotEmpty();
        notes = env ("LIVEROOM_PROBE_NOTES").isNotEmpty();
        playAfter = env ("LIVEROOM_PROBE_PLAY").getIntValue();

        if (const auto path = env ("LIVEROOM_PROBE_CAPTURE"); path.isNotEmpty())
        {
            captureFile = File (path);
            capture.setSize (2, 480000);
            capture.clear();
        }

        inputs.setSize (32, 8192);
        launched = Time::getMillisecondCounter();
        startTimer (250);
    }

    static bool wanted()
    {
        return SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty()
            && SystemStats::getEnvironmentVariable ("LIVEROOM_PROBE", {}).isNotEmpty();
    }

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const AudioIODeviceCallbackContext& context) override
    {
        const auto started = Time::getHighResolutionTicks();
        const auto usable = numIn <= inputs.getNumChannels() && n <= inputs.getNumSamples();
        const auto wantsCapture = capture.getNumSamples() > 0;

        if (usable)
        {
            const auto toneOn = signal && (! wantsCapture || rolling);

            for (int ch = 0; ch < numIn; ++ch)
            {
                auto* dest = inputs.getWritePointer (ch);

                if (! signal)
                    FloatVectorOperations::copy (dest, in[ch], n);
                else if (! toneOn)
                    FloatVectorOperations::clear (dest, n);
                else
                    for (int i = 0; i < n; ++i)
                        dest[i] = 0.2f * (float) std::sin (MathConstants<double>::twoPi * 220.0 * (double) (tonePos + i) / rate);
            }

            if (signal && toneOn)
                tonePos += n;

            inner.audioDeviceIOCallbackWithContext (inputs.getArrayOfReadPointers(), numIn, out, numOut, n, context);
        }
        else
        {
            inner.audioDeviceIOCallbackWithContext (in, numIn, out, numOut, n, context);
        }

        // The transport began in this block if its position has just moved for the first time.
        if (! rolling && samples.load() > 0)
            rolling = true;

        if (rolling && wantsCapture && captured < capture.getNumSamples())
        {
            const auto count = jmin (n, capture.getNumSamples() - captured);

            for (int ch = 0; ch < jmin (2, numOut); ++ch)
                capture.copyFrom (ch, captured, out[ch], count);

            captured += count;
            capturedSoFar.store (captured);
        }

        for (int ch = 0; ch < numOut; ++ch)
            FloatVectorOperations::clear (out[ch], n);

        const auto micros = (int64) (Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - started) * 1.0e6);
        totalMicros.fetch_add (micros);
        blocks.fetch_add (1);

        if ((double) micros > 1.0e6 * (double) n / rate)
            late.fetch_add (1);

        if (micros > slowest.load())
            slowest.store (micros);
    }

    void audioDeviceAboutToStart (AudioIODevice* device) override
    {
        rate = device->getCurrentSampleRate() > 0.0 ? device->getCurrentSampleRate() : 48000.0;
        inner.audioDeviceAboutToStart (device);
    }

    void audioDeviceStopped() override                        { inner.audioDeviceStopped(); }
    void audioDeviceError (const String& message) override    { inner.audioDeviceError (message); }

private:
    void timerCallback() override
    {
        const auto now = Time::getMillisecondCounter() - launched;

        if (notes && playNote != nullptr)
            playNote (std::array<int, 4> { 36, 42, 38, 42 }[(size_t) (ticks % 4)]);

        if (playAfter > 0 && ! pressed && (int) now >= playAfter && pressPlay != nullptr)
        {
            pressed = true;
            pressPlay();
        }

        if (++ticks % 8 == 0)   // every two seconds: milliseconds since launch, blocks, late, microseconds in all, slowest, device xruns
            statsFile.appendText (String (now) + " " + String (blocks.load()) + " " + String (late.load()) + " " + String (totalMicros.load())
                                  + " " + String (slowest.exchange (0)) + " " + String (deviceManager.getXRunCount()) + "\n");

        if (capture.getNumSamples() > 0 && ! written && capturedSoFar.load() >= capture.getNumSamples())
        {
            written = true;
            captureFile.deleteFile();
            std::unique_ptr<OutputStream> stream { captureFile.createOutputStream() };
            WavAudioFormat wav;

            if (stream != nullptr)
                if (auto writer = wav.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (32)
                                                                   .withSampleFormat (AudioFormatWriterOptions::SampleFormat::floatingPoint)))
                    writer->writeFromAudioSampleBuffer (capture, 0, capture.getNumSamples());
        }
    }

    AudioIODeviceCallback& inner;
    AudioDeviceManager& deviceManager;
    std::atomic<int64>& samples;
    std::function<void (int)> playNote;
    std::function<void()> pressPlay;

    File statsFile, captureFile;
    bool signal = false, notes = false, pressed = false, written = false;
    int playAfter = 0, ticks = 0;
    uint32 launched = 0;

    AudioBuffer<float> inputs, capture;
    double rate = 48000.0;
    int64 tonePos = 0;
    bool rolling = false;
    int captured = 0;
    std::atomic<int> capturedSoFar { 0 };
    std::atomic<int64> blocks { 0 }, late { 0 }, totalMicros { 0 }, slowest { 0 };
};
