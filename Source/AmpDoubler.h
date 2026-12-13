#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

/** Neural Amp Modeler's Doubler (docs/nam-plan.md 5e): a second take of what is played, made from the amp's finished
    sound. No library, no JUCE in this file, so that a small program can test it alone (Tests/amp_doubler.py builds
    Tests/amp_doubler.cpp round it).

    In the amp it stands after the cab and before Volume and Output level (5e section 3; not wired in yet: step D3).

    The method: `second`, the second take, is the played sound read from a ring of its last 8192 samples through one
    tap that stands `centre` behind the newest sample and drifts slowly round it (two slow sines whose rates have no
    short common period). A distance that moves is a pitch that moves: the copy is a few cents flat while it falls
    back and sharp while it catches up, and exactly in tune on average. That one moving tap is both things a second
    take differs by: when it plays and how it is tuned. There is one tap and never a jump, so nothing is spliced.

    What comes out is `second[i] = played[i] + mix * (copy - played[i])`: at mix 1 the second take alone, at 0 the
    played sound. The mix is the switch and Spread in one value (Spread / 10 when on, 0 when off), ramped over 30 ms
    for its whole travel. Linear on purpose: the result is never louder than the louder of the two (5e section 6).

    The played sound is taken as `const` and never written: the amp's left side stays the samples it gives today.

    Off, once the mix has reached 0, process() copies the piece into the ring and into `second` and does nothing
    else: `second` is `played`, bit for bit, and the drift stands still. The ring is still written, so that switching
    on starts from real sound.

    The delay this adds to what is played is none: the played sound is not delayed by a sample. The second take is
    late on purpose; that is the effect, not latency, and the amp goes on reporting 0 (5e section 7).

    Real-time rules (docs/realtime-rules.md 2): everything is in the object and is the audio thread's own. Nothing is
    allocated anywhere, prepare() included; no lock, no logging, no other thread. The work is the same for every
    sample (one write, one cubic read, the drift's step, the mix): no search, so the worst piece is the average
    piece. The drift and the mix are counted in samples, never in pieces, so the output depends on the samples only,
    not on how they are cut into pieces.

    The tap cannot pass the newest sample nor leave the ring: its distance is held between `nearestMs` and
    `farthestMs` (and inside the ring at any rate), and it moves at most 0.45 % of real time, both by construction.

    A sample that is not a number goes into the ring as silence and counts as silence in the mix, so while the
    Doubler is on `second` is always a number: a model gone wrong is not kept and played back 18 ms later. (Off,
    `second` is the copy of `played`, whatever that holds: the amp's last look is after this.) Denormals are the
    caller's: the amp's block has them flushed (juce::ScopedNoDenormals in Processor::processBlock), and the test
    runs the same way. Nothing here feeds back, so it makes none of its own.

    Only prepare() may be called from another thread than the one that calls process(), and only while process() is
    not running. Everything else is the audio thread's, the figures for tests included.
*/
namespace amp
{
class Doubler
{
public:
    //==============================================================================
    // The plan's constants (5e section 2). Times in milliseconds; prepare() works them out for the rate.
    static constexpr int ringSize = 8192;              // a power of two; 30 ms is 5760 samples at 192 kHz

    static constexpr double centreMs = 18.0;           // how far behind the second take plays. The owner's ear sets it
                                                       // (5e D2: 12, 18 and 25 ms are rendered)
    static constexpr double driftMs = 2.5;             // it strays this far either way
    static constexpr double driftHz1 = 0.23, driftHz2 = 0.37;      // at these rates,
    static constexpr double driftShare1 = 0.6, driftShare2 = 0.4;  // by these shares of driftMs
    static constexpr double nearestMs = 9.0;           // the bound that matters: never nearer (one guitar pulled aside),
    static constexpr double farthestMs = 30.0;         // never further (an echo)
    static constexpr double rampMs = 30.0;             // on, off and Spread: the mix's whole travel

    //==============================================================================
    /** Clears, puts the drift at its start and snaps the mix to the switch and Spread last given to set() (off, in a
        new object): no fade in after it. Nothing is allocated: everything is in the object. Not the audio thread's
        (four cosines); call it where the amp prepares. */
    void prepare (double rate) noexcept
    {
        perMs = (rate > 8000.0 ? rate : 8000.0) / 1000.0;
        mixStep = (float) (1.0 / (rampMs * perMs));

        const double twoPi = 6.283185307179586476925;
        cos1 = std::cos (twoPi * driftHz1 / (perMs * 1000.0));
        sin1 = std::sin (twoPi * driftHz1 / (perMs * 1000.0));
        cos2 = std::cos (twoPi * driftHz2 / (perMs * 1000.0));
        sin2 = std::sin (twoPi * driftHz2 / (perMs * 1000.0));

        setCentre (centreMs);
        clear();
    }

    /** The switch and Spread (0 to 10): what the mix fades to from the next sample, over 30 ms for its whole travel.
        Audio thread, at the start of a piece (and before prepare() or clear(), which snap to it). */
    void set (bool on, float spread) noexcept
    {
        const float s = spread * 0.1f;
        target = on ? (s > 1.0f ? 1.0f : s > 0.0f ? s : 0.0f) : 0.0f;       // (not a number: 0)

        if (target > 0.0f)
            running = true;
    }

