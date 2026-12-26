#include "Media.h"

#include <cstdio>
#include <filesystem>

/*  Sound files in and out. Reading goes through JUCE's readers (wav, aiff, flac, ogg; on a Mac CoreAudio's as well,
    which gives mp3, m4a, aac and alac). Everything the helper writes is 32-bit float: WAV for what stays in the
    song's media folder, plain floats for the job folder's in-between files. A file gets its name only when it is
    whole (written as <name>.tmp, then renamed).
*/
namespace media
{
File tempOf (const File& target)
{
    return target.getSiblingFile (target.getFileName() + ".tmp");
}

void renameOver (const File& from, const File& to)
{
    std::error_code error;
   #if JUCE_WINDOWS
    std::filesystem::rename (std::filesystem::path (from.getFullPathName().toWideCharPointer()),
                             std::filesystem::path (to.getFullPathName().toWideCharPointer()), error);
   #else
    std::filesystem::rename (std::filesystem::path (from.getFullPathName().toStdString()),
                             std::filesystem::path (to.getFullPathName().toStdString()), error);
   #endif

    if (error)
        fail ("internal", "could not put " + to.getFullPathName() + " in place: " + String (error.message()));
}

//==============================================================================
namespace
{
struct SoundFileSource final : Source
{
    explicit SoundFileSource (juce::AudioFormatReader* r) : reader (r)
    {
        channels = (int) reader->numChannels;
        frames = reader->lengthInSamples;
        rate = reader->sampleRate;
    }

    void read (int64 start, float* const* dest, int count) override
    {
        for (int c = 0; c < channels; ++c)
            juce::FloatVectorOperations::clear (dest[c], count);

        const auto from = juce::jmax ((int64) 0, start), to = juce::jmin (frames, start + count);

        if (to <= from)
            return;

        float* at[64] = {};

        for (int c = 0; c < juce::jmin (channels, 64); ++c)
            at[c] = dest[c] + (from - start);

        if (! reader->read (at, juce::jmin (channels, 64), from, (int) (to - from)))
            fail ("unreadable", "reading stopped at sample " + String (from));
    }

    std::unique_ptr<juce::AudioFormatReader> reader;
};

juce::AudioFormatManager& formats()
{
    static juce::AudioFormatManager manager;
    static bool made = false;

    if (! made)
    {
        manager.registerBasicFormats();
        made = true;
    }

    return manager;
}

//==============================================================================
struct WavSink final : Sink
{
    WavSink (const File& t, int channels, double rate) : target (t), temp (tempOf (t))
    {
        temp.deleteFile();
        std::unique_ptr<juce::OutputStream> stream (new juce::FileOutputStream (temp));

        if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
            fail ("internal", "cannot write " + temp.getFullPathName());

        juce::WavAudioFormat wav;
        writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                  .withSampleRate (rate)
                                                  .withNumChannels (channels)
                                                  .withBitsPerSample (32)
                                                  .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));

        if (writer == nullptr)
            fail ("internal", "no WAV writer for " + temp.getFullPathName());
    }

    ~WavSink() override
    {
        if (writer != nullptr)
        {
            writer.reset();
            temp.deleteFile();
        }
    }

    void write (const float* const* data, int count) override
    {
        if (count > 0 && ! writer->writeFromFloatArrays (data, (int) writer->getNumChannels(), count))
            fail ("noSpace", "writing " + target.getFileName() + " stopped (the disk may be full)");
    }

    void finish() override
    {
        const auto ok = writer->flush();
        writer.reset();   // (writes the header's lengths)

        if (! ok)
        {
            temp.deleteFile();
            fail ("noSpace", "writing " + target.getFileName() + " stopped (the disk may be full)");
        }

        renameOver (temp, target);
    }

    File target, temp;
    std::unique_ptr<juce::AudioFormatWriter> writer;
};

//==============================================================================
struct FloatsSource final : Source
{
    FloatsSource (const File& file, int ch, double r) : handle (std::fopen (file.getFullPathName().toRawUTF8(), "rb"))
    {
        channels = ch;
        rate = r;
        frames = file.getSize() / (int64) (sizeof (float) * (size_t) ch);

        if (handle == nullptr)
            fail ("internal", "cannot read " + file.getFullPathName());
    }

    ~FloatsSource() override { std::fclose (handle); }

    void read (int64 start, float* const* dest, int count) override
    {
        for (int c = 0; c < channels; ++c)
            juce::FloatVectorOperations::clear (dest[c], count);

        const auto from = juce::jmax ((int64) 0, start), to = juce::jmin (frames, start + count);

        if (to <= from)
            return;

        const auto n = (size_t) (to - from);
        mixed.resize (n * (size_t) channels);

        if (fseeko (handle, (off_t) (from * (int64) sizeof (float) * channels), SEEK_SET) != 0
             || std::fread (mixed.data(), sizeof (float) * (size_t) channels, n, handle) != n)
            fail ("internal", "an in-between file ended early");

        for (int c = 0; c < channels; ++c)
        {
            auto* d = dest[c] + (from - start);

            for (size_t i = 0; i < n; ++i)
                d[i] = mixed[i * (size_t) channels + (size_t) c];
        }
    }

