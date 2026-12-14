#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

/** Neural Amp Modeler's Doubler (docs/nam-plan.md 5e): a second take of what is played, made from the amp's finished
    sound. No library, no JUCE in this file, so that a small program can test it alone (Tests/amp_doubler.py builds
    Tests/amp_doubler.cpp round it).

    In the amp it stands after the cab and before Volume and Output level (5e section 3; Amp.cpp, Impl::piece).

    The method (5e sections 2 and 7; what Neural DSP's doubler does, and what the owner chose by ear): `second`, the
    second take, is the played sound read from a ring of its last 8192 samples, `D` samples behind the newest. `D` is
    a whole number, so nothing is read between samples: outside a change `second[i]` is `played[i - D]`, the same
    bits. Each time the player strikes a note a new `D` is drawn, Spread plus anything from 0 to 10 ms by chance, and
    then held until the next. A distance that does not move is a pitch that does not move.

    A struck note is looked for in `heard`, the player's sound before anything has driven it (in the amp: after
    Transpose, before the pedal board), the same piece of time as `played`. A driven amp's level hardly moves at an
    attack; the bare strings' does.

    The detector, the same work for every sample: what it follows is how sharply `heard` bends, the difference
    taken twice, each time between samples `apartMs` apart (two samples at 48 kHz): `now - 2 * before + beforeThat`.
    That is the sound with its low end taken down 12 dB for each octave, most kept at 12 kHz and nothing at 24: a
    struck string begins with a burst at the top; a chord left ringing, whose level swells and falls as its strings
    beat, has almost nothing there; and a string that is still ringing when the next is struck has lost its top by
    then. `quick` follows the size of that (up in a fifth of a millisecond, down in 30 ms, so that a low note is a
    level and not a row of humps), `slow` follows `quick` (25 ms). An attack is the sample at which `quick` first
    stands over `attackRatio` times `slow` (and over a floor far under any playing). It is taken only at that
    sample: an attack that begins while the last one's wait runs is not taken late, when the wait ends, because its
    copy would then come out half at the old distance and half at the new. It is passed by, and the distance stays.
    The samples are a time apart and not a count, so the detector listens in the same band at every rate, and the
    floor means the same playing at every rate.
    A sound cut off dead, in one sample, is a step as well, and may be taken for an attack (the test tells it of a
    held chord whose strings are cut one after another): a new distance where nothing was struck, no more than that.

    (Why this and nothing simpler, all of it tried against Tests/amp_doubler.py's made-up playing, which is all
    there is until a guitar is played through it in the room. The level of `heard` as it is, which the plan first
    asked: no ratio found both the strums and no attack in a held chord, and of a riff struck softly it found 16 to
    36 of 49 hits. The difference taken once, between neighbouring samples, which the Doubler was first built on
    (6 dB an octave): every hit of the test's own strings, but of a second kind of made-up string that keeps its
    top (5e section 14) 10, 7 and 3 of 16 strums and 22, 19 and 11 of 24 notes struck over ringing ones, because
    what still rings holds `quick` up. The difference taken twice between neighbouring samples, which the review
    tried: 16, 16, 7 and 24, 24, 20, but it listens where hiss is loudest and a pickup gives least, and with hiss
    under quiet playing it lost the muted riff itself. Two samples apart finds 16, 15, 7 and 24, 24, 19, and the
    test's own softly struck strings sooner than the first did; with hiss under the playing it finds as much as
    the first or more wherever the playing's largest sample is a hundred times the hiss's, bare or through a
    made-up pickup. Where it is only forty times, through the pickup, it finds fewer hits of a muted riff than the
    first did (33 of 48 against 42) and takes four that are no hit; both have lost every strum by then. Three
    apart, and a mix of two and three, stand hiss better still and find softly struck strings later. The test
    tells all of it for the one that is here. The cost over the first: one more subtraction, and the last few
    samples heard kept.)

    The move from the old distance to the new one is a linear crossfade between two taps, 3 ms long, moved on every
    sample. The rules that guard it: never more than two taps (the one playing, the one faded to); a fade once begun
    always ends; a new distance is taken only when no fade runs and the wait of 80 ms since the last one is over;
    both distances are inside the bounds (5 to 30 ms, and inside the ring at any rate). And the tie: the fade and
    the time to find an attack are together no longer than the nearest distance, so the fade has ended before the
    attack's own copy comes out. (The 2 ms is checked by the test on its muted riff, its strums and its plucks as
    they come, driven or not, and at a hundredth of their level. Strings struck softly with their top taken off
    above 500 Hz are told there, not checked: all are found, most within 2 ms and the rest within 5, and a note
    with so little attack has little to split.)

    A changed Spread is taken as an attack, by the same rules, so that a turn of the knob is heard without striking
    a note. The knob never moves a tap by any other way.

    The draw is a small generator of whole numbers in the object, started from a fixed number in prepare() and
    clear() and stepped only when a distance is drawn: the same playing gives the same bits on every run. The first
    distance is Spread plus 5 ms.

    On and off: `second[i] = played[i] + mix * (copy - played[i])`, the mix 0 or 1, ramped over 30 ms and moved on
    every sample while the doubler runs; it runs until the mix has reached 0. Linear on purpose: the result is never
    louder than the louder of the two. With the mix at 1 nothing is multiplied: `second[i]` is the copy. Spread has no
    part in the mix. The copy is as loud as the played take: the owner heard it so, and with the right side 1.3 dB
    up as Neural DSP's has it, and chose equal loudness (5e section 14, 2026-12-12). Nothing is multiplied where
    `second` is written.

    The played sound is taken as `const` and never written, and so is `heard`: the amp's left side stays the samples
    it gives today.

    Off, once the mix has reached 0, process() copies the piece into the ring and into `second` and does nothing
    else: `second` is `played`, bit for bit, `heard` is not read, the detector and the draw stand still. The ring is
    still written, so that switching on starts from real sound. Switched on, the followers start from nothing, so
    the first sound is an attack; the distance it starts from is the Spread of that moment plus what was last drawn.

    The delay this adds to what is played is none: the played sound is not delayed by a sample. The second take is
    late on purpose; that is the effect, not latency, and the amp goes on reporting 0 (5e section 7).

    Real-time rules (docs/realtime-rules.md 2): everything is in the object and is the audio thread's own. Nothing is
    allocated anywhere, prepare() included; no lock, no logging, no other thread. The work is the same for every
    sample (one write, the detector's step, one read, two while a fade runs, the mix): no search, so the worst piece
    is the average piece. The detector, the wait, the fade and the mix are counted in samples, never in pieces, so
    the output depends on the samples only, not on how they are cut into pieces.

    Numbers. A sample is taken into the ring, and into the detector, only if its size is under `tooLarge`; an
    infinity, a not-a-number and anything larger count as silence (the comparison is false for all three). So while
    the Doubler is on `second` is always a number, and no sum here can leave a float: the largest is the
    twice-taken difference of three samples heard, a follower's step or a fade between two samples, each no more than 4 * tooLarge. A denormal is silence too, so that the ring never
    holds one: every other sample is kept bit for bit. (Off, `second` is the copy of `played`, whatever that holds: the amp's last
    look is after this.) Nothing here feeds back; the followers fall towards nothing, and the amp's block has
    denormals flushed (juce::ScopedNoDenormals in Processor::processBlock), as the test has.

    Only prepare() may be called from another thread than the one that calls process(), and only while process() is
    not running. Everything else is the audio thread's, the figures for tests included.
*/
namespace amp
{
class Doubler
{
public:
    //==============================================================================
    // The plan's constants (5e section 2). Times in milliseconds; prepare() works them out for the rate, each to a
    // whole number of samples.
    static constexpr int ringSize = 8192;              // a power of two; 30 ms is 5760 samples at 192 kHz

