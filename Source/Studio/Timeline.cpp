#include "Timeline.h"
#include "../Engine.h"
#include "../PanLaw.h"

namespace studio
{
namespace
{
/** Moves a value towards a target by no more than `most`. */
float towards (float value, float target, float most) noexcept
{
    return target > value ? jmin (target, value + most) : jmax (target, value - most);
}

/** Track volume and pan as the gain of each side. Centre is full on both sides, so a recording plays back
    at the level it was made. The pan law is the one the Main mix and the players' mixes use (PanLaw.h).
*/
void sideGains (const TrackPlan& track, int64 t, float& left, float& right) noexcept
{
    const auto gain = Decibels::decibelsToGain (track.gainDb.at (t), -90.0f);
    panSides (track.pan.at (t), left, right);
    left *= gain;
    right *= gain;
}

bool silencedByRecording (const TrackPlan& track, const Timeline::Block& b) noexcept
{
    return (track.armed || (track.inBandFolder && b.bandPass)) && b.recordPass && b.pos >= b.muteFrom && b.pos < b.muteTo;
}
}

//==============================================================================
Source::Source (const File& f, AudioFormatManager& formats, double projectRate) : file (f)
{
    reader.reset (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0 || reader->numChannels == 0)
        return;

    // A recording that was cut off can have a header claiming more than the file holds: play what is there.
    sourceFrames = reader->lengthInSamples;

    if (const auto present = wavFramesOnDisk (file, false); present >= 0 && present < sourceFrames)
        sourceFrames = present;

    if (sourceFrames <= 0)
        return;

    channels = jmin (2, (int) reader->numChannels);
    ratio = reader->sampleRate / projectRate;
    resampled = std::abs (ratio - 1.0) > 1.0e-9;
    length = resampled ? (int64) std::floor ((double) sourceFrames / ratio) : sourceFrames;

    const auto pieces = (size_t) ((length + chunkFrames - 1) / chunkFrames);
    table = std::vector<std::atomic<Chunk*>> (pieces);

    for (auto& entry : table)
        entry.store (nullptr);

    wantedAt.assign (pieces, 0);
    usable = length > 0;
}

Source::~Source()
{
    for (auto& entry : table)
        delete entry.load();
}

bool Source::fetch (int64 from, int n, float* left, float* right) const noexcept
{
    auto complete = true;
    auto done = 0;

    while (done < n)
    {
        const auto at = from + done;

        if (at < 0 || at >= length)   // outside the recording: silence, and nothing to wait for
        {
            const auto count = at < 0 ? (int) jmin ((int64) (n - done), -at) : n - done;
            FloatVectorOperations::clear (left + done, count);
            FloatVectorOperations::clear (right + done, count);
            done += count;
            continue;
        }

        const auto index = (size_t) (at / chunkFrames);
        const auto within = (int) (at % chunkFrames);
        const auto count = jmin (n - done, chunkFrames - within);

        if (const auto* chunk = table[index].load (std::memory_order_acquire))
        {
            const auto* data = chunk->data.get();
            FloatVectorOperations::copy (left + done, data + within, count);
            FloatVectorOperations::copy (right + done, data + (channels > 1 ? chunkFrames : 0) + within, count);
        }
        else
        {
            FloatVectorOperations::clear (left + done, count);
            FloatVectorOperations::clear (right + done, count);
            complete = false;
        }

        done += count;
    }

    return complete;
}

bool Source::load (int index)
{
    const ScopedLock guard (readLock);

    if (! usable || ! isPositiveAndBelow (index, numChunks()))
        return false;

    if (isLoaded (index))
        return true;

    auto chunk = std::make_unique<Chunk>();
    chunk->data.calloc ((size_t) (channels * chunkFrames));
    float* sides[2] = { chunk->data.get(), chunk->data.get() + chunkFrames };
    const auto first = (int64) index * chunkFrames;

    if (! resampled)
    {
        AudioBuffer<float> view (sides, channels, chunkFrames);
        const auto count = (int) jmin ((int64) chunkFrames, sourceFrames - first);

        if (count > 0 && ! reader->read (&view, 0, count, first, true, true))
        {
            view.clear();   // unreadable: it plays as silence, and is not asked for again and again
            failures.fetch_add (1);
        }
    }
    else
    {
        // Made at another sample rate: each project sample is worked out from the four file samples around
        // where it falls (a smooth curve through them). Good enough to play; not a mastering-grade conversion.
        const auto sourceFirst = (int64) std::floor ((double) first * ratio) - 1;
        const auto sourceCount = (int) std::ceil ((double) chunkFrames * ratio) + 4;
        scratch.setSize (channels, sourceCount, false, false, true);
        scratch.clear();

        const auto readFrom = jmax ((int64) 0, sourceFirst);
        const auto readCount = (int) jmin ((int64) sourceCount - (readFrom - sourceFirst), sourceFrames - readFrom);

        if (readCount > 0 && ! reader->read (&scratch, (int) (readFrom - sourceFirst), readCount, readFrom, true, true))
        {
            scratch.clear();
            failures.fetch_add (1);
        }

        for (int ch = 0; ch < channels; ++ch)
        {
            const auto* in = scratch.getReadPointer (ch);

            for (int i = 0; i < chunkFrames; ++i)
            {
                const auto where = (double) (first + i) * ratio - (double) sourceFirst;
                const auto k = (int) where;
                const auto f = (float) (where - (double) k);
                const auto a = in[k - 1], b = in[k], c = in[jmin (k + 1, sourceCount - 1)], d = in[jmin (k + 2, sourceCount - 1)];
                sides[ch][i] = b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
            }
        }
    }

    table[(size_t) index].store (chunk.release(), std::memory_order_release);
    loaded.push_back (index);
    return true;
}

Source::Chunk* Source::unload (int index)
{
    const ScopedLock guard (readLock);
    loaded.erase (std::remove (loaded.begin(), loaded.end(), index), loaded.end());
    return table[(size_t) index].exchange (nullptr);
}

//==============================================================================
CaptureSink::CaptureSink (int numChannels, int capacityFrames)
    : channels (numChannels), fifo (capacityFrames)
{
    store.assign ((size_t) numChannels, std::vector<float> ((size_t) capacityFrames, 0.0f));
}

void CaptureSink::write (const float* const* data, int numAvailable, int from, int n) noexcept
{
    int start1, size1, start2, size2;
    fifo.prepareToWrite (n, start1, size1, start2, size2);

    for (int ch = 0; ch < channels; ++ch)
    {
        auto* dest = store[(size_t) ch].data();

        if (data == nullptr)   // silence
        {
            FloatVectorOperations::clear (dest + start1, size1);
            FloatVectorOperations::clear (dest + start2, size2);
        }
        else
        {
            const auto* source = data[jmin (ch, numAvailable - 1)] + from;
            FloatVectorOperations::copy (dest + start1, source, size1);
            FloatVectorOperations::copy (dest + start2, source + size1, size2);
        }
    }

    fifo.finishedWrite (size1 + size2);
}

void CaptureSink::push (const float* const* data, int numAvailable, int n) noexcept
{
    if ((gate != nullptr && ! *gate) || numAvailable <= 0)
        return;

    auto from = 0;

    if (const auto toSkip = skip.load (std::memory_order_relaxed); toSkip > 0)
    {
        from = (int) jmin ((int64) n, toSkip);
        skip.store (toSkip - from, std::memory_order_relaxed);
        n -= from;
    }

    const auto left = remaining.load (std::memory_order_relaxed);
    n = (int) jmin ((int64) n, left);

    if (n <= 0)
        return;

    remaining.store (left - n, std::memory_order_relaxed);

    // Silence owed for blocks that found the queue full goes in first, so the stream stays in order.
    if (debt > 0)
    {
        const auto pay = (int) jmin (debt, (int64) fifo.getFreeSpace());

        if (pay > 0)
        {
            write (nullptr, 0, 0, pay);
            debt -= pay;
        }
    }

    if (debt == 0 && fifo.getFreeSpace() >= n)
    {
        write (data, numAvailable, from, n);
        taken.fetch_add (n, std::memory_order_relaxed);
    }
    else   // no room (whoever empties the queue has fallen behind): this block becomes silence, later
    {
        debt += n;
        dropped.fetch_add (n, std::memory_order_relaxed);
    }

    owed.store (debt, std::memory_order_relaxed);
    auto loudest = 0.0f;

    for (int ch = 0; ch < jmin (channels, numAvailable); ++ch)
    {
        const auto range = FloatVectorOperations::findMinAndMax (data[ch] + from, n);
        loudest = jmax (loudest, -range.getStart(), range.getEnd());
    }

    if (loudest > peak.load (std::memory_order_relaxed))
        peak.store (loudest, std::memory_order_relaxed);
}

int CaptureSink::pull (AudioBuffer<float>& dest)
{
    const auto count = fifo.getNumReady();
    dest.setSize (channels, jmax (1, count), false, false, true);

    int start1, size1, start2, size2;
    fifo.prepareToRead (count, start1, size1, start2, size2);

    for (int ch = 0; ch < channels; ++ch)
    {
        const auto* source = store[(size_t) ch].data();
        FloatVectorOperations::copy (dest.getWritePointer (ch), source + start1, size1);
        FloatVectorOperations::copy (dest.getWritePointer (ch) + size1, source + start2, size2);
    }

    fifo.finishedRead (size1 + size2);
    return size1 + size2;
}

int64 wavFramesOnDisk (const File& file, bool mend)
{
    int64 dataAt = -1, total = 0, frames = 0, claimedFrames = 0;
    int frameBytes = 0;

    {
        FileInputStream in (file);
        total = in.openedOk() ? in.getTotalLength() : 0;
        char id[4] {};

        if (total < 12 || in.read (id, 4) != 4 || std::memcmp (id, "RIFF", 4) != 0)   // (not ours to judge: an RF64 file, say)
            return -1;

        in.readInt();

        if (in.read (id, 4) != 4 || std::memcmp (id, "WAVE", 4) != 0)
            return -1;

        while (in.getPosition() + 8 <= total)
        {
            if (in.read (id, 4) != 4)
                break;

            const auto size = (int64) (uint32) in.readInt();
            const auto at = in.getPosition();

            if (std::memcmp (id, "fmt ", 4) == 0)
            {
                in.readShort();
                const auto numChannels = (int) in.readShort();
                in.readInt();
                in.readInt();
                in.readShort();
                frameBytes = numChannels * ((int) in.readShort() / 8);
            }
            else if (std::memcmp (id, "data", 4) == 0)
            {
                if (frameBytes <= 0)
                    return -1;

                dataAt = at;
                const auto present = (total - at) / frameBytes;
                claimedFrames = size / frameBytes;
                frames = (claimedFrames == 0 || claimedFrames > present) ? present : claimedFrames;
                break;
            }

            in.setPosition (at + size + (size & 1));
        }
    }

    if (dataAt < 0)
        return -1;

    if (mend && frames != claimedFrames)
    {
        FileOutputStream out (file);   // (opens the file as it is, to write into it)

        if (out.openedOk())
        {
            const auto end = dataAt + frames * frameBytes;
            out.setPosition (end);
            out.truncate();
            out.setPosition (dataAt - 4);
            out.writeInt ((int) (uint32) (frames * frameBytes));
            out.setPosition (4);
            out.writeInt ((int) (uint32) (end - 8));
            out.flush();
        }
    }

    return frames;
}

void MidiSink::push (int64 at, const MidiMessage& m) noexcept
{
    if ((gate != nullptr && ! *gate) || m.getRawDataSize() > 3 || m.getRawDataSize() < 2 || m.getRawData()[0] >= 0xf0)
        return;   // (only channel messages: notes, controllers, pressure, bend, program)

    int start1, size1, start2, size2;
    fifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 + size2 < 1)
    {
        ++dropped;
        return;
    }

