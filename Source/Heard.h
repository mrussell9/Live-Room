#pragma once

#include <JuceHeader.h>

/*  "Is somebody playing?" The two halves of Engine::bandHeard (docs/stem-split-plan.md appendix A 4.2, the governor:
    separating a song is paused while the band plays; Design/05-studio.md U4; docs/realtime-rules.md 3.15).

    PlayMeter   the audio thread's half, one for each input a player's instrument or microphone comes in on (in its
                feed, studio::MemberFeed, or for an input pair that goes past the feed in its volume stage,
                GainProcessor). It measures how loud the input is, 20 ms at a time, and keeps two numbers in two
                atomics. Nothing else: no decision is made on the audio thread.
    PlayJudge   the message thread's half, one for each instrument. From those numbers it says whether the input is
                being PLAYED, which is more than "has a signal": a hum, an amp's hiss, a quiet room and a fan are a
                signal and are not playing.

    Both are plain values with no heap behind them (a PlayJudge is about 2.4 KB of arrays).
*/
namespace heard
{
//==============================================================================
/** How loud an input is: the mean of its squared samples over windows of about 20 ms (a window ends with the block
    in which it became 20 ms long, so it is a whole number of blocks: 15 blocks of 64 at 48 kHz, one block of 1024).

    Audio thread (add): one pass over the block's samples, and when a window ends two relaxed atomics: `loudest`, the
    loudest window since the reader last came (load, compare, store: a meter like the others, docs/realtime-rules.md
    3.1 and 3.8), and `latest`, the window that just ended (store). No allocation, lock, wait or I/O; no sample is
    changed. `sum` and `count` are the writing thread's own (the audio thread's, or the export thread's while the
    device callback is taken away: one writer at a time, as for every meter).
    One reader (take...), the message thread: Engine::listenForBand.
*/
class PlayMeter
{
public:
    static constexpr double windowSeconds = 0.02;

    void prepare (double sampleRate) noexcept     { window.store (jmax (32, roundToInt (sampleRate * windowSeconds)), std::memory_order_relaxed); }

    void add (const float* in, int n) noexcept                         { close (sumOfSquares (in, n), n); }
    void add (const float* left, const float* right, int n) noexcept   { close (jmax (sumOfSquares (left, n), sumOfSquares (right, n)), n); }   // a pair: its louder side

    /** The loudest window since the last call (a mean of squares; 0: none has ended since). */
    float takeLoudest() noexcept                  { return loudest.exchange (0.0f, std::memory_order_relaxed); }
    /** The window that ended last, if one has since the last call (a mean of squares), or -1. */
    float takeLatest() noexcept                   { return latest.exchange (-1.0f, std::memory_order_relaxed); }

    /** Four sums side by side, so that the compiler may add four samples at a time without being allowed to reorder
        a float sum (about 10 ns for a block of 64 on the band's Mac). */
    static float sumOfSquares (const float* x, int n) noexcept
    {
        auto a = 0.0f, b = 0.0f, c = 0.0f, d = 0.0f;
        auto i = 0;

        for (; i + 4 <= n; i += 4)
        {
            a += x[i] * x[i];
            b += x[i + 1] * x[i + 1];
            c += x[i + 2] * x[i + 2];
            d += x[i + 3] * x[i + 3];
        }

        for (; i < n; ++i)
            a += x[i] * x[i];

        return (a + b) + (c + d);
    }

private:
    void close (float sumOfBlock, int n) noexcept
    {
        sum += (double) sumOfBlock;
        count += n;

        if (count >= window.load (std::memory_order_relaxed))
        {
            // (a not-a-number never passes the comparison and is stored in `latest`, which the reader passes over;
            //  it ends with its window: `sum` starts again at 0)
            const auto mean = (float) (sum / (double) count);

            if (mean > loudest.load (std::memory_order_relaxed))
                loudest.store (mean, std::memory_order_relaxed);

            latest.store (mean, std::memory_order_relaxed);
            sum = 0.0;
            count = 0;
        }
    }

