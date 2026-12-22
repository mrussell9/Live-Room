#include "Lanes.h"
#include "Ruler.h"
#include "StudioSheets.h"

#include <unordered_set>

namespace studio
{
namespace
{
constexpr int padTop = 2, padBottom = 3;      // the air between a clip and the edges of its row
constexpr int titleHeight = 13;               // the strip along the top of a clip that carries its name (05 section 5.1)
constexpr int handlesFrom = 30;               // a clip this tall or taller (medium height) has its name strip, fades, gain and takes badge
constexpr int edgeGrab = 5;                   // how close to an edge the pointer must be to trim it
constexpr int handleGrab = 7;

int titleOf (Rectangle<int> clipRect)         { return clipRect.getHeight() >= handlesFrom ? titleHeight : 0; }
bool handlesOn (Rectangle<int> clipRect)      { return clipRect.getHeight() >= handlesFrom; }

/** Where a fade's handle sits: on the line where the fade ends, just under the clip's title, kept inside the clip. */
int handleX (Rectangle<int> r, double fadePixels, bool fadeIn)
{
    const auto x = fadeIn ? (double) r.getX() + fadePixels : (double) r.getRight() - fadePixels;
    return jlimit (r.getX() + 5, jmax (r.getX() + 5, r.getRight() - 5), roundToInt (x));
}
}

Lanes::Lanes (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);
}

Rectangle<int> Lanes::rectOf (const ClipBox& clip, const TrackRow& row) const
{
    const auto x1 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (clip.start)));
    const auto x2 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (clip.end())));
    return { x1, row.y - a.scrollY + padTop, jmax (2, x2 - x1 - 1), row.laneHeight - padTop - padBottom };
}

Rectangle<int> Lanes::gainBadge (Rectangle<int> r) const
{
    // the clip gain handle at the top centre, under the name strip
    if (! handlesOn (r) || r.getWidth() < 70)
        return {};

    return { r.getCentreX() - 26, r.getY() + titleOf (r) + 2, 52, 14 };
}

Rectangle<int> Lanes::takesBadge (Rectangle<int> r, const ClipBox& clip) const
{
    // the takes badge at the bottom left
    if (clip.takes.size() < 2 || ! handlesOn (r) || r.getWidth() < 48)
        return {};

    return { r.getX() + 3, r.getBottom() - 15, 31, 13 };
}

//==============================================================================
// DRAWING
ClipBox Lanes::preview (const ClipBox& clip) const
{
    auto shown = clip;

    if (drag == Drag::move)
    {
        shown.start = jmax ((int64) 0, clip.start + dragDelta);
    }
    else if (drag == Drag::trimStart)
    {
        // The edge moves; what is heard stays where it is. An audio clip can't start before its recording does.
        auto delta = jlimit (-clip.start, clip.length - 1, dragDelta);

        if (clip.peaks != nullptr || ! clip.file.isEmpty())
            delta = jmax (delta, -clip.offset);

        shown.start += delta;
        shown.length -= delta;
        shown.offset = jmax ((int64) 0, clip.offset + delta);
    }
    else if (drag == Drag::trimEnd)
    {
        auto longest = std::numeric_limits<int64>::max();

        if (clip.peaks != nullptr && clip.peaks->sampleRate.load() > 0.0)
            longest = (int64) ((double) clip.peaks->lengthInSamples.load() * a.rate() / clip.peaks->sampleRate.load()) - clip.offset;
        else if (clip.file.isNotEmpty())
            longest = clip.length;

        shown.length = jlimit ((int64) 1, jmax ((int64) 1, longest), clip.length + dragDelta);
    }
    else if (drag == Drag::fadeIn)
    {
        shown.fadeIn = jlimit ((int64) 0, jmax ((int64) 0, clip.length - clip.fadeOut), dragFade);
    }
    else if (drag == Drag::fadeOut)
    {
        shown.fadeOut = jlimit ((int64) 0, jmax ((int64) 0, clip.length - clip.fadeIn), dragFade);
    }
    else if (drag == Drag::gain)
    {
        shown.gainDb = jlimit (-60.0, 24.0, clip.gainDb + dragGain);
    }

    return shown;
}

void Lanes::paint (Graphics& g)
{
    if (g.getClipBounds() == getLocalBounds())
        jobHits.clear();
    else
        jobHits.erase (std::remove_if (jobHits.begin(), jobHits.end(), [&g] (const JobHit& h) { return g.getClipBounds().intersects (h.area); }), jobHits.end());

    const auto began = Time::getHighResolutionTicks();
    const auto clip = g.getClipBounds();
    const auto& rows = a.rows();

    g.fillAll (look::lanes);

    // rows: a hairline under each, and a red cast on those that will be recorded
    for (const auto& row : rows)
    {
        const auto y = row.y - a.scrollY;

        if (y > clip.getBottom() || y + row.height < clip.getY())
            continue;

        // a row being recorded carries the red wash (armed alone shows only in its R)
        if (a.daw.isRecording() && (row.armed || a.liveTakes.count (row.id) != 0))
        {
            g.setColour (pt::rec.withAlpha (0.08f));
            g.fillRect (clip.getX(), y, clip.getWidth(), row.height - 1);
        }

        if (row.id == dropRow)
        {
            g.setColour (pt::text1.withAlpha (0.08f));
            g.fillRect (clip.getX(), y, clip.getWidth(), row.height - 1);
        }

        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (clip.getX(), y + row.height - 1, clip.getWidth(), 1);
    }

    drawGrid (g, clip);

    // the loop and punch ranges, as a faint band down the lanes
    const auto band2 = [&] (std::pair<int64, int64> range, Colour colour, bool on)
    {
        if (range.second <= range.first)
            return;

        const auto x1 = roundToInt (a.xOf (range.first)), x2 = roundToInt (a.xOf (range.second));

        if (x2 < clip.getX() || x1 > clip.getRight())
            return;

        if (on)
        {
            g.setColour (colour.withAlpha (0.045f));
            g.fillRect (x1, clip.getY(), x2 - x1, clip.getHeight());
        }

        g.setColour (colour.withAlpha (on ? 0.5f : 0.16f));
        g.fillRect (x1, clip.getY(), 1, clip.getHeight());
        g.fillRect (x2 - 1, clip.getY(), 1, clip.getHeight());
    };

    band2 (a.loopShown(), look::stage4::loopOn, a.loopOn() || a.loopPreview.has_value());
    band2 (a.punchShown(), pt::rec, a.daw.punchOn() || a.punchPreview.has_value());

    // markers
    for (const auto& marker : a.project.tree)
        if (marker.hasType (ids::MARKER))
        {
            g.setColour (pt::text3.withAlpha (0.35f));
            g.fillRect (roundToInt (a.xOf (numberIn (marker, ids::t))), clip.getY(), 1, clip.getHeight());
        }

    // the clips. While some are being dragged, those are drawn last, where the drag would leave them.
    const auto dragging = drag != Drag::none && drag != Drag::pending && drag != Drag::band;

    for (const auto& row : rows)
    {
        const auto y = row.y - a.scrollY;

        if (y > clip.getBottom() || y + row.height < clip.getY())
            continue;

        if (row.folder)
            drawFolder (g, row, clip);

        for (const auto& box : row.clips)
        {
            const auto isSelected = a.selected.count (box.id) != 0;

            if (hidesClips (row))   // "Not in Take n": the other takes stay in the take lanes, not here
                break;

            if (dragging && isSelected && ! (drag == Drag::move && dragCopy))
                continue;

            const auto r = rectOf (box, row);

            if (r.getRight() < clip.getX() || r.getX() > clip.getRight())
                continue;

            Shown shown;
            shown.selected = isSelected && ! dragging;
            shown.hovered = hover.clipId == box.id && ! a.splitTool;
            shown.hoverZone = shown.hovered ? hover.zone : Zone::none;
            drawClip (g, row, box, r, shown);
        }

        drawHandovers (g, row, clip);
        drawLiveTake (g, row, clip);
        drawSubLanes (g, row, clip);
        drawRowWords (g, row, clip);

        if (row.id == dropRow)
            look::stage4::drawSelectionLine (g, Rectangle<int> (clip.getX(), y, clip.getWidth(), row.height));
    }

    if (dragging)
        for (size_t i = 0; i < rows.size(); ++i)
            for (const auto& box : rows[i].clips)
                if (a.selected.count (box.id) != 0)
                {
                    const auto& target = rows[(size_t) jlimit (0, (int) rows.size() - 1, (int) i + (drag == Drag::move ? dragRows : 0))];
                    const auto moved = preview (box);
                    Shown shown;
                    shown.selected = true;
                    shown.ghost = true;
                    shown.hovered = box.id == grabbed.clipId;
                    shown.hoverZone = shown.hovered ? grabbed.zone : Zone::none;

                    // on its new row it takes that row's colour
                    TrackRow asThere;
                    asThere.midi = rows[i].midi;
                    asThere.y = target.y;
                    asThere.height = target.height;
                    asThere.laneHeight = target.laneHeight;
                    asThere.colour = target.colour;
                    asThere.dry = target.dry;
                    asThere.audible = target.audible;
                    drawClip (g, asThere, moved, rectOf (moved, asThere), shown);
                }

    // the rubber band
    if (drag == Drag::band && ! band.isEmpty())
    {
        g.setColour (pt::text1.withAlpha (0.07f));
        g.fillRect (band);
        g.setColour (pt::text1.withAlpha (0.55f));
        g.drawRect (band, 1);
    }

    // the split tool's line
    if (a.splitTool && splitLineX >= 0)
    {
        g.setColour (pt::text1);
        g.fillRect (splitLineX, clip.getY(), 1, clip.getHeight());
    }

    drawMaster (g, clip);

    const auto ms = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - began) * 1000.0;
    ++stats.paints;
    stats.totalMs += ms;
    stats.slowestMs = jmax (stats.slowestMs, ms);
    stats.pixels += (double) clip.getWidth() * clip.getHeight();
}

void Lanes::drawGrid (Graphics& g, Rectangle<int> area)
{
    const auto grid = a.gridLines();
    const auto perBar = grid.samplesPerBeat * grid.beatsPerBar;
    const auto first = a.scrollX + (double) area.getX() * a.samplesPerPixel();
    const auto last = a.scrollX + (double) area.getRight() * a.samplesPerPixel();
    auto bar = jmax ((int64) 0, (int64) std::floor (first / perBar));
    bar -= bar % grid.barStep;

    // the bar strongest, then the beat, then each halving of the beat down to the grid in force, fainter the finer
    const auto levels = grid.beats && grid.barStep == 1 ? subdivisionLevels (a, grid.samplesPerBeat / a.samplesPerPixel()) : 0;
    const auto line = [&] (double beats)
    {
        g.fillRect (roundToInt (a.xOf ((int64) std::llround (beats * grid.samplesPerBeat))), area.getY(), 1, area.getHeight());
    };

    for (; (double) bar * perBar <= last; bar += grid.barStep)
    {
        const auto barBeat = (double) bar * grid.beatsPerBar;

        for (int k = levels; k >= 1; --k)   // (the finest first, so a coarser line is drawn over it)
        {
            const auto parts = 1 << k;
            g.setColour (gridLineColour (k + 1));

            for (int beat = 0; beat < grid.beatsPerBar; ++beat)
                for (int j = 1; j < parts; j += 2)
                    line (barBeat + beat + (double) j / parts);
        }

        if (grid.beats && grid.barStep == 1)
        {
            g.setColour (gridLineColour (1));

            for (int beat = 1; beat < grid.beatsPerBar; ++beat)
                line (barBeat + beat);
        }

        g.setColour (gridLineColour (0));
        line (barBeat);
    }
}