    auto& e = store[(size_t) (size1 > 0 ? start1 : start2)];
    e.at = at;
    e.bytes[0] = e.bytes[1] = e.bytes[2] = 0;
    std::memcpy (e.bytes, m.getRawData(), (size_t) m.getRawDataSize());
    fifo.finishedWrite (1);

    if (m.isNoteOn())
        peak.store (jmax (peak.load(), m.getFloatVelocity()));
}

void MidiSink::pull (std::vector<Event>& dest)
{
    int start1, size1, start2, size2;
    fifo.prepareToRead (fifo.getNumReady(), start1, size1, start2, size2);

    for (int i = 0; i < size1; ++i)   dest.push_back (store[(size_t) (start1 + i)]);
    for (int i = 0; i < size2; ++i)   dest.push_back (store[(size_t) (start2 + i)]);

    fifo.finishedRead (size1 + size2);
}

//==============================================================================
float Curve::at (int64 t) const noexcept
{
    if (points.empty())
        return fixed;

    if (t <= points.front().first)   return points.front().second;
    if (t >= points.back().first)    return points.back().second;

    const auto next = std::upper_bound (points.begin(), points.end(), t, [] (int64 value, const auto& p) { return value < p.first; });
    const auto& a = *(next - 1);
    const auto& b = *next;
    return a.second + (b.second - a.second) * (float) ((double) (t - a.first) / (double) (b.first - a.first));
}

bool renderClips (const TrackPlan& track, int64 pos, int n, float* left, float* right, float* spareL, float* spareR) noexcept
{
    FloatVectorOperations::clear (left, n);
    FloatVectorOperations::clear (right, n);
    auto complete = true;

    for (const auto& clip : track.clips)
    {
        if (clip.end <= pos || clip.start >= pos + n || clip.source == nullptr)
            continue;

        const auto from = jmax (pos, clip.start), to = jmin (pos + n, clip.end);
        const auto count = (int) (to - from), offset = (int) (from - pos);

        complete = clip.source->fetch (clip.fileStart + (from - clip.start), count, spareL, spareR) && complete;

        const auto fadingIn = clip.fadeIn > 0 && from < clip.start + clip.fadeIn;
        const auto fadingOut = clip.fadeOut > 0 && to > clip.end - clip.fadeOut;

        if (! (fadingIn || fadingOut))
        {
            FloatVectorOperations::addWithMultiply (left + offset, spareL, clip.gain, count);
            FloatVectorOperations::addWithMultiply (right + offset, spareR, clip.gain, count);
            continue;
        }

        for (int i = 0; i < count; ++i)
        {
            const auto t = from + i;
            auto gain = clip.gain;

            if (fadingIn && t < clip.start + clip.fadeIn)      gain *= (float) (t - clip.start) / (float) clip.fadeIn;
            if (fadingOut && t >= clip.end - clip.fadeOut)     gain *= (float) (clip.end - t) / (float) clip.fadeOut;

            left[offset + i] += spareL[i] * gain;
            right[offset + i] += spareR[i] * gain;
        }
    }

    return complete;
}

//==============================================================================
Timeline::Timeline (Transport& t) : Thread ("Live Room studio loader"), transport (t)
{
    inputPointers.resize (256);
    outputPointers.resize (256);
    startThread();
}

Timeline::~Timeline()
{
    stopThread (4000);
    collect (true);
}

void Timeline::attach (AudioProcessorPlayer& p, AudioProcessorGraph& g)
{
    player = &p;
    graph = &g;
}

double Timeline::beatsAt (int64 position) const
{
    return (double) position * (double) transport.bpm.load() / (60.0 * rate());
}

int64 Timeline::position() const
{
    const auto asked = locating.load();
    return asked >= 0 ? asked : shownPos.load();
}

//==============================================================================
void Timeline::send (const Command& c)
{
    const ScopedLock guard (commandLock);
    int start1, size1, start2, size2;
    commandFifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 + size2 > 0)
    {
        commands[(size_t) (size1 > 0 ? start1 : start2)] = c;
        commandFifo.finishedWrite (1);
    }
    else if (c.type == Command::start)
    {
        --pendingStarts;   // the queue is full (the device has stopped calling): the request is dropped
    }
}

void Timeline::go (const Start& what)
{
    Command c;
    c.type = Command::start;
    c.what = what;
    c.serial = nextSerial++;
    ++pendingStarts;

    if (what.pos >= 0)
        locating.store (what.pos);   // also tells the loader to keep that place in memory

    {
        const ScopedLock guard (startLock);
        waitingStarts.push_back (c);
    }

    notify();   // the loader reads in what will be heard there, then passes the command on
}

void Timeline::stop()
{
    Command c;
    c.type = Command::halt;
    c.serial = nextSerial++;
    send (c);
}

void Timeline::takeCommands()
{
    while (commandFifo.getNumReady() > 0)
    {
        int start1, size1, start2, size2;
        commandFifo.prepareToRead (1, start1, size1, start2, size2);
        const auto c = commands[(size_t) (size1 > 0 ? start1 : start2)];
        commandFifo.finishedRead (1);

        if (c.type == Command::halt)
        {
            haltSerial = c.serial;

            if (state == 2)   // still counting in: nothing has sounded yet
            {
                state = 0;
                flushNext = true;
            }
            else if (state == 1)
            {
                if (afterFade == After::jump)   // a jump was on its way: stop first, and end up where it was going
                    relocate = jumpTo.pos;

                afterFade = After::stop;
            }
        }
        else
        {
            --pendingStarts;

            if (state == 1 && c.what.pos >= 0)   // playing: fade out, then jump there
            {
                if (afterFade == After::stop && ! (c.what.play && c.serial > haltSerial))
                {
                    relocate = c.what.pos;   // already stopping: just end up there
                }
                else
                {
                    afterFade = After::jump;
                    jumpTo = c.what;
                    jumpSerial = c.serial;
                    relocate = -1;
                }
            }
            else
            {
                apply (c.what, c.serial);
            }
        }
    }

    // A recording that was armed but never reached (stopped during the count-in or the run-up) is over.
    if (state == 0 && captureArmed && ! captureInRange && captureTailLeft == 0 && captureCount == 0)
    {
        captureArmed = false;
        captureStartPos.store (pos);
        captureEndPos.store (pos);
        captureSerial.fetch_add (1);
    }
}

void Timeline::apply (const Start& s, uint32 serial)
{
    const auto wasRolling = state == 1;

    if (s.pos >= 0)
    {
        pos = s.pos;
        flushNext = true;
        auto expected = s.pos;
        locating.compare_exchange_strong (expected, -1);
    }

    const auto play = s.play && serial > haltSerial;   // a stop pressed after this play was asked for wins

    if (play && s.capture && ! captureArmed && captureTailLeft == 0)
    {
        captureArmed = true;
        captureInRange = false;
        captureFrom = s.pos >= 0 ? s.captureFrom : pos;
        captureTo = s.captureTo;
        muteFrom = s.pos >= 0 ? s.muteFrom : pos;
        muteTo = s.muteTo;
        captureTail = s.captureTail;
        captureCount = 0;
    }

    if (wasRolling)
    {
        if (s.pos >= 0)   // a jump while playing: carry on from the new place
        {
            fade = 0.0f;
            transport.beats.store (beatsAt (pos));
            transport.resync.store (true);
        }
    }
    else if (play)
    {
        fade = 0.0f;

        if (s.countIn > 0)
        {
            state = 2;
            countInLeft = s.countIn;
            transport.beats.store (beatsAt (pos) - (double) s.countIn * (double) transport.bpm.load() / (60.0 * rate()));
        }
        else
        {
            state = 1;
            transport.beats.store (beatsAt (pos));
        }

        transport.resync.store (true);
    }
    else
    {
        transport.beats.store (beatsAt (pos));
    }
}

//==============================================================================
struct Timeline::Render
{
    virtual ~Render() = default;
    virtual void render (int offset, int numSamples) = 0;
};