    FILE* handle;
    std::vector<float> mixed;
};

struct FloatsSink final : Sink
{
    FloatsSink (const File& t, int ch) : target (t), temp (tempOf (t)), channels (ch),
                                         handle (std::fopen (temp.getFullPathName().toRawUTF8(), "wb"))
    {
        if (handle == nullptr)
            fail ("internal", "cannot write " + temp.getFullPathName());
    }

    ~FloatsSink() override
    {
        if (handle != nullptr)
        {
            std::fclose (handle);
            temp.deleteFile();
        }
    }

    void write (const float* const* data, int count) override
    {
        mixed.resize ((size_t) count * (size_t) channels);

        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < count; ++i)
                mixed[(size_t) i * (size_t) channels + (size_t) c] = data[c][i];

        if (std::fwrite (mixed.data(), sizeof (float), mixed.size(), handle) != mixed.size())
            fail ("noSpace", "writing " + target.getFileName() + " stopped (the disk may be full)");
    }

    void finish() override
    {
        const auto ok = std::fclose (handle) == 0;
        handle = nullptr;

        if (! ok)
        {
            temp.deleteFile();
            fail ("noSpace", "writing " + target.getFileName() + " stopped (the disk may be full)");
        }

        renameOver (temp, target);
    }

    File target, temp;
    int channels;
    FILE* handle;
    std::vector<float> mixed;
};
}

std::unique_ptr<Source> openSoundFile (const File& file)
{
    if (auto* reader = formats().createReaderFor (file))
    {
        if (reader->numChannels > 0 && reader->sampleRate > 0.0 && reader->lengthInSamples > 0)
            return std::make_unique<SoundFileSource> (reader);

        delete reader;
    }

    return {};
}

std::unique_ptr<Sink> makeWav (const File& target, int channels, double rate)   { return std::make_unique<WavSink> (target, channels, rate); }
std::unique_ptr<Source> openFloats (const File& file, int channels, double rate) { return std::make_unique<FloatsSource> (file, channels, rate); }
std::unique_ptr<Sink> makeFloats (const File& target, int channels)              { return std::make_unique<FloatsSink> (target, channels); }

int64 framesAtRate (const Source& source, double rate)
{
    return std::abs (source.rate - rate) < 1.0e-9 ? source.frames
                                                  : juce::jmax ((int64) 1, (int64) std::llround ((double) source.frames * rate / source.rate));
}

void writeAtRate (Source& source, const File& target, double rate, Meter* meter, const std::function<void (double)>& progress)
{
    const auto channels = juce::jmin (2, source.channels);
    auto sink = makeWav (target, channels, rate);
    juce::AudioBuffer<float> all (source.channels, 16384);
    int64 at = 0;

    platform::convertRate (source.rate, rate, channels, framesAtRate (source, rate),
                           [&] (float* const* dest, int want)
                           {
                               Control::get().checkpoint();
                               const auto count = (int) juce::jmin ((int64) want, (int64) all.getNumSamples(), source.frames - at);

                               if (count <= 0)
                                   return 0;

                               source.read (at, all.getArrayOfWritePointers(), count);

                               for (int c = 0; c < channels; ++c)
                                   juce::FloatVectorOperations::copy (dest[c], all.getReadPointer (c), count);

                               at += count;
                               progress ((double) at / (double) source.frames);
                               return count;
                           },
                           [&] (const float* const* data, int count)
                           {
                               sink->write (data, count);

                               if (meter != nullptr)
                                   meter->add (data, count);
                           });
    sink->finish();
}

//==============================================================================
// A protected (rights-managed) MPEG-4 file names its sound "drms" where an open one says "mp4a" or "alac": the
// first entry of the track's sample description box (stsd: size, "stsd", version, count, then the entry's size and
// name). No decoder is asked; the file's own words are read.
bool looksProtected (const File& file)
{
    if (file.hasFileExtension ("m4p"))
        return true;

    juce::FileInputStream in (file);

    if (! in.openedOk())
        return false;

    const int blockSize = 1 << 20, keep = 32;
    juce::HeapBlock<char> block (blockSize + keep);
    int held = 0;

    for (int64 done = 0; done < (64ll << 20);)   // (the description is in the file's index, at its start or its end)
    {
        if (done == (8ll << 20) && in.getTotalLength() > (64ll << 20))
        {
            in.setPosition (in.getTotalLength() - (56ll << 20));
            held = 0;
        }

        const auto got = in.read (block.get() + held, blockSize);

        if (got <= 0)
            break;

        const auto have = held + got;

        for (int i = 0; i + 20 <= have; ++i)
            if (std::memcmp (block.get() + i, "stsd", 4) == 0
                 && (std::memcmp (block.get() + i + 16, "drms", 4) == 0 || std::memcmp (block.get() + i + 16, "drmi", 4) == 0))
                return true;

        held = juce::jmin (keep, have);
        std::memmove (block.get(), block.get() + have - held, (size_t) held);
        done += got;
    }

    return false;
}
}
