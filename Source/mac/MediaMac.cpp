#include "../Media/Media.h"

#include <AudioToolbox/AudioToolbox.h>
#include <CommonCrypto/CommonDigest.h>
#include <dispatch/dispatch.h>
#include <libproc.h>
#include <pthread/qos.h>
#include <sys/resource.h>
#include <sys/sysctl.h>

/*  The Mac's bodies of media::platform (Source/Media/Media.h): what the helper asks of the system itself.
    Rate conversion by AudioConverter at its best setting, SHA-256 by CommonCrypto, memory by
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
namespace
{
String textOf (CFStringRef text)
{
    return text != nullptr ? String::fromCFString (text) : String();
}

var varOf (CFTypeRef item, int depth, int& left)
{
    if (item == nullptr || depth > 16 || --left < 0)   // (a stranger's file: never deeper or longer than this)
        return {};

    const auto type = CFGetTypeID (item);

    if (type == CFStringGetTypeID())
        return textOf ((CFStringRef) item);

    if (type == CFBooleanGetTypeID())
        return CFBooleanGetValue ((CFBooleanRef) item) != 0;

    if (type == CFNumberGetTypeID())
    {
        double number = 0.0;
        CFNumberGetValue ((CFNumberRef) item, kCFNumberDoubleType, &number);
        return number;
    }

    if (type == CFArrayGetTypeID())
    {
        juce::Array<var> list;

        for (CFIndex i = 0; i < CFArrayGetCount ((CFArrayRef) item) && left > 0; ++i)
            list.add (varOf (CFArrayGetValueAtIndex ((CFArrayRef) item, i), depth + 1, left));

        return list;
    }

    if (type == CFDictionaryGetTypeID())
    {
        const auto count = CFDictionaryGetCount ((CFDictionaryRef) item);
        std::vector<const void*> keys ((size_t) count), values ((size_t) count);
        CFDictionaryGetKeysAndValues ((CFDictionaryRef) item, keys.data(), values.data());
        auto made = object ({});

        for (size_t i = 0; i < (size_t) count && left > 0; ++i)
            if (CFGetTypeID (keys[i]) == CFStringGetTypeID())
                if (const auto name = textOf ((CFStringRef) keys[i]); name.isNotEmpty())
                    set (made, name, varOf (values[i], depth + 1, left));

        return made;
    }

    return {};
}
}

var propertyList (const void* data, size_t size)
{
    const auto bytes = CFDataCreate (nullptr, static_cast<const UInt8*> (data), (CFIndex) size);

    if (bytes == nullptr)
        return {};

    const auto list = CFPropertyListCreateWithData (nullptr, bytes, kCFPropertyListImmutable, nullptr, nullptr);
    CFRelease (bytes);

    if (list == nullptr)
        return {};

    int left = 100000;
    const auto made = varOf (list, 0, left);
    CFRelease (list);
    return made;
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
