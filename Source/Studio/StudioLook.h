#pragma once

#include "../MainComponent.h"
#include "../StageLook.h"
#include "Studio.h"

/** What the Studio tab's screens share: how they read the project, the few colours they add to Live Room's
    palette, the icons (drawn as paths, like the rest of the app's) and the small flat button they are shown on.
*/
namespace studio
{
// Reading values out of the project tree (a project read from a file holds text, so everything is converted).
inline int64 numberIn (const ValueTree& v, const Identifier& property)   { return (int64) v.getProperty (property); }
inline bool flagIn (const ValueTree& v, const Identifier& property)      { return (bool) v.getProperty (property); }
inline String textIn (const ValueTree& v, const Identifier& property)    { return v.getProperty (property).toString(); }

namespace look
{
    const Colour lanes     = pt::bg1;        // behind the clips: a little darker than the window, so clips stand forward (the Stage's look, 2026-12-17)
    /** THE GRID'S STRENGTHS, one scale for the lanes, the ruler's ticks and the piano roll: 0 the bar, 1 the beat,
        2 the 1/2 beat, 3 the 1/4, and so on, each a step fainter. Chosen to be seen on an ordinary screen over the
        lanes' #121212 at the finest step drawn (1/16 beat), with the bar clearly strongest (the owner's ask, 2026-12-13). */
    inline Colour gridLine (int level)
    {
        static constexpr uint8 alpha[] = { 0x4c, 0x30, 0x24, 0x1c, 0x16, 0x12, 0x10, 0x10 };
        return Colours::white.withAlpha (alpha[jlimit (0, 7, level)]);
    }

    /** The ruler's tick for a grid line below the beat: its height, the beat's being 6 px (1: the 1/2 beat ...). */
    inline int gridTickHeight (int level)   { return jmax (2, 5 - level); }

    const Colour gridBar   = gridLine (0);   // a line at every bar
    const Colour gridBeat  = gridLine (1);   // and a fainter one at every beat
    const Colour playhead  { 0xfff2f2f2 };
    const Colour mutedLit  = pt::mute;       // a lit Mute button: blue, everywhere in the app

    constexpr int headerWidth = 256;         // the column of track headers
    constexpr int rulerHeight = 30;
    constexpr int barHeight = 52;            // the Studio's transport bar
    constexpr int statusHeight = 24;         // the line along the bottom
    constexpr int scrollBarSize = 12;

    /*  THE STUDIO OF REDESIGN STAGE 4 (Design/02-direction.md section 3, Design/05-studio.md section 1 and
        Design/06-studio-lower.md section 1, at revision 2d). The sizes above are today's views'; each view step of
        docs/stage4-plan.md (V1 to V10) moves onto these and the old ones go with the last of them. Colours and type
        are the app's own tokens (ui:: in MainComponent.h, one type step up already): nothing here adds a colour of
        its own except where a Studio part needs a name for one of them. There is no amber: a loop, an automated
        control and a lit toggle are neutral or the track's own colour; selection is only ever a 1 px line in pt::text1,
        a translucent band or a row highlight. */
    namespace stage4
    {
        // --- the window (05 section 1)
        constexpr int toolbarHeight = ui::toolbarHeight;          // 32: song tabs, then the transport, in one row
        constexpr int smallestWidth = 1240, smallestHeight = 660;
        constexpr int onePanelBelow = 1300;                      // narrower than this, the inspector and the browser take turns
        constexpr int sidePanelWidth = 240, sidePanelMin = 200, sidePanelMax = 360;   // inspector (I, left) and browser (B, right)

        // --- the track headers (05 section 4)
        constexpr int headerWidth = 268, headerMin = 200, headerMax = 400;
        constexpr int headerValueHidesBelow = 232;               // a narrower column shows the level without its number
        constexpr int trackSmall = 24, trackMedium = 44, trackLarge = 66;   // one, two and three rows
        constexpr int trackMin = 30, trackMax = 400;             // a header's bottom edge dragged
        constexpr int folderIndent = 12;                         // each folder level indents the name; the stripe stays at the left
        constexpr int stripe = 3;                                // the identity colour along a header, a plate, a strip's source row
        constexpr int headerMeter = 3;                           // a header's meter: two bars this wide (ChannelStrip::drawThinMeter)

