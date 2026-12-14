#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

/** Neural Amp Modeler's Transpose (docs/nam-plan.md 5c): the guitar's pitch moved by whole semitones before the amp,
    by a pitch shifter of our own in the time domain. No library, no JUCE in this file, so that a small program can
    test it alone (Tests/amp_transpose.py builds Tests/amp_transpose.cpp round it).

    In the amp it stands after Input level and before the gate's listening (Amp.cpp, Impl::piece).

    The method: one read tap on a ring of the input, moving at the pitch ratio r = 2^(semitones/12), which alone is
    the pitch change and is exact. Shifting down, the tap falls behind the input; when it has fallen a whole repeat
    of the sound behind, it jumps forward by that repeat. Shifting up, it catches the input up; when it reaches the
    nearest place it may read, it jumps back by a repeat. The repeat is found by correlation (search()), and a jump is
    a short crossfade between the old tap and the new one, which are the same sound one repeat apart. At a picked
    attack the tap goes back to the shortest delay (step 8 of the plan, behind `backAtAnAttack`).

    The delay this adds is not one number: it runs from `nearest` up to one repeat of what is being played and jumps
    back (5c.5). The amp reports none of it as latency, on purpose (5c.6; docs/realtime-rules.md 5).

    Real-time rules (docs/realtime-rules.md 2 and 3.4): everything is in the object and is the audio thread's own.
    Nothing is allocated anywhere, prepare() included; no lock, no logging, no other thread. Every loop is bounded by
    the piece's length or by the constants below. A search is at most (longest jump / 4) places of (window / 4)
    thinned samples and 9 places of the whole window, and two searches are never nearer than 64 samples, so never
    two in one piece of 64. The output depends on the samples only, not on how they are cut into pieces.

    At 0 semitones, once the 20 ms fade has ended, process() copies the piece into the ring and does not touch it:
    the samples are the ones that came in, bit for bit.

    A sample that is not a number goes into the ring as silence (the amp takes those out before this, but the Input
    level after that could still make an infinity of a very large one), so nothing read from the ring, and nothing a
    search works out, is ever anything but a number. Denormals are the caller's: the amp's block has them flushed
    (juce::ScopedNoDenormals in Processor::processBlock), and the test runs the same way.

    Only prepare() may be called from another thread than the one that calls process(), and only while process() is
    not running. Everything else is the audio thread's, the counts for tests included.
*/
namespace amp
{
class Transposer
{
public:
    //==============================================================================
    // The plan's constants (5c.4), in samples at 48 kHz; prepare() works them out for the rate.
    static constexpr int ringSize = 8192;                  // a power of two
    static constexpr int mostSemitones = 12;

    static constexpr double longestJumpMs = 25.0;          // Lmax: the one constant that trades delay against clean
                                                           // low chords (5c.5). 1200 samples
    static constexpr bool backAtAnAttack = true;           // step 8: at a picked attack, back to the shortest delay