    static constexpr double spreadLeastMs = 5.0;       // Spread, the knob: how far behind the second take plays,
    static constexpr double spreadMostMs = 20.0;       // before what is drawn is added
    static constexpr double spreadStartMs = 6.0;
    static constexpr double drawnMs = 10.0;            // drawn at each attack: 0 to this, every length as likely
    static constexpr double firstDrawnMs = 5.0;        // the drawn part before anything is drawn
    static constexpr double nearestMs = 5.0;           // the bound: never nearer,
    static constexpr double farthestMs = 30.0;         // never further (an echo)
    static constexpr double fadeMs = 3.0;              // from one distance to the next
    static constexpr double findMs = 2.0;              // an attack is found within this (the test checks it)
    static constexpr double waitMs = 80.0;             // after a new distance, before the next is taken
    static constexpr double rampMs = 30.0;             // on and off: the mix's whole travel

    // The detector's (plugin-host's to set against the test, 5e section 7).
    static constexpr double quickRiseMs = 0.2, quickFallMs = 30.0, slowMs = 25.0;
    static constexpr double apartMs = 1.0 / 24.0;      // what is followed: the difference taken twice, each time over
                                                       // this long (two samples at 48 kHz; most kept at 12 kHz)
    static constexpr int keptHeard = 32;               // the last samples heard, for that: a power of two, and more
                                                       // than twice `apartMs` at any rate to 192 kHz
    static constexpr float attackRatio = 1.7f;         // an attack: `quick` over this many times `slow`
    // and over this. What it means for playing (the test tells it): playing with any top to it is found far
    // lower than anyone plays (every hit of the test's muted riff with its largest sample at 0.001, 60 dB under
    // full scale); strings struck softly with nothing above 500 Hz are all found while their largest sample is
    // over about 0.005 (45 dB under), most of them at 0.0016 (56 dB under) and none at 0.0005. The detector
    // listens after the Input knob, so a player whose meter is in its zone is far above that.
    static constexpr float attackFloor = 2.0e-4f;

