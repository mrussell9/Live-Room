#pragma once

#include <algorithm>

/** The one pan law: how much of a stereo pair's left and right side is heard for a pan from -1 (left) through
    0 (centre) to +1 (right). The Studio's tracks, the Main mix and every player's mix use it, so a take plays
    back where it was heard.

        left  = min (1, 1 - pan)
        right = min (1, 1 + pan)

    Centre is exactly 1 on both sides (multiplying by it changes nothing, bit for bit), and no pan ever makes a
    side louder, so it cannot push a mix into its limiter. For a mono instrument (the same on both sides) it
    places it; for a stereo sound it is a balance: turning fully left drops the right side, it does not fold the
    right into the left. A pan outside -1..1 counts as the nearest end; one that is not a number, as centre.

    Called on the message thread for the live mixes (the audio thread is handed the two gains and only ramps
    them) and on the audio thread for a Studio track's own pan: it allocates nothing and cannot fail.
*/
inline void panSides (float pan, float& left, float& right) noexcept
{
    if (! (pan >= -1.0f))   pan = pan < -1.0f ? -1.0f : 0.0f;   // (below the left end; or not a number at all)
    if (pan > 1.0f)         pan = 1.0f;

    left = std::min (1.0f, 1.0f - pan);
    right = std::min (1.0f, 1.0f + pan);
}

/** A pan as it is stored: within -1..1, centre if it is not a number. */
inline float clampedPan (float pan) noexcept
{
    return pan >= -1.0f ? std::min (1.0f, pan) : (pan < -1.0f ? -1.0f : 0.0f);
}