    static constexpr double nearest48 = 16.0;              // Dmin shifting down: room for the cubic and nothing more
    static constexpr double spliceFade48 = 192.0;          // X: a splice's crossfade, 4 ms
    static constexpr double window48 = 384.0;              // the compared window, 8 ms
    static constexpr double shortestJump48 = 96.0;         // Llo is max (this, (X + gap) * |1 - r|)
    static constexpr double jumpGap48 = 96.0;
    static constexpr double tryAgain48 = 48.0;             // a repeat not reachable yet: tried again this much later
    static constexpr double afterJump48 = 8.0;             // after a good jump of L the next is tried at L + this
    static constexpr float goodMatch = 0.93f;              // a repeat is taken at this or better
    static constexpr float nearBest = 0.05f;               // ... if it is within this of the best in the range
    static constexpr float thinnedSlack = 0.1f;            // the thinned pass lets this much less than goodMatch by
    static constexpr float quiet = 1.0e-3f;                // about -60 dBFS: below it nothing is searched
    static constexpr double onOffFade48 = 960.0;           // 20 ms between the input and the shifted sound
    static constexpr double attackTap48 = 112.0;           // Don: where the tap goes at an attack
    static constexpr double attackFade48 = 96.0;
    static constexpr double attackPause48 = 1440.0;        // at most one in 30 ms
    static constexpr float attackRise = 6.0f;              // times the power, about 8 dB
    static constexpr float attackFloor = 1.0e-5f;          // (mean square: a rise out of nothing is not an attack)
    static constexpr double attackNow48 = 64.0;            // the level of the last 64 samples ...
    static constexpr double attackBefore48 = 256.0;        // ... against the 256 ...
    static constexpr double attackBack48 = 160.0;          // ... that ended 160 earlier
    static constexpr int attackEvery = 16;                 // looked at every 16 samples
    static constexpr int thin = 4;                         // the first pass of a search is on a copy thinned 4 to 1
    static constexpr int searchesApart = 64;               // never two searches in one piece
    static constexpr double leastTap = 2.0;                // no tap is ever read nearer the newest sample than this

    //==============================================================================
    /** Clears, and sets 0 semitones. Nothing is allocated: everything is in the object. Not the audio thread's
        (cosines); call it where the amp prepares. The amp plays only at 48 kHz; other rates (32 to 96 kHz) scale the
        constants and are not what the tests' figures are about. */
    void prepare (double rate) noexcept
    {
        const double k = (rate > 96000.0 ? 96000.0 : rate < 32000.0 ? 32000.0 : rate) / 48000.0;
        const auto whole = [k] (double at48) noexcept { return (int) (at48 * k + 0.5); };

        perMs = 48.0 * k;
        nearest = nearest48 * k;
        fadeLen = whole (spliceFade48);
        window = (whole (window48) / (8 * thin)) * (8 * thin);     // (the sums below go 8 thinned samples at a time)
        shortestJump = shortestJump48 * k;
        jumpGap = jumpGap48 * k;
        tryAgain = whole (tryAgain48);
        afterJump = whole (afterJump48);
        longestJump = whole (longestJumpMs * 48.0);
        mixStep = (float) (1.0 / (onOffFade48 * k));
        attackTap = attackTap48 * k;
        attackFadeLen = whole (attackFade48);
        attackPause = whole (attackPause48);
        attackNow = whole (attackNow48);
        attackBefore = whole (attackBefore48);
        attackBack = whole (attackBack48);
        attackOn = backAtAnAttack;

        for (int i = 0; i < fadeLen; ++i)
            fadeTable[i] = (float) (0.5 - 0.5 * std::cos (pi * (double) (i + 1) / (double) fadeLen));

        for (int i = 0; i < attackFadeLen; ++i)
            attackTable[i] = (float) (0.5 - 0.5 * std::cos (pi * (double) (i + 1) / (double) attackFadeLen));

        for (int s = -mostSemitones; s <= mostSemitones; ++s)
            ratios[s + mostSemitones] = std::pow (2.0, (double) s / 12.0);

        asked = 0;
        clear();
    }

    /** -12..12. Audio thread, at the start of a piece. From 0 the shifted sound comes in over 20 ms, to 0 it goes
        out over 20 ms with the tap still running; between two shifts only the tap's speed changes: the tap's place is
        continuous, so the sound has no step. That change waits for a crossfade that is running to end (4 ms at
        most), so that a tap already on its way out never meets a faster speed than it was started for. */
    void setSemitones (int semitones) noexcept
    {
        const int s = semitones < -mostSemitones ? -mostSemitones : semitones > mostSemitones ? mostSemitones : semitones;

        if (s == asked)
            return;

        asked = s;

        if (s == 0)
        {
            mixTarget = 0.0f;       // (the tap runs on at the shift it had until the mix is at 0)
            waiting = none;
            return;
        }

        mixTarget = 1.0f;

        if (! running)
        {
            setRatio (s);
            startTap();
            mix = 0.0f;
            running = true;
        }
        else
        {
            waiting = s == shift ? none : s;    // (taken in process(), as soon as no crossfade is running)
        }
    }