void Timeline::makeBlocks (int numSamples, Render& render)
{
    const auto* snapshot = liveSnapshot.load (std::memory_order_acquire);
    const auto latency = graphLatency.load (std::memory_order_relaxed);
    transport.clickDelay.store (latency);

    const auto loopShown = snapshot != nullptr && snapshot->loopOn && ! offline;
    transport.looping.store (loopShown);

    if (loopShown)
    {
        transport.loopStart.store (snapshot->loopStart);
        transport.loopEnd.store (snapshot->loopEnd);
    }

    if (! offline)
        takeCommands();

    auto remaining = numSamples, offset = 0;

    while (remaining > 0)
    {
        auto chunk = remaining;
        auto step = 0.0f;
        auto inLoopTail = false;

        // The loop is honoured only if it is long enough to fade out of and into, and never while recording.
        const auto looping = snapshot != nullptr && snapshot->loopOn && ! offline && ! (captureArmed || captureTailLeft > 0)
                             && snapshot->loopEnd - snapshot->loopStart >= 4 * fadeLength;

        if (state == 2)
        {
            chunk = (int) jmin ((int64) chunk, countInLeft);
        }
        else if (state == 1)
        {
            if (looping && pos < snapshot->loopEnd)
            {
                const auto fadeFrom = snapshot->loopEnd - fadeLength;
                inLoopTail = pos >= fadeFrom;
                chunk = (int) jmin ((int64) chunk, (inLoopTail ? snapshot->loopEnd : fadeFrom) - pos);
            }

            const auto target = (afterFade != After::nothing || inLoopTail) ? 0.0f : 1.0f;

            if (fade != target)
            {
                step = (target > fade ? 1.0f : -1.0f) / (float) fadeLength;
                chunk = jmin (chunk, jmax (1, (int) std::ceil (std::abs (target - fade) * (float) fadeLength - 1.0e-3f)));
            }

            if (captureArmed)
            {
                if (pos < captureFrom)       chunk = (int) jmin ((int64) chunk, captureFrom - pos);
                else if (pos < captureTo)    chunk = (int) jmin ((int64) chunk, captureTo - pos);
            }
        }

        // Recording: the taps run while the playhead is inside the stretch being recorded, and then for a
        // little longer, because what the player did at the end is still on its way in.
        const auto inRange = state == 1 && captureArmed && pos >= captureFrom && pos < captureTo;

        if (inRange && ! captureInRange)
        {
            if (captureCount == 0)
                captureStartPos.store (pos);

            captureActive.store (true);
        }
        else if (captureInRange && ! inRange)
        {
            captureEndPos.store (pos);
            captureArmed = false;
            captureTailLeft = jmax ((int64) 1, captureTail);
        }

        captureInRange = inRange;

        if (! inRange && captureTailLeft > 0)
            chunk = (int) jmin ((int64) chunk, captureTailLeft);

        now.snapshot = snapshot;
        now.pos = pos;
        now.rolling = state == 1;
        now.flush = flushNext;
        now.capturing = inRange || captureTailLeft > 0;
        now.captureIndex = captureCount;
        now.recordPass = captureArmed || captureTailLeft > 0;
        now.bandPass = bandPass.load (std::memory_order_relaxed);
        now.muteFrom = muteFrom;
        now.muteTo = muteTo;
        now.fade = fade;
        now.fadeStep = step;
        now.offline = offline;
        now.graphLatency = latency;
        flushNext = false;

        transport.samples.store (pos);
        transport.drive.store (state);
        transport.recording.store (now.capturing);
        shownPos.store (pos);
        mode.store (state);

        render.render (offset, chunk);

        if (now.capturing)
        {
            captureCount += chunk;

            if (! inRange && (captureTailLeft -= chunk) <= 0)
            {
                captureTailLeft = 0;
                captureActive.store (false);
                captureSerial.fetch_add (1);
            }
        }

        if (state == 2)
        {
            if ((countInLeft -= chunk) <= 0)
            {
                state = 1;
                fade = 0.0f;
                transport.beats.store (beatsAt (pos));   // the count-in ends exactly on the place it led up to
            }
        }
        else if (state == 1)
        {
            pos += chunk;
            fade = jlimit (0.0f, 1.0f, fade + step * (float) chunk);

            if (fade < 1.0e-4f)          fade = 0.0f;
            if (fade > 1.0f - 1.0e-4f)   fade = 1.0f;

            if (afterFade != After::nothing && fade <= 0.0f)
            {
                const auto what = std::exchange (afterFade, After::nothing);

                if (what == After::stop)
                {
                    state = 0;
                    flushNext = true;

                    if (const auto goTo = std::exchange (relocate, (int64) -1); goTo >= 0)
                    {
                        pos = goTo;
                        auto expected = goTo;
                        locating.compare_exchange_strong (expected, -1);
                        transport.beats.store (beatsAt (pos));
                    }
                }
                else
                {
                    apply (jumpTo, jumpSerial);
                }
            }
            else if (inLoopTail && pos >= snapshot->loopEnd && fade <= 0.0f)
            {
                pos = snapshot->loopStart;
                flushNext = true;
                transport.beats.store (beatsAt (pos));
                transport.resync.store (true);
            }
        }

        offset += chunk;
        remaining -= chunk;
    }

    transport.samples.store (pos);
    transport.drive.store (state);
    shownPos.store (pos);
    mode.store (state);
}

//==============================================================================
void Timeline::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs, float* const* outputs, int numOutputs,
                                                 int numSamples, const AudioIODeviceCallbackContext& context)
{
   #if JUCE_WINDOWS
    // Windows only (docs/windows-port-plan.md 2.5; the Mac's arithmetic is not touched): numbers too small for a float's
    // ordinary form (below about 1.2e-38, the end of every decay) are off for the whole device block, taken as 0 and
    // never made. On a PC's processor a sum or a product that meets one can take many times longer (Intel's above
    // all; on the owner's Ryzen 5 3600X a third more through a one-pole filter), and the mixes, the limiters, the
    // Studio's tracks and every hosted plugin ran with them on; the amp alone switched them off (Amp.cpp,
    // Processor::processBlock, which now nests inside this one). Two bits of this thread's own control register
    // (MXCSR: flush to zero, denormals are zero), set here and put back as they were when the block is done: the
    // driver's thread is handed back as it came. No heap, no lock, nothing shared. An export is not the audio thread
    // and does not come through here: renderOffline has the same line of its own (docs/realtime-rules.md 9.1), so a
    // song is written down in the arithmetic it is played in. Tests/denormal_blocks.py.
    const ScopedNoDenormals noDenormals;
   #endif

    blockCount.fetch_add (1);   // odd: a block is being made
    const auto started = Time::getHighResolutionTicks();
    studioTicks = 0;

    struct DeviceRender final : Render
    {
        void render (int offset, int n) override
        {
            for (int i = 0; i < numIns; ++i)    owner->inputPointers[(size_t) i] = ins[i] + offset;
            for (int i = 0; i < numOuts; ++i)   owner->outputPointers[(size_t) i] = outs[i] + offset;

            owner->player->audioDeviceIOCallbackWithContext (owner->inputPointers.data(), numIns, owner->outputPointers.data(), numOuts, n, *context);
        }

        Timeline* owner = nullptr;
        const float* const* ins = nullptr;
        float* const* outs = nullptr;
        int numIns = 0, numOuts = 0;
        const AudioIODeviceCallbackContext* context = nullptr;
    };

    if (player != nullptr && numInputs <= (int) inputPointers.size() && numOutputs <= (int) outputPointers.size())
    {
        DeviceRender render;
        render.owner = this;
        render.ins = inputs;
        render.outs = outputs;
        render.numIns = numInputs;
        render.numOuts = numOutputs;
        render.context = &context;
        makeBlocks (numSamples, render);
    }

    if (muteOutput || player == nullptr)
        for (int i = 0; i < numOutputs; ++i)
            FloatVectorOperations::clear (outputs[i], numSamples);

    const auto took = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - started);
    const auto micros = (int) (took * 1.0e6);

    blockMicros.fetch_add (micros, std::memory_order_relaxed);
    blockNanos.fetch_add ((int64) (took * 1.0e9), std::memory_order_relaxed);

    if (micros > slowestBlockMicros.load (std::memory_order_relaxed))
        slowestBlockMicros.store (micros, std::memory_order_relaxed);

    if ((double) micros > 1.0e6 * (double) numSamples / rate())
        lateBlocks.fetch_add (1, std::memory_order_relaxed);

    const auto ours = (int) (Time::highResolutionTicksToSeconds (studioTicks) * 1.0e6);
    studioMicros.fetch_add (ours, std::memory_order_relaxed);
    studioNanos.fetch_add ((int64) (Time::highResolutionTicksToSeconds (studioTicks) * 1.0e9), std::memory_order_relaxed);

    if (ours > slowestStudioMicros.load (std::memory_order_relaxed))
        slowestStudioMicros.store (ours, std::memory_order_relaxed);

    blocksMade.fetch_add (1, std::memory_order_relaxed);
    blockCount.fetch_add (1);   // even: done
}

void Timeline::audioDeviceAboutToStart (AudioIODevice* device)
{
    sampleRate.store (device->getCurrentSampleRate() > 0.0 ? device->getCurrentSampleRate() : 48000.0);
    fadeLength = jmax (16, roundToInt (rate() * jumpFadeSeconds));

    if (player != nullptr)
        player->audioDeviceAboutToStart (device);
}

void Timeline::audioDeviceStopped()
{
    if (player != nullptr)
        player->audioDeviceStopped();
}

void Timeline::audioDeviceError (const String& message)
{
    if (player != nullptr)
        player->audioDeviceError (message);
}

//==============================================================================
void Timeline::beginOffline (int64 from, double newRate, int blockSize)
{
    // The device is not calling while this is used, so the audio thread's state is ours to set.
    sampleRate.store (newRate);
    fadeLength = jmax (16, roundToInt (newRate * jumpFadeSeconds));
    offline = true;
    state = 1;
    pos = from;
    fade = 1.0f;
    afterFade = After::nothing;
    captureArmed = captureInRange = false;
    captureTailLeft = 0;
    flushNext = true;
    locating.store (-1);
    shownPos.store (from);
    transport.beats.store (beatsAt (from));
    transport.resync.store (true);

    const auto channels = graph != nullptr ? jmax (2, graph->getTotalNumInputChannels(), graph->getTotalNumOutputChannels()) : 2;
    offlineBuffer.setSize (channels, blockSize);
    offlineMidi.ensureSize (2048);
}

void Timeline::renderOffline (int numSamples)
{
   #if JUCE_WINDOWS
    // Windows only, as at the top of audioDeviceIOCallbackWithContext (docs/realtime-rules.md 9.1): an export runs the
    // same graph on a thread of its own, and is made in the arithmetic the song is played in. Without the line a
    // song's tails and silences through the track effects would be worked out in numbers below a float's ordinary
    // form (many times slower on a processor that stalls on them), and a 32-bit float file could hold numbers the
    // live Main mix never held. Set here and put back when the block is done; the first line, nothing above it.
    const ScopedNoDenormals noDenormals;
   #endif

    struct OfflineRender final : Render
    {
        void render (int, int n) override
        {
            AudioBuffer<float> view (owner->offlineBuffer.getArrayOfWritePointers(), owner->offlineBuffer.getNumChannels(), n);
            view.clear();
            owner->offlineMidi.clear();
            owner->graph->processBlock (view, owner->offlineMidi);
        }

        Timeline* owner = nullptr;
    };

    blockCount.fetch_add (1);
    OfflineRender render;
    render.owner = this;
    makeBlocks (jmin (numSamples, offlineBuffer.getNumSamples()), render);
    blockCount.fetch_add (1);
}

void Timeline::endOffline()
{
    offline = false;
    state = 0;
    fade = 1.0f;
    flushNext = true;
    mode.store (0);
    transport.drive.store (0);
}

//==============================================================================
void Timeline::setSnapshot (std::shared_ptr<const Snapshot> next)
{
    std::shared_ptr<const Snapshot> old;

    {
        const ScopedLock guard (snapshotLock);
        old = std::exchange (heldSnapshot, next);
    }

    liveSnapshot.store (next.get(), std::memory_order_release);
    retire (std::const_pointer_cast<Snapshot> (old));
    notify();
}

std::shared_ptr<const Snapshot> Timeline::snapshot() const
{
    const ScopedLock guard (snapshotLock);
    return heldSnapshot;
}