void Lanes::drawClip (Graphics& g, const TrackRow& row, const ClipBox& clip, Rectangle<int> r, Shown shown)
{
    const auto clipBounds = g.getClipBounds();

    if (! r.intersects (clipBounds))
        return;

    const auto audio = ! row.midi;
    const auto state = clip.peaks != nullptr ? clip.peaks->state.load() : PeakFile::State::missing;
    const auto missing = audio && state == PeakFile::State::missing;

    // A muted clip loses its colour altogether; a clip on a track that isn't heard keeps a little.
    auto colour = row.colour;

    if (clip.mute)             colour = colour.withSaturation (0.0f).withBrightness (0.5f);
    else if (! row.audible)    colour = colour.withMultipliedSaturation (0.4f).withMultipliedBrightness (0.72f);

    // Wet clips are solid: that sound is fixed. Dry and MIDI clips are drawn hollow: they are what was played,
    // and still pass through the player's plugin.
    // (the Stage's look, 2026-12-17: the track's colour only as a tint and a line along the top; the wave and the
    // notes light grey, the name white)
    const auto hollow = row.dry;
    auto body = look::lanes.interpolatedWith (colour, hollow ? 0.08f : row.midi ? 0.16f : 0.2f);
    auto title = look::lanes.interpolatedWith (colour, hollow ? 0.2f : 0.36f);
    auto titleText = clip.mute || ! row.audible ? pt::text3 : pt::text1;
    auto ink = pt::text2.withAlpha (hollow ? 0.55f : 0.8f);

    if (shown.selected)
    {
        body = body.brighter (0.12f);
        title = title.brighter (0.15f);
        ink = pt::text1.withAlpha (hollow ? 0.7f : 0.92f);
    }

    // A stretch moved here from another part (Project.h, CLIP adds) is part of what this part plays: its wave is drawn
    // into the lane as if it were the part's own, with no box, name or line of its own (owner, 2026-12-22: "look
    // seamless"). Selected, a faint outline says where it is.
    if (clip.adds && audio && ! missing)
    {
        const auto inner = r.withTrimmedTop (titleOf (r));
        drawWave (g, clip, inner.reduced (0, 2), ink, clipBounds);

        if (shown.selected)
        {
            g.setColour (pt::text1.withAlpha (0.45f));
            g.drawRect (inner, 1);
        }

        return;
    }

    if (missing)
    {
        body = pt::bg0;
        title = pt::rec.withMultipliedBrightness (0.7f);
        titleText = Colours::white;
    }

    const auto rf = r.toFloat();
    const auto radius = r.getWidth() >= 8 ? 4.0f : 0.0f;
    const auto titleH = titleOf (r);
    auto bodyArea = r.withTrimmedTop (titleH);

    g.setColour (body);

    if (radius > 0.0f)   g.fillRoundedRectangle (rf, radius);
    else                 g.fillRect (r);

    if (titleH > 0)
    {
        g.setColour (title);

        if (radius > 0.0f)
        {
            Path top;
            top.addRoundedRectangle (rf.getX(), rf.getY(), rf.getWidth(), (float) titleH, radius, radius, true, true, false, false);
            g.fillPath (top);
        }
        else
        {
            g.fillRect (r.withHeight (titleH));
        }
    }

    if (! missing)   // the track's colour: a 2 px line along the top
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.withHeight (2));
        g.setColour (colour.withMultipliedAlpha (hollow ? 0.6f : 1.0f));

        if (radius > 0.0f)   g.fillRoundedRectangle (rf.withHeight (2.0f + radius * 2.0f), radius);
        else                 g.fillRect (r.withHeight (2));
    }

    // what is inside it
    if (missing)
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (bodyArea);
        g.setColour (pt::rec.withAlpha (0.2f));

        const auto from = jmax (bodyArea.getX(), clipBounds.getX()) - bodyArea.getHeight() - 10;
        const auto first = from - ((from - bodyArea.getX()) % 10);

        for (int x = first; x < jmin (bodyArea.getRight(), clipBounds.getRight()); x += 10)
            g.drawLine ((float) x, (float) bodyArea.getBottom(), (float) (x + bodyArea.getHeight()), (float) bodyArea.getY(), 1.5f);

        if (bodyArea.getWidth() > 90 && bodyArea.getHeight() > 20)
        {
            g.setColour (ui::dangerText);
            g.setFont (ui::small());
            g.drawText (clip.file.isEmpty() ? String ("No recording") : "Can't find " + clip.file,
                        bodyArea.reduced (8, 2), Justification::centredLeft, true);
        }
    }
    else if (audio)
    {
        drawWave (g, clip, bodyArea.reduced (0, 2), ink, clipBounds);

        if (state == PeakFile::State::loading && clip.peaks->progress() <= 0.0f && bodyArea.getWidth() > 90)
        {
            g.setColour (ink.withAlpha (0.6f));
            g.setFont (ui::small());
            g.drawText ("Reading...", bodyArea.reduced (8, 2), Justification::centredLeft, true);
        }
    }
    else
    {
        drawNotes (g, clip, bodyArea.reduced (0, 3), ink, clipBounds);
    }

    // fades: the part that is faded is shaded, with a line showing the slope
    if (audio && ! missing && (clip.fadeIn > 0 || clip.fadeOut > 0))
    {
        const auto top = (float) bodyArea.getY(), bottom = (float) bodyArea.getBottom();

        if (clip.fadeIn > 0)
        {
            const auto x = jmin (rf.getRight(), rf.getX() + (float) ((double) clip.fadeIn / a.samplesPerPixel()));
            Path shade;
            shade.addTriangle (rf.getX(), top, x, top, rf.getX(), bottom);
            g.setColour (look::lanes.withAlpha (0.62f));
            g.fillPath (shade);
            g.setColour (Colours::white.withAlpha (0.7f));
            g.drawLine (rf.getX(), bottom, x, top, 1.0f);
        }

        if (clip.fadeOut > 0)
        {
            const auto x = jmax (rf.getX(), rf.getRight() - (float) ((double) clip.fadeOut / a.samplesPerPixel()));
            Path shade;
            shade.addTriangle (x, top, rf.getRight(), top, rf.getRight(), bottom);
            g.setColour (look::lanes.withAlpha (0.62f));
            g.fillPath (shade);
            g.setColour (Colours::white.withAlpha (0.7f));
            g.drawLine (x, top, rf.getRight(), bottom, 1.0f);
        }
    }

    // its name, and how many takes lie beneath it
    const auto badge = takesBadge (r, clip);

    if (titleH > 0 && r.getWidth() >= 34)
    {
        // the name, then the take it is in lighter type when takes lie beneath it ("take 2")
        auto nameArea = Rectangle<int> (r.getX() + 6, r.getY(), r.getWidth() - 10, titleH);
        const auto nameFont = ui::font (10.5f, ui::Weight::medium);
        g.setColour (titleText);
        g.setFont (nameFont);
        g.drawText (clip.name, nameArea, Justification::centredLeft, true);

        if (audio && a.daw.importOfClip (clip.id) != 0)   // the imported song's clip: "Everlong ORIGINAL" (U2)
        {
            const auto used = GlyphArrangement::getStringWidthInt (nameFont, clip.name) + 8;

            if (used + 60 < nameArea.getWidth())
                pt::drawLabel (g, "ORIGINAL", nameArea.withTrimmedLeft (used), titleText.withAlpha (0.6f), Justification::centredLeft,
                               pt::font (9.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        }
        else if (clip.takes.size() > 1 && clip.pass > 0)
        {
            const auto used = GlyphArrangement::getStringWidthInt (nameFont, clip.name) + 6;

            if (used + 30 < nameArea.getWidth())
            {
                g.setColour (titleText.withAlpha (0.6f));
                g.setFont (ui::font (10.5f));
                g.drawText ("take " + String (clip.pass), nameArea.withTrimmedLeft (used), Justification::centredLeft, true);
            }
        }
    }

    if (! badge.isEmpty() && (shown.hovered || shown.selected))   // like the fade and gain handles (05 section 5)
    {
        const auto lit = shown.hoverZone == Zone::takes;
        g.setColour (pt::bg0.withAlpha (lit ? 0.85f : 0.6f));
        g.fillRoundedRectangle (badge.toFloat(), 3.0f);
        g.setColour (pt::text1.withAlpha (lit ? 1.0f : 0.9f));
        icons::draw (g, icons::layers(), badge.toFloat().withWidth (15.0f).translated (1.0f, 0.0f), 10.0f);
        g.setFont (ui::font (9.5f, ui::Weight::bold));
        g.drawText (String (clip.takes.size()), badge.withTrimmedLeft (14), Justification::centred, false);
    }

    // clip gain: the handle at the top centre, with a thin line across the clip at its level, shown on a clip under
    // the pointer or selected (and the number alone when it has been changed)
    if (audio && ! missing)
        if (const auto pill = gainBadge (r); ! pill.isEmpty() && (shown.hovered || shown.selected || std::abs (clip.gainDb) > 0.05))
        {
            const auto lit = shown.hoverZone == Zone::gain;

            if (shown.hovered || shown.selected)
            {
                const auto inside = r.withTrimmedTop (titleH).reduced (0, 2);
                const auto proportion = jlimit (0.0f, 1.0f, Decibels::decibelsToGain ((float) clip.gainDb) / Decibels::decibelsToGain (12.0f));
                const auto y = (float) inside.getBottom() - proportion * (float) inside.getHeight();
                g.setColour ((lit ? pt::text1 : Colours::white).withAlpha (0.55f));
                g.fillRect ((float) r.getX() + 1.0f, y, (float) r.getWidth() - 2.0f, 1.0f);
            }

            g.setColour (pt::bg0.withAlpha (lit ? 0.9f : 0.62f));
            g.fillRoundedRectangle (pill.toFloat(), 3.0f);
            g.setColour (lit ? pt::text1 : pt::text1.withAlpha (0.9f));
            g.setFont (ui::font (9.5f, ui::Weight::medium));
            g.drawText (look::decibels (clip.gainDb), pill, Justification::centred, false);
        }

    // fade handles: a square at each top corner (at the fade's end), when the clip is under the pointer or selected
    if (audio && ! missing && handlesOn (r) && r.getWidth() >= 24 && (shown.hovered || shown.selected))
    {
        const auto y = (float) (r.getY() + titleH) + 4.5f;

        for (const auto in : { true, false })
        {
            const auto x = (float) handleX (r, (double) (in ? clip.fadeIn : clip.fadeOut) / a.samplesPerPixel(), in);
            const auto lit = shown.hoverZone == (in ? Zone::fadeIn : Zone::fadeOut);
            g.setColour (pt::bg0.withAlpha (0.7f));
            g.fillRect (x - 4.5f, y - 4.5f, 9.0f, 9.0f);
            g.setColour (Colours::white);   // (lit: a size larger, as the Stage's hover)
            g.fillRect (lit ? Rectangle<float> (x - 4.0f, y - 4.0f, 8.0f, 8.0f) : Rectangle<float> (x - 3.0f, y - 3.0f, 6.0f, 6.0f));
        }
    }

    // its outline: 1 px in the selection colour when selected, a hairline on a hollow clip
    if (shown.selected)
    {
        g.setColour (pt::text1);

        if (radius > 0.0f)   g.drawRoundedRectangle (rf.reduced (0.5f), radius, 1.0f);
        else                 g.drawRect (r, 1);
    }
    else if (hollow || missing)
    {
        g.setColour ((missing ? pt::rec : colour).withAlpha (0.4f));

        if (radius > 0.0f)   g.drawRoundedRectangle (rf.reduced (0.5f), radius, 1.0f);
        else                 g.drawRect (r, 1);
    }

    if (audio)
        drawSeparating (g, clip, r);
}

void Lanes::drawSeparating (Graphics& g, const ClipBox& clip, Rectangle<int> r)
{
    // the job on the Original's clip (U4): a 3 px bar along its foot, and a dark label over its left end with the flask,
    // the state and its actions (each a word that can be clicked)
    const auto import = a.daw.importOfClip (clip.id);

    if (import == 0)
        return;

    const auto job = a.daw.separating (import);
    const auto words = SeparatingWords::of (job);

    if (words.text.isEmpty())
        return;

    const auto foot = r.removeFromBottom (3).toFloat();
    g.setColour (pt::bg0.withAlpha (0.8f));
    g.fillRect (foot);
    g.setColour (pt::text1.withAlpha (words.dim ? 0.45f : 0.9f));
    g.fillRect (foot.withWidth (foot.getWidth() * (float) jlimit (0.0, 1.0, job.percent / 100.0)));

    const auto font = ui::font (10.5f, ui::Weight::medium);
    const auto actionFont = ui::font (10.5f, ui::Weight::bold);
    const String dot = String::fromUTF8 (" \xc2\xb7 ");
    auto width = 8 + 13 + 6 + GlyphArrangement::getStringWidthInt (font, words.text) + 8;

    for (const auto& act : words.actions)
        width += GlyphArrangement::getStringWidthInt (font, dot) + GlyphArrangement::getStringWidthInt (actionFont, act);

    const auto visibleLeft = jmax (r.getX(), getLocalBounds().getX());
    // (under the name row, as tall as the clip lets it be: 18 px, no less than 13)
    const auto top = r.getY() + titleOf (r) + 2;
    auto label = Rectangle<int> (visibleLeft + 4, top, jmin (width, r.getRight() - visibleLeft - 8), jmin (18, r.getBottom() - top - 1));

    if (label.getWidth() < 40 || label.getHeight() < 13)
        return;

    g.setColour (pt::bg0.withAlpha (0.88f));
    g.fillRoundedRectangle (label.toFloat(), 3.0f);
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (label);
    auto at = label.reduced (8, 0);
    drawFlask (g, at.removeFromLeft (13).toFloat().withSizeKeepingCentre (12.0f, 12.0f), pt::text2);
    at.removeFromLeft (6);
    g.setColour (pt::text1);
    g.setFont (font);
    const auto textWidth = GlyphArrangement::getStringWidthInt (font, words.text);
    g.drawText (words.text, at.removeFromLeft (textWidth), Justification::centredLeft, false);

    for (const auto& act : words.actions)
    {
        g.setColour (pt::text3);
        g.setFont (font);
        const auto dotWidth = GlyphArrangement::getStringWidthInt (font, dot);
        g.drawText (dot, at.removeFromLeft (dotWidth), Justification::centredLeft, false);
        const auto hit = at.removeFromLeft (GlyphArrangement::getStringWidthInt (actionFont, act));
        g.setColour (pt::text1);
        g.setFont (actionFont);
        g.drawText (act, hit, Justification::centredLeft, false);
        jobHits.push_back ({ hit.getIntersection (label), import, act });
    }
}

void Lanes::drawWave (Graphics& g, const ClipBox& clip, Rectangle<int> body, Colour colour, Rectangle<int> clipBounds)
{
    if (clip.peaks == nullptr || body.getHeight() < 4)
        return;

    const auto fileRate = clip.peaks->sampleRate.load();

    if (fileRate <= 0.0)
        return;

    // Only the columns that need drawing: when the playhead passes, that is a sliver of each clip.
    const auto x1 = jmax (body.getX(), clipBounds.getX()), x2 = jmin (body.getRight(), clipBounds.getRight());

    if (x2 <= x1)
        return;

    const auto perPixel = a.samplesPerPixel();
    const auto ratio = fileRate / a.rate();
    const auto gain = (float) Decibels::decibelsToGain (clip.gainDb, -100.0);
    const auto middle = (float) body.getCentreY();
    const auto half = (float) body.getHeight() * 0.5f;
    const auto origin = a.scrollX - (double) clip.start;   // timeline samples from the clip's start to pixel 0
    RectangleList<float> columns;
    columns.ensureStorageAllocated (x2 - x1);

    for (int x = x1; x < x2; ++x)
    {
        const auto into = origin + (double) x * perPixel;   // samples into the clip at this column
        float low = 0.0f, high = 0.0f;

        if (! clip.peaks->range (((double) clip.offset + into) * ratio, ((double) clip.offset + into + perPixel) * ratio, low, high))
            continue;

        auto scale = gain;

        // (a stretch moved out to another part is silent here, crossing over at its ends as it is heard: Project.h, GAP)
        for (const auto& [from, to, fade] : clip.gaps)
        {
            const auto t = (double) clip.start + into, h = (double) fade * 0.5;

            if (t >= (double) from + h && t < (double) to - h)       scale = 0.0f;
            else if (h > 0.0 && std::abs (t - (double) from) < h)    scale *= (float) (((double) from + h - t) / (2.0 * h));
            else if (h > 0.0 && std::abs (t - (double) to) < h)      scale *= (float) ((t - ((double) to - h)) / (2.0 * h));
        }

        if (clip.fadeIn > 0 && into < (double) clip.fadeIn)
            scale *= (float) jmax (0.0, into / (double) clip.fadeIn);

        if (clip.fadeOut > 0 && into > (double) (clip.length - clip.fadeOut))
            scale *= (float) jmax (0.0, ((double) clip.length - into) / (double) clip.fadeOut);

        const auto top = middle - jlimit (-1.0f, 1.0f, high * scale) * half;
        const auto bottom = middle - jlimit (-1.0f, 1.0f, low * scale) * half;
        columns.addWithoutMerging ({ (float) x, top, 1.0f, jmax (1.0f, bottom - top) });
    }

    g.setColour (colour);
    g.fillRectList (columns);
}

void Lanes::drawNotes (Graphics& g, const ClipBox& clip, Rectangle<int> body, Colour colour, Rectangle<int> clipBounds)
{
    if (clip.notes.empty() || body.getHeight() < 4)
        return;

    // The clip's own range of notes fills its height (never less than an octave, so one note isn't a slab).
    const auto span = jmax (12, clip.highestNote - clip.lowestNote + 1);
    const auto lowest = clip.lowestNote - (span - (clip.highestNote - clip.lowestNote + 1)) / 2;
    const auto step = (float) body.getHeight() / (float) span;
    const auto height = jlimit (1.5f, 5.0f, step - 0.5f);
    const auto origin = clip.start - clip.offset;   // where the clip's untrimmed start sits on the timeline
    const auto left = (float) jmax (body.getX(), clipBounds.getX() - 2), right = (float) jmin (body.getRight(), clipBounds.getRight() + 2);
    RectangleList<float> bars;
    std::unordered_set<uint32> taken;

    for (const auto& note : clip.notes)
    {
        const auto x1 = (float) a.xOf (origin + note.t);

        if (x1 >= right)
            break;   // (they are in order of time)

        const auto x2 = jmax (x1 + 1.5f, (float) a.xOf (origin + note.t + note.length));

        if (x2 <= left)
            continue;

        // (zoomed far out, many notes land on the same pixel: one bar is drawn at each place, however many there are)
        if (! taken.insert ((uint32) note.note << 24 | ((uint32) roundToInt (x1) & 0xffffff)).second)
            continue;

        const auto y = (float) body.getBottom() - ((float) (note.note - lowest) + 0.5f) * step - height * 0.5f;
        bars.addWithoutMerging ({ jmax (left, x1), y, jmin (right, x2) - jmax (left, x1), height });
    }

    g.setColour (colour);
    g.fillRectList (bars);
}

void Lanes::drawLiveTake (Graphics& g, const TrackRow& row, Rectangle<int> clipBounds)
{
    const auto found = a.liveTakes.find (row.id);

    if (found == a.liveTakes.end() || found->second.length <= 0)
        return;

    // Square-cornered and drawn the same way every frame, so only the newest sliver has to be painted as it grows.
    const auto& take = found->second;
    const auto x1 = (int) std::floor (a.xOf (take.start)), x2 = (int) std::ceil (a.xOf (take.start + take.length));
    const Rectangle<int> r (x1, row.y - a.scrollY + padTop, jmax (1, x2 - x1), row.laneHeight - padTop - padBottom);

    if (! r.intersects (clipBounds))
        return;

    const auto titleH = titleOf (r.withWidth (100));
    g.setColour (look::lanes.interpolatedWith (pt::rec, 0.3f));
    g.fillRect (r);

    if (titleH > 0)
    {
        g.setColour (pt::rec);
        g.fillRect (r.withHeight (titleH));

        if (clipBounds.getX() < r.getX() + 80 && r.getWidth() > 60)
        {
            g.setColour (Colours::white);
            g.setFont (ui::font (10.5f, ui::Weight::bold));
            g.drawText ("Recording", r.withHeight (titleH).withTrimmedLeft (6), Justification::centredLeft, false);
        }
    }

    if (take.samplesPerPeak <= 0 || take.lowest.empty())
        return;   // (a MIDI take has no picture until it is finished)

    const auto body = r.withTrimmedTop (titleH).reduced (0, 2);
    const auto middle = (float) body.getCentreY(), half = (float) body.getHeight() * 0.5f;
    const auto count = (int64) jmin (take.lowest.size(), take.highest.size());
    const auto perPixel = a.samplesPerPixel() / (double) take.samplesPerPeak;   // peaks to a pixel
    const auto left = jmax (r.getX(), clipBounds.getX()), right = jmin (r.getRight(), clipBounds.getRight());
    RectangleList<float> columns;

    for (int x = left; x < right; ++x)
    {
        const auto first = (int64) std::floor ((double) (x - x1) * perPixel);
        const auto last = jmin (count, jmax (first + 1, (int64) std::ceil ((double) (x - x1 + 1) * perPixel)));

        if (first < 0 || first >= count)
            continue;

        auto low = 1.0f, high = -1.0f;

        for (auto i = first; i < last; ++i)
        {
            low = jmin (low, take.lowest[(size_t) i]);
            high = jmax (high, take.highest[(size_t) i]);
        }

        const auto top = middle - jlimit (-1.0f, 1.0f, high) * half;
        const auto bottom = middle - jlimit (-1.0f, 1.0f, low) * half;
        columns.addWithoutMerging ({ (float) x, top, 1.0f, jmax (1.0f, bottom - top) });
    }

    g.setColour (pt::rec.interpolatedWith (Colours::white, 0.6f));
    g.fillRectList (columns);
}

//==============================================================================
// A FOLDER'S ROW
void Lanes::drawFolder (Graphics& g, const TrackRow& row, Rectangle<int> clipBounds)
{
    const Rectangle<int> lane (clipBounds.getX(), row.y - a.scrollY, clipBounds.getWidth(), row.height - 1);
    g.setColour (Colours::white.withAlpha (0.025f));
    g.fillRect (lane);

    const auto inner = Rectangle<int> (0, row.y - a.scrollY + padTop, getWidth(), row.height - padTop - padBottom);
    const auto chosen = row.band && ! row.open ? a.project.chosenBandTake() : ValueTree();

    if (chosen.isValid())
    {
        // The band's folder, closed: the take that is heard as one block, every instrument's sound laid over the others.
        const auto start = numberIn (chosen, ids::start), length = jmax ((int64) 1, numberIn (chosen, ids::length));
        const auto x1 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (start))), x2 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (start + length)));
        const Rectangle<int> r (x1, inner.getY(), jmax (2, x2 - x1 - 1), inner.getHeight());

        if (! r.intersects (clipBounds))
            return;

        const auto titleH = titleOf (r);
        g.setColour (look::lanes.interpolatedWith (pt::text2, 0.2f));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);

        if (titleH > 0)
        {
            Path top;
            top.addRoundedRectangle ((float) r.getX(), (float) r.getY(), (float) r.getWidth(), (float) titleH, 3.0f, 3.0f, true, true, false, false);
            g.setColour (pt::text3);
            g.fillPath (top);
        }

        const auto body = r.withTrimmedTop (titleH).reduced (0, 2);

        for (const auto& track : row.inside)
            if (track.wetAudio)
                for (const auto& clip : track.clips)
                    if (! clip.mute && clip.end() > start && clip.start < start + length)
                    {
                        const auto cx1 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (clip.start))), cx2 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (clip.end())));
                        drawWave (g, clip, body.withX (jmax (r.getX(), cx1)).withRight (jmin (r.getRight(), cx2)), track.colour.interpolatedWith (Colours::white, 0.2f).withAlpha (0.5f), clipBounds);
                    }

        if (r.getWidth() >= 60)
        {
            const auto seconds = (int64) ((double) length / a.rate());
            g.setColour (pt::bg0);
            g.setFont (ui::font (10.5f, ui::Weight::bold));
            g.drawText ("Full band" + String::fromUTF8 ("  \xc2\xb7  ") + textIn (chosen, ids::name) + String::fromUTF8 ("  \xc2\xb7  ")
                            + String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2),
                        r.withHeight (jmax (titleH, 15)).withTrimmedLeft (6).withTrimmedRight (4), Justification::centredLeft, true);
        }

        return;
    }

    // Any other folder (and the band's while it is open): a thin stripe for each track inside, showing where its clips are.
    if (row.inside.empty())
        return;

    const auto each = jlimit (2.0f, 9.0f, (float) inner.getHeight() / (float) row.inside.size());
    auto y = (float) inner.getCentreY() - each * (float) row.inside.size() * 0.5f;

    for (const auto& track : row.inside)
    {
        RectangleList<float> bars;

        for (const auto& clip : track.clips)
        {
            const auto x1 = (float) jlimit (-1.0e6, 1.0e6, a.xOf (clip.start)), x2 = (float) jlimit (-1.0e6, 1.0e6, a.xOf (clip.end()));

            if (x2 >= (float) clipBounds.getX() && x1 <= (float) clipBounds.getRight() && ! clip.mute)
                bars.addWithoutMerging ({ x1, y, jmax (2.0f, x2 - x1 - 1.0f), jmax (1.0f, each - 1.0f) });
        }

        g.setColour (track.colour.withAlpha (0.75f));
        g.fillRectList (bars);
        y += each;
    }
}

