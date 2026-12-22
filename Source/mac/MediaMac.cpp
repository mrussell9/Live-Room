#include "../Media/Media.h"

#include <Accelerate/Accelerate.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CommonCrypto/CommonDigest.h>
#include <dispatch/dispatch.h>
#include <libproc.h>
#include <pthread/qos.h>
#include <sys/resource.h>
#include <sys/sysctl.h>

/*  The Mac's bodies of media::platform (Source/Media/Media.h): what the helper asks of the system itself.
    Rate conversion by AudioConverter at its best setting, SHA-256 by CommonCrypto, the FFT by Accelerate, memory by
    the kernel's own counters. Windows will have a file of its own beside Source/win/ (appendix A 11).
*/
namespace media::platform
{
//==============================================================================
// Rate conversion.
//
// AudioConverter at "mastering" complexity and the highest quality. Measured on this Mac (2026-12-21, a 3 kHz
// pulse, six pairs of rates): with its usual priming the output is in step with the input to the sample (no delay
// to remove), is exactly frames * to / from long, and differs from the true value by -140 dB. Priming "pre" must
// NOT be asked for: it drops the first 576 to 1258 frames.
namespace
{
struct Feed
{
    const std::function<int (float* const*, int)>* read = nullptr;
    juce::AudioBuffer<float> block;
    std::exception_ptr thrown;
    bool ended = false;
};

OSStatus feedConverter (AudioConverterRef, UInt32* packets, AudioBufferList* io, AudioStreamPacketDescription**, void* user)
{
    auto& feed = *static_cast<Feed*> (user);
    int got = 0;

    if (! feed.ended)
    {
        const auto want = juce::jmin ((int) *packets, feed.block.getNumSamples());

        // (nothing may be thrown through the system's own frames: kept, and thrown again by convertRate)
        try                 { got = (*feed.read) (feed.block.getArrayOfWritePointers(), want); }
        catch (...)         { feed.thrown = std::current_exception(); got = 0; }

        if (got <= 0)
            feed.ended = true;
    }

    for (UInt32 c = 0; c < io->mNumberBuffers; ++c)
    {
        io->mBuffers[c].mData = feed.block.getWritePointer ((int) c);
        io->mBuffers[c].mDataByteSize = (UInt32) juce::jmax (0, got) * sizeof (float);
    }

    *packets = (UInt32) juce::jmax (0, got);
    return feed.thrown != nullptr ? (OSStatus) -1 : noErr;
}
}

void convertRate (double from, double to, int channels, int64 framesOut,
                  const std::function<int (float* const*, int)>& read,
                  const std::function<void (const float* const*, int)>& write)
{
    const int blockSize = 16384;
    juce::AudioBuffer<float> out (channels, blockSize);
    int64 written = 0;

    auto give = [&] (int frames)
    {
        frames = (int) juce::jmin ((int64) frames, framesOut - written);

        if (frames > 0)
        {
            write (out.getArrayOfReadPointers(), frames);
            written += frames;
        }
    };

    if (std::abs (from - to) < 1.0e-9)
    {
        while (written < framesOut)
        {
            const auto got = read (out.getArrayOfWritePointers(), blockSize);

            if (got <= 0)
                break;

            give (got);
        }
    }
    else
    {
        AudioStreamBasicDescription in {};
        in.mSampleRate = from;
        in.mFormatID = kAudioFormatLinearPCM;
        in.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
        in.mBitsPerChannel = 32;
        in.mChannelsPerFrame = (UInt32) channels;
        in.mBytesPerFrame = in.mBytesPerPacket = sizeof (float);
        in.mFramesPerPacket = 1;
        auto made = in;
        made.mSampleRate = to;

        AudioConverterRef converter = nullptr;

        if (AudioConverterNew (&in, &made, &converter) != noErr || converter == nullptr)
            fail ("internal", "the system gave no converter from " + String (from) + " to " + String (to) + " Hz");

        UInt32 complexity = kAudioConverterSampleRateConverterComplexity_Mastering, quality = kAudioConverterQuality_Max;
        const auto asked = AudioConverterSetProperty (converter, kAudioConverterSampleRateConverterComplexity, sizeof (complexity), &complexity) == noErr
                        && AudioConverterSetProperty (converter, kAudioConverterSampleRateConverterQuality, sizeof (quality), &quality) == noErr;

        Feed feed;
        feed.read = &read;
        feed.block.setSize (channels, blockSize);

        std::vector<char> listBytes (sizeof (AudioBufferList) + sizeof (AudioBuffer) * (size_t) channels);
        auto* list = reinterpret_cast<AudioBufferList*> (listBytes.data());
        OSStatus status = asked ? noErr : (OSStatus) -2;

        while (status == noErr && written < framesOut)
        {
            list->mNumberBuffers = (UInt32) channels;

            for (int c = 0; c < channels; ++c)
            {
                list->mBuffers[c].mNumberChannels = 1;
                list->mBuffers[c].mData = out.getWritePointer (c);
                list->mBuffers[c].mDataByteSize = (UInt32) blockSize * sizeof (float);
            }

            UInt32 frames = (UInt32) blockSize;
            status = AudioConverterFillComplexBuffer (converter, feedConverter, &feed, &frames, list, nullptr);
            give ((int) frames);

            if (frames == 0)
                break;
        }

        AudioConverterDispose (converter);

        if (feed.thrown != nullptr)
            std::rethrow_exception (feed.thrown);

        if (status != noErr)
            fail ("internal", "the system's rate converter stopped with " + String ((int) status));
    }

    // (a frame short at the very end: silence, as the song's own end is)
    out.clear();

    while (written < framesOut)
        give (blockSize);
}

//==============================================================================
String sha256OfFile (const File& file, const std::function<void()>& tick)
{
    juce::FileInputStream in (file);

    if (! in.openedOk())
        return {};

    CC_SHA256_CTX context;
    CC_SHA256_Init (&context);
    juce::HeapBlock<unsigned char> block (1 << 22);

    for (;;)
    {
        const auto got = in.read (block.get(), 1 << 22);

        if (got <= 0)
            break;

        CC_SHA256_Update (&context, block.get(), (CC_LONG) got);

        if (tick)
            tick();
    }

    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final (digest, &context);
    return String::toHexString (digest, CC_SHA256_DIGEST_LENGTH, 0);
}

//==============================================================================
// The FFT: Accelerate's real transform of `size` points in doubles. Its packing (even samples and odd samples as
// the two halves; the Nyquist bin's real part where bin 0's imaginary part would be) is hidden here, and its
// scale is MEASURED when the object is made (an impulse there, a constant back), not taken from a manual.
struct Fft::Impl
{
    vDSP_DFT_SetupD there = nullptr, back = nullptr;
    std::vector<double> a, b, c, d;
    double scaleThere = 1.0, scaleBack = 1.0;
};

Fft::Fft (int n) : size (n), impl (new Impl())
{
    impl->there = vDSP_DFT_zrop_CreateSetupD (nullptr, (vDSP_Length) n, vDSP_DFT_FORWARD);
    impl->back = vDSP_DFT_zrop_CreateSetupD (nullptr, (vDSP_Length) n, vDSP_DFT_INVERSE);

    if (impl->there == nullptr || impl->back == nullptr)
        fail ("internal", "no FFT of " + String (n) + " points");

    const auto half = (size_t) n / 2;
    impl->a.resize (half); impl->b.resize (half); impl->c.resize (half); impl->d.resize (half);

    std::vector<double> x ((size_t) n, 0.0), re (half + 1), im (half + 1);
    x[0] = 1.0;                                    // (an impulse: every bin of its true DFT is 1)
    forward (x.data(), re.data(), im.data());
    impl->scaleThere = 1.0 / re[1];
    std::fill (re.begin(), re.end(), 0.0);
    std::fill (im.begin(), im.end(), 0.0);
    re[0] = (double) n;                            // (the DFT of a constant 1)
    inverse (re.data(), im.data(), x.data());
    impl->scaleBack = 1.0 / x[0];
}

Fft::~Fft()
{
    if (impl->there != nullptr) vDSP_DFT_DestroySetupD (impl->there);
    if (impl->back != nullptr)  vDSP_DFT_DestroySetupD (impl->back);
}

void Fft::forward (const double* in, double* re, double* im) const
{
    const auto half = size / 2;

    for (int i = 0; i < half; ++i)
    {
        impl->a[(size_t) i] = in[2 * i];
        impl->b[(size_t) i] = in[2 * i + 1];
    }

    vDSP_DFT_ExecuteD (impl->there, impl->a.data(), impl->b.data(), impl->c.data(), impl->d.data());
    const auto s = impl->scaleThere;
    re[0] = impl->c[0] * s;
    im[0] = 0.0;
    re[half] = impl->d[0] * s;
    im[half] = 0.0;

    for (int k = 1; k < half; ++k)
    {
        re[k] = impl->c[(size_t) k] * s;
        im[k] = impl->d[(size_t) k] * s;
    }
}

void Fft::inverse (const double* re, const double* im, double* out) const
{
    const auto half = size / 2;
    impl->a[0] = re[0];
    impl->b[0] = re[half];

    for (int k = 1; k < half; ++k)
    {
        impl->a[(size_t) k] = re[k];
        impl->b[(size_t) k] = im[k];
    }

    vDSP_DFT_ExecuteD (impl->back, impl->a.data(), impl->b.data(), impl->c.data(), impl->d.data());
    const auto s = impl->scaleBack;

    for (int i = 0; i < half; ++i)
    {
        out[2 * i] = impl->c[(size_t) i] * s;
        out[2 * i + 1] = impl->d[(size_t) i] * s;
    }
}

//==============================================================================
namespace
{
rusage_info_v4 usage()
{
    rusage_info_v4 info {};
    proc_pid_rusage (getpid(), RUSAGE_INFO_V4, reinterpret_cast<rusage_info_t*> (&info));
    return info;
}

int64 sysctlNumber (const char* name)
{
    int64 value = 0;
    size_t size = sizeof (value);
    return sysctlbyname (name, &value, &size, nullptr, 0) == 0 ? value : 0;
}
}

int64 footprintBytes()        { return (int64) usage().ri_phys_footprint; }
int64 peakFootprintBytes()    { return (int64) usage().ri_lifetime_max_phys_footprint; }

int64 availableMemoryBytes()
{
    // (the kernel's own "percent of memory still to be had", the figure its memory pressure goes by)
    return sysctlNumber ("hw.memsize") / 100 * juce::jlimit ((int64) 0, (int64) 100, sysctlNumber ("kern.memorystatus_level"));
}

int memoryPressureLevel()
{
    const auto level = (int) sysctlNumber ("kern.memorystatus_vm_pressure_level");
    return level > 0 ? level : 1;
}

void watchMemoryPressure (std::atomic<int>& level)
{
    static dispatch_source_t source = nullptr;

    if (source != nullptr)
        return;

    source = dispatch_source_create (DISPATCH_SOURCE_TYPE_MEMORYPRESSURE, 0,
                                     DISPATCH_MEMORYPRESSURE_NORMAL | DISPATCH_MEMORYPRESSURE_WARN | DISPATCH_MEMORYPRESSURE_CRITICAL,
                                     dispatch_get_global_queue (QOS_CLASS_UTILITY, 0));

    if (source == nullptr)
        return;

    auto* target = &level;
    dispatch_source_set_event_handler (source, ^{
        const auto now = dispatch_source_get_data (source);
        target->store ((now & DISPATCH_MEMORYPRESSURE_CRITICAL) != 0 ? 4 : (now & DISPATCH_MEMORYPRESSURE_WARN) != 0 ? 2 : 1);
    });
    dispatch_resume (source);
}

void lowPriority()
{
    pthread_set_qos_class_self_np (QOS_CLASS_UTILITY, 0);
    setiopolicy_np (IOPOL_TYPE_DISK, IOPOL_SCOPE_PROCESS, IOPOL_UTILITY);
}
}