    /** n samples in place; any n (the amp's pieces are at most 64). At 0 and settled: copies io into the ring and
        leaves io alone. */
    void process (float* io, int n) noexcept
    {
        int i = 0;

        if (running)
        {
            for (; i < n; ++i)
            {
                const float x = std::isfinite (io[i]) ? io[i] : 0.0f;   // (the ring holds numbers only)
                ring[write & mask] = x;
                ++write;
                tap += tapStep;

                float y;

                if (fade > 0)
                {
                    tapNew += step;
                    pin (tap);
                    pin (tapNew);
                    const float g = fadeIsAttack ? attackTable[fadeOf - fade] : fadeTable[fadeOf - fade];
                    y = read (tap) * (1.0f - g) + read (tapNew) * g;

                    if (--fade == 0)
                    {
                        tap = tapNew;
                        tapStep = step;
                    }
                }
                else
                {
                    pin (tap);
                    y = read (tap);

                    if (waiting != none && sinceSearch >= searchesApart)
                    {
                        changeShift();
                    }
                    else if (attackOn && (ticks & (attackEvery - 1)) == 0 && sinceAttack > attackPause
                        && tap > attackTapNow + (double) attackFadeLen && attack())
                    {
                        tapNew = attackTapNow;
                        fade = fadeOf = attackFadeLen;
                        fadeIsAttack = true;
                        sinceAttack = 0;
                        want = shortestNow;
                        ++counted.attacks;
                    }
                    else if (sinceSearch >= searchesApart)
                    {
                        if (! up && tap - nearestNow >= (double) want)
                            spliceDown();
                        else if (up && tap <= nearestNow)
                            spliceUp();
                    }
                }

                ++ticks;
                sinceSearch += sinceSearch < far ? 1 : 0;
                sinceAttack += sinceAttack < far ? 1 : 0;

                if (mix < mixTarget)        mix = mix + mixStep < 1.0f ? mix + mixStep : 1.0f;
                else if (mix > mixTarget)   mix = mix - mixStep > 0.0f ? mix - mixStep : 0.0f;

                if (mix >= 1.0f)
                {
                    io[i] = y;
                }
                else if (mix > 0.0f)
                {
                    io[i] = x + mix * (y - x);
                }
                else if (mixTarget <= 0.0f)
                {
                    running = false;    // (this sample and the rest of the piece are left as they came in)
                    fade = 0;
                    ++i;
                    break;
                }
            }
        }

        for (; i < n; ++i)
        {
            ring[write & mask] = std::isfinite (io[i]) ? io[i] : 0.0f;
            ++write;
        }
    }

    /** false at 0 once the fade has ended. */
    bool active() const noexcept                { return running; }

    /** With the amp's other memories (reset): the ring emptied; the shift asked for stays, fully on or fully off. */
    void clear() noexcept
    {
        std::memset (ring, 0, sizeof (ring));
        write = 0;
        ticks = 0;
        fade = 0;
        fadeOf = 1;
        fadeIsAttack = false;
        sinceSearch = sinceAttack = far;
        running = asked != 0;
        mix = mixTarget = running ? 1.0f : 0.0f;
        waiting = none;
        setRatio (running ? asked : 0);
        startTap();
        counted = {};
    }

    //==============================================================================
    // For tests: the audio thread's own, read between pieces.
    struct Counts
    {
        long splices = 0;       // jumps by a repeat (every one is a crossfade); attacks are not among them
        long forced = 0;        // of those: taken with no good repeat found (no peak in the range, or under goodMatch)
        long quiet = 0;         // of those: taken in quiet, by the shortest jump, with nothing searched
        long searches = 0;
        long attacks = 0;       // times the tap went back to the shortest delay at an attack
        long pinned = 0;        // samples a tap was held at leastTap or at the far end: 0 unless something is wrong
        float lastJump = 0;     // samples
        float lastMatch = 0;
    };