    static constexpr float tooLarge = 1.0e30f;         // what is taken in is smaller than this
    static constexpr float smallest = 1.17549435e-38f; // and no smaller than this, the smallest ordinary float: a
                                                       // denormal is silence

    //==============================================================================
    /** Clears, starts the draw again and snaps the mix to the switch last given to set() (off, in a new object): no
        fade in after it. The distance is the Spread last given plus 5 ms. Nothing is allocated: everything is in
        the object. Not the audio thread's (three exponentials); call it where the amp prepares, after set(). */
    void prepare (double rate) noexcept
    {
        perMs = (rate > 8000.0 ? rate : 8000.0) / 1000.0;

        most = whole (farthestMs);
        if (most > ringSize - 2) most = ringSize - 2;               // (beyond 192 kHz: held at what the ring allows)
        least = whole (nearestMs);
        if (least > most) least = most;

        fadeLength = whole (fadeMs);
        if (fadeLength < 1) fadeLength = 1;
        fadeStep = 1.0f / (float) fadeLength;
        waitLength = whole (waitMs);
        if (waitLength <= fadeLength) waitLength = fadeLength + 1;  // (an attack never finds a fade running)
        drawnMost = whole (drawnMs);
        mixStep = (float) (1.0 / (rampMs * perMs));

        apart = (std::uint32_t) whole (apartMs);
        if (apart < 1u) apart = 1u;
        if (apart > (std::uint32_t) (keptHeard - 1) / 2u) apart = (std::uint32_t) (keptHeard - 1) / 2u;   // (beyond 360 kHz)

        quickRise = (float) (1.0 - std::exp (-1.0 / (quickRiseMs * perMs)));
        quickFall = (float) (1.0 - std::exp (-1.0 / (quickFallMs * perMs)));
        slowStep = (float) (1.0 - std::exp (-1.0 / (slowMs * perMs)));

        spreadWanted = spreadIn (wantedMs);
        clear();
    }

    /** The switch, and Spread in milliseconds (5 to 20; less is 5, more is 20, not a number is 5). The switch is
        what the mix fades to from the next sample, over 30 ms; a changed Spread is a new distance, drawn as soon as
        no fade runs and the wait is over. Audio thread, at the start of a piece (and before prepare() or clear(),
        which snap to it). */
    void set (bool on, float spreadMs) noexcept
    {
        wantedOn = on;
        wantedMs = spreadMs >= (float) spreadLeastMs ? (spreadMs <= (float) spreadMostMs ? spreadMs : (float) spreadMostMs)
                                                      : (float) spreadLeastMs;        // (not a number: the least)
        spreadWanted = spreadIn (wantedMs);
        target = on ? 1.0f : 0.0f;

        if (on && ! running)
            start();
    }

