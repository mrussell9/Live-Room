#include "Peaks.h"

namespace studio
{
namespace
{
const char* const savedMagic = "LRPEAKS1";

int8 toByte (float v)   { return (int8) jlimit (-127, 127, roundToInt (v * 127.0f)); }
}

//==============================================================================
bool PeakFile::range (double from, double to, float& lowest, float& highest) const noexcept
{
    const auto ready = levelsReady.load (std::memory_order_acquire);

    if (ready <= 0 || to <= from)
        return false;

    // The coarsest level that still gives this stretch at least one point of its own.
    auto index = 0;

    while (index + 1 < ready && (double) levels[(size_t) index + 1].samplesPerPoint <= to - from)
        ++index;

    const auto& level = levels[(size_t) index];
    const auto count = index == 0 && ready == 1 ? pointsDone.load (std::memory_order_acquire) : (int64) level.lowest.size();

    if (to - from < (double) basePoint)
    {
        // Zoomed in closer than the finest level: slide between neighbouring points, so the picture is a
        // smooth outline and not a row of blocks.
        const auto place = (from + to) * 0.5 / (double) basePoint - 0.5;
        const auto before = (int64) std::floor (place);

        if (before >= count || count <= 0)
            return false;

        const auto a = (size_t) jlimit ((int64) 0, count - 1, before), b = (size_t) jlimit ((int64) 0, count - 1, before + 1);
        const auto mix = (float) (place - (double) before);
        lowest = ((float) level.lowest[a] + ((float) level.lowest[b] - (float) level.lowest[a]) * mix) / 127.0f;
        highest = ((float) level.highest[a] + ((float) level.highest[b] - (float) level.highest[a]) * mix) / 127.0f;
        return true;
    }

    const auto first = jmax ((int64) 0, (int64) std::floor (from / (double) level.samplesPerPoint));
    const auto last = jmin (count, (int64) std::ceil (to / (double) level.samplesPerPoint));

    if (first >= last)
        return false;

    // While a file is still being read only the finest level exists: look at a sample of the points
    // rather than every one, so a zoomed-out view of it stays quick.
    const auto step = jmax ((int64) 1, (last - first) / 32);
    int lo = 127, hi = -127;

    for (auto i = first; i < last; i += step)
    {
        lo = jmin (lo, (int) level.lowest[(size_t) i]);
        hi = jmax (hi, (int) level.highest[(size_t) i]);
    }

    lowest = (float) lo / 127.0f;
    highest = (float) hi / 127.0f;
    return true;
}

float PeakFile::progress() const noexcept
{
    if (state.load() == State::ready)
        return 1.0f;

    const auto length = lengthInSamples.load();
    return length > 0 ? jlimit (0.0f, 1.0f, (float) ((double) (pointsDone.load() * basePoint) / (double) length)) : 0.0f;
}

File PeakFile::savedFile() const
{
    // <project>/peaks/<recording>.peaks, beside <project>/media/
    return file.getParentDirectory().getSiblingFile ("peaks").getChildFile (file.getFileName() + ".peaks");
}

bool PeakFile::readSaved (const File& saved)
{
    FileInputStream in (saved);

    if (! in.openedOk())
        return false;

    char magic[8] {};

    if (in.read (magic, 8) != 8 || memcmp (magic, savedMagic, 8) != 0)
        return false;

    const auto savedSize = in.readInt64();
    const auto savedTime = in.readInt64();
    const auto rate = in.readDouble();
    const auto length = in.readInt64();
    const auto points = in.readInt64();

    // Only if it was made from the file as it is now.
    if (savedSize != size || savedTime != modified.toMilliseconds() || rate <= 0.0 || points < 0
        || points != (length + basePoint - 1) / basePoint || in.getNumBytesRemaining() < points * 2)
        return false;

    auto& finest = levels[0];
    finest.samplesPerPoint = basePoint;
    finest.lowest.resize ((size_t) points);
    finest.highest.resize ((size_t) points);

    if (in.read (finest.lowest.data(), (int) points) != (int) points || in.read (finest.highest.data(), (int) points) != (int) points)
        return false;

    sampleRate.store (rate);
    lengthInSamples.store (length);
    pointsDone.store (points);
    return true;
}

void PeakFile::writeSaved (const File& saved) const
{
    saved.getParentDirectory().createDirectory();
    TemporaryFile temp (saved);

    {
        FileOutputStream out (temp.getFile());

        if (! out.openedOk())
            return;

        const auto& finest = levels[0];
        out.write (savedMagic, 8);
        out.writeInt64 (size);
        out.writeInt64 (modified.toMilliseconds());
        out.writeDouble (sampleRate.load());
        out.writeInt64 (lengthInSamples.load());
        out.writeInt64 ((int64) finest.lowest.size());
        out.write (finest.lowest.data(), finest.lowest.size());
        out.write (finest.highest.data(), finest.highest.size());
    }

    temp.overwriteTargetFileWithTemporary();
}

void PeakFile::buildCoarserLevels()
{
    for (int i = 1; i < numLevels; ++i)
    {
        const auto& finer = levels[(size_t) i - 1];
        auto& level = levels[(size_t) i];
        const auto count = (finer.lowest.size() + 3) / 4;
        level.samplesPerPoint = finer.samplesPerPoint * 4;
        level.lowest.resize (count);
        level.highest.resize (count);

        for (size_t p = 0; p < count; ++p)
        {
            int8 lo = 127, hi = -127;

            for (size_t k = p * 4; k < jmin (finer.lowest.size(), p * 4 + 4); ++k)
            {
                lo = jmin (lo, finer.lowest[k]);
                hi = jmax (hi, finer.highest[k]);
            }

            level.lowest[p] = lo;
            level.highest[p] = hi;
        }

        levelsReady.store (i + 1, std::memory_order_release);
    }
}

void PeakFile::load (AudioFormatManager& formats)
{
    if (readSaved (savedFile()))
    {
        levelsReady.store (1, std::memory_order_release);
        buildCoarserLevels();
        firstDataAt.store (Time::getMillisecondCounterHiRes());
        readyAt.store (Time::getMillisecondCounterHiRes());
        state.store (State::ready);
        return;
    }

    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0)
    {
        state.store (State::missing);
        return;
    }