//==============================================================================
// THE LANES BENEATH THE CLIPS: TAKES AND AUTOMATION
Rectangle<int> Lanes::subRect (const TrackRow& row, const SubLane& lane) const
{
    return { 0, row.y - a.scrollY + lane.y, getWidth(), lane.height };
}

float Lanes::valueToY (SubLane::Kind kind, double value, Rectangle<int> lane)
{
    // volume runs on the same scale as the track's fader (0 dB well up the lane); pan runs left at the top to right at the bottom
    const auto area = lane.toFloat().reduced (0.0f, 7.0f);
    const auto p = kind == SubLane::Kind::pan ? 1.0 - (jlimit (-1.0, 1.0, value) + 1.0) * 0.5
                                              : std::pow (jlimit (0.0, 1.0, (value + 60.0) / 66.0), 2.0);
    return area.getBottom() - area.getHeight() * (float) p;
}

double Lanes::yToValue (SubLane::Kind kind, float y, Rectangle<int> lane)
{
    const auto area = lane.toFloat().reduced (0.0f, 7.0f);
    const auto p = jlimit (0.0, 1.0, (double) ((area.getBottom() - y) / area.getHeight()));

    if (kind == SubLane::Kind::pan)
    {
        const auto pan = std::round ((1.0 - p) * 200.0 - 100.0) / 100.0;
        return std::abs (pan) < 0.04 ? 0.0 : pan;   // the middle is easy to find
    }

    const auto db = std::round ((std::sqrt (p) * 66.0 - 60.0) * 10.0) / 10.0;
    return std::abs (db) < 0.6 ? 0.0 : db;   // 0 dB is easy to find
}