    /** Fills `second` from `played`; attacks are looked for in `heard`. Neither is written; `second` may be the
        memory of neither. Any `n` (the amp's pieces are 64 at most). */
    void process (const float* played, const float* heard, float* second, int n) noexcept
    {
        int i = 0;

        while (i < n)
        {
            if (! running)
            {
                // Off: the ring keeps the sound, `second` is `played` bit for bit. `heard` is not read.
                for (int k = i; k < n; ++k)
                    ring[(write + (std::uint32_t) (k - i)) & mask] = taken (played[k]);

                write += (std::uint32_t) (n - i);
                std::memcpy (second + i, played + i, sizeof (float) * (std::size_t) (n - i));
                return;
            }

            for (; i < n && running; ++i)
            {
                const float d = taken (played[i]);
                ring[write & mask] = d;
                ++write;

                // the detector: the same work on every sample
                const float now = taken (heard[i]);
                const float h = std::fabs (now - 2.0f * before[(heardAt - apart) & keptMask] + before[(heardAt - 2u * apart) & keptMask]);
                before[heardAt & keptMask] = now;
                ++heardAt;
                quick += (h > quick ? quickRise : quickFall) * (h - quick);
                slow += slowStep * (quick - slow);
                const bool over = quick > attackRatio * slow + attackFloor;
                const bool attack = over && ! wasOver;
                wasOver = over;

                if (waitLeft > 0)
                {
                    --waitLeft;
                }
                else if (fadeLeft == 0 && (attack || spreadWanted != spreadDrawnFrom))
                {
                    if (attack) ++attacks; else ++turns;
                    draw();
                }

                // the copy: one sample out of the ring, or two while a fade runs
                float c = ring[(write - 1u - (std::uint32_t) distance) & mask];

                if (fadeLeft > 0)
                {
                    --fadeLeft;

                    if (fadeLeft > 0)
                    {
                        const float old = ring[(write - 1u - (std::uint32_t) distanceBefore) & mask];
                        c = old + (float) (fadeLength - fadeLeft) * fadeStep * (c - old);
                    }
                }

                // on and off
                if (mix < target)       { mix += mixStep; if (mix > target) mix = target; }
                else if (mix > target)  { mix -= mixStep; if (mix < target) mix = target; }

                if (mix >= 1.0f)
                {
                    second[i] = c;
                }
                else if (mix > 0.0f || target > 0.0f)
                {
                    second[i] = d + mix * (c - d);
                }
                else
                {
                    second[i] = played[i];      // the fade out has ended on this sample: from here it is not there
                    running = false;
                }
            }
        }
    }

    /** false once the mix has reached 0: `second` is then `played`. */
    bool active() const noexcept            { return running; }

    /** With the amp's other memories (reset, and a piece the amp's last look refuses): the ring and the detector
        emptied, the draw at its start again, the distance the Spread last given plus 5 ms; the switch asked for
        stays, fully there. Audio thread: 32 kB set to zero, nothing else. Call set() before it. */
    void clear() noexcept
    {
        std::memset (ring, 0, sizeof (ring));
        write = 0;
        seed = seedAtStart;
        drawn = whole (firstDrawnMs);
        mix = target;
        running = false;

        if (wantedOn)
            start();

        attacks = turns = fades = 0;
        clearFigures();
    }