    double sum = 0.0;                        // the writing thread's own
    int count = 0;
    std::atomic<int> window { 960 };         // samples (prepare)
    std::atomic<float> loudest { 0.0f };     // audio thread: load, compare, store; message thread: exchange
    std::atomic<float> latest { -1.0f };     // audio thread: store; message thread: exchange
};

//==============================================================================
/** Whether one input is being played. Message thread only; the time is handed in (milliseconds, any clock that only
    goes forward), so the rule can be tried on made-up sound with a made-up clock (`--test-heard`, Tests/band_heard.py).

    THE RULE, for each reading (the loudest 20 ms since the last reading, as a level in dB below full scale):
      1. At certainDb or above it is playing, whatever came before. No hum or hiss arrives this loud at an input.
      2. Below the quiet line it is nothing. For a microphone that line is quietMicDb: a quiet room, a fan, somebody
         talking across the room are below it. For anything else (a guitar, a bass, a keyboard, an audio source: what
         comes down a cable) it is quietLineDb, lower, because soft playing is soft there and a room is not heard.
      3. In between it has to stand marginDb above the input's own noise floor, if one is known yet, AND to be
         moving: among the readings of the last 1.5 s that passed so far, at least four, and the loudest of them
         movingDb above the third quietest. A note is struck and dies away, a voice rises and falls; a hum or a hiss
         stays where it is (measured this way it stays within about 1 dB), also in its first minute, before the
         floor has caught up with it. The two quietest are passed over because a noise that is switched on or off
         begins and ends with a window it only partly fills.
    THE NOISE FLOOR is learned while the input is quiet (nothing played on it for 2 s): the 10th percentile of its
    level, read ten times a second, over the last minute of such quiet. It is not learned while somebody plays, or a
    minute of dense playing would become the floor and the playing would stop counting. The price: a noise that
    moves (a fan with a rumble beside an open microphone, people talking into it) and is louder than the quiet line
    goes on counting for as long as it lasts. That is what Design/05-studio.md U4 has its sentence for, after two minutes:
    "Paused: Lee's mic is picking up sound."

    NOT CAUGHT: a sound below certainDb that holds still for longer than Engine::bandHeardHoldSeconds (an organ note
    held for half a minute and played softly) stops counting until it changes; and playing that stays within marginDb
    of the input's own noise.
    COUNTED A LITTLE LONG: a hum that passes 2 and the floor counts for up to 1.5 s after the last note, while the
    notes are still among the readings "moving" looks at.
    COUNTED THOUGH NOBODY PLAYED: one click at full scale (its 20 ms are as loud as certainDb); one of half that is not.
*/
class PlayJudge
{
public:
    static constexpr float certainDb = -30.0f;
    static constexpr float quietMicDb = -50.0f, quietLineDb = -60.0f;
    static constexpr float marginDb = 8.0f;
    static constexpr float movingDb = 3.0f;
    static constexpr double recentMs = 1500.0;        // how far back "moving" looks
    static constexpr int movingNeeds = 4;             // readings
    static constexpr double quietAfterMs = 2000.0;    // nothing played for this long: the floor is learned again
    static constexpr double floorEveryMs = 100.0;
    static constexpr int floorReadings = 600;         // a minute of quiet at ten a second
    static constexpr float lowestDb = -127.0f;

    static float toDb (float meanSquare) noexcept
    {
        return meanSquare > 2.0e-13f ? jmin (0.0f, 10.0f * std::log10 (meanSquare)) : lowestDb;
    }

    /** Which quiet line it has (rule 2). A microphone's until told otherwise. */
    void listensToMicrophone (bool microphone) noexcept   { quietDb = microphone ? quietMicDb : quietLineDb; }

    /** Starts afresh: another socket was chosen for the instrument. */
    void reset() noexcept
    {
        const auto line = quietDb;
        *this = PlayJudge();
        quietDb = line;
    }