        // --- the ruler block (05 section 3): bars with the loop bar on top, time with the punch bar under, markers
        constexpr int rulerBars = 20, rulerTime = 14, rulerMarkers = 16, rulerBlock = rulerBars + rulerTime + rulerMarkers;
        constexpr int loopBar = 6, punchBar = 4;

        // --- the lower zone (06 section 1): one occupant at a time
        constexpr int zoneDivider = 5, zoneTabBar = 22, zoneMin = 258;
        constexpr float zoneShare = 0.4f;                        // its default height: the larger of zoneMin and this share of the window
        constexpr int stripWidth = 84, outputStripWidth = 100;   // the Song mixer's strips (tracks and folders; buses and the Song master)

        constexpr int scrollBarBottom = 12, scrollBarRight = 10;

        // --- colours that have a Studio name (all of them ui:: tokens)
        const Colour loopOn = pt::text1, loopOff = pt::tick;       // the loop bar and its edges; the band over the lanes is loopOn at 5 %
        const Colour punchOn = pt::rec, punchOff = ui::recDim;   // the punch bar along the time row
        const Colour timeSelection = pt::selFill;                // a stretch of time chosen, edged in pt::text1
        const Colour selectedHeader = pt::bg4;                   // a selected header's ground (with selectionLine round it)

        // --- type (ui::font and ui::numbers add the type step; these are the sizes before it)
        inline Font trackName()     { return ui::font (13.0f, ui::Weight::bold); }     // 14: a track's name in its header
        inline Font kindLine()      { return ui::font (11.0f); }                       // 12: "Yash · wet · doubled", in text3
        inline Font counter()       { return ui::numbers (20.0f, ui::Weight::medium); } // 21: the toolbar's two counters only
        inline Font readOut()       { return ui::numbers (11.0f, ui::Weight::medium); } // 12: a level's number in its field

        /** The selection: a 1 px line in pt::text1 just inside the area. Never a fill (02 section 3.1). */
        inline void drawSelectionLine (Graphics& g, Rectangle<int> area)
        {
            g.setColour (pt::text1);
            g.drawRect (area, 1);
        }

        /** The focused panel (02 section 7): a 1 px pt::text1 line along the top edge of its bar. */
        inline void drawFocusLine (Graphics& g, Rectangle<int> bar)
        {
            g.setColour (pt::text1);
            g.fillRect (bar.withHeight (1));
        }

        /** What an automated control is drawn in, where today's is amber (05 section 7): the track's own colour. */
        inline Colour automatedColour (Colour identity)   { return identity.isTransparent() ? pt::text1 : identity.withAlpha (1.0f); }
    }

    /** The colour a track is drawn in: by its instrument, by its player or its own, in the scheme chosen in the
        Studio's settings (see Project.h, COLOUR CODING). The Studio's view says which Engine holds that choice.
    */
    inline Engine*& colourEngine()   { static Engine* engine = nullptr; return engine; }

    inline Colour colourOf (const ValueTree& track)
    {
        auto* engine = colourEngine();

        if (engine == nullptr)
            return ownColourOf (track);

        return colourFor (track, (ColourBy) engine->studioColourBy, engine->studioColourScheme, [engine] (const String& uid)
        {
            for (auto* m : engine->members)
                if (m->uid == uid)
                    return (int) m->type;

            return -1;
        });
    }

    /** A track's thin meter in the Stage's look: two white bars 1 px apart, the clip light at their top (red once
        clipped), as ChannelStrip::drawThinMeter lays them out. */
    inline void drawThinMeter (Graphics& g, Rectangle<float> area, float level, float peak, bool clipped, float bar)
    {
        auto bars = area.withSizeKeepingCentre (bar * 2.0f + 1.0f, area.getHeight());
        const auto light = bars.removeFromTop (4.0f);
        bars.removeFromTop (2.0f);
        g.setColour (clipped ? pt::rec : pt::bg4);
        g.fillRect (light);
        pt::drawMeter (g, bars.withWidth (bar), level, true, peak);
        pt::drawMeter (g, bars.withLeft (bars.getRight() - bar), level, true, peak);
    }

    inline void drawCaption (Graphics& g, const String& text, Rectangle<int> area, Justification justification = Justification::centredLeft)
    {
        g.setColour (pt::text3);
        g.setFont (ui::caption());
        g.drawText (text, area, justification);
    }