void markNotes (Snapshot& next, const Snapshot* previous)
{
    static std::atomic<uint64> lastMark { 0 };   // (one count for every track of every song: a mark is never given twice)

    const auto sameEvent = [] (const MidiEvent& a, const MidiEvent& b)
    {
        return a.t == b.t && a.bytes[0] == b.bytes[0] && a.bytes[1] == b.bytes[1] && a.bytes[2] == b.bytes[2];
    };

    for (auto& track : next.tracks)
    {
        track.notesMark = 0;

        if (track.kind != TrackPlan::Kind::midi)
            continue;

        if (previous != nullptr)
            for (const auto& was : previous->tracks)
                if (was.id == track.id)
                {
                    if (was.kind == TrackPlan::Kind::midi && was.notesMark != 0 && was.memberId == track.memberId
                        && was.spans == track.spans
                        && std::equal (was.events.begin(), was.events.end(), track.events.begin(), track.events.end(), sameEvent))
                        track.notesMark = was.notesMark;

                    break;
                }

        if (track.notesMark == 0)
            track.notesMark = ++lastMark;
    }
}

void Timeline::retire (std::shared_ptr<void> thing)
{
    if (thing == nullptr)
        return;

    const ScopedLock guard (retireLock);
    retired.push_back ({ std::move (thing), blockCount.load() });
}

void Timeline::collect (bool everything)
{
    std::vector<Retired> finished;

    {
        const ScopedLock guard (retireLock);

        for (size_t i = retired.size(); i-- > 0;)
            if (everything || passed (retired[i].stamp))
            {
                finished.push_back (std::move (retired[i]));
                retired.erase (retired.begin() + (std::ptrdiff_t) i);
            }
    }
}   // freed here, outside the lock

void Timeline::waitForAudioThread() const
{
    const auto stamp = blockCount.load();

    for (int i = 0; i < 2000 && ! passed (stamp); ++i)   // two seconds at most: a device that has hung must not hang the app
        Thread::sleep (1);
}

//==============================================================================
bool Timeline::loadFor (const Snapshot& snap, int64 from, int64 to, uint32 pass, bool mayStop)
{
    auto budget = 24;   // at most this many pieces before looking again at where the playhead is

    for (const auto& track : snap.tracks)
        for (const auto& clip : track.clips)
        {
            if (clip.source == nullptr || ! clip.source->usable || clip.end <= from || clip.start >= to)
                continue;

            auto& source = *clip.source;
            const auto fileFrom = clip.fileStart + (jmax (from, clip.start) - clip.start);
            const auto fileTo = clip.fileStart + (jmin (to, clip.end) - clip.start);
            const auto first = (int) jlimit ((int64) 0, (int64) source.numChunks() - 1, fileFrom / Source::chunkFrames);
            const auto last = (int) jlimit ((int64) 0, (int64) source.numChunks() - 1, (fileTo - 1) / Source::chunkFrames);

            for (int i = first; i <= last; ++i)
            {
                source.wantedAt[(size_t) i] = pass;

                if (! source.isLoaded (i) && (! mayStop || budget > 0))
                {
                    source.load (i);
                    --budget;
                }
            }
        }

    return budget > 0;
}

static CriticalSection& loadingLock()
{
    static CriticalSection lock;   // one thread at a time decides what is loaded
    return lock;
}

bool Timeline::ensureLoaded (int64 from, int64 to)
{
    const auto snap = snapshot();

    if (snap == nullptr)
        return true;

    const ScopedLock guard (loadingLock());
    return loadFor (*snap, from, to, loaderPass, false);
}

void Timeline::keepLoaded()
{
    const auto snap = snapshot();

    if (snap == nullptr)
        return;

    const ScopedLock guard (loadingLock());
    const auto pass = ++loaderPass;
    const auto ahead = (int64) (rate() * readAheadSeconds), behind = (int64) (rate() * 0.25);

    // What must be in memory: around the playhead, and wherever playback may suddenly go next.
    std::array<int64, 4> anchors { shownPos.load(), locating.load(), snap->loopOn ? snap->loopStart : -1, home.load() };
    auto finished = true;

    for (const auto anchor : anchors)
        if (anchor >= 0)
            finished = loadFor (*snap, anchor - behind, anchor + ahead, pass, true) && finished;

    if (! finished)
    {
        notify();   // more to read: come straight back
        return;
    }

    for (const auto& source : snap->sources)
    {
        const auto held = source->loaded;

        for (const auto index : held)
            if (source->wantedAt[(size_t) index] != pass)
                retire (std::shared_ptr<Source::Chunk> (source->unload (index)));
    }
}

void Timeline::run()
{
    while (! threadShouldExit())
    {
        std::vector<Command> starts;

        {
            const ScopedLock guard (startLock);
            starts.swap (waitingStarts);
        }

        for (const auto& c : starts)
        {
            if (c.what.pos >= 0)
                ensureLoaded (c.what.pos, c.what.pos + (int64) (rate() * 1.0));

            send (c);
        }

        keepLoaded();
        collect (false);
        wait (20);
    }
}

//==============================================================================
StudioMix::StudioMix (Timeline& t)
    : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::discreteChannels (nodeChannels), true)   // (the first outputChannels of them are never wired: Timeline.h, THE NODE'S CHANNELS)
                                       .withOutput ("Out", AudioChannelSet::discreteChannels (outputChannels))),
      timeline (t)
{
}

void StudioMix::prepareToPlay (double rate, int blockSize)
{
    scratch.setSize (4, jmax (8192, blockSize));
    effectScratch.setSize (mostEffectChannels, jmax (8192, blockSize));
    busScratch.setSize ((mostBuses + 1) * 2, jmax (8192, blockSize));
    inputScratch.setSize (1 + mostTestInputs, jmax (8192, blockSize));
    inputScratch.clear();   // (channel 0 is the silence a tap is given for a channel that is not there: never written)
    tapScratch.setSize (2, jmax (8192, blockSize));
    noMidi.ensureSize (256);
    monitorStep = (float) (1.0 / jmax (1.0, rate * monitorSeconds));
}

bool StudioMix::attachInputTap (CaptureSink& sink, int left, int right)
{
    for (int i = 0; i < mostInputTaps; ++i)
        if (auto& tap = inputTaps[i]; tap.sink.load (std::memory_order_acquire) == nullptr)
        {
            tap.left.store (left, std::memory_order_relaxed);     // (its channels first: the audio thread reads them only
            tap.right.store (right, std::memory_order_relaxed);   //  after it has seen the sink)
            tap.sink.store (&sink, std::memory_order_release);
            tapsInUse.store (jmax (i + 1, tapsInUse.load (std::memory_order_relaxed)), std::memory_order_release);
            return true;
        }

    return false;
}

void StudioMix::detachInputTaps()
{
    for (auto& tap : inputTaps)
        tap.sink.store (nullptr, std::memory_order_release);

    tapsInUse.store (0, std::memory_order_release);
}

/*  The interface's inputs for this block, before anything is played: where each channel's samples are (inputNow),
    a test copy's made-up signals in their place, the meters and the recording taps. Input n is the block's channel
    firstInputChannel + n: the inputs come in after the node's outputs, so none of them is on a channel the node
    plays out of. `wanted`: a track may hear its input in this block. Returns whether inputNow may be used by the
    tracks. Nothing is read, heard or captured while a file is rendered (Block::offline).

    Nothing here writes to the block's channels: from firstInputChannel on they are the graph's own buffers, which
    the players' feeds read too.
*/
bool StudioMix::takeInputs (AudioBuffer<float>& buffer, const Timeline::Block& b, int n, bool wanted)
{
    const auto taps = jmin (mostInputTaps, tapsInUse.load (std::memory_order_acquire));
    const auto metered = meteredInputs.load (std::memory_order_relaxed);

    if (b.offline || n <= 0 || ! (wanted || taps > 0 || metered != 0))
        return false;

    const auto channels = buffer.getNumChannels();
    const auto fits = n <= inputScratch.getNumSamples();   // (a block larger than was made ready for: nothing is allocated here)

    for (int ch = 0; ch < inputChannels; ++ch)
        inputNow[ch] = firstInputChannel + ch < channels ? buffer.getReadPointer (firstInputChannel + ch) : nullptr;

    if (fits && testInputsOn.load (std::memory_order_relaxed) > 0)
        for (int i = 0; i < mostTestInputs; ++i)
        {
            auto& test = testInputs[i];
            const auto channel = test.channel.load (std::memory_order_relaxed);
            const auto mode = test.signal.mode.load (std::memory_order_relaxed);

            if (! isPositiveAndBelow (channel, inputChannels) || mode == TestSignal::off)
                continue;

            auto* made = inputScratch.getWritePointer (1 + i);
            FloatVectorOperations::clear (made, n);
            const auto level = test.signal.level.load();

            if (mode == TestSignal::impulses && b.rolling)   // (as MemberFeed's: the same samples for the same period and delay)
            {
                const auto period = jmax ((int64) 1, test.signal.period.load());
                const auto first = b.pos - test.signal.delay.load();

                for (auto t = ((first + period - 1) / period) * period; t < first + n; t += period)
                    if (t >= first && t >= 0)
                        made[(int) (t - first)] = level;
            }
            else if (mode == TestSignal::sine)
            {
                const auto step = MathConstants<double>::twoPi * (double) test.signal.frequency.load() / getSampleRate();

                for (int k = 0; k < n; ++k, test.phase += step)
                    made[k] = level * (float) std::sin (test.phase);

                test.phase = std::fmod (test.phase, MathConstants<double>::twoPi);
            }

            inputNow[channel] = made;
        }

    if (metered != 0)
        for (int ch = 0; ch < inputChannels; ++ch)
            if (const auto* in = inputNow[ch]; in != nullptr && ((metered >> ch) & 1) != 0)
            {
                const auto range = FloatVectorOperations::findMinAndMax (in, n);
                const auto loudest = jmax (-range.getStart(), range.getEnd());

                if (loudest > inputPeaks[(size_t) ch].load (std::memory_order_relaxed))
                    inputPeaks[(size_t) ch].store (loudest, std::memory_order_relaxed);
            }

    // The recording taps: every block, whatever the snapshot holds (docs/realtime-rules.md 3.6).
    for (int i = 0; i < taps; ++i)
        if (auto* sink = inputTaps[i].sink.load (std::memory_order_acquire))
        {
            const auto left = inputTaps[i].left.load (std::memory_order_relaxed);
            const auto right = inputTaps[i].right.load (std::memory_order_relaxed);
            const auto* silence = fits ? inputScratch.getReadPointer (0) : nullptr;
            const auto at = [this, silence] (int channel)
            {
                const auto* in = isPositiveAndBelow (channel, inputChannels) ? inputNow[channel] : nullptr;
                return in != nullptr ? in : silence;   // (a channel that is not there is silence: the file keeps its time)
            };
            const float* both[2] = { at (left), right >= 0 ? at (right) : nullptr };

            if (both[0] != nullptr && (right < 0 || both[1] != nullptr))
                sink->push (both, right >= 0 ? 2 : 1, n);
        }

    return wanted && fits;
}