    const auto length = (int64) reader->lengthInSamples;
    const auto points = (length + basePoint - 1) / basePoint;
    auto& finest = levels[0];
    finest.samplesPerPoint = basePoint;
    finest.lowest.assign ((size_t) points, 0);
    finest.highest.assign ((size_t) points, 0);
    sampleRate.store (reader->sampleRate);
    lengthInSamples.store (length);
    levelsReady.store (1, std::memory_order_release);

    // Read a second or so at a time; the highest and lowest of every channel together make one picture.
    const auto channels = (int) jmin ((unsigned int) 2, reader->numChannels);
    constexpr int pointsPerBlock = 256;
    AudioBuffer<float> block (channels, basePoint * pointsPerBlock);

    for (int64 point = 0; point < points && ! abandoned.load(); point += pointsPerBlock)
    {
        const auto start = point * basePoint;
        const auto count = (int) jmin ((int64) block.getNumSamples(), length - start);

        if (! reader->read (&block, 0, count, start, true, channels > 1))
            break;

        for (int p = 0; p * basePoint < count; ++p)
        {
            const auto n = jmin (basePoint, count - p * basePoint);
            auto range = FloatVectorOperations::findMinAndMax (block.getReadPointer (0, p * basePoint), n);

            if (channels > 1)
                range = range.getUnionWith (FloatVectorOperations::findMinAndMax (block.getReadPointer (1, p * basePoint), n));

            finest.lowest[(size_t) (point + p)] = toByte (range.getStart());
            finest.highest[(size_t) (point + p)] = toByte (range.getEnd());
        }

        pointsDone.store (jmin (points, point + pointsPerBlock), std::memory_order_release);

        if (point == 0)
            firstDataAt.store (Time::getMillisecondCounterHiRes());
    }

    if (abandoned.load())
        return;

    pointsDone.store (points, std::memory_order_release);
    buildCoarserLevels();
    readyAt.store (Time::getMillisecondCounterHiRes());
    state.store (State::ready);
    writeSaved (savedFile());
}

//==============================================================================
PeakStore::PeakStore (AudioFormatManager& f)  : formats (f) {}

PeakStore::~PeakStore()
{
    clear();
}

void PeakStore::clear()
{
    for (auto& entry : files)
        entry.second->abandoned.store (true);

    pool.removeAllJobs (true, 10000);
    files.clear();
    stopTimer();
}

double PeakStore::firstPictureMs() const
{
    auto first = 0.0;

    for (auto& entry : files)
        if (const auto at = entry.second->firstDataAt.load(); at > 0.0)
            first = first > 0.0 ? jmin (first, at) : at;

    return first > 0.0 ? first - began : 0.0;
}

double PeakStore::allPicturesMs() const
{
    auto last = 0.0;

    for (auto& entry : files)
    {
        if (entry.second->state.load() == PeakFile::State::loading)
            return 0.0;

        last = jmax (last, entry.second->readyAt.load());
    }

    return last > 0.0 ? last - began : 0.0;
}

std::shared_ptr<PeakFile> PeakStore::get (const File& file)
{
    const auto key = file.getFullPathName();
    auto& entry = files[key];

    // A file that could not be read is looked at again only once it has changed (a recording that has
    // just been finished, or a missing file put back).
    if (entry != nullptr && entry->state.load() == PeakFile::State::missing
        && (file.getSize() != entry->size || file.getLastModificationTime() != entry->modified))
        entry = nullptr;

    if (entry == nullptr)
    {
        entry = std::make_shared<PeakFile> (file);
        entry->size = file.getSize();
        entry->modified = file.getLastModificationTime();

        if (! file.existsAsFile())
        {
            entry->state.store (PeakFile::State::missing);
            return entry;
        }

        if (began <= 0.0 || ! isTimerRunning())
            began = Time::getMillisecondCounterHiRes();

        pool.addJob ([peaks = entry, this] { peaks->load (formats); });
        startTimer (100);
    }

    return entry;
}

void PeakStore::timerCallback()
{
    int64 seen = 0;
    auto loading = false;

    for (auto& entry : files)
    {
        const auto state = entry.second->state.load();
        seen += entry.second->pointsDone.load() + (state == PeakFile::State::ready ? 1 : 0) + (state == PeakFile::State::missing ? 2 : 0);
        loading = loading || state == PeakFile::State::loading;
    }

    if (seen != lastSeen)
    {
        lastSeen = seen;

        if (onProgress != nullptr)
            onProgress();
    }

    if (! loading)
        stopTimer();
}
}