    /** "+2.5 dB", "0.0 dB", "-inf". */
    inline String decibels (double db)
    {
        if (db <= -100.0)
            return "-inf";

        return (db > 0.04 ? "+" : "") + String (std::abs (db) < 0.05 ? 0.0 : db, 1) + " dB";
    }

    /** "L30", "R100", and at the centre "C" (the Studio) or, with longForm, "Centre" (the Mixes tab: a bare "C" did
        not say what it was; Design/04 1.4.1). One function, so the two read the same everywhere else. */
    inline String panText (double pan, bool longForm = false)
    {
        const auto amount = roundToInt (std::abs (pan) * 100.0);
        return amount == 0 ? String (longForm ? "Centre" : "C") : (pan < 0.0 ? "L" : "R") + String (amount);
    }

    /** The small flat slider's drawing (MiniSlider, the Studio's volume and pan bars; the Mixes tab's pan bar):
        a 4 px track in the well colour, inset 3 px at each end, filled from the left (a volume) or from the centre
        mark (a pan) to the thumb, a 4 x 12 thumb with a dark halo. Disabled: the track in bg3, no fill, no thumb,
        the centre mark kept. */
    inline void drawMiniSlider (Graphics& g, Rectangle<float> area, double proportion, bool centred, bool over,
                                bool automated = false, bool enabled = true)
    {
        // the Stage's look (2026-12-17): a black slot, the travel to the thumb in white, the lit white cap of its faders
        const auto track = area.withSizeKeepingCentre (area.getWidth() - 6.0f, 3.0f);
        const auto x = track.getX() + track.getWidth() * (float) jlimit (0.0, 1.0, proportion);

        g.setColour (enabled ? pt::faderSlot : pt::bg3);
        g.fillRoundedRectangle (track, 1.5f);

        if (enabled)
        {
            const auto from = centred ? track.getCentreX() : track.getX();
            g.setColour (over ? pt::text1 : pt::text2.withAlpha (0.75f));
            g.fillRoundedRectangle (jmin (from, x), track.getY(), std::abs (x - from), track.getHeight(), 1.5f);
        }

        if (centred)
        {
            g.setColour (pt::tick);
            g.fillRect (track.getCentreX() - 0.5f, track.getY() - 3.0f, 1.0f, track.getHeight() + 6.0f);
        }

        if (! enabled)
            return;

        const auto cap = Rectangle<float> (5.0f, 12.0f).withCentre ({ x, area.getCentreY() });

        if (over)
        {
            g.setColour (Colours::white.withAlpha (0.25f));
            g.fillRoundedRectangle (cap.expanded (2.5f), 3.0f);
        }

        g.setColour (automated ? pt::text1 : pt::faderCap);
        g.fillRoundedRectangle (cap, 2.0f);

        if (automated)   // (an automated control: a dark line across, as the Stage's cap reads)
        {
            g.setColour (pt::bg0);
            g.fillRect (cap.withSizeKeepingCentre (1.0f, cap.getHeight() - 4.0f));
        }
    }
}

//==============================================================================
/** The icons, each drawn in a 16 x 16 box. */
namespace icons
{
    inline Path stroked (const Path& line, float thickness = 1.5f)
    {
        Path out;
        PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (out, line);
        return out;
    }

    /** An icon of the mock-ups' 24-unit SVG drawings, outlined as they are (1.5 px at 16), in the 16 x 16 box. */
    inline Path fromSvg24 (const char* svgPath, float thickness = 1.5f)
    {
        auto line = Drawable::parseSVGPath (svgPath);
        line.applyTransform (AffineTransform::scale (16.0f / 24.0f));
        return stroked (line, thickness);
    }

    /** The flask: what separating made, Experimental (Design/05-studio.md U1). Never coloured. */
    inline Path flask()       { return fromSvg24 ("M9 3h6M10 3v6.5L4.8 18.6A1.6 1.6 0 0 0 6.2 21h11.6a1.6 1.6 0 0 0 1.4-2.4L14 9.5V3M7.2 15h9.6"); }
    /** Headphones: a player's own mix (OFF FOR MASON is about headphones, not the track). */
    inline Path headphones()  { return fromSvg24 ("M4 17v-4a8 8 0 0 1 16 0v4M3 14h4.5v7H3zM16.5 14H21v7h-4.5z"); }
    /** A note: the imported song's track. */
    inline Path songNote()    { return fromSvg24 ("M9 18V5l11-2v13M4 18a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0M15 16a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0"); }