    /** Fills `second` from `played`, which is never written; the two may not be the same memory. Any `n` (the amp's
        pieces are 64 at most). */
    void process (const float* played, float* second, int n) noexcept
    {
        int i = 0;

        while (i < n)
        {
            if (! running)
            {
                // Off: the ring keeps the sound (numbers only), `second` is `played` bit for bit.
                for (int k = i; k < n; ++k)
                    ring[(write + (std::uint32_t) (k - i)) & mask] = std::isfinite (played[k]) ? played[k] : 0.0f;

                write += (std::uint32_t) (n - i);
                std::memcpy (second + i, played + i, sizeof (float) * (std::size_t) (n - i));
                return;
            }

            for (; i < n && running; ++i)
            {
                const float d = std::isfinite (played[i]) ? played[i] : 0.0f;
                ring[write & mask] = d;
                ++write;

                // the drift: two slow turns, a step each sample
                const double s1 = sinA * cos1 + cosA * sin1, c1 = cosA * cos1 - sinA * sin1;
                const double s2 = sinB * cos2 + cosB * sin2, c2 = cosB * cos2 - sinB * sin2;
                sinA = s1; cosA = c1; sinB = s2; cosB = c2;

                if ((++ticks & 0xffffu) == 0)       // (kept on the circle: a rounding's worth every second or so)
                {
                    const double ka = 0.5 * (3.0 - (sinA * sinA + cosA * cosA)), kb = 0.5 * (3.0 - (sinB * sinB + cosB * cosB));
                    sinA *= ka; cosA *= ka; sinB *= kb; cosB *= kb;
                }

                double t = centre + depth1 * sinA + depth2 * sinB;

                if (t < least)          { t = least; ++held; }
                else if (t > most)      { t = most; ++held; }

                tap = t;
                if (t < tapLeast) tapLeast = t;
                if (t > tapMost)  tapMost = t;

                const float c = read (t);

                if (mix < target)       { mix += mixStep; if (mix > target) mix = target; }
                else if (mix > target)  { mix -= mixStep; if (mix < target) mix = target; }

                if (mix > 0.0f || target > 0.0f)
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

    /** With the amp's other memories (reset): the ring emptied, the drift back at its start; the switch and Spread
        asked for stay, fully there. Audio thread: 32 kB set to zero, nothing else. */
    void clear() noexcept
    {
        std::memset (ring, 0, sizeof (ring));
        write = 0;
        ticks = 0;
        sinA = sinB = 0.0;
        cosA = cosB = 1.0;
        mix = target;
        running = target > 0.0f;
        tap = centre;
        clearFigures();
    }

    //==============================================================================
    // For tests: the audio thread's own, read between pieces.
    /** The tap's distance behind the newest sample, in samples: now, and the least and most since clearFigures(). */
    double tapNow() const noexcept          { return tap; }
    double leastTap() const noexcept        { return tapLeast; }
    double mostTap() const noexcept         { return tapMost; }
    /** Samples the tap was held at a bound: 0 unless something is wrong. */
    long heldAtABound() const noexcept      { return held; }
    float mixNow() const noexcept           { return mix; }
    double samplesPerMs() const noexcept    { return perMs; }
    void clearFigures() noexcept            { tapLeast = 1.0e9; tapMost = 0.0; held = 0; }

    /** For the tests and the listening files only (the owner's ear settles how far behind, 5e D2): call after
        prepare(), before the first process(). */
    void setCentreForTest (double ms) noexcept      { setCentre (ms); tap = centre; }

private:
    //==============================================================================
    static constexpr std::uint32_t mask = ringSize - 1;
    static_assert ((ringSize & (ringSize - 1)) == 0);
    // (the tap's speed: at most this share of real time. 2 % is the plan's bound)
    static_assert (driftMs * 0.001 * 6.283185307179586476925 * (driftShare1 * driftHz1 + driftShare2 * driftHz2) < 0.02);
    static_assert (centreMs - driftMs >= nearestMs && centreMs + driftMs <= farthestMs);

    /** Where the tap stands and how far it strays, in samples, inside the bounds whatever is asked and whatever the
        rate: between nearestMs and farthestMs, and never further than the ring holds (beyond 192 kHz the times are
        held at what the ring allows). */
    void setCentre (double ms) noexcept
    {
        const double ringMost = (double) (ringSize - 8);            // (the cubic reads one sample further back)
        most = farthestMs * perMs < ringMost ? farthestMs * perMs : ringMost;
        least = nearestMs * perMs < most - 16.0 ? nearestMs * perMs : most - 16.0;

        double depth = driftMs * perMs;
        if (depth > 0.5 * (most - least)) depth = 0.5 * (most - least);

        const double c = ms * perMs;
        centre = c < least + depth ? least + depth : c > most - depth ? most - depth : c;
        depth1 = depth * driftShare1;
        depth2 = depth * driftShare2;
    }

    /** The ring `delay` samples behind the newest, between samples by a 4-point cubic (Catmull-Rom), as the
        transposer reads. `delay` is at least `least`, which is far more than the two samples this needs. */
    float read (double delay) const noexcept
    {
        const int whole = (int) delay;
        const float f = 1.0f - (float) (delay - (double) whole);
        const std::uint32_t i = write - 2u - (std::uint32_t) whole;     // (the sample before the place)
        const float a = ring[(i - 1u) & mask], b = ring[i & mask], c = ring[(i + 1u) & mask], e = ring[(i + 2u) & mask];
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
    }

    //==============================================================================
    float ring[ringSize] = {};
    std::uint32_t write = 0, ticks = 0;

    double perMs = 48.0;
    double centre = centreMs * 48.0, depth1 = 0.0, depth2 = 0.0, least = nearestMs * 48.0, most = farthestMs * 48.0;
    double cos1 = 1.0, sin1 = 0.0, cos2 = 1.0, sin2 = 0.0;      // one sample's turn of each
    double sinA = 0.0, cosA = 1.0, sinB = 0.0, cosB = 1.0;      // where each turn is

    float mix = 0.0f, target = 0.0f, mixStep = 1.0f / 1440.0f;
    bool running = false;

    double tap = centreMs * 48.0, tapLeast = 1.0e9, tapMost = 0.0;
    long held = 0;
};
}