/*  One track on its way to the players' mixes, while the song has parts (docs/stem-split-plan.md, step E1): what
    renderTrack has just left in scratch 0-1 (the track after its own effects, level, pan, mute and solo; before any
    bus and the Song master) is added to the pair of its part, or, if it is no part, to the Song channel's pair.
    The Main mix is not touched by any of this.

      - Held back first by the delay of the effects it has yet to pass on its way to the Main mix (TrackPlan::tapDelay,
        none for most tracks), so it stands on the same sample in the players' mixes as in the Main mix. A track that
        gave nothing in this block (`rendered` false) is run on with silence while its delay still holds sound.
      - Then its share (TrackState::tapGate), which moves by time, the whole way in jumpFadeSeconds (`gateMove` is this
        block's part of that): to nothing while the bus it plays into or the Song master is muted or soloed away, and
        to nothing and back when the track is given another part or none, the other pair taken up only at nothing. A
        track not tapped in the chunk before begins where it belongs: the start it comes with has a fade of its own.
        The one start that has none is the song's first part being given while it plays: a part then begins at
        `shareNow`, the Song channel's own share on its way up (mix), and rises with it.
      - A delay line is never changed under a sound. Before a snapshot that gives the track another line (or one
        where it had none, or none where it had one) is handed over, the message thread says which line is coming
        (TrackState::tapAwait) and the share goes to nothing on the line the track has (the taps' hold, Timeline.h);
        a block that leaves a held track still heard says so (tapHeldHeard). When the other line is here the share
        is at nothing (or is put there: the hold gave up, and this is the cut it would have been), stays there
        until the line has been given its whole length (tapFill), and then comes up by time like any other. The
        same for a track first tapped while the song plays (`fromNothing` false) through a line: what an empty line
        gives is silence and then the sound at full size. A start of the timeline needs none of it: the sound that
        goes into the line has the timeline's own fade.

    Nothing is allocated; the delay's memory was made with the snapshot.
*/
void StudioMix::tap (const TrackPlan& track, bool rendered, int n, float gateMove, float shareNow, bool fromNothing, AudioBuffer<float>& buffer)
{
    auto& st = *track.state;
    auto* delay = track.tapDelay.get();

    if (! rendered && (delay == nullptr || delay->owed <= 0))
        return;

    const auto wanted = isPositiveAndBelow (track.part, parts) ? track.part : -1;
    const auto line = delay != nullptr ? delay->id : 0;
    const auto awaited = st.tapAwait.load (std::memory_order_acquire);
    const auto held = awaited >= 0 && awaited != line;   // (the next snapshot brings another line: nothing of this one is to be sounding when it does)

    if (st.tapChunk != chunkNow - 1)
    {
        st.tapDest = wanted;
        st.tapLine = line;
        st.tapFill = delay != nullptr && ! fromNothing ? delay->length : 0;
        st.tapGate = ! track.tapHeard || held || st.tapFill > 0 ? 0.0f : wanted >= 0 ? shareNow : 1.0f;
    }
    else if (st.tapLine != line)
    {
        st.tapLine = line;
        st.tapFill = delay != nullptr ? delay->length : 0;
        st.tapGate = 0.0f;
    }

    st.tapChunk = chunkNow;

    if (st.tapDest != wanted && st.tapGate <= 0.0f)
        st.tapDest = wanted;

    const auto open = st.tapDest == wanted && track.tapHeard && ! held && st.tapFill <= 0;
    const auto from = st.tapGate;
    const auto to = st.tapGate = towards (from, open ? 1.0f : 0.0f, gateMove);
    st.tapFill = jmax (0, st.tapFill - n);   // (this block gives the line n more, sound or silence)
    tapHeldHeard = tapHeldHeard || (held && to > 0.0f);
    const auto* left = rendered ? scratch.getReadPointer (0) : inputScratch.getReadPointer (0);    // (inputScratch 0: silence)
    const auto* right = rendered ? scratch.getReadPointer (1) : inputScratch.getReadPointer (0);

    if (delay != nullptr)
    {
        auto* heldL = delay->left.data();
        auto* heldR = delay->right.data();
        auto* lateL = tapScratch.getWritePointer (0);
        auto* lateR = tapScratch.getWritePointer (1);
        auto at = delay->at;

        for (int i = 0; i < n; ++i)
        {
            lateL[i] = heldL[at];
            lateR[i] = heldR[at];
            heldL[at] = left[i];
            heldR[at] = right[i];

            if (++at >= delay->length)
                at = 0;
        }

        delay->at = at;
        delay->owed = rendered ? delay->length : jmax (0, delay->owed - n);
        left = lateL;
        right = lateR;
    }

    if (from <= 0.0f && to <= 0.0f)
        return;

    const auto pair = st.tapDest < 0 ? (int) songPair : firstPartChannel + st.tapDest * 2;
    buffer.addFromWithRamp (pair, 0, left, n, from, to);
    buffer.addFromWithRamp (pair + 1, 0, right, n, from, to);
    fedPairs |= 1u << (st.tapDest + 1);
}