    inline Path play()
    {
        Path p;
        p.addTriangle (4.5f, 2.8f, 13.5f, 8.0f, 4.5f, 13.2f);
        return p.createPathWithRoundedCorners (1.2f);
    }

    inline Path stop()      { Path p; p.addRoundedRectangle (3.5f, 3.5f, 9.0f, 9.0f, 1.2f); return p; }
    inline Path record()    { Path p; p.addEllipse (3.0f, 3.0f, 10.0f, 10.0f); return p; }

    inline Path toStart()
    {
        Path p;
        p.addTriangle (13.0f, 3.0f, 13.0f, 13.0f, 5.5f, 8.0f);
        p = p.createPathWithRoundedCorners (1.0f);
        p.addRoundedRectangle (3.0f, 3.0f, 2.0f, 10.0f, 0.8f);
        return p;
    }

    inline Path loop()
    {
        // a rounded track with a gap at the top left, and an arrowhead closing it
        Path line;
        line.startNewSubPath (7.5f, 4.0f);
        line.lineTo (11.0f, 4.0f);
        line.addArc (8.0f, 4.0f, 6.0f, 8.0f, 0.0f, MathConstants<float>::pi);
        line.lineTo (5.0f, 12.0f);
        line.addArc (2.0f, 4.0f, 6.0f, 8.0f, MathConstants<float>::pi, MathConstants<float>::pi * 1.62f);
        auto p = stroked (line);
        p.addTriangle (5.2f, 1.4f, 5.2f, 6.6f, 8.6f, 4.0f);
        return p;
    }

    inline Path punch()
    {
        // a record dot between two posts: record only between here and there
        Path p;
        p.addRoundedRectangle (2.0f, 2.5f, 1.6f, 11.0f, 0.8f);
        p.addRoundedRectangle (12.4f, 2.5f, 1.6f, 11.0f, 0.8f);
        p.addEllipse (5.2f, 5.2f, 5.6f, 5.6f);
        return p;
    }

    inline Path metronome()
    {
        Path body;
        body.startNewSubPath (4.0f, 13.5f);
        body.lineTo (6.3f, 2.5f);
        body.lineTo (9.7f, 2.5f);
        body.lineTo (12.0f, 13.5f);
        body.closeSubPath();
        auto p = stroked (body, 1.4f);
        Path arm;
        arm.startNewSubPath (8.0f, 11.0f);
        arm.lineTo (12.6f, 4.2f);
        p.addPath (stroked (arm, 1.4f));
        return p;
    }

    inline Path magnet()
    {
        // a horseshoe, its two poles cut off from the body by a gap
        Path u;
        u.startNewSubPath (4.6f, 6.6f);
        u.lineTo (4.6f, 9.2f);
        u.addArc (4.6f, 5.8f, 6.8f, 6.8f, -MathConstants<float>::halfPi, -MathConstants<float>::halfPi - MathConstants<float>::pi);
        u.lineTo (11.4f, 6.6f);
        Path p;
        PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::butt).createStrokedPath (p, u);
        p.addRectangle (3.3f, 2.6f, 2.6f, 2.6f);
        p.addRectangle (10.1f, 2.6f, 2.6f, 2.6f);
        return p;
    }

    inline Path scissors()
    {
        Path rings;
        rings.addEllipse (2.2f, 9.6f, 4.0f, 4.0f);
        rings.addEllipse (9.8f, 9.6f, 4.0f, 4.0f);
        auto p = stroked (rings, 1.3f);
        Path blades;
        blades.startNewSubPath (5.4f, 10.2f);
        blades.lineTo (11.6f, 2.2f);
        blades.startNewSubPath (10.6f, 10.2f);
        blades.lineTo (4.4f, 2.2f);
        p.addPath (stroked (blades, 1.3f));
        return p;
    }

    inline Path follow()
    {
        // an arrow running into the playhead
        Path line;
        line.startNewSubPath (2.0f, 8.0f);
        line.lineTo (8.6f, 8.0f);
        line.startNewSubPath (6.0f, 5.2f);
        line.lineTo (8.8f, 8.0f);
        line.lineTo (6.0f, 10.8f);
        auto p = stroked (line, 1.4f);
        p.addRoundedRectangle (11.4f, 2.5f, 1.8f, 11.0f, 0.9f);
        return p;
    }