int Lanes::pointAt (const TrackRow& row, const SubLane& lane, Point<int> p) const
{
    const auto points = a.project.automation (row.node, lane.kind == SubLane::Kind::pan ? "pan" : "gain", false);
    const auto area = subRect (row, lane);

    for (int i = 0; i < points.getNumChildren(); ++i)
    {
        const auto x = (float) a.xOf (numberIn (points.getChild (i), ids::t));
        const auto y = valueToY (lane.kind, (double) points.getChild (i).getProperty (ids::value), area);

        if (std::abs (x - (float) p.x) <= 7.0f && std::abs (y - (float) p.y) <= 7.0f)
            return i;
    }

    return -1;
}

void Lanes::drawSubLanes (Graphics& g, const TrackRow& row, Rectangle<int> clipBounds)
{
    for (const auto& lane : row.subs)
    {
        const auto area = subRect (row, lane);

        if (! area.intersects (clipBounds))
            continue;

        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillRect (area.getIntersection (clipBounds).withTrimmedBottom (lane.y + lane.height == row.height ? 1 : 0));
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (clipBounds.getX(), area.getY(), clipBounds.getWidth(), 1);

        if (lane.kind == SubLane::Kind::take)
        {
            // Every piece of this take. The pieces that are heard are solid and bright; the rest are dim outlines.
            if (! isPositiveAndBelow (lane.pass - 1, (int) row.takes.size()))
                continue;

            for (const auto& piece : row.takes[(size_t) lane.pass - 1].pieces)
            {
                const auto x1 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (piece.start))), x2 = (int) std::floor (jlimit (-1.0e7, 1.0e7, a.xOf (piece.end())));
                const Rectangle<int> r (x1, area.getY() + 3, jmax (2, x2 - x1 - 1), area.getHeight() - 6);

                if (! r.intersects (clipBounds))
                    continue;

                const auto colour = piece.heard ? row.colour : row.colour.withMultipliedSaturation (0.35f).withMultipliedBrightness (0.6f);
                g.setColour (look::lanes.interpolatedWith (colour, piece.heard ? 0.42f : 0.1f));
                g.fillRoundedRectangle (r.toFloat(), 2.0f);
                const auto ink = piece.heard ? colour.interpolatedWith (Colours::white, 0.35f) : colour.withAlpha (0.75f);

                if (row.midi)   drawNotes (g, piece, r.reduced (0, 2), ink, clipBounds);
                else            drawWave (g, piece, r.reduced (0, 1), ink, clipBounds);

                g.setColour (piece.heard ? Colours::white.withAlpha (0.75f) : colour.withAlpha (0.5f));
                g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 2.0f, 1.0f);
            }

            // the stretch being swept out
            if (drag == Drag::comp && subMoved && subTrack == row.id && subDown.pass == lane.pass)
            {
                const auto x1 = roundToInt (a.xOf (jmin (compFrom, compTo))), x2 = roundToInt (a.xOf (jmax (compFrom, compTo)));
                g.setColour (pt::text1.withAlpha (0.28f));
                g.fillRect (x1, area.getY() + 1, x2 - x1, area.getHeight() - 1);
                g.setColour (pt::text1);
                g.fillRect (x1, row.y - a.scrollY, 1, area.getBottom() - (row.y - a.scrollY));
                g.fillRect (x2 - 1, row.y - a.scrollY, 1, area.getBottom() - (row.y - a.scrollY));
            }

            continue;
        }

        // an automation lane: the resting line (0 dB, or the middle), then the curve through the points
        const auto pan = lane.kind == SubLane::Kind::pan;
        const auto restY = valueToY (lane.kind, 0.0, area);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.fillRect ((float) clipBounds.getX(), restY, (float) clipBounds.getWidth(), 1.0f);

        struct Dot { float x, y; bool lit; };
        std::vector<Dot> dots;
        const auto points = a.project.automation (row.node, pan ? "pan" : "gain", false);
        const auto dragging = drag == Drag::point && subTrack == row.id && subDown.kind == lane.kind;

        for (int i = 0; i < points.getNumChildren(); ++i)
        {
            if (dragging && i == pointIndex)
                continue;

            dots.push_back ({ (float) jlimit (-1.0e6, 1.0e6, a.xOf (numberIn (points.getChild (i), ids::t))),
                              valueToY (lane.kind, (double) points.getChild (i).getProperty (ids::value), area), false });
        }

        if (dragging)
            dots.push_back ({ (float) a.xOf (pointT), valueToY (lane.kind, pointValue, area), true });

        std::sort (dots.begin(), dots.end(), [] (const Dot& l, const Dot& r) { return l.x < r.x; });
        const auto colour = row.colour.interpolatedWith (Colours::white, 0.25f);
        Path curve;

        if (dots.empty())
        {
            // no points: the track's own fader or pan knob decides, shown as a quiet level line
            const auto y = valueToY (lane.kind, (double) row.node.getProperty (pan ? ids::pan : ids::gainDb), area);
            g.setColour (colour.withAlpha (0.45f));
            g.fillRect ((float) clipBounds.getX(), y - 0.5f, (float) clipBounds.getWidth(), 1.0f);
        }
        else
        {
            curve.startNewSubPath ((float) jmin (clipBounds.getX(), (int) dots.front().x) - 2.0f, dots.front().y);

            for (const auto& dot : dots)
                curve.lineTo (dot.x, dot.y);

            curve.lineTo ((float) jmax (clipBounds.getRight(), (int) dots.back().x) + 2.0f, dots.back().y);
            auto under = curve;
            under.lineTo ((float) jmax (clipBounds.getRight(), (int) dots.back().x) + 2.0f, pan ? restY : (float) area.getBottom());
            under.lineTo ((float) jmin (clipBounds.getX(), (int) dots.front().x) - 2.0f, pan ? restY : (float) area.getBottom());
            under.closeSubPath();
            g.setColour (colour.withAlpha (0.1f));
            g.fillPath (under);
            g.setColour (colour);
            g.strokePath (curve, PathStrokeType (1.5f));

            for (const auto& dot : dots)
                if (dot.x > (float) clipBounds.getX() - 8.0f && dot.x < (float) clipBounds.getRight() + 8.0f)
                {
                    g.setColour (look::lanes);
                    g.fillEllipse (dot.x - 4.5f, dot.y - 4.5f, 9.0f, 9.0f);
                    g.setColour (dot.lit ? pt::text1 : colour);
                    g.fillEllipse (dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f);

                    if (dot.lit)   // the value, beside the point being dragged
                    {
                        const auto text = pan ? look::panText (pointValue) : look::decibels (pointValue);
                        const Rectangle<float> label (dot.x + 8.0f, jlimit ((float) area.getY() + 2.0f, (float) area.getBottom() - 17.0f, dot.y - 8.0f), 58.0f, 15.0f);
                        g.setColour (pt::bg0.withAlpha (0.9f));
                        g.fillRoundedRectangle (label, 3.0f);
                        g.setColour (pt::text1);
                        g.setFont (ui::font (9.5f, ui::Weight::medium));
                        g.drawText (text, label, Justification::centred, false);
                    }
                }
        }
    }
}