    const Counts& counts() const noexcept       { return counted; }
    void clearCounts() noexcept                 { counted = {}; }

    /** The tap's delay behind the newest sample, in samples (through a crossfade: the tap that is leaving). */
    double tapDelay() const noexcept            { return tap; }
    /** The nearest of the taps being read. */
    double nearestTap() const noexcept          { return fade > 0 && tapNew < tap ? tapNew : tap; }
    int semitones() const noexcept              { return asked; }

    /** For the tests and the listening files only (the owner's ear settles the longest jump, 5c.11): call after
        prepare(), before setSemitones(). */
    void setLongestJumpForTest (double ms) noexcept
    {
        const int n = (int) (ms * perMs + 0.5);
        longestJump = n > mostLongest ? mostLongest : n < 2 * thin ? 2 * thin : n;
        longestNow = longestJump > shortestNow + 2 * thin ? longestJump : shortestNow + 2 * thin;
    }

    void setBackAtAnAttackForTest (bool on) noexcept    { attackOn = on; }

private:
    //==============================================================================
    static constexpr double pi = 3.14159265358979323846;
    static constexpr std::uint32_t mask = ringSize - 1;
    static constexpr int far = 1 << 30;
    static constexpr int none = 99;
    static constexpr int mostFade = 384, mostAttackFade = 192, mostWindow = 768;        // (at 96 kHz)
    static constexpr int mostLongest = 2400;
    static constexpr int mostThinned = (mostWindow + mostLongest) / thin + 8;
    static constexpr int mostPlaces = mostLongest / thin + 8;
    static constexpr double farthestTap = (double) (ringSize - mostWindow - 64);        // (never reached: see pin)

    static_assert ((ringSize & (ringSize - 1)) == 0);
    // the oldest sample a search reads is the tap + the longest jump + the window behind the newest
    static_assert (2 * mostLongest + 2 * mostFade + mostWindow + 512 < ringSize);

    //==============================================================================
    void setRatio (int s) noexcept
    {
        const double r = ratios[s + mostSemitones];
        shift = s;
        step = 1.0 - r;
        up = r > 1.0;
        nearestNow = nearest + (up ? (double) fadeLen * (r - 1.0) : 0.0);
        const double lo = ((double) fadeLen + jumpGap) * (up ? r - 1.0 : 1.0 - r);
        shortestNow = (int) (lo > shortestJump ? lo : shortestJump);
        longestNow = longestJump > shortestNow + 2 * thin ? longestJump : shortestNow + 2 * thin;
        const double on = nearestNow + (double) shortestNow;
        attackTapNow = (double) (int) (up && on > attackTap ? on : attackTap);
        want = shortestNow;
    }

    void startTap() noexcept
    {
        tap = nearestNow + (up ? (double) shortestNow : 0.0);
        tapNew = tap;
        tapStep = step;
        fade = 0;
        want = shortestNow;
    }

    /** From one shift to another while it runs (no crossfade is running, and a search is allowed). The speed simply
        changes. If the tap is now nearer than the new shift allows, it jumps back at once (spliceUp: far enough
        to stand where a jump of the new shift's own would have put it), and through that crossfade the tap that is
        leaving keeps the speed it had: it was always far enough for one crossfade at its own speed, and might not
        be at the new one (16 samples from the newest, at +12, would run 176 past it). */
    void changeShift() noexcept
    {
        setRatio (waiting);
        waiting = none;

        if (up && tap <= nearestNow)
            spliceUp();             // (tapStep stays as it was until this crossfade ends)
        else
            tapStep = step;
    }