    inline Path layers()
    {
        Path top;
        top.startNewSubPath (8.0f, 2.5f);
        top.lineTo (14.0f, 6.0f);
        top.lineTo (8.0f, 9.5f);
        top.lineTo (2.0f, 6.0f);
        top.closeSubPath();
        Path under;
        under.startNewSubPath (2.6f, 9.4f);
        under.lineTo (8.0f, 12.6f);
        under.lineTo (13.4f, 9.4f);
        auto p = stroked (top, 1.3f);   // (line drawn, as the Stage's icons)
        p.addPath (stroked (under, 1.3f));
        return p;
    }

    inline Path curve()
    {
        // a line through three points: automation
        Path line;
        line.startNewSubPath (2.0f, 11.5f);
        line.lineTo (6.0f, 5.0f);
        line.lineTo (10.0f, 9.0f);
        line.lineTo (14.0f, 3.5f);
        auto p = stroked (line, 1.3f);
        p.addEllipse (4.4f, 3.4f, 3.2f, 3.2f);
        p.addEllipse (8.4f, 7.4f, 3.2f, 3.2f);
        return p;
    }

    inline Path gear()
    {
        // a toothed ring with a hole: settings
        Path p;
        const Point<float> centre (8.0f, 8.0f);
        const int teeth = 8;

        for (int i = 0; i < teeth * 4; ++i)
        {
            const auto angle = MathConstants<float>::twoPi * ((float) i - 0.5f) / (float) (teeth * 4);
            const auto radius = (i % 4) < 2 ? 6.6f : 4.9f;
            const auto point = centre.getPointOnCircumference (radius, angle);

            if (i == 0)  p.startNewSubPath (point);
            else         p.lineTo (point);
        }

        p.closeSubPath();
        p = p.createPathWithRoundedCorners (0.8f);
        p.addEllipse (5.8f, 5.8f, 4.4f, 4.4f);
        p.setUsingNonZeroWinding (false);
        return p;
    }

    inline Path plus()
    {
        Path p;
        p.addRoundedRectangle (7.2f, 3.0f, 1.6f, 10.0f, 0.8f);
        p.addRoundedRectangle (3.0f, 7.2f, 10.0f, 1.6f, 0.8f);
        return p;
    }

    inline Path minus()     { Path p; p.addRoundedRectangle (3.0f, 7.2f, 10.0f, 1.6f, 0.8f); return p; }

    inline Path chevron()
    {
        Path line;
        line.startNewSubPath (4.5f, 6.5f);
        line.lineTo (8.0f, 10.0f);
        line.lineTo (11.5f, 6.5f);
        return stroked (line, 1.5f);
    }

    inline Path chevronRight()
    {
        Path line;
        line.startNewSubPath (6.5f, 4.5f);
        line.lineTo (10.0f, 8.0f);
        line.lineTo (6.5f, 11.5f);
        return stroked (line, 1.5f);
    }

    inline Path chevronLeft()
    {
        Path line;
        line.startNewSubPath (9.5f, 4.5f);
        line.lineTo (6.0f, 8.0f);
        line.lineTo (9.5f, 11.5f);
        return stroked (line, 1.5f);
    }

    inline Path cross()
    {
        Path line;
        line.startNewSubPath (4.5f, 4.5f);
        line.lineTo (11.5f, 11.5f);
        line.startNewSubPath (11.5f, 4.5f);
        line.lineTo (4.5f, 11.5f);
        return stroked (line, 1.4f);
    }

    inline Path fit()
    {
        // two arrowheads pushing out to two posts: everything, edge to edge
        Path p;
        p.addRoundedRectangle (1.8f, 3.0f, 1.5f, 10.0f, 0.7f);
        p.addRoundedRectangle (12.7f, 3.0f, 1.5f, 10.0f, 0.7f);
        Path line;
        line.startNewSubPath (5.0f, 8.0f);
        line.lineTo (11.0f, 8.0f);
        line.startNewSubPath (6.8f, 6.0f);
        line.lineTo (4.8f, 8.0f);
        line.lineTo (6.8f, 10.0f);
        line.startNewSubPath (9.2f, 6.0f);
        line.lineTo (11.2f, 8.0f);
        line.lineTo (9.2f, 10.0f);
        p.addPath (stroked (line, 1.3f));
        return p;
    }