bool Lanes::subLaneDown (const MouseEvent& e)
{
    const auto rowIndex = a.rowAt (e.y);

    if (rowIndex < 0 || a.splitTool)
        return false;

    const auto& row = a.rows()[(size_t) rowIndex];
    const auto* lane = row.subAt (e.y - (row.y - a.scrollY));

    if (lane == nullptr)
        return false;

    subTrack = row.id;
    subDown = *lane;
    subMoved = false;
    const auto at = a.snapped (downSample, e.mods.isShiftDown());

    if (lane->kind == SubLane::Kind::take)
    {
        if (e.mods.isPopupMenu())
        {
            showTakeMenu (a, row.id, lane->pass);
            return true;
        }

        if (e.mods.isAltDown())
        {
            // hear this take alone, in place of the comp, until the next click
            a.auditionTake (row.id, lane->pass);
            a.say ("Hearing take " + String (lane->pass) + " alone. Click anywhere to hear your chosen parts again");
            repaint();
            return true;
        }

        downPiece = 0;

        if (isPositiveAndBelow (lane->pass - 1, (int) row.takes.size()))
            for (const auto& piece : row.takes[(size_t) lane->pass - 1].pieces)
                if (downSample >= piece.start && downSample < piece.end())
                    downPiece = piece.id;

        compFrom = compTo = at;
        drag = Drag::comp;
        return true;
    }

    const auto pan = lane->kind == SubLane::Kind::pan;
    pointIndex = pointAt (row, *lane, e.getPosition());

    if (pointIndex >= 0 && (e.mods.isPopupMenu() || e.mods.isAltDown()))
    {
        a.removeAutomationPoint (row.id, pan, pointIndex);   // right-click or alt-click a point: it goes
        return true;
    }

    if (e.mods.isPopupMenu())
        return true;

    const auto points = a.project.automation (row.node, pan ? "pan" : "gain", false);
    pointT = pointIndex >= 0 ? numberIn (points.getChild (pointIndex), ids::t) : at;
    pointValue = pointIndex >= 0 ? (double) points.getChild (pointIndex).getProperty (ids::value)
                                 : yToValue (lane->kind, e.position.y, subRect (row, *lane));
    drag = Drag::point;
    repaint();
    return true;
}

int passHolding (Arrange& a, int trackId, int clipId)
{
    for (const auto& row : a.rows())
        if (row.id == trackId)
            for (const auto& take : row.takes)
                for (const auto& piece : take.pieces)
                    if (piece.id == clipId)
                        return take.number;

    return 0;
}

void toggleAudition (Arrange& a, int trackId, int pass)
{
    if (a.audition() == std::make_pair (trackId, pass))
    {
        a.endAudition();
        a.say ("Your chosen parts are heard again");
    }
    else
    {
        a.auditionTake (trackId, pass);
        a.say ("Hearing take " + String (pass) + " alone. Click anywhere to hear your chosen parts again");
    }
}

void showTakeMenu (Arrange& a, int trackId, int pass)
{
    enum { whole = 1, renameIt, remove, flatten, hide, alone };

    // (Takes are numbered afresh whenever the project changes. The menu answers later, so it remembers one of
    // the take's own clips and finds the take again by that; if the clip has gone, it does nothing.)
    auto pieceId = 0;

    for (const auto& row : a.rows())
        if (row.id == trackId && isPositiveAndBelow (pass - 1, (int) row.takes.size()) && ! row.takes[(size_t) pass - 1].pieces.empty())
            pieceId = row.takes[(size_t) pass - 1].pieces.front().id;

    PopupMenu menu;
    menu.addSectionHeader ("Take " + String (pass));
    const auto heard = a.audition() == std::make_pair (trackId, pass);
    menu.addItem (alone, heard ? "Stop hearing this take alone" : "Hear this take alone");
    menu.addSeparator();
    menu.addItem (whole, "Use this take throughout");
    menu.addItem (renameIt, "Name this take...");
    menu.addItem (remove, "Delete this take");
    menu.addSeparator();
    menu.addItem (flatten, "Keep only what you hear (deletes the unused takes)");
    menu.addItem (hide, "Hide the take lanes");

    menu.showMenuAsync (PopupMenu::Options(), [&a, trackId, pieceId] (int result)
    {
        if (result == flatten)   { a.flattenTakes (trackId); return; }
        if (result == hide)      { a.showTakes (trackId, false); return; }

        const auto now = passHolding (a, trackId, pieceId);

        if (now == 0)
            return;   // that take has gone

        if (result == alone)
        {
            toggleAudition (a, trackId, now);
            return;
        }

        if (result == whole)           a.useWholeTake (trackId, now);
        else if (result == remove)     a.deleteTake (trackId, now);
        else if (result == renameIt && a.askName != nullptr)
            a.askName ("Name take " + String (now), "Take " + String (now), [&a, trackId, pieceId] (const String& name)
            {
                if (const auto then = passHolding (a, trackId, pieceId); then != 0)
                    a.renameTake (trackId, then, name);
            });
    });
}

//==============================================================================
// THE MOUSE
Lanes::Hit Lanes::hitAt (Point<int> p)
{
    Hit hit;
    hit.row = a.rowAt (p.y);

    if (hit.row < 0)
        return hit;

    const auto& row = a.rows()[(size_t) hit.row];

    for (auto it = row.clips.rbegin(); it != row.clips.rend() && ! hidesClips (row); ++it)   // later clips are drawn on top
    {
        const auto r = rectOf (*it, row);

        if (! r.contains (p))
            continue;

        hit.clipId = it->id;
        hit.zone = Zone::body;
        const auto audio = ! row.midi && it->peaks != nullptr && it->peaks->state.load() != PeakFile::State::missing;
        const auto titleH = titleOf (r);

        if (takesBadge (r, *it).contains (p))
        {
            hit.zone = Zone::takes;
        }
        else if (audio && gainBadge (r).contains (p))
        {
            hit.zone = Zone::gain;
        }
        else
        {
            if (audio && handlesOn (r) && r.getWidth() >= 24 && p.y >= r.getY() + titleH && p.y < r.getY() + titleH + 12)
            {
                if (std::abs (p.x - handleX (r, (double) it->fadeIn / a.samplesPerPixel(), true)) <= handleGrab)
                    hit.zone = Zone::fadeIn;
                else if (std::abs (p.x - handleX (r, (double) it->fadeOut / a.samplesPerPixel(), false)) <= handleGrab)
                    hit.zone = Zone::fadeOut;
            }

            if (hit.zone == Zone::body && r.getWidth() >= 12)
            {
                if (p.x - r.getX() < edgeGrab)             hit.zone = Zone::trimStart;
                else if (r.getRight() - p.x <= edgeGrab)   hit.zone = Zone::trimEnd;
            }
        }

        break;
    }

    return hit;
}

void Lanes::setHover (Hit hit)
{
    if (hit.clipId == hover.clipId && hit.zone == hover.zone)
        return;

    // only the clips whose look changes are painted again
    for (const auto id : { hover.clipId, hit.clipId })
    {
        auto rowIndex = 0;

        if (const auto* clip = a.find (id, &rowIndex))
            repaint (rectOf (*clip, a.rows()[(size_t) rowIndex]).expanded (2));
    }

    hover = hit;
}

void Lanes::updateCursor (const Hit& hit, const ModifierKeys& mods)
{
    auto cursor = MouseCursor::NormalCursor;

    if (a.splitTool)                           cursor = MouseCursor::CrosshairCursor;
    else if (hit.zone == Zone::trimStart)      cursor = MouseCursor::LeftEdgeResizeCursor;
    else if (hit.zone == Zone::trimEnd)        cursor = MouseCursor::RightEdgeResizeCursor;
    else if (hit.zone == Zone::fadeIn || hit.zone == Zone::fadeOut)   cursor = MouseCursor::LeftRightResizeCursor;
    else if (hit.zone == Zone::gain)           cursor = MouseCursor::UpDownResizeCursor;
    else if (hit.zone == Zone::takes)          cursor = MouseCursor::PointingHandCursor;
    else if (hit.zone == Zone::body && mods.isAltDown())   cursor = MouseCursor::CopyingCursor;

    setMouseCursor (cursor);
}