    /** The last guard: whatever the rules above let through, no tap reads ahead of the newest sample (the cubic
        needs the sample after the next one) or back past what a search may read. A pinned tap moves with the input
        for that sample: no step. The rules keep every tap about 14 samples behind or more (a tap leaving shifting up
        ends its crossfade at `nearest` less one sample's travel; one arriving starts at least a shortest jump behind
        `nearestNow`, which is more than one crossfade's travel; changeShift keeps both true across a change), so
        this is not expected to happen: Tests/amp_transpose.py holds `pinned` at 0 through every case, the shift
        changed at 200 places among them. */
    void pin (double& t) noexcept
    {
        if (t < leastTap)           { t = leastTap; ++counted.pinned; }
        else if (t > farthestTap)   { t = farthestTap; ++counted.pinned; }
    }

    /** The ring `delay` samples behind the newest, between samples by a 4-point cubic (Catmull-Rom). */
    float read (double delay) const noexcept
    {
        const int whole = (int) delay;                      // (delay >= leastTap: this is its floor)
        const float f = 1.0f - (float) (delay - (double) whole);
        const std::uint32_t i = write - 2u - (std::uint32_t) whole;     // (the sample before the place)
        const float a = ring[(i - 1u) & mask], b = ring[i & mask], c = ring[(i + 1u) & mask], e = ring[(i + 2u) & mask];
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
    }

    //==============================================================================
    void spliceDown() noexcept
    {
        const int reach = (int) (tap - nearestNow);
        const bool mustTake = reach >= longestNow;
        const auto found = search (shortestNow, reach < longestNow ? reach : longestNow, true, mustTake);

        if (! found.taken)
        {
            want = reach + tryAgain;        // (the repeat is not within reach yet)
            return;
        }

        tapNew = tap - found.by;
        want = found.match >= goodMatch && (int) found.by + afterJump > shortestNow ? (int) found.by + afterJump : shortestNow;
        beginSplice (found);
    }

    void spliceUp() noexcept
    {
        // The new tap must start a shortest jump behind `nearestNow`, to have room for its own crossfade and the
        // gap after it. It always does when the jump begins at `nearestNow`. Begun nearer (changeShift, from a
        // shift that let the tap nearer than this one does), the jump is that much longer.
        const double nearer = nearestNow - tap;
        const int lo = shortestNow + (nearer > 1.0 ? (int) nearer + 1 : 0);
        const auto found = search (lo, longestNow > lo + 2 * thin ? longestNow : lo + 2 * thin, false, true);
        tapNew = tap + found.by;
        beginSplice (found);
    }

    struct Found
    {
        double by = 0;
        float match = 0;
        bool taken = false, forced = false, quiet = false;
    };

    void beginSplice (const Found& found) noexcept
    {
        fade = fadeOf = fadeLen;
        fadeIsAttack = false;
        ++counted.splices;
        counted.forced += found.forced ? 1 : 0;
        counted.quiet += found.quiet ? 1 : 0;
        counted.lastJump = (float) found.by;
        counted.lastMatch = found.match;
    }

    /** n is a multiple of 8. Eight sums side by side, so that it is quick without the compiler being let loose on
        the order of the additions. */
    static void sums (const float* a, const float* b, int n, float& ab, float& bb) noexcept
    {
        float s[8] = {}, e[8] = {};

        for (int i = 0; i < n; i += 8)
            for (int k = 0; k < 8; ++k)
            {
                s[k] += a[i + k] * b[i + k];
                e[k] += b[i + k] * b[i + k];
            }

        ab = ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
        bb = ((e[0] + e[1]) + (e[2] + e[3])) + ((e[4] + e[5]) + (e[6] + e[7]));
    }