/*  One track (or bus) into scratch 0-1: its clips, what was played into it (a bus), its own input while that is
    heard (`inputs`: the block's input channels, or none), its effects, its volume and pan.
    Returns false if it gives nothing in this block.
*/
bool StudioMix::renderTrack (const TrackPlan& track, const Timeline::Block& b, int n, const float* inL, const float* inR, float gateMove,
                             const float* const* inputs)
{
    auto* left = scratch.getWritePointer (0);
    auto* right = scratch.getWritePointer (1);
    auto& st = *track.state;
    const auto hasEffects = ! track.effects.empty();
    const auto fed = inL != nullptr && inR != nullptr;   // a bus that something played into in this block

    // The track's own input (docs/track-inputs-plan.md 2.1, 2.2): which channels are heard, and how much of them at
    // each end of this block. The way between nothing and all of it takes monitorSeconds, counted in samples, so
    // it is as long however the block was cut. Another input is taken up only once the one before is heard no more.
    const float* liveL = nullptr;
    const float* liveR = nullptr;
    auto liveFrom = 0.0f, liveTo = 0.0f;

    // (A track that was not played in the chunk before this one, taken away and brought back by an undo, say,
    //  begins with its input at nothing whatever it was left at.)
    if (st.chunk != chunkNow - 1)
        st.monitorGain = 0.0f;

    st.chunk = chunkNow;

    if (inputs == nullptr)   // (a file being rendered, or nothing to hear anywhere)
    {
        st.monitorGain = 0.0f;
        st.heardL = st.heardR = -1;
    }
    else if (track.inL >= 0 || st.monitorGain > 0.0f)
    {
        if (st.monitorGain <= 0.0f)
        {
            st.heardL = track.inL;
            st.heardR = track.inR;
        }

        const auto at = [inputs] (int channel) { return isPositiveAndBelow (channel, inputChannels) ? inputs[channel] : nullptr; };
        liveL = at (st.heardL);
        liveR = st.heardR >= 0 ? at (st.heardR) : liveL;   // (one input: both sides)

        if (liveL == nullptr || liveR == nullptr)   // not among this block's channels: the device changed under the snapshot
        {
            liveL = liveR = nullptr;
            st.monitorGain = 0.0f;
        }
        else
        {
            const auto wanted = track.monitor && openNow && st.heardL == track.inL && st.heardR == track.inR;
            liveFrom = st.monitorGain;
            liveTo = st.monitorGain = towards (liveFrom, wanted ? 1.0f : 0.0f, (float) n * monitorStep);

            // For the inputs' hold an input is heard until what its effects still hold of it has come out too:
            // an effect that delays its sound gives the end of the fade that much later.
            // (`latency` is written by the message thread as it makes the next snapshot, before that is handed over:
            //  the most it was while the input was heard is what the effects in use may still hold.)
            if (liveFrom > 0.0f || liveTo > 0.0f)
            {
                const auto late = jmax (0, st.latency.load (std::memory_order_relaxed));
                st.owed = liveFrom > 0.0f ? jmax (st.owed, late) : late;
                st.sinceHeard = 0;
            }
            else
            {
                st.sinceHeard = jmin (1 << 30, st.sinceHeard + n);
            }

            anyInputHeard = anyInputHeard || liveTo > 0.0f || st.sinceHeard < st.owed;
        }
    }

    const auto live = liveL != nullptr && (liveFrom > 0.0f || liveTo > 0.0f);   // its input is in this block's sound
    const auto ownInput = track.inL >= 0 || live;

    // Its gate is set where mute and solo want it, not moved there, when the track is first seen and whenever nothing
    // of it is sounding as the block begins: a gate left open from the last time it played would let a muted
    // track's input through for the moment it takes to close.
    const auto idle = ! b.rolling && liveFrom <= 0.0f && ! (st.ringing && hasEffects);

    if (ownInput && (! st.met || idle))
        st.gate = track.audible ? 1.0f : 0.0f;

    st.met = true;

    if (! b.rolling)
    {
        // Stopped: nothing plays, except what effects are still sounding (a reverb's tail, a delay's echoes),
        // and a track's own input, which is heard stopped or rolling.
        if (! ((st.ringing && hasEffects) || fed || live))
        {
            st.ringing = false;
            return false;
        }

        FloatVectorOperations::clear (left, n);    // (silence in: only what the effects still hold comes out)
        FloatVectorOperations::clear (right, n);
    }

    // Effects deliver the sound late by their own delay (and those of the bus and the master it passes
    // through after), so the clips are read that much ahead: what comes out at the end is in time.
    const auto ahead = b.rolling ? (int64) jmax (0, st.latency.load (std::memory_order_relaxed)) : (int64) 0;

    // An armed track is silent while it is recorded over. On a track with an input of its own that is for its clips
    // alone, and before its effects (clipGate): the input goes on being heard through the take. Its gate, after the
    // effects, is then mute and solo only, and moves while the timeline is stopped too.
    const auto over = silencedByRecording (track, b);
    auto clipFrom = 1.0f, clipTo = 1.0f;

    if (ownInput && b.rolling)
    {
        const auto at = b.pos + ahead;   // (the place the clips are read from)
        const auto clipsOver = (track.armed || (track.inBandFolder && b.bandPass)) && b.recordPass && at >= b.muteFrom && at < b.muteTo;

        if (b.flush || ! st.primed)   // (a start or a jump: the timeline's own fade covers it)
            st.clipGate = clipsOver ? 0.0f : 1.0f;

        clipFrom = st.clipGate;
        clipTo = st.clipGate = towards (clipFrom, clipsOver ? 0.0f : 1.0f, gateMove);
    }

    const auto heard = track.audible && (ownInput || ! over);
    const auto gateStart = st.gate;
    const auto gateEnd = (b.rolling || ownInput) ? towards (gateStart, heard ? 1.0f : 0.0f, gateMove) : gateStart;
    st.gate = gateEnd;

    if (gateStart == 0.0f && gateEnd == 0.0f)
    {
        st.primed = false;
        st.ringing = false;
        return false;
    }

    // The fade every timeline sound is given at a start, a stop or a jump goes on what effects are fed, not on
    // what they give: a tail then rings through a stop instead of being cut by it. (What a bus is fed has had it.)
    // On a track with an input of its own it goes on the clips too, so that it never touches the input.
    const auto fadeFirst = hasEffects || track.bus || ownInput;

    if (b.rolling)
    {
        if (! renderClips (track, b.pos + ahead, n, left, right, scratch.getWritePointer (2), scratch.getWritePointer (3)))
            timeline.underruns.fetch_add (1, std::memory_order_relaxed);

        if (fadeFirst)
        {
            const auto clipStep = (clipTo - clipFrom) / (float) n;

            for (int i = 0; i < n; ++i)
            {
                const auto fade = (b.fade + (float) i * b.fadeStep) * (clipFrom + (float) i * clipStep);   // (the second is exactly 1 on any other track)
                left[i] *= fade;
                right[i] *= fade;
            }
        }
    }

    if (fed)
    {
        FloatVectorOperations::add (left, inL, n);
        FloatVectorOperations::add (right, inR, n);
    }

    if (live)   // the input as it comes in, before the effects
    {
        const auto step = (liveTo - liveFrom) / (float) n;

        for (int i = 0; i < n; ++i)
        {
            const auto gain = liveFrom + (float) i * step;
            left[i] += liveL[i] * gain;
            right[i] += liveR[i] * gain;
        }
    }

    if (hasEffects && (b.rolling || fed || live))
    {
        st.ringing = true;
        st.quietFor = st.rungFor = 0;
    }

    // The track's effects, in order, before its volume: each plugin is handed the track's sound in a buffer
    // of the shape it asks for (a mono plugin gets both sides summed, and its one output goes to both).
    auto passedOver = false;

    for (const auto& effect : track.effects)
    {
        auto& plugin = *effect.plugin;

        if (effect.channels > mostEffectChannels)   // (never run: not part of the track's sound at all)
            continue;

        if (n > effect.blockSize || n > effectScratch.getNumSamples())
        {
            passedOver = true;
            continue;
        }

        const ScopedTryLock lock (plugin.getCallbackLock());   // (held while it is being set up again: it is passed over)

        if (! lock.isLocked() || plugin.isSuspended())
        {
            passedOver = true;
            continue;
        }

        AudioBuffer<float> io (effectScratch.getArrayOfWritePointers(), effect.channels, n);
        io.clear();

        if (effect.ins == 1)
        {
            auto* mono = io.getWritePointer (0);

            for (int i = 0; i < n; ++i)
                mono[i] = 0.5f * (left[i] + right[i]);
        }
        else
        {
            io.copyFrom (0, 0, left, n);
            io.copyFrom (1, 0, right, n);
        }

        noMidi.clear();
        plugin.processBlock (io, noMidi);
        FloatVectorOperations::copy (left, io.getReadPointer (0), n);
        FloatVectorOperations::copy (right, io.getReadPointer (effect.outs == 1 ? 0 : 1), n);
    }

    // An effect passed over is a blip on a recording. On an input being played it would be the bare input in place
    // of the effect's sound for as long as the effect is busy, and back: this block is silence instead, and the
    // input comes back by its own fade once every effect is run again (docs/track-inputs-plan.md 8.4).
    if (passedOver && live)
    {
        FloatVectorOperations::clear (left, n);
        FloatVectorOperations::clear (right, n);
        st.monitorGain = 0.0f;
        heardInputsCut.fetch_add (1, std::memory_order_relaxed);   // (counted: the inputs' hold should have been there first)
    }

    // The track's own volume and pan, and nothing else. (What was recorded was taken before the player's volume
    // and pan in the main mix; a wet track is given those as its own when it is recorded, on the message thread,
    // and does not follow the live mix afterwards. A MIDI track still does: it plays through the player's own
    // volume stage.)
    float endL, endR;
    sideGains (track, b.pos + n, endL, endR);

    if (! b.rolling)
    {
        if (! st.primed)   // (a bus that has not played yet: its volume as it is set)
        {
            st.gainL = endL;
            st.gainR = endR;
            st.primed = true;
        }

        if (! live)   // (a tail keeps the volume and pan the track had when the timeline stopped; an input being heard follows its fader)
        {
            endL = st.gainL;
            endR = st.gainR;
        }
    }
    else if (! st.primed || (b.flush && ! live))
    {
        sideGains (track, b.pos, st.gainL, st.gainR);
        st.primed = true;
    }

    auto stepL = (endL - st.gainL) / (float) n, stepR = (endR - st.gainR) / (float) n;

    if (live)
    {
        // Under an input being played a level never moves faster than monitorSeconds for the whole of unity,
        // however short this block was cut: what is left of the way is gone in the blocks that follow.
        // (docs/realtime-rules.md section 6: any other track's level is ramped across one chunk.)
        if (std::abs (stepL) > monitorStep)
        {
            stepL = stepL > 0.0f ? monitorStep : -monitorStep;
            endL = st.gainL + stepL * (float) n;
        }

        if (std::abs (stepR) > monitorStep)
        {
            stepR = stepR > 0.0f ? monitorStep : -monitorStep;
            endR = st.gainR + stepR * (float) n;
        }
    }

    const auto gateStep = (gateEnd - gateStart) / (float) n;
    auto loudest = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const auto shape = (fadeFirst ? 1.0f : b.fade + (float) i * b.fadeStep) * (gateStart + (float) i * gateStep);
        left[i] *= (st.gainL + (float) i * stepL) * shape;
        right[i] *= (st.gainR + (float) i * stepR) * shape;
        loudest = jmax (loudest, std::abs (left[i]), std::abs (right[i]));
    }

    st.gainL = endL;
    st.gainR = endR;

    if (loudest > st.peak.load (std::memory_order_relaxed))
        st.peak.store (loudest, std::memory_order_relaxed);

    if (! b.rolling)
    {
        // a tail is over once it has been silent for a moment (or has gone on far longer than any tail does)
        st.quietFor = loudest < 1.0e-5f ? st.quietFor + n : 0;
        st.rungFor += n;

        if ((double) st.quietFor > getSampleRate() * 0.4 || (double) st.rungFor > getSampleRate() * 30.0)
            st.ringing = false;
    }
    else if (auto* stem = st.stem.load (std::memory_order_acquire))
    {
        const float* both[2] = { left, right };
        stem->push (both, 2, n);
    }

    return true;
}

void StudioMix::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const Timeline::Stopwatch watch (timeline);

    // The inputs' hold: its number first, "open or closed" second (docs/realtime-rules.md 3.9), and the number is
    // stored back only by a block that saw it closed and leaves no input in what is heard.
    const auto holdNumber = inputHoldSerial.load (std::memory_order_acquire);
    openNow = inputsOpen.load (std::memory_order_acquire) != 0;
    anyInputHeard = false;

    // The taps' hold (Timeline.h): its number first, the tracks' tapAwait after it (in tap), and the number is stored
    // back only by a block that leaves no track under the hold heard in a player's mix.
    const auto tapHoldNumber = tapHoldSerial.load (std::memory_order_acquire);
    tapHeldHeard = false;

    mix (buffer);

    if (! openNow && ! anyInputHeard)
        inputsSilentSerial.store (holdNumber, std::memory_order_release);

    if (! tapHeldHeard && ! timeline.now.offline)   // (a file being rendered taps nothing and answers for nobody)
        tapsQuietSerial.store (tapHoldNumber, std::memory_order_release);
}