    /** One reading: PlayMeter::takeLoudest and takeLatest, and the time now. True if the input counts as played at
        this reading. */
    bool take (float loudest, float latest, double nowMs) noexcept
    {
        auto playedNow = false;

        while (numRecent > 0 && nowMs - recent[(size_t) firstRecent].at > recentMs)
        {
            firstRecent = (firstRecent + 1) % (int) recent.size();
            --numRecent;
        }

        if (std::isfinite (loudest) && loudest > 0.0f)
        {
            level = toDb (loudest);
            const auto passes = level >= quietDb && (numFloor == 0 || level >= floorDb() + marginDb);

            if (passes)
            {
                if (numRecent == (int) recent.size())   // (full: the oldest goes)
                {
                    firstRecent = (firstRecent + 1) % (int) recent.size();
                    --numRecent;
                }

                recent[(size_t) ((firstRecent + numRecent++) % (int) recent.size())] = { nowMs, level };
            }

            if (level >= certainDb || (passes && isMoving()))
            {
                playedAt = nowMs;
                playedNow = true;
            }
        }

        if (std::isfinite (latest) && latest >= 0.0f
            && (playedAt < 0.0 || nowMs - playedAt > quietAfterMs)
            && (floorAt < 0.0 || nowMs - floorAt >= floorEveryMs))
        {
            floorAt = nowMs;
            const auto bin = (uint8) jlimit (0, 127, roundToInt (toDb (latest) - lowestDb));

            if (numFloor == floorReadings)
                --histogram[floorRing[(size_t) nextFloor]];
            else
                ++numFloor;

            floorRing[(size_t) nextFloor] = bin;
            ++histogram[bin];
            nextFloor = (nextFloor + 1) % floorReadings;
        }

        return playedNow;
    }

    /** When it last counted as played (the clock handed to take), or -1: never. */
    double lastPlayedAt() const noexcept   { return playedAt; }

    /** The level of the last reading, in dB (lowestDb before any). */
    float levelDb() const noexcept         { return level; }

    /** The noise floor in dB: the 10th percentile of the quiet readings kept (lowestDb with none). */
    float floorDb() const noexcept
    {
        const auto wanted = (numFloor + 9) / 10;
        auto seen = 0;

        for (int bin = 0; bin < 128 && numFloor > 0; ++bin)
            if ((seen += histogram[(size_t) bin]) >= wanted)
                return lowestDb + (float) bin;

        return lowestDb;
    }

    bool knowsFloor() const noexcept       { return numFloor > 0; }

private:
    bool isMoving() const noexcept
    {
        if (numRecent < movingNeeds)
            return false;

        auto loudest = lowestDb, low1 = 1000.0f, low2 = 1000.0f, low3 = 1000.0f;   // the three quietest, low1 the quietest

        for (int i = 0; i < numRecent; ++i)
        {
            const auto db = recent[(size_t) ((firstRecent + i) % (int) recent.size())].db;
            loudest = jmax (loudest, db);

            if (db < low1)        { low3 = low2; low2 = low1; low1 = db; }
            else if (db < low2)   { low3 = low2; low2 = db; }
            else if (db < low3)   { low3 = db; }
        }

        return loudest - low3 >= movingDb;
    }

    struct Reading { double at = 0.0; float db = 0.0f; };
    std::array<Reading, 96> recent {};                     // the readings of the last recentMs that passed 2 and the floor
    int firstRecent = 0, numRecent = 0;
    std::array<uint8, (size_t) floorReadings> floorRing {};   // the quiet readings, as whole dB above lowestDb
    std::array<uint16, 128> histogram {};                  // ...and how many of each
    int numFloor = 0, nextFloor = 0;
    double floorAt = -1.0, playedAt = -1.0;
    float level = lowestDb;
    float quietDb = quietMicDb;
};
}
