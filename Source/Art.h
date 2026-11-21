#pragma once

#include "Engine.h"
#include "BinaryData.h"
#include "SpriteMetrics.h"

/*  The room and every instrument are 3D renders made by art/render.py (Blender).
    The numbers below describe the cameras used there, so the app can place each
    instrument cut-out on the stage floor at the right size for its depth.
*/
namespace art
{
// The room camera: how far it tilts down, its height above the floor (m) and its focal length
// as a multiple of the image height. Printed by `render.py room`.
constexpr float cameraPitch = 0.24498f;
constexpr float cameraHeight = 3.2f;
constexpr float focalOverHeight = 1.66667f;
constexpr float roomAspect = 2.0f;
constexpr float zoomAtBack = 1.65f, zoomAtFront = 0.95f;
constexpr float floorTop = 0.46f;     // where the floor meets the back wall, as a fraction of the image height

struct Sprite
{
    Image image;
    float metresWide;      // real-world width covered by the whole image
    float anchorY;         // where the floor point under the instrument sits, as a fraction of the image height
    float footprint;       // approximate width of the instrument on the floor, in metres
};

/** The instruments a member of this type can choose between (just one for keys and vocals). */
inline StringArray models (InstrumentType type)
{
    if (type == InstrumentType::guitar)  return { "Stratocaster", "Les Paul", "ES-335", "Acoustic" };
    if (type == InstrumentType::bass)    return { "P Bass", "PJ Bass", "Rickenbacker 4001" };
    if (type == InstrumentType::drums)   return { "Blue kit", "Black kit" };
    return { instrumentLabel (type) };
}

inline Sprite makeSprite (const char* data, int size, metrics::Frame frame, float footprint)
{
    return { ImageCache::getFromMemory (data, size), frame.metresWide, frame.anchorY, footprint };
}

inline const Sprite& sprite (InstrumentType type, int model)
{
    using namespace BinaryData;
    static const std::array<Sprite, 4> guitars
    {
        makeSprite (guitar_strat_png,   guitar_strat_pngSize,   metrics::guitar_strat, 0.75f),
        makeSprite (guitar_lespaul_png, guitar_lespaul_pngSize, metrics::guitar_lespaul, 0.75f),
        makeSprite (guitar_es335_png,   guitar_es335_pngSize,   metrics::guitar_es335, 0.75f),
        makeSprite (guitar_acoustic_png, guitar_acoustic_pngSize, metrics::guitar_acoustic, 0.75f),
    };
    static const std::array<Sprite, 3> basses
    {
        makeSprite (bass_pbass_png,   bass_pbass_pngSize,   metrics::bass_pbass, 0.75f),
        makeSprite (bass_pjbass_png,  bass_pjbass_pngSize,  metrics::bass_pjbass, 0.75f),
        makeSprite (bass_ric4001_png, bass_ric4001_pngSize, metrics::bass_ric4001, 0.75f),
    };
    static const std::array<Sprite, 2> kits
    {
        makeSprite (drums_blue_png,  drums_blue_pngSize,  metrics::drums_blue, 2.7f),
        makeSprite (drums_black_png, drums_black_pngSize, metrics::drums_black, 2.7f),
    };
    static const Sprite keys   = makeSprite (keys_png,   keys_pngSize,   metrics::keys, 1.6f);
    static const Sprite vocals = makeSprite (vocals_png, vocals_pngSize, metrics::vocals, 0.7f);

    const auto wrap = [model] (size_t count)   { return (size_t) (((model % (int) count) + (int) count) % (int) count); };

    switch (type)
    {
        case InstrumentType::drums:   return kits[wrap (kits.size())];
        case InstrumentType::guitar:  return guitars[wrap (guitars.size())];
        case InstrumentType::bass:    return basses[wrap (basses.size())];
        case InstrumentType::keys:    return keys;
        case InstrumentType::vocals:  return vocals;
    }

    return keys;
}

/** The amp standing in the room for an instrument, or nullptr if it has none (see Member::usesAmp).
    Amps come only from plugins that have amps of their own: Archetype Nolly and Tone King.
*/
inline const Sprite* ampSprite (const Member& m)
{
    using namespace BinaryData;

    if (! m.usesAmp())
        return nullptr;

    if (m.followsToneKing())   // the combo, in the colour chosen in the plugin
    {
        static const std::array<Sprite, 4> combos
        {
            makeSprite (toneking_turquoise_png, toneking_turquoise_pngSize, metrics::toneking_turquoise, 0.65f),
            makeSprite (toneking_red_png,       toneking_red_pngSize,       metrics::toneking_red,       0.65f),
            makeSprite (toneking_brown_png,     toneking_brown_pngSize,     metrics::toneking_brown,     0.65f),
            makeSprite (toneking_cream_png,     toneking_cream_pngSize,     metrics::toneking_cream,     0.65f),
        };

        return &combos[(size_t) jlimit (0, 3, m.toneKingColour)];
    }

    if (m.followsNolly())   // the cab the plugin is set to; its head goes on top (see ampHead)
    {
        static const std::array<Sprite, 4> cabs
        {
            makeSprite (nolly_cab_clean_png,  nolly_cab_clean_pngSize,  metrics::nolly_cab_clean,  0.8f),
            makeSprite (nolly_cab_crunch_png, nolly_cab_crunch_pngSize, metrics::nolly_cab_crunch, 0.8f),
            makeSprite (nolly_cab_rhythm_png, nolly_cab_rhythm_pngSize, metrics::nolly_cab_rhythm, 0.8f),
            makeSprite (nolly_cab_lead_png,   nolly_cab_lead_pngSize,   metrics::nolly_cab_lead,   0.8f),
        };

        return &cabs[(size_t) jlimit (0, 3, m.nollyCab)];
    }

    if (m.followsDarkglass())   // the bass cabinet the plugin is set to; its pedal goes on top (see ampHead)
    {
        static const std::array<Sprite, 2> cabs
        {
            makeSprite (darkglass_cab_2x10_png, darkglass_cab_2x10_pngSize, metrics::darkglass_cab_2x10, 0.7f),
            makeSprite (darkglass_cab_8x10_png, darkglass_cab_8x10_pngSize, metrics::darkglass_cab_8x10, 0.75f),
        };

        return &cabs[(size_t) jlimit (0, 1, m.darkglassCab)];
    }

    return nullptr;
}

/** The separate amp head that stands on top of the cabinet from ampSprite(), if this amp has one. */
inline const Sprite* ampHead (const Member& m)
{
    using namespace BinaryData;

    if (m.usesAmp() && m.followsDarkglass())   // not a head but the preamp pedal, stood on the cabinet
    {
        static const std::array<Sprite, 2> pedals
        {
            makeSprite (darkglass_pedal_b7k_png, darkglass_pedal_b7k_pngSize, metrics::darkglass_pedal_b7k, 0.3f),
            makeSprite (darkglass_pedal_vdu_png, darkglass_pedal_vdu_pngSize, metrics::darkglass_pedal_vdu, 0.3f),
        };

        return &pedals[(size_t) jlimit (0, 1, m.darkglassPedal)];
    }

    if (! (m.usesAmp() && m.followsNolly()))
        return nullptr;

    static const std::array<Sprite, 4> heads
    {
        makeSprite (nolly_head_clean_png,  nolly_head_clean_pngSize,  metrics::nolly_head_clean,  0.7f),
        makeSprite (nolly_head_crunch_png, nolly_head_crunch_pngSize, metrics::nolly_head_crunch, 0.7f),
        makeSprite (nolly_head_rhythm_png, nolly_head_rhythm_pngSize, metrics::nolly_head_rhythm, 0.7f),
        makeSprite (nolly_head_lead_png,   nolly_head_lead_pngSize,   metrics::nolly_head_lead,   0.7f),
    };

    return &heads[(size_t) jlimit (0, 3, m.nollyHead)];
}

// How far up the screen the top of a Nolly cabinet is from its base, in metres of sprite scale
// (the cabinet is 0.52 m tall, seen from 17 degrees above).
constexpr float nollyCabTop = 0.52f * 0.956f;

/** The same for whichever cabinet this member's amp is (the two Darkglass cabinets are 0.92 m and 1.22 m tall). */
inline float cabTop (const Member& m)
{
    if (m.followsDarkglass())
        return (m.darkglassCab == 1 ? 1.22f : 0.92f) * 0.956f;

    return nollyCabTop;
}

constexpr float depthToScreen = 0.29f;   // how far up the picture a metre of depth moves something (sine of the 17 degree view)

inline const Image& room()
{
    static const Image image = ImageCache::getFromMemory (BinaryData::room_jpg, BinaryData::room_jpgSize);
    return image;
}

/** How many screen pixels one metre covers for something standing on the floor at height `y`
    (a fraction of the room image's height), when the room image is drawn `imageHeight` pixels tall.
*/
inline float pixelsPerMetre (float y, float imageHeight)
{
    const auto focal = focalOverHeight * imageHeight;
    const auto below = jmax (0.02f, cameraPitch + std::atan ((y - 0.5f) * imageHeight / focal));   // ray angle below horizontal
    const auto depth = cameraHeight / std::sin (below) * std::cos (below - cameraPitch);
    return focal / depth;
}
}