    inline Path warning()
    {
        Path t;
        t.addTriangle (8.0f, 2.0f, 14.5f, 13.5f, 1.5f, 13.5f);
        t = t.createPathWithRoundedCorners (1.5f);
        t.setUsingNonZeroWinding (false);
        t.addRoundedRectangle (7.3f, 6.0f, 1.4f, 4.2f, 0.7f);
        t.addEllipse (7.2f, 11.0f, 1.6f, 1.6f);
        return t;
    }

    /** Draws an icon centred in `area` at `size` pixels across. */
    inline void draw (Graphics& g, const Path& icon, Rectangle<float> area, float size = 16.0f)
    {
        const auto scale = size / 16.0f;
        g.fillPath (icon, AffineTransform::scale (scale).translated (area.getCentreX() - size * 0.5f, area.getCentreY() - size * 0.5f));
    }
}

//==============================================================================
/** A flat button showing an icon, a word, or both. As a switch it lights up in `lit` while it is on. */
class IconButton final : public Button
{
public:
    IconButton (const String& name, Path iconToShow, const String& tooltip = {})  : Button (name), icon (std::move (iconToShow))
    {
        setTooltip (tooltip);
        setWantsKeyboardFocus (false);   // the keyboard belongs to the timeline
        setMouseClickGrabsKeyboardFocus (false);
    }

    Path icon;
    String label;                 // shown beside the icon (or alone)
    Colour lit = pt::text1;         // its fill while on
    Colour litText = pt::bg0;
    Colour tint;                  // the icon's colour while off, if not the usual
    bool outlined = false;        // a hairline box round it: for buttons that open a menu
    bool chevron = false;         // a little arrow at the right: it opens a menu
    bool quiet = false;           // while on it is only raised, with its icon lit: for switches that are usually on
    Colour dot;                   // a small light before the label, if not transparent
    float iconSize = 16.0f;
    bool heading = false;         // its word is drawn larger and bolder: for the project's name

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto on = getToggleState();
        const auto alpha = isEnabled() ? 1.0f : 0.35f;

        if (on)
        {
            g.setColour ((quiet ? pt::bg5 : lit).withMultipliedAlpha (alpha).brighter (over ? 0.1f : 0.0f));
            g.fillRoundedRectangle (area, pt::cornerControl);
        }
        else
        {
            if (outlined)
            {
                g.setColour (pt::bg4.withMultipliedAlpha (alpha));
                g.fillRoundedRectangle (area, pt::cornerControl);
                g.setColour (pt::line2.withMultipliedAlpha (alpha));
                g.drawRoundedRectangle (area, pt::cornerControl, 1.0f);
            }

            if (isEnabled() && (over || down))
            {
                g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.06f));
                g.fillRoundedRectangle (area, pt::cornerControl);
            }
        }

        const auto colour = (on ? (quiet ? lit : litText) : (tint.isTransparent() ? pt::text1.withAlpha (over ? 1.0f : 0.8f) : tint)).withMultipliedAlpha (alpha);
        g.setColour (colour);
        const auto wordOnly = icon.isEmpty() && ! chevron && dot.isTransparent();
        auto content = area.reduced (label.isNotEmpty() && ! wordOnly ? 9.0f : 0.0f, 0.0f);

        if (chevron)
            icons::draw (g, icons::chevron(), content.removeFromRight (12.0f), 12.0f);

        if (! dot.isTransparent())
        {
            const auto light = content.removeFromLeft (7.0f).withSizeKeepingCentre (7.0f, 7.0f);
            g.setColour (dot);
            g.fillEllipse (light);
            g.setColour (colour);
            content.removeFromLeft (8.0f);
        }

        if (! icon.isEmpty())
        {
            if (label.isEmpty())
            {
                icons::draw (g, icon, content, iconSize);
            }
            else
            {
                icons::draw (g, icon, content.removeFromLeft (iconSize), iconSize);
                content.removeFromLeft (6.0f);
            }
        }

        if (label.isNotEmpty())
        {
            if (! on && ! tint.isTransparent())   // (a tint colours the icon only)
                g.setColour (pt::text1.withAlpha (over ? 1.0f : 0.88f).withMultipliedAlpha (alpha));

            g.setFont (heading ? ui::font (13.0f, ui::Weight::bold) : wordOnly && getWidth() < 30 ? ui::font (10.5f, ui::Weight::bold) : ui::strong());
            g.drawText (label, content, wordOnly ? Justification::centred : Justification::centredLeft, ! wordOnly);
        }
    }
};
}