    /** The window that ends at ring place `end` against the one that ends at `other`, whole (not thinned). */
    void wholeSums (std::uint32_t end, std::uint32_t other, double& ab, double& bb) const noexcept
    {
        double s[4] = {}, e[4] = {};
        const std::uint32_t a0 = end - (std::uint32_t) window + 1u, b0 = other - (std::uint32_t) window + 1u;

        for (int i = 0; i < window; i += 4)
            for (int k = 0; k < 4; ++k)
            {
                const double a = ring[(a0 + (std::uint32_t) (i + k)) & mask], b = ring[(b0 + (std::uint32_t) (i + k)) & mask];
                s[k] += a * b;
                e[k] += b * b;
            }

        ab = (s[0] + s[1]) + (s[2] + s[3]);
        bb = (e[0] + e[1]) + (e[2] + e[3]);
    }

    /** The repeat of the sound at the tap, among the jumps lo..hi: forward (shifting down: towards the newest
        sample) or back. The window of samples that ends at the tap's place is compared with the one that ends the
        jump further on: first on a copy thinned 4 to 1, then within 4 samples at the full rate, then between samples
        by a parabola. Taken: the shortest jump that is a peak inside the range, at least goodMatch, within nearBest
        of the best. With mustTake, the best there is when there is no such peak (a forced splice). */
    Found search (int lo, int hi, bool forward, bool mustTake) noexcept
    {
        ++counted.searches;
        sinceSearch = 0;

        const std::uint32_t place = write - 1u - (std::uint32_t) (int) tap;
        const int nc = window / thin;
        const int first = (lo + thin - 1) / thin, last = hi / thin, places = last - first + 1;
        const int length = nc + (last > 0 ? last : 0);
        // thinned[m] is the sum of the 4 samples from `base + 4m`; the tap's own window is thinned[own .. own + nc)
        const int own = forward ? 0 : (last > 0 ? last : 0);
        const std::uint32_t base = place - (std::uint32_t) window + 1u - (std::uint32_t) (own * thin);

        for (int m = own; m < own + nc; ++m)
            thinned[m] = thinOf (base + (std::uint32_t) (m * thin));

        float ownPower, unused;
        sums (thinned + own, thinned + own, nc, unused, ownPower);

        if (ownPower < (float) nc * 16.0f * quiet * quiet)
            return { (double) lo, 1.0f, true, false, true };        // quiet: any place will do, the nearest one

        if (places <= 0)
            return { (double) lo, 0.0f, mustTake, true, false };

        for (int m = 0; m < length; ++m)
            if (m < own || m >= own + nc)
                thinned[m] = thinOf (base + (std::uint32_t) (m * thin));

        float best = -2.0f;
        int bestAt = 0;

        for (int j = 0; j < places; ++j)
        {
            const int by = first + j;       // (a jump of by * thin samples)
            float ab, bb;
            sums (thinned + own, thinned + (forward ? by : own - by), nc, ab, bb);
            const float s = ab / std::sqrt (ownPower * bb + 1.0e-12f);
            scores[j] = s;

            if (s > best)
            {
                best = s;
                bestAt = j;
            }
        }

        int pick = -1;

        for (int j = 1; j < places - 1; ++j)
            if (scores[j] >= best - nearBest && scores[j] >= goodMatch - thinnedSlack && scores[j - 1] <= scores[j] && scores[j] >= scores[j + 1])
            {
                pick = j;
                break;
            }

        bool forced = false;

        if (pick < 0)
        {
            if (! mustTake)
                return { 0.0, best, false, false, false };

            pick = bestAt;
            forced = true;
        }

        // at the full rate, within one thinned step of the pick
        const int middle = (first + pick) * thin;
        const int from = middle - thin > lo ? middle - thin : lo, to = middle + thin < hi ? middle + thin : hi;
        double ownWhole, unusedWhole, match[2 * thin + 1] = {};
        wholeSums (place, place, unusedWhole, ownWhole);
        int at = 0;

        for (int c = from; c <= to; ++c)
        {
            double ab, bb;
            wholeSums (place, forward ? place + (std::uint32_t) c : place - (std::uint32_t) c, ab, bb);
            match[c - from] = ab / std::sqrt (ownWhole * bb + 1.0e-12);

            if (match[c - from] > match[at])
                at = c - from;
        }

        double by = (double) (from + at);
        const double top = match[at];

        if (at > 0 && at < to - from)
        {
            const double a = match[at - 1], c = match[at + 1], bend = a - 2.0 * top + c;

            if (bend < 0.0)
                by += 0.5 * (a - c) / bend;
        }
        else if (! mustTake)
        {
            return { 0.0, (float) top, false, false, false };      // the peak is at the edge of what can be reached yet: wait for it
        }

        if (top < (double) goodMatch)
        {
            if (! mustTake)
                return { 0.0, (float) top, false, false, false };

            forced = true;
        }

        return { by, (float) top, true, forced, false };
    }