void Lanes::mouseMove (const MouseEvent& e)
{
    if (a.splitTool)
    {
        const auto x = roundToInt (a.xOf (a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown())));

        if (x != splitLineX)
        {
            repaint (splitLineX - 1, 0, 3, getHeight());
            repaint (x - 1, 0, 3, getHeight());
            splitLineX = x;
        }
    }

    const auto hit = e.y >= getHeight() - masterHeight() ? Hit() : hitAt (e.getPosition());
    setHover (hit);
    updateCursor (hit, e.mods);

    // in a lane beneath the clips: a take lane is swept sideways, an automation point is picked up
    if (const auto rowIndex = a.rowAt (e.y); rowIndex >= 0 && ! a.splitTool)
    {
        const auto& row = a.rows()[(size_t) rowIndex];

        if (const auto* lane = row.subAt (e.y - (row.y - a.scrollY)))
        {
            setMouseCursor (lane->kind == SubLane::Kind::take ? MouseCursor::IBeamCursor
                            : pointAt (row, *lane, e.getPosition()) >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);

            if (lane->kind == SubLane::Kind::take)
            {
                setLaneHelp ("Take " + String (lane->pass), String::fromUTF8 ("Click a part to use it \xc2\xb7 Option-click to hear this take alone"));
                return;
            }
        }
    }

    setLaneHelp ({}, {});
}

void Lanes::setLaneHelp (const String& name, const String& text)
{
    // the hover help over a take lane; elsewhere the lanes have none of their own
    auto& p = getProperties();

    if (p[ui::helpNameId].toString() == name && p[ui::helpTextId].toString() == text)
        return;

    if (name.isEmpty())
    {
        p.remove (ui::helpNameId);
        p.remove (ui::helpTextId);
    }
    else
    {
        p.set (ui::helpNameId, name);
        p.set (ui::helpTextId, text);
    }
}

void Lanes::mouseExit (const MouseEvent&)
{
    setHover ({});

    if (splitLineX >= 0)
    {
        repaint (splitLineX - 1, 0, 3, getHeight());
        splitLineX = -1;
    }
}

void Lanes::mouseDown (const MouseEvent& e)
{
    if (a.wantFocus != nullptr)
        a.wantFocus();

    finishRename (true);
    downAt = e.getPosition();
    downSample = a.sampleAt (e.position.x);
    const auto hit = hitAt (downAt);
    drag = Drag::none;
    deselectOnUp = false;
    removeOnUp = false;
    dragDelta = 0;
    dragRows = 0;
    dragCopy = false;
    dragGain = 0.0;

    // the pinned Song master's lane: a click there chooses the master (no clips live on it)
    if (e.y >= getHeight() - masterHeight())
    {
        if (const auto* m = a.masterRow(); m != nullptr && a.onTrackClicked != nullptr)
            a.onTrackClicked (m->id);

        drag = Drag::none;
        return;
    }

    // a take heard alone ends at the next click, which does nothing else
    if (a.audition().first != 0)
    {
        a.endAudition();
        a.say ("Your chosen parts are heard again");
        repaint();
        return;
    }

    if (a.locked (false))
    {
        // recording: clips can be looked at and selected, nothing more
        if (hit.clipId != 0 || e.mods.isPopupMenu() || a.splitTool)
            a.locked();   // (says why in the status line)

        a.select (hit.clipId != 0 ? std::set<int> { hit.clipId } : std::set<int>());
        return;
    }

    if (subLaneDown (e))
        return;

    // a word of a separation's label on its clip: Cancel, Carry on, Start again, Remove (U4)
    if (! e.mods.isPopupMenu())
        for (const auto& h : jobHits)
            if (h.area.contains (downAt))
            {
                if (h.action == "Cancel")            a.daw.cancelSeparating (h.importId);
                else if (h.action == "Carry on")     a.daw.carryOnSeparating (h.importId);
                else if (h.action == "Start again")  a.daw.startSeparatingAgain (h.importId);
                else if (h.action == "Remove")       a.daw.removeSeparating (h.importId);

                repaint();
                return;
            }

    if (e.mods.isPopupMenu())
    {
        const auto at = a.snapped (downSample, e.mods.isShiftDown());

        if (hit.clipId != 0)
        {
            if (a.selected.count (hit.clipId) == 0)
                a.select ({ hit.clipId });

            showClipMenu (hit.clipId, at);
        }
        else
        {
            showLaneMenu (at);
        }

        return;
    }

    if (a.splitTool)
    {
        if (hit.clipId != 0)
            a.splitClipAt (hit.clipId, a.snapped (downSample, e.mods.isShiftDown()));

        return;
    }

    if (hit.zone == Zone::takes)
    {
        showTakesMenu (hit.clipId);
        return;
    }

    if (hit.clipId == 0)
    {
        // empty lane, upper half: a click moves the playhead there, a drag does nothing (05 section 5.2, zone 9)
        if (const auto rowIndex = a.rowAt (e.y); rowIndex >= 0 && ! a.rows()[(size_t) rowIndex].folder)
        {
            const auto& row = a.rows()[(size_t) rowIndex];

            if (e.y - (row.y - a.scrollY) < row.laneHeight / 2)
            {
                drag = Drag::locate;
                return;
            }
        }

        // lower half (or below the rows): a box that selects clips; a click deselects (shift adds to what is selected)
        selectedBeforeBand = e.mods.isShiftDown() ? a.selected : std::set<int>();
        a.select (selectedBeforeBand);
        band = {};
        drag = Drag::band;
        return;
    }

    if (e.mods.isShiftDown())
    {
        auto now = a.selected;

        // Shift-click adds a clip, or takes it out again: but only when the mouse comes up without having
        // dragged, because shift is also how a drag goes without snapping.
        if (now.count (hit.clipId) != 0)
        {
            removeOnUp = true;
        }
        else
        {
            now.insert (hit.clipId);
            a.select (now);
        }
    }
    else if (a.selected.count (hit.clipId) == 0)
    {
        a.select ({ hit.clipId });
    }
    else
    {
        deselectOnUp = a.selected.size() > 1;
    }

    if (const auto* clip = a.find (hit.clipId))
    {
        grabbed = hit;
        grabbedClip = *clip;
        drag = Drag::pending;
    }
}

void Lanes::mouseDrag (const MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto bypass = e.mods.isShiftDown();

    if (drag == Drag::pending)
    {
        if (e.getDistanceFromDragStart() < 4)
            return;

        deselectOnUp = false;
        removeOnUp = false;
        drag = grabbed.zone == Zone::trimStart ? Drag::trimStart
             : grabbed.zone == Zone::trimEnd   ? Drag::trimEnd
             : grabbed.zone == Zone::fadeIn    ? Drag::fadeIn
             : grabbed.zone == Zone::fadeOut   ? Drag::fadeOut
             : grabbed.zone == Zone::gain      ? Drag::gain : Drag::move;

        if (drag == Drag::move)
            setMouseCursor (MouseCursor::DraggingHandCursor);
    }

    // a drag that reaches the left or right edge takes the view along with it
    if (drag != Drag::gain && drag != Drag::point && (e.x < 24 || e.x > getWidth() - 24))
    {
        a.setScroll (a.scrollX + (e.x < 24 ? -1.0 : 1.0) * jlimit (8.0, 60.0, (double) (e.x < 24 ? 24 - e.x : e.x - (getWidth() - 24)) * 2.0 + 8.0) * a.samplesPerPixel(), a.scrollY);
    }

    const auto here = a.sampleAt (e.position.x);

    if (drag == Drag::move)
    {
        // The clip that was grabbed lands on the grid; the rest of the selection keeps its distance from it.
        const auto landed = a.snapped (grabbedClip.start + (here - downSample), bypass);
        dragDelta = jmax (landed - grabbedClip.start, -a.selectedRange().first);
        dragCopy = e.mods.isAltDown();

        const auto row = a.rowAt (e.y);
        const auto rows = row >= 0 ? row - grabbed.row : 0;
        dragRows = a.canMoveRows (rows) ? rows : 0;
    }
    else if (drag == Drag::trimStart)
    {
        dragDelta = a.snapped (grabbedClip.start + (here - downSample), bypass) - grabbedClip.start;
    }
    else if (drag == Drag::trimEnd)
    {
        dragDelta = a.snapped (grabbedClip.end() + (here - downSample), bypass) - grabbedClip.end();
    }
    else if (drag == Drag::fadeIn)
    {
        dragFade = jlimit ((int64) 0, jmax ((int64) 0, grabbedClip.length - grabbedClip.fadeOut), here - grabbedClip.start);
    }
    else if (drag == Drag::fadeOut)
    {
        dragFade = jlimit ((int64) 0, jmax ((int64) 0, grabbedClip.length - grabbedClip.fadeIn), grabbedClip.end() - here);
    }
    else if (drag == Drag::gain)
    {
        // a tenth of a decibel for every pixel; shift makes it finer
        dragGain = std::round ((double) (downAt.y - e.y) * (bypass ? 0.25 : 1.0)) * 0.1;
    }
    else if (drag == Drag::comp)
    {
        subMoved = subMoved || std::abs (e.getDistanceFromDragStartX()) >= 4;
        compTo = a.snapped (here, bypass);
    }
    else if (drag == Drag::point)
    {
        subMoved = subMoved || e.getDistanceFromDragStart() >= 3;

        for (const auto& row : a.rows())
            if (row.id == subTrack)
            {
                const auto lane = subRect (row, subDown);
                pointT = a.snapped (here, bypass);
                pointValue = yToValue (subDown.kind, e.position.y, lane);
                a.say ((subDown.kind == SubLane::Kind::pan ? "Pan " + look::panText (pointValue) : "Level " + look::decibels (pointValue))
                       + " at " + a.project.barsBeats (pointT));
            }
    }
    else if (drag == Drag::band)
    {
        band = Rectangle<int> (downAt, e.getPosition());
        auto now = selectedBeforeBand;

        for (const auto& row : a.rows())
            for (const auto& clip : row.clips)
                if (rectOf (clip, row).intersects (band))
                    now.insert (clip.id);

        a.selected = now;   // (told to everyone when the band is let go; the lanes are repainted below)
    }

    repaint();
}

void Lanes::mouseUp (const MouseEvent& e)
{
    const auto was = std::exchange (drag, Drag::none);
    setMouseCursor (MouseCursor::NormalCursor);

    if (was == Drag::move)             a.moveSelected (dragDelta, dragRows, dragCopy);
    else if (was == Drag::trimStart)   a.trimSelected (true, dragDelta);
    else if (was == Drag::trimEnd)     a.trimSelected (false, dragDelta);
    else if (was == Drag::fadeIn)      a.fadeSelected (true, dragFade);
    else if (was == Drag::fadeOut)     a.fadeSelected (false, dragFade);
    else if (was == Drag::gain)        a.changeGainOfSelected (dragGain);
    else if (was == Drag::pending && deselectOnUp)   a.select ({ grabbed.clipId });
    else if (was == Drag::pending && removeOnUp)
    {
        auto now = a.selected;
        now.erase (grabbed.clipId);
        a.select (now);
    }
    else if (was == Drag::comp)
    {
        if (subMoved)               a.comp (subTrack, subDown.pass, compFrom, compTo);
        else if (downPiece != 0)    a.chooseTake (downPiece);   // a click on a piece: that piece is heard
    }
    else if (was == Drag::point)
    {
        const auto pan = subDown.kind == SubLane::Kind::pan;

        if (pointIndex < 0)     a.addAutomationPoint (subTrack, pan, pointT, pointValue);
        else if (subMoved)      a.moveAutomationPoint (subTrack, pan, pointIndex, pointT, pointValue);
    }
    else if (was == Drag::locate)
    {
        if (e.getDistanceFromDragStart() < 4)
        {
            a.select ({});
            a.daw.locate (a.snapped (downSample, e.mods.isShiftDown()));
        }
    }
    else if (was == Drag::band)
    {
        band = {};

        if (a.onChange != nullptr)
            a.onChange (Arrange::selection);
    }

    dragDelta = 0;
    dragRows = 0;
    dragCopy = false;
    dragGain = 0.0;
    a.invalidate();
    repaint();
    ignoreUnused (e);
}