void StudioMix::mix (AudioBuffer<float>& buffer)
{
    const auto n = buffer.getNumSamples();
    const auto& b = timeline.now;
    const auto usable = b.snapshot != nullptr && n <= scratch.getNumSamples() && buffer.getNumChannels() >= outputChannels;
    const TrackPlan* master = nullptr;
    auto anyBus = false, anyRinging = false, anyInput = false, anyOwed = false;
    ++chunkNow;

    if (usable)
        for (const auto& track : b.snapshot->tracks)
        {
            anyBus = anyBus || track.slot >= 0;
            anyRinging = anyRinging || (track.state->ringing && ! track.effects.empty());
            anyInput = anyInput || (track.inL >= 0 && track.monitor) || track.state->monitorGain > 0.0f;
            anyOwed = anyOwed || (track.tapDelay != nullptr && track.tapDelay->owed > 0);

            if (track.master && master == nullptr)
                master = &track;
        }

    const auto haveInputs = takeInputs (buffer, b, n, usable && anyInput);

    // (Nothing is cleared here. The sixteen output channels are inputs nobody is wired to, which the graph clears
    //  before every block (Timeline.h, THE NODE'S CHANNELS); every channel after them is one of the graph's own
    //  buffers, an input that the players' feeds read as well: nothing may ever be written there.)

    // The players' mixes (channels 2 to 15; docs/stem-split-plan.md, step E1). With no part in the song the Song
    // channel is given the whole song as the Main mix has it, and the part pairs nothing. With parts, every track is
    // given to the pair of its part, or to the Song channel's, as it is before any bus and the Song master (tap).
    // Going from the one to the other (a track given the song's first part, or its last taken away) the Song channel
    // passes from the one sound to the other by time (tapShare). Not while a file is rendered: nobody hears a mix then.
    const auto wantsTaps = usable && b.snapshot->hasParts && ! b.offline;

    if (! usable)
    {
        anyInputHeard = b.snapshot != nullptr;   // (a block that could not be played says nothing about the hold)
        return;
    }

    if (! b.rolling && ! anyRinging && ! haveInputs && ! anyOwed)
    {
        if (! b.offline)
            tapShare = wantsTaps ? 1.0f : 0.0f;   // (nothing is sounding: the Song channel is where it should be when something next does)

        return;   // stopped, no effect still sounding, and no track's input to hear
    }

    const auto& tracks = b.snapshot->tracks;
    const auto* const* inputs = haveInputs ? inputNow : nullptr;
    auto* outL = buffer.getWritePointer (mainPair);
    auto* outR = buffer.getWritePointer (mainPair + 1);
    const auto* left = scratch.getReadPointer (0);
    const auto* right = scratch.getReadPointer (1);
    const auto gateMove = (float) n / (float) jmax (1.0, getSampleRate() * jumpFadeSeconds);
    const auto shareFrom = b.offline ? 0.0f : tapShare;
    const auto shareTo = b.offline ? 0.0f : towards (shareFrom, wantsTaps ? 1.0f : 0.0f, gateMove);
    const auto tapping = shareFrom > 0.0f || shareTo > 0.0f;   // (while the share is on its way back to 0 the tracks are still given one by one)
    fedPairs = 0;

    if (! b.offline)
        tapShare = shareTo;

    // Where buses and the master collect what plays into them.
    bool fed[mostBuses + 1] = {};
    const auto masterSlot = mostBuses;
    auto* masterL = busScratch.getWritePointer (masterSlot * 2);
    auto* masterR = busScratch.getWritePointer (masterSlot * 2 + 1);

    if (anyBus || master != nullptr)
        for (int channel = 0; channel < busScratch.getNumChannels(); ++channel)
            FloatVectorOperations::clear (busScratch.getWritePointer (channel), n);

    const auto into = [&] (int slot, float gain)
    {
        FloatVectorOperations::addWithMultiply (busScratch.getWritePointer (slot * 2), left, gain, n);
        FloatVectorOperations::addWithMultiply (busScratch.getWritePointer (slot * 2 + 1), right, gain, n);
        fed[slot] = true;
    };

    const auto toMainMix = [&]
    {
        if (master != nullptr)
        {
            into (masterSlot, 1.0f);
        }
        else
        {
            FloatVectorOperations::add (outL, left, n);
            FloatVectorOperations::add (outR, right, n);
        }
    };

    // The tracks, each into its bus or the main mix, and a share of it to every bus it sends to. A part of a backing
    // song is a track like any other here: the Main mix has it through its bus and the Song master.
    for (const auto& track : tracks)
    {
        if (track.kind == TrackPlan::Kind::midi || track.slot >= 0 || track.master)   // (a midi track plays through its member's plugin: MemberFeed)
            continue;

        const auto rendered = renderTrack (track, b, n, nullptr, nullptr, gateMove, inputs);

        if (tapping)
            tap (track, rendered, n, gateMove, shareFrom, b.rolling && b.fade <= 0.0f, buffer);

        if (! rendered)
            continue;

        if (isPositiveAndBelow (track.outputSlot, mostBuses))   into (track.outputSlot, 1.0f);
        else                                                    toMainMix();

        for (const auto& [slot, gain] : track.sends)
            if (isPositiveAndBelow (slot, mostBuses))
                into (slot, gain);
    }

    // The buses, each with what was played into it, into the main mix.
    for (const auto& track : tracks)
        if (track.slot >= 0 && ! track.master && track.kind != TrackPlan::Kind::midi)
            if (renderTrack (track, b, n, fed[track.slot] ? busScratch.getReadPointer (track.slot * 2) : nullptr,
                             fed[track.slot] ? busScratch.getReadPointer (track.slot * 2 + 1) : nullptr, gateMove, nullptr))
                toMainMix();

    // The master last: everything passes through it.
    if (master != nullptr)
        if (renderTrack (*master, b, n, fed[masterSlot] ? masterL : nullptr, fed[masterSlot] ? masterR : nullptr, gateMove, nullptr))
        {
            FloatVectorOperations::add (outL, left, n);
            FloatVectorOperations::add (outR, right, n);
        }

    if (b.offline)
        return;   // (a file being rendered is the Main mix's pair alone)

    // The Song channel of the players' mixes. No part in the song: the whole song, as the Main mix has it, which is
    // what it has always been (one copy of two channels). Parts: what the taps put there, and nothing to do. Between
    // the two, both, each by its share.
    auto* songL = buffer.getWritePointer (songPair);
    auto* songR = buffer.getWritePointer (songPair + 1);

    if (! tapping)
    {
        FloatVectorOperations::copy (songL, outL, n);
        FloatVectorOperations::copy (songR, outR, n);
    }
    else if (shareFrom < 1.0f || shareTo < 1.0f)
    {
        buffer.applyGainRamp (songPair, 0, n, shareFrom, shareTo);
        buffer.applyGainRamp (songPair + 1, 0, n, shareFrom, shareTo);
        buffer.addFromWithRamp (songPair, 0, outL, n, 1.0f - shareFrom, 1.0f - shareTo);
        buffer.addFromWithRamp (songPair + 1, 0, outR, n, 1.0f - shareFrom, 1.0f - shareTo);
    }

    // The part channels' meters (one reader: Engine::updateMeters).
    for (int part = 0; part < parts; ++part)
        if ((fedPairs & (1u << (part + 1))) != 0)
        {
            const auto loudest = jmax (buffer.getMagnitude (firstPartChannel + part * 2, 0, n), buffer.getMagnitude (firstPartChannel + part * 2 + 1, 0, n));

            if (loudest > partPeaks[(size_t) part].load (std::memory_order_relaxed))
                partPeaks[(size_t) part].store (loudest, std::memory_order_relaxed);
        }
}

//==============================================================================
MemberFeed::MemberFeed (Timeline& t, int id)
    : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo())
                                       .withOutput ("Out", AudioChannelSet::stereo())),
      timeline (t), memberId (id)
{
}

void MemberFeed::prepareToPlay (double sampleRate, int blockSize)
{
    if (route != nullptr && sampleRate > 0.0)
        route->collector.reset (sampleRate);

    scratch.setSize (5, jmax (8192, blockSize));
    outgoing.ensureSize (16384);

    if (sampleRate > 0.0)
        played.prepare (sampleRate);
}

void MemberFeed::setTestNotes (Timeline& t, std::shared_ptr<const TestNotes> notes)
{
    testNotes.store (notes.get());
    t.retire (std::const_pointer_cast<TestNotes> (std::exchange (heldTestNotes, notes)));
}

void MemberFeed::setVelocityTable (Timeline& t, std::shared_ptr<const VelocityTable> table)
{
    velocityTable.store (table.get(), std::memory_order_release);
    t.retire (std::const_pointer_cast<VelocityTable> (std::exchange (heldVelocityTable, table)));
}

void MemberFeed::setHatPedalTable (Timeline& t, std::shared_ptr<const HatPedalTable> table)
{
    hatPedalTable.store (table.get(), std::memory_order_release);
    t.retire (std::const_pointer_cast<HatPedalTable> (std::exchange (heldHatPedalTable, table)));
}

/*  The last thing done to the MIDI before the plugin has it, whether it was played just now, comes from a
    recorded track or is a note being tried: each note-on's velocity is looked up in the member's table.
    With no table nothing is looked at at all. Changes the bytes where they lie: nothing is allocated.

    A drummer's hi-hat pedal settings come after that, from a table of their own (none: nothing is touched):
    a note is passed on as another (the velocity curve above is the one of the note as it was played), its
    note-off likewise, and the pedal's controller is stretched to the player's own range.
*/
void MemberFeed::shapeVelocities (MidiBuffer& midi) noexcept
{
    // Let go of the cymbals grabbed a few blocks ago (see below).
    if (grabsToLetGo > 0 && --grabsToLetGo == 0)
        for (int channel = 0; channel < 16; ++channel)
            if (grabbed[(size_t) channel].any())
            {
                for (int note = 0; note < 128; ++note)
                    if (grabbed[(size_t) channel][(size_t) note])
                        midi.addEvent (MidiMessage::aftertouchChange (channel + 1, note, 0), 0);

                grabbed[(size_t) channel].reset();
            }

    const auto* table = velocityTable.load (std::memory_order_acquire);
    const auto* hat = hatPedalTable.load (std::memory_order_acquire);

    for (const auto meta : midi)
    {
        if (meta.numBytes != 3)
            continue;

        const auto kind = meta.data[0] & 0xf0;

        if (kind == 0x90 && meta.data[2] != 0 && table != nullptr)
            const_cast<uint8*> (meta.data)[2] = table->out[meta.data[1] & 0x7f][meta.data[2] & 0x7f];

        if (hat != nullptr)
        {
            if (kind == 0x90 || kind == 0x80)
                const_cast<uint8*> (meta.data)[1] = hat->note[meta.data[1] & 0x7f];
            else if (kind == 0xb0 && meta.data[1] == hat->controller)
                const_cast<uint8*> (meta.data)[2] = hat->position[meta.data[2] & 0x7f];
        }

        // A cymbal grabbed on an electronic kit arrives as polyphonic aftertouch. Superior Drummer only stops the
        // cymbal for a full one, and some modules (the EFNOTE: 48 of 127) send a weaker one, which it ignores:
        // so any grab is passed on at full strength. (Measured: 48 leaves the cymbal ringing, 127 silences it.)
        // The EFNOTE also never says the cymbal was let go, and while Superior Drummer thinks a cymbal is held
        // it mutes every later hit on that note and takes no notice of the next grab: so each grab is followed
        // by a letting go a few blocks later. (Measured: the cymbal is still silenced, and the next hit rings.)
        if (kind == 0xa0 && meta.data[2] != 0)
        {
            const_cast<uint8*> (meta.data)[2] = 127;
            grabbed[(size_t) (meta.data[0] & 0x0f)].set ((size_t) (meta.data[1] & 0x7f));
            grabsToLetGo = 4;
        }
    }
}

void MemberFeed::log (int64 at, const uint8* bytes, bool fromTrack) noexcept
{
    if (const auto index = numSent.load (std::memory_order_relaxed); index < logSize)
    {
        sent[(size_t) index] = { at, { bytes[0], bytes[1], bytes[2] }, fromTrack };
        numSent.store (index + 1, std::memory_order_release);
    }
}

void MemberFeed::noteSent (const uint8* bytes) noexcept
{
    const auto status = bytes[0] & 0xf0;
    const auto channel = (size_t) (bytes[0] & 0x0f);
    used = (uint16) (used | (1u << channel));

    if (status == 0x90 && bytes[2] > 0)         sounding[channel].set (bytes[1] & 0x7f);
    else if (status == 0x80 || status == 0x90)  sounding[channel].reset (bytes[1] & 0x7f);
    else if (status == 0xa0)                    pressed[channel].set (bytes[1] & 0x7f, bytes[2] > 0);
    else if (status == 0xd0)                    pressured = (uint16) (bytes[1] > 0 ? pressured | (1u << channel) : pressured & ~(1u << channel));
    else if (status == 0xe0)                    bent = (uint16) ((bytes[1] != 0 || bytes[2] != 0x40) ? bent | (1u << channel) : bent & ~(1u << channel));
}