    float thinOf (std::uint32_t at) const noexcept
    {
        return (ring[at & mask] + ring[(at + 1u) & mask]) + (ring[(at + 2u) & mask] + ring[(at + 3u) & mask]);
    }

    /** Has the level just risen by about 8 dB? The last `attackNow` samples against the `attackBefore` that ended
        `attackBack` earlier. */
    bool attack() const noexcept
    {
        float now[4] = {}, before[4] = {};
        const std::uint32_t newest = write - 1u;

        for (int i = 0; i < attackNow; ++i)
        {
            const float v = ring[(newest - (std::uint32_t) i) & mask];
            now[i & 3] += v * v;
        }

        for (int i = 0; i < attackBefore; ++i)
        {
            const float v = ring[(newest - (std::uint32_t) (attackBack + i)) & mask];
            before[i & 3] += v * v;
        }

        const float n = ((now[0] + now[1]) + (now[2] + now[3])) / (float) attackNow;
        const float b = ((before[0] + before[1]) + (before[2] + before[3])) / (float) attackBefore;
        return n > attackRise * b + attackFloor;
    }

    //==============================================================================
    float ring[ringSize] = {};
    std::uint32_t write = 0;            // the next place written (it wraps; only differences are used)
    std::uint32_t ticks = 0;

    double tap = 16.0, tapNew = 16.0;   // samples behind the newest; tapNew is the one a crossfade is going to
    double step = 0.0;                  // 1 - r: what the shift in force adds to a tap each sample
    double tapStep = 0.0;               // what `tap` moves by (the same, but through the crossfade of changeShift)
    bool up = false, running = false;
    int asked = 0;                      // what setSemitones was last given
    int shift = 0;                      // the shift the tap runs at (through a fade to 0: the one it had)
    int waiting = none;                 // a shift asked for while a crossfade runs

    int fade = 0, fadeOf = 1;           // samples left of the crossfade, and its length
    bool fadeIsAttack = false;
    int want = 96;                      // shifting down: a splice is tried once the tap is this far past `nearestNow`
    int sinceSearch = far, sinceAttack = far;
    float mix = 0.0f, mixTarget = 0.0f, mixStep = 1.0f / 960.0f;

    // worked out from the rate (prepare) and from the shift (setRatio)
    double nearest = 16.0, shortestJump = 96.0, jumpGap = 96.0, attackTap = 112.0;
    double nearestNow = 16.0, attackTapNow = 112.0;
    double perMs = 48.0;
    int fadeLen = 192, window = 384, tryAgain = 48, afterJump = 8, longestJump = 1200;
    int shortestNow = 96, longestNow = 1200;
    int attackFadeLen = 96, attackPause = 1440, attackNow = 64, attackBefore = 256, attackBack = 160;
    bool attackOn = backAtAnAttack;

    double ratios[2 * mostSemitones + 1] = {};
    float fadeTable[mostFade] = {}, attackTable[mostAttackFade] = {};
    float thinned[mostThinned] = {}, scores[mostPlaces] = {};       // a search's scratch
    Counts counted;
};
} // namespace amp