bool Lanes::cancelDrag()
{
    if (renameBox != nullptr)
    {
        finishRename (false);
        return true;
    }

    if (drag == Drag::none)
        return false;

    if (drag == Drag::band)
        a.selected = selectedBeforeBand;

    drag = Drag::none;
    band = {};
    dragDelta = 0;
    dragRows = 0;
    setMouseCursor (MouseCursor::NormalCursor);
    repaint();
    return true;
}

void Lanes::mouseDoubleClick (const MouseEvent& e)
{
    if (e.y >= getHeight() - masterHeight())
        return;

    const auto hit = hitAt (e.getPosition());

    if (a.splitTool)
        return;

    if (a.locked (false))
    {
        // (opening and closing a folder is only looking: allowed)
        if (const auto rowIndex = a.rowAt (e.y); rowIndex >= 0 && a.rows()[(size_t) rowIndex].folder)
            a.setFolderOpen (a.rows()[(size_t) rowIndex].id, ! a.rows()[(size_t) rowIndex].open);
        else
            a.locked();

        return;
    }

    if (const auto rowIndex = a.rowAt (e.y); rowIndex >= 0)
    {
        // double-click a folder's row: it opens or closes. An automation point: it is taken away
        const auto& row = a.rows()[(size_t) rowIndex];

        if (row.folder)
        {
            a.setFolderOpen (row.id, ! row.open);
            return;
        }

        if (const auto* lane = row.subAt (e.y - (row.y - a.scrollY)))
        {
            if (lane->kind == SubLane::Kind::take)
                a.useWholeTake (row.id, lane->pass);   // double-click a take lane: that take throughout

            if (lane->kind != SubLane::Kind::take)
                if (const auto index = pointAt (row, *lane, e.getPosition()); index >= 0)
                    a.removeAutomationPoint (row.id, lane->kind == SubLane::Kind::pan, index);

            return;
        }
    }

    if (hit.clipId == 0)
    {
        a.daw.locate (a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown()));   // double-click an empty lane: the playhead goes there
        return;
    }

    a.select ({ hit.clipId });

    if (hit.zone == Zone::gain)        a.resetGainOfSelected();
    else if (hit.zone == Zone::fadeIn)   a.fadeSelected (true, 0);
    else if (hit.zone == Zone::fadeOut)  a.fadeSelected (false, 0);
    else if (hit.row >= 0 && a.rows()[(size_t) hit.row].midi && a.openMidiClip != nullptr)   a.openMidiClip (hit.clipId);   // a MIDI clip opens in the piano roll
    else                               startRename (hit.clipId);
}

void Lanes::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (onWheel != nullptr)
        onWheel (e, wheel);
}

void Lanes::mouseMagnify (const MouseEvent& e, float scale)
{
    if (onMagnify != nullptr)
        onMagnify (e, scale);
}

//==============================================================================
// RENAMING, AND THE MENUS
void Lanes::startRename (int clipId)
{
    auto rowIndex = 0;
    const auto* clip = a.find (clipId, &rowIndex);

    if (clip == nullptr)
        return;

    const auto r = rectOf (*clip, a.rows()[(size_t) rowIndex]).getIntersection (getLocalBounds());
    renaming = clipId;
    renameBox = std::make_unique<TextEditor>();
    addAndMakeVisible (*renameBox);
    renameBox->setFont (ui::small());
    renameBox->setText (clip->name, false);
    renameBox->setBounds (r.getX(), r.getY(), jlimit (120, 260, r.getWidth()), 20);
    renameBox->selectAll();
    renameBox->grabKeyboardFocus();
    renameBox->onReturnKey = [this] { finishRename (true); };
    renameBox->onEscapeKey = [this] { finishRename (false); };
    renameBox->onFocusLost = [this] { finishRename (true); };
}

void Lanes::finishRename (bool keep)
{
    if (renameBox == nullptr)
        return;

    const auto box = std::move (renameBox);   // (so that losing focus as it goes doesn't come back here)
    const auto text = box->getText();
    const auto id = std::exchange (renaming, 0);

    if (keep)
        a.rename (id, text);

    if (a.wantFocus != nullptr)
        a.wantFocus();
}

void Lanes::addTakeItems (PopupMenu& menu, const ClipBox& clip, int firstId)
{
    // one line for each take that has something under this clip (not one for every piece it has been cut into)
    auto rowIndex = 0;

    if (a.find (clip.id, &rowIndex) == nullptr)
        return;

    for (const auto& take : a.rows()[(size_t) rowIndex].takes)
        for (const auto& piece : take.pieces)
            if (clip.takes.contains (piece.id))
            {
                menu.addItem (firstId + take.number, "Take " + String (take.number) + (take.name.isNotEmpty() ? "  " + take.name : String()), true, take.number == clip.pass);
                break;
            }
}

void Lanes::showTakesMenu (int clipId)
{
    auto rowIndex = 0;
    const auto* clip = a.find (clipId, &rowIndex);

    if (clip == nullptr)
        return;

    const auto trackId = a.rows()[(size_t) rowIndex].id;
    PopupMenu menu;
    menu.addSectionHeader ("Takes of this part");
    addTakeItems (menu, *clip, 0);
    menu.addSeparator();
    menu.addItem (1000, "Show the takes as lanes", true, a.takesOpen.count (trackId) != 0);

    menu.showMenuAsync (PopupMenu::Options(), [this, trackId, from = clip->start, to = clip->end(), heard = clip->pass] (int result)
    {
        if (result == 1000)                        a.showTakes (trackId, a.takesOpen.count (trackId) == 0);
        else if (result > 0 && result != heard)    a.comp (trackId, result, from, to);
    });
}

void Lanes::showClipMenu (int clipId, int64 at)
{
    enum { split = 1, duplicate, remove, mute, renameIt, gainUp, gainDown, gainReset, noFades, loopToIt, zoomToIt, separateIt, firstTake = 100, firstPart = 1000 };
    auto rowAt = 0;
    const auto* clip = a.find (clipId, &rowAt);

    if (clip == nullptr)
        return;

    const auto* row = &a.rows()[(size_t) rowAt];

    const auto many = a.selected.size() > 1;
    const auto inside = at > clip->start && at < clip->end();

    PopupMenu menu;
    menu.addItem (split, "Split at " + a.project.barsBeats (at), inside);

    if (! row->midi && a.separate != nullptr)   // (U3: audio clips only, with the flask; greyed with nothing to separate)
    {
        PopupMenu::Item item ("Separate instruments...");
        item.setID (separateIt);
        item.setEnabled (a.whyNoSeparate == nullptr || a.whyNoSeparate().isEmpty());
        auto flask = std::make_unique<DrawablePath>();
        flask->setPath (icons::flask());
        flask->setFill (pt::text3);
        item.setImage (std::move (flask));
        menu.addItem (std::move (item));
    }

    if (const auto parts = a.partsToMoveTo (clipId); ! parts.empty() && ! many)
    {
        // (a separated song's part: what the separation put here by mistake goes to the part it belongs in)
        const auto why = a.whyNoStretch (clipId);
        PopupMenu to;

        for (const auto& [trackId, name] : parts)
            to.addItem (firstPart + trackId, name, why.isEmpty());

        menu.addSubMenu ("Move the looped stretch to", to, why.isEmpty());

        if (why.isNotEmpty())
            menu.addItem (-1, "    " + why, false);
    }

    menu.addItem (duplicate, "Duplicate", true, false);
    menu.addItem (mute, clip->mute ? "Unmute" : "Mute");
    menu.addItem (renameIt, "Rename...", ! many);
    menu.addSeparator();

    if (clip->file.isNotEmpty())
    {
        PopupMenu gain;
        gain.addItem (gainUp, "Louder by 1 dB");
        gain.addItem (gainDown, "Quieter by 1 dB");
        gain.addItem (gainReset, "Back to 0 dB", std::abs (clip->gainDb) > 0.05);
        menu.addSubMenu ("Clip gain  (" + look::decibels (clip->gainDb) + ")", gain);
        menu.addItem (noFades, "Remove fades", clip->fadeIn > 0 || clip->fadeOut > 0 || many);
    }

    if (clip->takes.size() > 1 && ! many)
    {
        PopupMenu takes;
        addTakeItems (takes, *clip, firstTake);
        menu.addSubMenu ("Takes  (" + String (clip->takeDepth) + ")", takes);
    }

    menu.addSeparator();
    menu.addItem (loopToIt, "Loop the selection");
    menu.addItem (zoomToIt, "Zoom to the selection");
    menu.addSeparator();
    menu.addItem (remove, many ? "Delete " + String ((int) a.selected.size()) + " clips" : String ("Delete"));

    menu.showMenuAsync (PopupMenu::Options(), [this, clipId, at, from = clip->start, to = clip->end(), heard = clip->pass] (int result)
    {
        if (result == split)            a.splitClipAt (clipId, at);
        else if (result == separateIt)  { if (a.separate != nullptr) a.separate(); }
        else if (result == duplicate)   a.duplicateSelected();
        else if (result == remove)      a.deleteSelected();
        else if (result == mute)        a.toggleMuteSelected();
        else if (result == renameIt)    startRename (clipId);
        else if (result == gainUp)      a.changeGainOfSelected (1.0);
        else if (result == gainDown)    a.changeGainOfSelected (-1.0);
        else if (result == gainReset)   a.resetGainOfSelected();
        else if (result == noFades)     a.removeFadesOfSelected();
        else if (result == loopToIt)    a.setLoopToSelection();
        else if (result == zoomToIt)    a.zoomToSelection();
        else if (result > firstPart)    a.moveLoopedStretch (clipId, result - firstPart);
        else if (result > firstTake && result - firstTake != heard)
        {
            auto rowIndex = 0;

            if (a.find (clipId, &rowIndex) != nullptr)
                a.comp (a.rows()[(size_t) rowIndex].id, result - firstTake, from, to);
        }
    });
}