void MemberFeed::endNotes (MidiBuffer& out, bool everyChannel)
{
    // Everything the track left the plugin holding is put back, by name (not every instrument obeys "all notes
    // off"): notes ended, pressure lifted, the pitch wheel centred. Then the sustain pedal is let go and "all
    // notes off" sent for good measure, on every channel the track played on (or all sixteen, when the track
    // is taking over from whoever was playing live).
    for (int ch = 0; ch < 16; ++ch)
    {
        const auto bit = (uint16) (1u << ch);

        if (! everyChannel && (used & bit) == 0)
            continue;

        for (int note = 0; note < 128; ++note)
        {
            if (pressed[(size_t) ch][(size_t) note])    out.addEvent (MidiMessage::aftertouchChange (ch + 1, note, 0), 0);
            if (sounding[(size_t) ch][(size_t) note])   out.addEvent (MidiMessage::noteOff (ch + 1, note), 0);
        }

        if ((pressured & bit) != 0)   out.addEvent (MidiMessage::channelPressureChange (ch + 1, 0), 0);
        if ((bent & bit) != 0)        out.addEvent (MidiMessage::pitchWheel (ch + 1, 0x2000), 0);

        out.addEvent (MidiMessage::controllerEvent (ch + 1, 64, 0), 0);
        out.addEvent (MidiMessage::allNotesOff (ch + 1), 0);
        sounding[(size_t) ch].reset();
        pressed[(size_t) ch].reset();
    }

    used = bent = pressured = 0;
}

/*  The input meter (readInputPeak). Audio thread: one pass over the block's samples and one atomic, nothing else.
    A not-a-number never passes the comparison; an infinity does, and the reader shows it as nothing.
    And how loud the input is, for Engine::bandHeard (`played`, heard::PlayMeter in Heard.h): a second pass over the
    samples, and two atomics when one of its 20 ms windows ends.
*/
void MemberFeed::meterInput (const float* in, int n) noexcept
{
    const auto range = FloatVectorOperations::findMinAndMax (in, n);
    const auto loudest = jmax (-range.getStart(), range.getEnd());

    if (loudest > inputPeak.load (std::memory_order_relaxed))
        inputPeak.store (loudest, std::memory_order_relaxed);

    played.add (in, n);
}

/*  The note-ons that arrived live in this block (notesPlayed, for Engine::bandHeard: an electronic kit or a keyboard
    is being played). Audio thread: the block's MIDI is looked through, usually none, and one atomic is counted up if
    a note-on was among it. A note-on with velocity 0 is a note let go.
*/
void MemberFeed::countPlayed (const MidiBuffer& midi) noexcept
{
    uint32 notes = 0;

    for (const auto meta : midi)
        if (meta.numBytes == 3 && (meta.data[0] & 0xf0) == 0x90 && meta.data[2] != 0)
            ++notes;

    if (notes != 0)
        liveNotes.fetch_add (notes, std::memory_order_relaxed);
}

void MemberFeed::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    const Timeline::Stopwatch watch (timeline);
    const auto n = buffer.getNumSamples();
    const auto& b = timeline.now;

    if (buffer.getNumChannels() < 2 || n <= 0)
        return;

    // A member given one MIDI device hears that device alone, not every device (see MidiRoute).
    if (route != nullptr && route->active.load (std::memory_order_relaxed))
    {
        midi.clear();
        route->collector.removeNextBlockOfMessages (midi, n);
    }

    auto* in = buffer.getWritePointer (0);

    // Idle (the timeline stopped, nothing being recorded, no test aid in use): the input and the MIDI go
    // straight through, exactly as they did before there was a Studio.
    if (! b.rolling && ! b.capturing && ! midiDriven
        && auditionNote < 0 && auditionAsked.load (std::memory_order_relaxed) == 0
        && test.mode.load (std::memory_order_relaxed) == TestSignal::off
        && drySink.load (std::memory_order_relaxed) == nullptr && midiSink.load (std::memory_order_relaxed) == nullptr)
    {
        meterInput (in, n);
        countPlayed (midi);
        buffer.copyFrom (1, 0, in, n);
        lastSnapshot = b.snapshot;
        shapeVelocities (midi);
        return;
    }

    // Test aid: a made-up signal in place of the real input.
    if (const auto testMode = test.mode.load (std::memory_order_relaxed); testMode != TestSignal::off)
    {
        FloatVectorOperations::clear (in, n);
        const auto level = test.level.load();

        if (testMode == TestSignal::impulses && b.rolling)
        {
            const auto period = jmax ((int64) 1, test.period.load());
            const auto first = b.pos - test.delay.load();   // the timeline position this block's first sample stands for

            for (auto t = ((first + period - 1) / period) * period; t < first + n; t += period)
                if (t >= first && t >= 0)
                    in[(int) (t - first)] = level;
        }
        else if (testMode == TestSignal::sine)
        {
            const auto step = MathConstants<double>::twoPi * (double) test.frequency.load() / getSampleRate();

            for (int i = 0; i < n; ++i, sinePhase += step)
                in[i] = level * (float) std::sin (sinePhase);

            sinePhase = std::fmod (sinePhase, MathConstants<double>::twoPi);
        }
        else if (testMode == TestSignal::noise || testMode == TestSignal::plucks || testMode == TestSignal::talk)
        {
            testSounds.render (testMode, in, n, getSampleRate(), level, test.frequency.load(), test.period.load());
        }
    }

    meterInput (in, n);   // (after the test aid: a made-up signal is metered as the input it stands for)

    // The recording tap for the bare input.
    if (auto* sink = drySink.load (std::memory_order_acquire))
    {
        const float* one[1] = { in };
        sink->push (one, 1, n);
    }

    // Which MIDI track plays this member's plugin in this block. (An audio track, wet or dry, never comes
    // through here: it plays straight into the mix, in StudioMix.)
    const TrackPlan* midiTrack = nullptr;

    // A track takes the member's place only while one of its clips is actually playing. Anywhere else on the
    // timeline the member is heard live, exactly as if there were no project.
    const auto from = b.pos, to = b.pos + n;

    if (b.snapshot != nullptr && b.rolling)
        for (const auto& track : b.snapshot->tracks)
            if (track.memberId == memberId && track.kind == TrackPlan::Kind::midi && track.audible && ! track.armed
                && ! silencedByRecording (track, b)
                && std::any_of (track.spans.begin(), track.spans.end(),
                                [&] (const auto& span) { return span.second > from && span.first < to; }))
            {
                midiTrack = &track;
                break;
            }

    const auto* leading = midiTrack;   // the track whose volume and pan the member's output is given

    buffer.copyFrom (1, 0, in, n);

    // The track's own volume and pan are applied after the plugin, in the member's volume stage.
    if (gainNode != nullptr)
    {
        auto trimL = 1.0f, trimR = 1.0f;

        if (leading != nullptr)
            sideGains (*leading, b.pos + n, trimL, trimR);

        static_cast<GainProcessor*> (gainNode->getProcessor())->setTrim (trimL, trimR);
    }

    // ---- MIDI
    if (const auto* notes = testNotes.load (std::memory_order_acquire); notes != nullptr && b.rolling)   // test aid: as if played live
    {
        const auto first = std::lower_bound (notes->events.begin(), notes->events.end(), b.pos,
                                             [] (const MidiEvent& e, int64 t) { return e.t < t; });

        for (auto e = first; e != notes->events.end() && e->t < b.pos + n; ++e)
            midi.addEvent (e->bytes, midiSize (e->bytes[0]), (int) (e->t - b.pos));
    }

    countPlayed (midi);   // (what arrived live, and a test's notes "as if played": before a recorded track takes its place below)

    if (auto* sink = midiSink.load (std::memory_order_acquire))
        for (const auto meta : midi)
            sink->push (b.captureIndex + meta.samplePosition, meta.getMessage());

    const auto changed = b.snapshot != lastSnapshot;
    lastSnapshot = b.snapshot;
    const auto wasDriven = midiDriven;

    if (midiTrack != nullptr)
    {
        // The track plays the plugin; what arrives live is set aside.
        outgoing.clear();

        // A new snapshot ends what the plugin is holding only if it changed this member's notes: the track playing
        // has other events or spans than it had (a clip moved, removed or muted, a note edited), or another track
        // of this member's has taken its place. A snapshot made for anything else (a level or a pan moved on any
        // track, a mute or a solo that leaves this track heard) leaves held notes held: the events are the same
        // and the block carries on from b.pos in them. (A mute or a solo that silences this track is not here:
        // then there is no track for this block, and the branch below ends its notes.)
        const auto notesChanged = changed && midiTrack->notesMark != drivenMark;
        drivenMark = midiTrack->notesMark;

        if (! midiDriven)
            endNotes (outgoing, true);
        else if (b.flush || notesChanged)
            endNotes (outgoing, false);

        const auto& events = midiTrack->events;
        const auto first = std::lower_bound (events.begin(), events.end(), b.pos, [] (const MidiEvent& e, int64 t) { return e.t < t; });
        auto loudest = 0.0f;

        for (auto e = first; e != events.end() && e->t < b.pos + n; ++e)
        {
            outgoing.addEvent (e->bytes, midiSize (e->bytes[0]), (int) (e->t - b.pos));
            noteSent (e->bytes);

            if ((e->bytes[0] & 0xf0) == 0x90)
                loudest = jmax (loudest, (float) e->bytes[2] / 127.0f);
        }

        if (loudest > midiTrack->state->peak.load (std::memory_order_relaxed))
            midiTrack->state->peak.store (loudest, std::memory_order_relaxed);

        midi.clear();   // (copied, not swapped: `outgoing` keeps the room it was given, so nothing is allocated here)
        midi.addEvents (outgoing, 0, n, 0);
        midiDriven = true;
    }
    else if (midiDriven)
    {
        // The track has let go (stopped, muted, armed...): end its notes, then the live MIDI carries on.
        outgoing.clear();
        endNotes (outgoing, false);
        outgoing.addEvents (midi, 0, n, 0);
        midi.clear();
        midi.addEvents (outgoing, 0, n, 0);
        midiDriven = false;
    }

    // One note tried from the piano roll: for this member's instrument only, and let go by itself.
    if (const auto asked = auditionAsked.exchange (0, std::memory_order_relaxed); asked != 0)
    {
        if (auditionNote >= 0)
            midi.addEvent (MidiMessage::noteOff (1, auditionNote), 0);

        auditionNote = (int) ((asked >> 8) & 0x7f);
        auditionLeft = (int64) (getSampleRate() * 0.4);
        midi.addEvent (MidiMessage::noteOn (1, auditionNote, (uint8) jmax (1u, asked & 0x7f)), 0);
    }
    else if (auditionNote >= 0 && (auditionLeft -= n) <= 0)
    {
        midi.addEvent (MidiMessage::noteOff (1, auditionNote), n - 1);
        auditionNote = -1;
    }

    // Here the live MIDI, a recorded track's and a tried note have all become the one stream the plugin gets.
    // (What is recorded was tapped above, so a recording stays as it was played.)
    shapeVelocities (midi);

    if (b.rolling || wasDriven)
        for (const auto meta : midi)
            if (meta.numBytes <= 3)
            {
                const uint8 bytes[3] = { meta.data[0], meta.numBytes > 1 ? meta.data[1] : (uint8) 0, meta.numBytes > 2 ? meta.data[2] : (uint8) 0 };
                log (b.pos + meta.samplePosition, bytes, midiDriven || wasDriven);
            }
}
}