    //==============================================================================
    // For tests: the audio thread's own, read between pieces.
    /** How far behind the newest sample the copy is read, in samples (while a fade runs: where it is going), and the
        least and most since clearFigures(). */
    int distanceNow() const noexcept        { return distance; }
    int leastDistance() const noexcept      { return distanceLeast; }
    int mostDistance() const noexcept       { return distanceMost; }
    /** Attacks taken, new distances taken for a turn of Spread, and fades begun (their sum), since prepare() or
        clear(). */
    long attacksTaken() const noexcept      { return attacks; }
    long spreadTurnsTaken() const noexcept  { return turns; }
    long fadesBegun() const noexcept        { return fades; }
    bool fading() const noexcept            { return fadeLeft > 0; }
    float mixNow() const noexcept           { return mix; }
    double samplesPerMs() const noexcept    { return perMs; }
    int fadeSamples() const noexcept        { return fadeLength; }
    int waitSamples() const noexcept        { return waitLength; }
    int nearestSamples() const noexcept     { return least; }
    int farthestSamples() const noexcept    { return most; }
    void clearFigures() noexcept            { distanceLeast = distanceMost = distance; }

private:
    //==============================================================================
    static constexpr std::uint32_t mask = ringSize - 1;
    static constexpr std::uint32_t seedAtStart = 0x2f6e2b1u;
    static constexpr std::uint32_t keptMask = keptHeard - 1;
    static_assert ((ringSize & (ringSize - 1)) == 0 && (keptHeard & (keptHeard - 1)) == 0);
    static_assert (fadeMs + findMs <= nearestMs);                   // the tie (5e section 2)
    static_assert (spreadLeastMs >= nearestMs && spreadMostMs + drawnMs <= farthestMs);
    static_assert (waitMs > fadeMs && firstDrawnMs <= drawnMs);

    int whole (double ms) const noexcept                { return (int) (ms * perMs + 0.5); }
    int spreadIn (float ms) const noexcept              { return bounded (whole ((double) ms)); }
    int bounded (int samples) const noexcept            { return samples < least ? least : samples > most ? most : samples; }

    static float taken (float x) noexcept
    {
        const float size = std::fabs (x);
        return size < tooLarge && size >= smallest ? x : 0.0f;
    }

    /** Running from here: the detector from nothing, no fade, no wait, and the distance the Spread of this moment
        plus what was last drawn. (The mix is at 0 or snapped: no tap is heard to move.) */
    void start() noexcept
    {
        running = true;
        quick = slow = 0.0f;
        std::memset (before, 0, sizeof (before));
        heardAt = 0;
        wasOver = false;
        waitLeft = fadeLeft = 0;
        spreadDrawnFrom = spreadWanted;
        distance = distanceBefore = bounded (spreadWanted + drawn);
        note();
    }

    /** A new distance: Spread plus 0 to 10 ms, every whole number of samples as likely as another; the fade to it
        and the wait begin. Called only when no fade runs. */
    void draw() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        drawn = (int) (((std::uint64_t) seed * (std::uint64_t) (drawnMost + 1)) >> 32);
        spreadDrawnFrom = spreadWanted;
        distanceBefore = distance;
        distance = bounded (spreadWanted + drawn);
        fadeLeft = fadeLength;
        waitLeft = waitLength;
        ++fades;
        note();
    }

    void note() noexcept
    {
        if (distance < distanceLeast) distanceLeast = distance;
        if (distance > distanceMost)  distanceMost = distance;
    }

    //==============================================================================
    float ring[ringSize] = {};
    std::uint32_t write = 0, seed = seedAtStart;

    double perMs = 48.0;
    int least = 240, most = 1440, fadeLength = 144, waitLength = 3840, drawnMost = 480;
    float fadeStep = 1.0f / 144.0f, mixStep = 1.0f / 1440.0f;
    float quickRise = 0.1f, quickFall = 0.0007f, slowStep = 0.00083f;

    float wantedMs = (float) spreadStartMs;
    bool wantedOn = false;
    int spreadWanted = 288, spreadDrawnFrom = 288, drawn = 240;
    int distance = 528, distanceBefore = 528, fadeLeft = 0, waitLeft = 0;

    float quick = 0.0f, slow = 0.0f;
    float before[keptHeard] = {};                       // the last samples heard, newest at heardAt - 1
    std::uint32_t heardAt = 0, apart = 2;
    bool wasOver = false;

    float mix = 0.0f, target = 0.0f;
    bool running = false;

    int distanceLeast = 528, distanceMost = 528;
    long attacks = 0, turns = 0, fades = 0;
};
}