void Lanes::showLaneMenu (int64 at)
{
    enum { locate = 1, selectAll, fit, splitTool, snap };
    PopupMenu menu;
    menu.addItem (locate, "Move the playhead to " + a.project.barsBeats (at));
    menu.addItem (selectAll, "Select all clips");
    menu.addSeparator();
    menu.addItem (splitTool, "Split tool", true, a.splitTool);
    menu.addItem (snap, "Snap to the grid", true, a.snapOn);
    menu.addSeparator();
    menu.addItem (fit, "Zoom to fit everything");

    menu.showMenuAsync (PopupMenu::Options(), [this, at] (int result)
    {
        if (result == locate)           a.daw.locate (at);
        else if (result == selectAll)   a.selectAll();
        else if (result == fit)         a.zoomToFit();
        else if (result == splitTool || result == snap)
        {
            (result == snap ? a.snapOn : a.splitTool) ^= true;

            if (a.onChange != nullptr)
                a.onChange (Arrange::view | Arrange::status);
        }
    });
}

//==============================================================================
// WORDS ON A ROW, HANDOVERS, THE PINNED SONG MASTER
String Lanes::rowWords (const TrackRow& row) const
{
    // during a band take: a row of someone left out says why it is not being recorded
    if (a.daw.isRecording() && a.liveTakes.count (row.id) == 0 && ! row.folder)
    {
        const auto uid = textIn (row.node, ids::member);
        const auto target = a.daw.recordTarget();

        if (target.band && uid.isNotEmpty())
            for (const auto& out : target.leftOut)
                if (out.uid == uid)
                {
                    const auto why = out.why.isNotEmpty() ? out.why.substring (0, 1).toLowerCase() + out.why.substring (1) : String ("not ready");
                    return "Not being recorded: " + why + ". After Stop, choose one on the Stage.";
                }
    }

    // after it: a row with nothing of the chosen band take
    if (row.notIn.isNotEmpty())
        return "Not in " + row.notIn + (row.notInWhy.isNotEmpty() ? ": " + row.notInWhy.substring (0, 1).toLowerCase() + row.notInWhy.substring (1) : String());

    return {};
}

void Lanes::drawRowWords (Graphics& g, const TrackRow& row, Rectangle<int> clipBounds)
{
    const auto words = rowWords (row);

    if (words.isEmpty())
        return;

    const auto lane = Rectangle<int> (0, row.y - a.scrollY, getWidth(), row.laneHeight);

    if (! lane.intersects (clipBounds))
        return;

    // at the left of what is in view: dim, alone on the empty lane after the take; in orange, on a backing so it
    // reads over the clips still shown, while the take runs
    const auto font = ui::font (11.0f);
    const auto width = jmin (getWidth() - 16, GlyphArrangement::getStringWidthInt (font, words) + 16);
    const auto box = Rectangle<int> (8, lane.getCentreY() - 9, width, 18);
    const auto empty = hidesClips (row) || row.clips.empty();

    if (! empty)
    {
        g.setColour (look::lanes.withAlpha (0.85f));
        g.fillRoundedRectangle (box.toFloat(), 3.0f);
    }

    g.setColour (a.daw.isRecording() ? pt::warn : pt::text3.withAlpha (0.8f));
    g.setFont (font);
    g.drawText (words, box.reduced (8, 0), Justification::centredLeft, true);
}

void Lanes::drawHandovers (Graphics& g, const TrackRow& row, Rectangle<int> clipBounds)
{
    // where one take hands over to another in what is heard (the automatic crossfade), a small cross on the seam
    if (row.takes.size() < 2 || row.folder || hidesClips (row))
        return;

    std::vector<const ClipBox*> heard;

    for (const auto& c : row.clips)
        if (! c.mute && c.pass > 0)
            heard.push_back (&c);

    std::sort (heard.begin(), heard.end(), [] (const ClipBox* l, const ClipBox* r) { return l->start < r->start; });

    for (size_t i = 0; i + 1 < heard.size(); ++i)
    {
        const auto* left = heard[i];
        const auto* right = heard[i + 1];

        if (left->pass == right->pass || std::abs (left->end() - right->start) > (int64) (a.samplesPerPixel() * 3.0))
            continue;

        const auto x = (float) a.xOf (right->start);
        const auto y = (float) (row.y - a.scrollY + padTop + titleOf (rectOf (*right, row)) + 6);

        if (x < (float) clipBounds.getX() - 6.0f || x > (float) clipBounds.getRight() + 6.0f)
            continue;

        g.setColour (pt::bg0.withAlpha (0.7f));
        g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (Colours::white.withAlpha (0.85f));
        g.drawLine (x - 2.5f, y - 2.5f, x + 2.5f, y + 2.5f, 1.2f);
        g.drawLine (x - 2.5f, y + 2.5f, x + 2.5f, y - 2.5f, 1.2f);
    }
}

int Lanes::masterHeight()
{
    if (const auto* m = a.masterRow())
        return m->height;

    return 0;
}

void Lanes::drawMaster (Graphics& g, Rectangle<int> clipBounds)
{
    // the Song master's lane, pinned at the foot while the rows scroll above it: it holds no clips, so it is hatched
    const auto h = masterHeight();

    if (h <= 0)
        return;

    const auto lane = Rectangle<int> (0, getHeight() - h, getWidth(), h);

    if (! lane.intersects (clipBounds))
        return;

    const auto area = lane.getIntersection (clipBounds);
    g.setColour (pt::bg2);
    g.fillRect (area);
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (area);
        g.setColour (Colours::white.withAlpha (0.035f));

        for (int x = area.getX() - h - ((area.getX() - h) % 12 + 12) % 12; x < area.getRight(); x += 12)
            g.drawLine ((float) x, (float) lane.getBottom(), (float) (x + h), (float) lane.getY(), 1.0f);
    }

    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillRect (area.getX(), lane.getY() - 6, area.getWidth(), 5);
    g.setColour (pt::bg0);
    g.fillRect (area.getX(), lane.getY() - 1, area.getWidth(), 1);
}

//==============================================================================
// DROPS FROM THE BROWSER: a song file onto an audio track, an effect onto a track
bool Lanes::isInterestedInDragSource (const SourceDetails& details)
{
    const auto what = details.description.toString();
    return what.startsWith ("songfile:") || what.startsWith ("effect:");
}

void Lanes::itemDragMove (const SourceDetails& details)
{
    const auto rowIndex = a.rowAt (details.localPosition.y);
    const auto id = rowIndex >= 0 && ! a.rows()[(size_t) rowIndex].folder ? a.rows()[(size_t) rowIndex].id : -1;

    if (id != dropRow)
    {
        dropRow = id;
        repaint();
    }
}

void Lanes::itemDragExit (const SourceDetails&)
{
    dropRow = -1;
    repaint();
}

void Lanes::itemDropped (const SourceDetails& details)
{
    const auto trackId = std::exchange (dropRow, -1);
    repaint();
    const auto what = details.description.toString();

    if (trackId <= 0)
        return a.say ("Drop it on a track");

    if (a.locked())
        return;

    if (what.startsWith ("songfile:"))
    {
        a.placeFile (what.fromFirstOccurrenceOf ("songfile:", false, false), trackId, a.sampleAt (details.localPosition.x));
        return;
    }

    const auto identifier = what.fromFirstOccurrenceOf ("effect:", false, false);
    const auto track = a.project.trackWithId (trackId);

    if (textIn (track, ids::kind) != "audio")
        return a.say ("Effects go on audio tracks. A MIDI track plays through its player's plugin");

    for (const auto& choice : a.daw.effectChoices())
        if (choice.createIdentifierString() == identifier)
        {
            if (! a.daw.addEffect (trackId, choice))
                a.say ("Effects can't be changed while recording or exporting");
            else if (const auto all = a.project.effectsOf (track); a.showEffectInPanel != nullptr && ! all.isEmpty())
                a.showEffectInPanel (trackId, (int) numberIn (all.getLast(), ids::id));

            return;
        }

    a.say ("That effect is no longer installed");
}

var Lanes::describe()
{
    auto* o = new DynamicObject();
    Array<var> rows;

    for (const auto& row : a.rows())
    {
        auto* r = new DynamicObject();
        r->setProperty ("id", row.id);
        r->setProperty ("name", textIn (row.node, ids::name));
        r->setProperty ("y", row.y - a.scrollY);
        r->setProperty ("height", row.height);
        r->setProperty ("laneHeight", row.laneHeight);
        r->setProperty ("words", rowWords (row));
        r->setProperty ("clipsShown", hidesClips (row) ? 0 : (int) row.clips.size());
        r->setProperty ("recordingWash", a.daw.isRecording() && (row.armed || a.liveTakes.count (row.id) != 0));
        Array<var> clips;

        for (const auto& c : row.clips)
        {
            auto* d = new DynamicObject();
            const auto rect = rectOf (c, row);
            d->setProperty ("id", c.id);
            d->setProperty ("x", rect.getX());
            d->setProperty ("y", rect.getY());
            d->setProperty ("w", rect.getWidth());
            d->setProperty ("h", rect.getHeight());
            d->setProperty ("title", titleOf (rect));
            d->setProperty ("handles", handlesOn (rect));
            d->setProperty ("pass", c.pass);
            d->setProperty ("takes", c.takes.size());
            d->setProperty ("mute", c.mute);
            const auto gain = gainBadge (rect), takes = takesBadge (rect, c);
            d->setProperty ("gainHandle", gain.isEmpty() ? var() : var (Array<var> { gain.getX(), gain.getY(), gain.getWidth(), gain.getHeight() }));
            d->setProperty ("takesBadge", takes.isEmpty() ? var() : var (Array<var> { takes.getX(), takes.getY(), takes.getWidth(), takes.getHeight() }));
            d->setProperty ("badgeShown", ! takes.isEmpty() && ! hidesClips (row) && (a.selected.count (c.id) != 0 || hover.clipId == c.id));
            clips.add (var (d));
        }

        r->setProperty ("clips", clips);
        Array<var> subs;

        for (const auto& lane : row.subs)
        {
            auto* d = new DynamicObject();
            d->setProperty ("kind", lane.kind == SubLane::Kind::take ? "take" : lane.kind == SubLane::Kind::pan ? "pan" : "gain");
            d->setProperty ("pass", lane.pass);
            d->setProperty ("y", row.y - a.scrollY + lane.y);
            d->setProperty ("height", lane.height);
            subs.add (var (d));
        }

        r->setProperty ("subs", subs);
        rows.add (var (r));
    }

    o->setProperty ("rows", rows);
    o->setProperty ("masterHeight", masterHeight());
    o->setProperty ("height", getHeight());
    o->setProperty ("auditionTrack", a.audition().first);
    o->setProperty ("auditionPass", a.audition().second);
    o->setProperty ("help", getProperties()[ui::helpNameId].toString() + " | " + getProperties()[ui::helpTextId].toString());
    o->setProperty ("dropRow", dropRow);
    {
        const auto grid = a.gridLines();
        o->setProperty ("gridLevels", grid.beats && grid.barStep == 1 ? subdivisionLevels (a, grid.samplesPerBeat / a.samplesPerPixel()) : 0);
        o->setProperty ("gridInForce", Arrange::gridName (a.gridInForce()));
        Array<var> names;

        for (const auto choice : Arrange::gridChoices())
            names.add (Arrange::gridName (choice));

        o->setProperty ("gridChoices", names);
    }
    return var (o);
}
}
