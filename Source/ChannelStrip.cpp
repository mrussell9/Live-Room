#include "ChannelStrip.h"
#include "StageLook.h"
#include "Studio/StudioLook.h"

namespace
{
const String infinity = String::fromUTF8 ("\xe2\x88\x9e");

void writeStripGallery (const File& folder);   // (at the end of this file)

int widthOfText (const Font& font, const String& text)   { return roundToInt (std::ceil (GlyphArrangement::getStringWidth (font, text))); }

void drawChevron (Graphics& g, Point<float> centre, bool open, Colour colour)
{
    Path p;

    if (open)   p.addTriangle (centre.x - 3.0f, centre.y - 1.5f, centre.x + 3.0f, centre.y - 1.5f, centre.x, centre.y + 2.0f);
    else        p.addTriangle (centre.x - 1.5f, centre.y - 3.0f, centre.x - 1.5f, centre.y + 3.0f, centre.x + 2.0f, centre.y);

    g.setColour (colour);
    g.fillPath (p);
}
}

//==============================================================================
StringArray ChannelStrip::nameLinesFor (const String& name, int room)
{
    // one line if it fits (a single word may be drawn up to 15% narrower); else two, split at the space that suits
    // both lines best; an empty array when even that does not show it whole
    const auto font = ui::plateName();
    const auto fits = [&] (const String& line) { return widthOfText (font, line) * nameSquash <= (float) room; };

    if (fits (name))
        return { name };

    auto best = -1;
    auto bestWidth = INT_MAX;

    for (int i = name.indexOfChar (' '); i > 0; i = name.indexOfChar (i + 1, ' '))
    {
        const auto a = name.substring (0, i).trimEnd(), b = name.substring (i + 1).trimStart();

        if (fits (a) && fits (b) && jmax (widthOfText (font, a), widthOfText (font, b)) < bestWidth)
        {
            best = i;
            bestWidth = jmax (widthOfText (font, a), widthOfText (font, b));
        }
    }

    if (best < 0)
        return {};

    return { name.substring (0, best).trimEnd(), name.substring (best + 1).trimStart() };
}

ChannelStrip::PlateLine ChannelStrip::plateLine() const
{
    PlateLine line;
    const auto room = (float) nameRoomFor (getWidth(), size == Size::master);
    const auto font = ui::small();
    const auto tagRoom = tag.isEmpty() ? 0.0f : (float) (widthOfText (ui::font (10.0f, ui::Weight::bold), tag) + 8 + 3);
    const auto fits = [&] (const String& text, float left) { return text.isEmpty() || widthOfText (font, text) * 0.85f <= left; };
    const auto both = subLead.isNotEmpty() && subName.isNotEmpty() ? subLead + " · " + subName : String();

    line.tag = tag.isNotEmpty();
    line.words = subName;

    if (subLead.isEmpty())
    {
        if (! fits (subName, room - tagRoom))
            line.tag = false;   // ("standby" wins over "own": the stronger wash on the fader still marks their own)
    }
    else if (subName.isEmpty())
    {
        if (fits (subLead, room - tagRoom))   line.words = subLead;   // (the player's name; or the "own" tag alone, or nothing: the group head names them)
    }
    else if (fits (both, room - tagRoom))     { line.words = subName; line.lead = subLead; }
    else if (! fits (subName, room - tagRoom)) line.tag = false;

    line.cut = ! fits (line.words.isEmpty() || line.lead.isEmpty() ? line.words : both, room - (line.tag ? tagRoom : 0.0f));
    return line;
}

String ChannelStrip::plateLineText() const
{
    const auto line = plateLine();
    auto text = line.lead.isNotEmpty() ? line.lead + " · " + line.words : line.words;

    if (line.tag)
        text = (text + " " + tag).trim();

    return text;
}

bool ChannelStrip::nameIsCut() const
{
    if (plateArea.isEmpty() || size == Size::row || size == Size::panel)
        return false;

    const auto lines = nameLinesFor (name, nameRoomFor (getWidth(), size == Size::master));
    return lines.isEmpty() || lines.size() > nameLines;
}

//==============================================================================
// the rows above the fader (Design/04 1.4): the state note, the pan, the button row
namespace
{
Font noteFont()      { return ui::font (11.0f, ui::Weight::bold); }   // 12 pt semibold: two lines of the state note
Font panFont()       { return ui::numbers (10.0f); }                   // 11 pt regular: the pan's read-out (a weight apart from the note)
Font captionFont()   { return ui::font (9.5f); }                       // 10.5 pt: the one "Pan" caption
const String panCaptionText = "Pan";
const String panOffText = "off";
}

String ChannelStrip::panText (float value)   { return studio::look::panText (value, true); }

bool ChannelStrip::parsePan (const String& typed, float& value)
{
    // C, Centre (or Center), 0; L30, L 30, R30, R 30; L or R alone (the end); a plain number, -100 (left) to 100 (right)
    auto text = typed.trim().toLowerCase().removeCharacters (" ");

    if (text == "c" || text == "centre" || text == "center")
    {
        value = 0.0f;
        return true;
    }

    const auto isNumber = [] (const String& t)
    {
        return t.isNotEmpty() && t.containsOnly ("0123456789.") && t.containsAnyOf ("0123456789") && t.indexOfChar ('.') == t.lastIndexOfChar ('.');
    };

    if (text.startsWithChar ('l') || text.startsWithChar ('r'))
    {
        const auto side = text.startsWithChar ('l') ? -1.0f : 1.0f;
        const auto rest = text.substring (1);

        if (rest.isEmpty())   { value = side; return true; }
        if (! isNumber (rest)) return false;

        value = side * jlimit (0.0f, 1.0f, rest.getFloatValue() / 100.0f);
        return true;
    }

    auto sign = 1.0f;

    if (text.startsWithChar ('-') || text.startsWithChar ('+'))
    {
        sign = text.startsWithChar ('-') ? -1.0f : 1.0f;
        text = text.substring (1);
    }

    if (! isNumber (text))
        return false;

    value = jlimit (-1.0f, 1.0f, sign * text.getFloatValue() / 100.0f);
    return true;
}

StringArray ChannelStrip::noteShown() const
{
    if (note.lines.isEmpty())
        return {};

    // the long form only on a strip 80 px wide or more, and with 3 px clear each side; else the short form, if there is one
    // (the advocate's pass of 2026-12-08: "Muted for all" squeezed against the edge of a 64 px strip)
    const auto room = (float) nameRoomFor (getWidth(), size == Size::master);
    const auto fits = [room] (const StringArray& lines)
    {
        for (const auto& line : lines)
            if ((float) widthOfText (noteFont(), line) * nameSquash > room - 6.0f)
                return false;

        return true;
    };

    return note.shortLines.isEmpty() || (getWidth() >= 80 && fits (note.lines)) ? note.lines : note.shortLines;
}

bool ChannelStrip::noteIsCut() const
{
    const auto room = (float) nameRoomFor (getWidth(), size == Size::master);

    for (const auto& line : noteShown())
        if ((float) widthOfText (noteFont(), line) * nameSquash > room)
            return true;

    return false;
}

String ChannelStrip::panShown() const
{
    return ! hasPan ? String() : panOff ? panOffText : panDoubled ? String (panDoubledText) : panText (pan);
}

bool ChannelStrip::panIsCut() const
{
    if (! hasPan)
        return false;

    const auto room = nameRoomFor (getWidth(), size == Size::master);
    const auto need = widthOfText (panFont(), panShown()) + (panCaption ? 3 + widthOfText (captionFont(), panCaptionText) + 4 : 0);
    return need > room;
}

Rectangle<int> ChannelStrip::letterBounds (int letter) const
{
    for (const auto& part : parts)
        if (part.what == Part::letter && part.a == letter)
            return part.area;

    return {};
}

//==============================================================================
ChannelStrip::ChannelStrip()
{
    setWantsKeyboardFocus (false);
    setRepaintsOnMouseActivity (false);

    // (a test copy only: LIVEROOM_STRIP_GALLERY=<folder> draws the Studio's forms of the strip once, off screen, as
    // pictures and a report for Tests/strip_forms.py. Unset in the installed app: nothing happens)
    static bool galleryAsked = false;

    if (! std::exchange (galleryAsked, true))
        if (const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_STRIP_GALLERY", {}); folder.isNotEmpty())
            MessageManager::callAsync ([folder] { writeStripGallery (File (folder)); });
}

String ChannelStrip::decibels (float db, bool unit)
{
    if (db <= lowestDb + 0.01f)
        return "-" + infinity + (unit ? " dB" : "");

    const auto rounded = std::round (db * 10.0f) / 10.0f;
    const auto zero = approximatelyEqual (rounded, 0.0f);
    return (rounded > 0.0f && ! zero ? "+" : "") + String (zero ? 0.0f : rounded, 1) + (unit ? " dB" : "");   // (a typed value always carries its sign)
}

bool ChannelStrip::parseDecibels (const String& typed, float& db)
{
    const auto text = typed.trim().toLowerCase();

    if (text.startsWith ("off") || text.contains ("inf") || text.contains (infinity))
    {
        db = lowestDb;
        return true;
    }

    const auto number = text.replaceCharacter (',', '.').retainCharacters ("+-0123456789.");

    if (! number.containsAnyOf ("0123456789"))
        return false;

    db = jlimit (lowestDb, highestDb, number.getFloatValue());
    return true;
}

String ChannelStrip::scaleText (int db, bool withSign)
{
    if (db <= (int) lowestDb)
        return (withSign ? "-" : "") + infinity;

    return (withSign && db > 0 ? "+" : withSign && db < 0 ? "-" : "") + String (std::abs (db));
}

Rectangle<int> ChannelStrip::letterBounds (const String& letter) const
{
    for (const auto& part : parts)
        if (part.what == Part::letter && isPositiveAndBelow (part.a, letters.size()) && letters.getReference (part.a).letter == letter)
            return part.area;

    return {};
}

Rectangle<int> ChannelStrip::washArea() const
{
    // the tint of whose mix it is: from the top of the strip (below any sections) down to the plate, so the space
    // above the fader reads as the fader's headroom, not a gap
    if (wash.isTransparent() || size == Size::master || size == Size::panel || size == Size::row || levelsArea.isEmpty())
        return {};

    return bodyArea.withTop (bodyArea.getY() + (sections.empty() ? 0 : sectionsEnd)).withBottom (plateArea.getY());
}

Colour ChannelStrip::ground() const
{
    if (ptLook)
        return selected ? pt::bg4 : pt::bg3;

    auto colour = size == Size::master || selected ? ui::bg3 : ui::bg2;

    if (size == Size::master && ! wash.isTransparent())
        colour = colour.interpolatedWith (wash.withAlpha (1.0f), 0.14f);

    return colour;
}

//==============================================================================
void ChannelStrip::drawFaderCap (Graphics& g, Rectangle<float> cap, bool vertical, bool active, bool enabled)
{
    g.setColour (Colour (0xff0a0a0a));
    g.fillRoundedRectangle (cap.expanded (1.0f), ui::corner);
    const auto top = ! enabled ? ui::bg5 : active ? Colour (0xfff0f0f0) : Colour (0xffdcdcdc), bottom = ! enabled ? ui::bg5 : active ? Colour (0xffb8b8b8) : Colour (0xffa4a4a4);
    g.setGradientFill (vertical ? ColourGradient (top, 0.0f, cap.getY(), bottom, 0.0f, cap.getBottom(), false)
                                : ColourGradient (top, cap.getX(), 0.0f, bottom, cap.getRight(), 0.0f, false));
    g.fillRoundedRectangle (cap, ui::corner - 1.0f);
    g.setColour (ui::bg1);
    g.fillRect (vertical ? cap.withSizeKeepingCentre (cap.getWidth() - 4.0f, 1.0f) : cap.withSizeKeepingCentre (1.0f, cap.getHeight() - 4.0f));
}

void ChannelStrip::drawThinMeter (Graphics& g, Rectangle<float> area, float left, float right, float peak, bool clipped, bool vertical, float bar)
{
    // the clip light at the end the level rises towards, 4 px and 2 px clear of the bars; then two bars, 1 px apart
    const auto across = bar * 2.0f + 1.0f;
    auto bars = vertical ? area.withSizeKeepingCentre (across, area.getHeight()) : area.withSizeKeepingCentre (area.getWidth(), across);
    const auto light = vertical ? bars.removeFromTop (4.0f) : bars.removeFromRight (4.0f);

    if (vertical) bars.removeFromTop (2.0f);
    else          bars.removeFromRight (2.0f);

    g.setColour (clipped ? ui::rec : ui::bg4);
    g.fillRect (light);

    const auto first = vertical ? bars.withWidth (bar) : bars.withHeight (bar);
    const auto second = vertical ? bars.withLeft (bars.getRight() - bar) : bars.withTop (bars.getBottom() - bar);
    ui::drawMeter (g, first, left, vertical, peak);
    ui::drawMeter (g, second, right, vertical, peak);
}

void ChannelStrip::drawLetter (Graphics& g, Rectangle<int> box, const Letter& l, bool over)
{
    const auto area = box.toFloat().reduced (0.5f);
    const auto brightLit = l.lit.getPerceivedBrightness() > 0.62f;   // (yellow and green take dark letters, blue and red white ones)

    g.setColour (! l.enabled && l.state == Letter::off ? ui::bg3
                 : l.state == Letter::on ? (over && l.enabled ? l.lit.brighter (0.12f) : l.lit)
                 : l.state == Letter::implied ? l.dim
                 : over ? ui::bg5 : ui::bg4);
    g.fillRoundedRectangle (area, ui::corner);
    g.setColour (ui::lineCtl);
    g.drawRoundedRectangle (area, ui::corner, 1.0f);
    g.setColour (l.state == Letter::on ? (brightLit ? ui::textOnLit : Colours::white)
                 : l.state == Letter::implied ? l.lit.brighter (0.7f)
                 : ! l.enabled ? ui::textOff : over ? ui::text1 : ui::text2);
    g.setFont (ui::font (box.getWidth() < 18 ? 10.0f : 11.0f, ui::Weight::bold));
    g.drawText (l.letter, box, Justification::centred, false);
}

void ChannelStrip::drawTag (Graphics& g, Rectangle<int> area, const String& tag, Colour colour)
{
    const auto font = ui::font (10.0f, ui::Weight::bold);
    const auto width = widthOfText (font, tag) + 8;
    const auto box = area.removeFromRight (width).withSizeKeepingCentre (width, 14);
    g.setColour (colour);
    g.fillRoundedRectangle (box.toFloat(), ui::corner);
    g.setColour (ui::textOnLit);
    g.setFont (font);
    g.drawText (tag, box, Justification::centred, false);
}

void ChannelStrip::drawSlot (Graphics& g, Rectangle<int> box, const Row& row, bool narrow, bool over)
{
    if (pt::painting())   // (the Studio's Song mixer in the Stage's look: a dark field, a 4 px corner, white words)
    {
        g.setColour (row.empty ? pt::bg2 : ! row.enabled ? pt::bg3 : over ? pt::bg5 : pt::bg4);
        g.fillRoundedRectangle (box.toFloat(), 4.0f);
        auto inner = box.reduced (narrow ? 3 : 6, 0);

        if (! row.colour.isTransparent() && ! row.empty)
        {
            g.setColour (row.colour);
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) inner.getX() + 3.0f, (float) box.getCentreY() }));
            inner.removeFromLeft (narrow ? 8 : 10);
        }

        if (row.menu && ! narrow)
        {
            pt::drawIcon (g, pt::Icon::chevronRight, inner.removeFromRight (10).toFloat().withSizeKeepingCentre (10.0f, 10.0f), pt::text3, 2.0f);
            inner.removeFromRight (2);
        }

        g.setColour (row.empty || ! row.enabled ? pt::textOff : pt::text1);
        g.setFont (ui::small());
        g.drawText (row.text, inner, Justification::centredLeft, true);
        return;
    }

    g.setColour (row.empty ? ui::bg1 : ! row.enabled ? ui::bg3 : over ? ui::bg5 : ui::bg4);
    g.fillRoundedRectangle (box.toFloat(), ui::corner);
    auto inner = box.reduced (narrow ? 2 : 4, 0);

    if (! row.colour.isTransparent() && ! row.empty)   // its light: on, loading, or in trouble
    {
        g.setColour (row.colour);
        g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ (float) inner.getX() + 2.5f, (float) box.getCentreY() }));
        inner.removeFromLeft (narrow ? 7 : 8);
    }

    if (row.menu && ! narrow)
    {
        drawChevron (g, { (float) inner.getRight() - 3.0f, (float) box.getCentreY() }, true, ui::text3);
        inner.removeFromRight (9);
    }

    g.setColour (row.empty || ! row.enabled ? ui::textOff : ui::text1);
    g.setFont (ui::small());
    g.drawText (row.text, inner, Justification::centredLeft, true);
}

void ChannelStrip::drawSend (Graphics& g, Rectangle<int> box, const Row& row, bool narrow, bool over, bool dragging)
{
    // the level is the bar itself: lighter up to where it stands, the well beyond
    const auto at = positionOf (row.value);
    g.setColour (ui::bg1);
    g.fillRoundedRectangle (box.toFloat(), ui::corner);
    g.setColour (row.current ? ui::selRow.brighter (0.25f) : over ? ui::bg5.brighter (0.08f) : ui::bg5);
    const auto barWidth = roundToInt ((float) box.getWidth() * at);
    g.fillRect (box.withWidth (barWidth));
    g.setColour (ui::text3);
    g.fillRect (box.getX() + roundToInt ((float) box.getWidth() * positionOf (0.0f)), box.getBottom() - 2, 1, 2);   // where 0 dB is

    if (row.edge && barWidth > 0)   // (the Song mixer: the bar ends in a bright edge, brighter when pointed at; dragged, the row is outlined)
    {
        // where the edge stands behind the number, it is drawn above and below the digits only, so the number stays clean
        const auto edgeX = box.getX() + jmax (0, barWidth - 1);
        const auto digits = ui::numbers (narrow ? 10.0f : 11.0f);
        const auto shown = row.value <= lowestDb + 0.01f ? String ("off") : String (row.value, 1);
        const auto numberLeft = box.getRight() - (narrow ? 2 : 4) - widthOfText (digits, shown) - 2;
        auto edge = Rectangle<int> (edgeX, box.getY(), 1, box.getHeight());
        g.setColour (dragging || over ? ui::text1 : ui::text2);

        if (edgeX >= numberLeft - 1)
        {
            g.fillRect (edge.removeFromTop (4));
            g.fillRect (edge.removeFromBottom (4));
        }
        else
        {
            g.fillRect (edge);
        }
    }

    if (row.edge && dragging)
    {
        g.setColour (ui::sel);
        g.drawRoundedRectangle (box.toFloat().reduced (0.5f), ui::corner, 1.0f);
    }

    auto inner = box;

    if (! row.colour.isTransparent())   // whose mix it goes to
    {
        g.setColour (row.colour);
        g.fillRect (inner.removeFromLeft (3));
    }

    inner = inner.reduced (narrow ? 2 : 4, 0);
    const auto off = row.value <= lowestDb + 0.01f;
    const auto rounded = roundToInt (row.value);
    String number = off ? String ("off") : std::abs (row.value - (float) rounded) < 0.05f ? String (rounded) : String (row.value, 1);

    if (row.edge && dragging && ! off)   // (while dragged: the exact value)
        number = String (row.value, 1);

    if (row.label.isNotEmpty() && ! off)   // (in a panel there is room for the unit, as on a strip)
        number << " dB";
    g.setFont (ui::numbers (narrow ? 10.0f : 11.0f));
    g.setColour (! row.enabled ? ui::textOff : row.edge && dragging ? ui::text1 : ui::text2);
    const auto numberWidth = widthOfText (g.getCurrentFont(), number) + 2;
    g.drawText (number, inner.removeFromRight (jmin (inner.getWidth(), numberWidth)), Justification::centredRight, false);

    if (narrow)
        return;

    if (row.tag.isNotEmpty() && inner.getWidth() > 70)
    {
        inner.removeFromRight (4);
        drawTag (g, inner.removeFromRight (widthOfText (ui::font (10.0f, ui::Weight::bold), row.tag) + 8), row.tag, row.colour.isTransparent() ? ui::lit : row.colour);
    }

    g.setFont (ui::small());
    g.setColour (row.enabled ? ui::text1 : ui::textOff);
    g.drawText (row.text, inner.withTrimmedRight (2), Justification::centredLeft, true);
}

//==============================================================================
bool ChannelStrip::stillThere (const Part& part) const
{
    const auto sectionThere = isPositiveAndBelow (part.a, (int) sections.size());

    switch (part.what)
    {
        case Part::sectionTitle:   return sectionThere;
        case Part::row:            return sectionThere && sections[(size_t) part.a].open && isPositiveAndBelow (part.b, sections[(size_t) part.a].rows.size());
        case Part::letter:         return isPositiveAndBelow (part.a, letters.size());
        case Part::faderPart:      return hasFader;
        case Part::meterPart:
        case Part::clipPart:
        case Part::peakPart:       return hasMeter;
        case Part::valuePart:      return hasFader;
        case Part::nothing:
        case Part::platePart:      return true;
        case Part::livePart:       return live != Live::none;
        case Part::linkPart:       return subLink;
        case Part::notePart:       return controlRows && ! note.lines.isEmpty();
        case Part::panPart:
        case Part::panReadPart:
        case Part::panCaptionPart: return controlRows && hasPan;
        case Part::lightPart:      return controlRows && light.isNotEmpty();
        case Part::folderPart:     return size == Size::folder;
    }

    return false;
}

void ChannelStrip::contentChanged()
{
    // The owner may have taken rows away (a player removed from a phone) while one of them was being dragged,
    // typed into or pointed at: what pointed at them is dropped, so nothing indexes past the end.
    if (editor != nullptr && ! stillThere (typing))
        endTyping (false);

    if (! stillThere (pressed))
    {
        pressed = {};
        dragging = moved = false;
    }

    if (! stillThere (over))
        over = {};

    layout();
    repaint();
}

void ChannelStrip::layoutRow()
{
    // one line: the live light, the name, the letters, the fader, the number, the meter and its clip light
    auto area = getLocalBounds();
    bodyArea = plateArea = levelsArea = area;
    faderArea = meterArea = clipArea = valueArea = peakArea = liveArea = {};
    area = area.reduced (8, 0);
    const auto cy = area.getCentreY();

    liveArea = Rectangle<int> (area.getX(), cy - 4, 8, 8);
    area.removeFromLeft (14);

    if (live != Live::none)
        parts.push_back ({ Part::livePart, -1, -1, liveArea.expanded (4, 6) });

    if (hasMeter)
    {
        clipArea = area.removeFromRight (4).withSizeKeepingCentre (4, 8);
        area.removeFromRight (2);
        meterArea = area.removeFromRight (hasFader ? 56 : 44).withSizeKeepingCentre (hasFader ? 56 : 44, 6);
        area.removeFromRight (8);
        parts.push_back ({ Part::clipPart, -1, -1, clipArea.expanded (3, 6) });
        parts.push_back ({ Part::meterPart, -1, -1, meterArea.expanded (0, 6) });
    }

    if (hasFader)
    {
        valueArea = area.removeFromRight (44).withSizeKeepingCentre (44, ui::smallHeight);
        area.removeFromRight (6);
        // (the name keeps at least 60 px beside its letters; the fader takes the rest, up to 84)
        const auto faderWidth = jlimit (40, 84, area.getWidth() - letters.size() * (ui::smallHeight + 2) - 4 - 60);
        faderArea = area.removeFromRight (faderWidth).withSizeKeepingCentre (faderWidth, 14);
        area.removeFromRight (6);
        parts.push_back ({ Part::valuePart, -1, -1, valueArea });
        parts.push_back ({ Part::faderPart, -1, -1, faderArea.expanded (2, 4) });
    }

    // the letters, right to left so the last is nearest the fader
    for (int i = letters.size(); --i >= 0;)
    {
        parts.push_back ({ Part::letter, i, -1, area.removeFromRight (ui::smallHeight).withSizeKeepingCentre (ui::smallHeight, ui::smallHeight) });
        area.removeFromRight (2);
    }

    area.removeFromRight (4);
    plateArea = area;
    parts.push_back ({ Part::platePart, -1, -1, area });
}

void ChannelStrip::layout()
{
    parts.clear();

    if (size == Size::row)
        return layoutRow();

    if (card && (size == Size::strip || size == Size::master))
        return layoutCard();

    const auto panel = size == Size::panel, narrow = compact();
    auto area = getLocalBounds().withTrimmedRight (1);   // (the last pixel is the line between strips)
    bodyArea = area;
    plateArea = panel ? area.removeFromTop (hasPlate ? 44 : 0) : area.removeFromBottom (plateHeightFor (jlimit (1, 2, nameLines)));
    levelsArea = faderArea = meterArea = clipArea = valueArea = peakArea = arrowArea = {};
    const auto folder = size == Size::folder;

    if (folder)   // the folder's arrow and the word "Folder", along its top (06 2.2 row 1, 2.5)
    {
        arrowArea = area.removeFromTop (18);
        parts.push_back ({ Part::folderPart, -1, -1, arrowArea });
    }

    // the sections, from the top
    const auto pad = panel ? 8 : 2;
    auto y = area.getY();

    for (int i = 0; i < (int) sections.size(); ++i)
    {
        const auto& section = sections[(size_t) i];
        y += panel ? 4 : 1;

        if (section.title.isNotEmpty())
        {
            const auto height = panel ? 20 : 12;
            parts.push_back ({ Part::sectionTitle, i, -1, { area.getX(), y, area.getWidth(), height } });
            y += height + 1;
        }

        if (section.open)
            for (int j = 0; j < section.rows.size(); ++j)
            {
                const auto kind = section.rows.getReference (j).kind;
                const auto height = kind == Row::Kind::pan ? 12 : kind == Row::Kind::text && ! panel ? 14 : sectionRowHeight();
                parts.push_back ({ Part::row, i, j, { area.getX() + pad, y, area.getWidth() - pad * 2, height } });
                y += height + (panel ? 2 : 1);
            }

        y += panel ? 5 : 2;
        parts.push_back ({ Part::nothing, i, -2, { area.getX(), y - 1, area.getWidth(), 1 } });   // the line under the section
    }

    sectionsEnd = y - (panel ? 0 : area.getY());
    area.setTop (jmin (jmax (y, (folder ? bodyArea.getY() : area.getY()) + reservedTop), area.getBottom()));   // (a folder's arrow row counts)

    if (! panel)
    {
        // from the bottom: the numbers, the fader and meter, the letter buttons; what is spare stays empty above them. With
        // the rows above the fader (the Mixes tab) the fader takes all the height they leave: no empty band above the notes
        // (Design/04 1.4, the advocate's pass of 2026-12-08); elsewhere it is never longer than 500
        auto read = area.removeFromBottom (20 + (readoutCaptions ? readoutCaptionHeight : 0)).withTrimmedBottom (2).reduced (2, 0);

        if (readoutCaptions)
            read.removeFromTop (readoutCaptionHeight);   // (the captions are drawn over the two fields, in the room left above them)

        // (a folder strip keeps the same room as a track strip beside it, its pan rows included though it has none, so
        // its M and S and its meter stand in line with theirs)
        const auto likeTrack = controlRows || folder;
        const auto longest = likeTrack ? area.getHeight() : 500;
        levelsArea = area.removeFromBottom (jlimit (jmin (80, area.getHeight()), jmax (jmin (80, area.getHeight()), longest), area.getHeight() - (likeTrack ? controlsHeightNow() : 26)));
        auto buttons = area.removeFromBottom (jmin (likeTrack ? buttonRowHeight : 26, area.getHeight()));
        noteArea = panReadArea = panBarArea = lightArea = captionArea = {};
        buttonArea = buttons;

        if (controlRows)
        {
            // directly above the fader, from the bottom up: the button row, 4 px, the pan bar, its read-out, the state note
            // (whatever the strip's height: the headroom above them gives way first, then the fader)
            const auto x0 = area.getX(), w = area.getWidth(), bottom = buttons.getY();
            const auto barRow = Rectangle<int> (x0, bottom - panGap - panBarHeight, w, panBarHeight);
            const auto readRow = barRow.translated (0, -panReadHeight);
            noteArea = Rectangle<int> (x0, readRow.getY() - noteHeight, w, noteRow ? noteHeight : 0);
            const auto room = nameRoomFor (getWidth(), size == Size::master);
            const auto inner = readRow.withSizeKeepingCentre (room, panReadHeight).withX (x0 + (w - room) / 2);

            if (! note.lines.isEmpty() && noteRow)
                parts.push_back ({ Part::notePart, -1, -1, noteArea.withTrimmedBottom (2) });

            if (hasPan)
            {
                // the bar: the strip's width less 5 px each side, at most 100 px, centred; it answers on its whole row and 4 px beyond each end
                const auto barWidth = jmin (100, getWidth() - 1 - 10);
                panBarArea = barRow.withSizeKeepingCentre (barWidth, panBarHeight);
                panReadArea = inner;

                if (panCaption)
                {
                    captionArea = inner.withWidth (3 + widthOfText (captionFont(), panCaptionText) + 2);
                    panReadArea = inner.withTrimmedLeft (captionArea.getWidth() + 2);
                    parts.push_back ({ Part::panCaptionPart, -1, -1, captionArea });
                }

                parts.push_back ({ Part::panReadPart, -1, -1, panReadArea });
                parts.push_back ({ Part::panPart, -1, -1, panBarArea.expanded (4, 0) });
            }

            if (light.isNotEmpty())
            {
                lightArea = buttons.withSizeKeepingCentre (26, 14);
                parts.push_back ({ Part::lightPart, -1, -1, lightArea });
            }
        }

        const auto side = narrow ? 16 : ui::smallHeight;
        auto x = buttons.getCentreX() - (letters.size() * side + (letters.size() - 1) * 2) / 2;

        for (int i = 0; i < letters.size(); ++i)
        {
            parts.push_back ({ Part::letter, i, -1, { x, buttons.getCentreY() - side / 2, side, side } });
            x += side + 2;
        }

        // across: the fader's scale, the fader, the meter, the meter's scale
        const auto scaleWidth = narrow ? 6 : 18, faderWidth = 22, meterWidth = size == Size::master ? 14 : 8;
        const auto total = scaleWidth + 2 + faderWidth + 2 + meterWidth + 2 + scaleWidth;
        const auto left = levelsArea.getX() + (levelsArea.getWidth() - total) / 2;
        const auto top = levelsArea.getY() + 10, height = jmax (10, levelsArea.getHeight() - 17);
        faderArea = { left + scaleWidth + 2, top, faderWidth, height };
        meterArea = { faderArea.getRight() + 2, top, meterWidth, height };
        clipArea = { meterArea.getX(), top - 6, meterWidth, 4 };

        if (folder)   // no fader and no scales: the thin meter in the middle, its clip light on top as on every strip
        {
            faderArea = {};
            meterArea = { levelsArea.getCentreX() - 3, top, 7, height };
            clipArea = { meterArea.getX(), top - 6, 7, 4 };
        }

        if (hasMeter)
        {
            parts.push_back ({ Part::clipPart, -1, -1, clipArea.expanded (4, 3) });
            parts.push_back ({ Part::meterPart, -1, -1, meterArea.withRight (levelsArea.getRight()) });
        }

        if (hasFader && ! folder)
            parts.push_back ({ Part::faderPart, -1, -1, faderArea.expanded (2, 8).withLeft (levelsArea.getX()) });

        if (narrow || ! hasMeter)   valueArea = read;
        else                        { peakArea = read.removeFromRight (30); valueArea = read.withTrimmedRight (1); }

        if (folder)                 valueArea = peakArea = {};   // (a folder has no level of its own; its meter has no numbers)

        if (hasFader && ! folder)   parts.push_back ({ Part::valuePart, -1, -1, valueArea });
        else                        valueArea = {};

        if (hasMeter && ! peakArea.isEmpty())
            parts.push_back ({ Part::peakPart, -1, -1, peakArea });
    }

    // the plate's second line, when it is a link: as wide as its words (so the rest of the plate still selects)
    if (subLink && ! panel && plateArea.getHeight() > 30)
    {
        const auto inset = size == Size::master ? 5 : narrow ? 3 : 5;
        const auto words = jmin (widthOfText (ptLook ? pt::caption() : ui::small(), subName) + 2, plateArea.getWidth() - inset * 2);
        const auto left = ptLook ? plateArea.getCentreX() - words / 2 - 4 : plateArea.getX() + inset;   // (ptLook: centred, as drawn)
        parts.push_back ({ Part::linkPart, -1, -1, { left, plateArea.getBottom() - 4 - 15, words + (ptLook ? 8 : 0), 15 } });
    }

    parts.push_back ({ Part::platePart, -1, -1, plateArea });
}

void ChannelStrip::layoutCard()
{
    // (see `card` in ChannelStrip.h)
    const auto w = getWidth(), h = getHeight();
    bodyArea = getLocalBounds();
    plateArea = { 0, 0, w, 52 };
    chainArea = { 8, 58, w - 16, 34 };
    noteArea = captionArea = lightArea = buttonArea = arrowArea = peakArea = {};
    sectionsEnd = chainArea.getBottom();

    // THE CHAIN: the source's word, the effects' blocks and "+", the sends' knobs, the output's icon; what is spare
    // between them is the wires'
    struct Item { Part part; int width; int group; };
    std::vector<Item> items;
    const auto wordFont = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);

    for (int i = 0; i < (int) sections.size(); ++i)
    {
        const auto& section = sections[(size_t) i];

        if (section.role == Section::Role::source)
        {
            items.push_back ({ { Part::nothing, i, -3, {} }, widthOfText (wordFont, section.title.toUpperCase()) + 2, 0 });
            continue;
        }

        for (int j = 0; j < section.rows.size(); ++j)
        {
            const auto& row = section.rows.getReference (j);

            if (section.role == Section::Role::sends && row.kind != Row::Kind::send)
                continue;   // (the card adds a send from its output's menu, which offers the same)

            const auto width = section.role == Section::Role::effects ? (row.empty && ! row.text.startsWith ("+") ? 0 : row.text.contains ("more") ? 36 : 28)
                             : section.role == Section::Role::sends ? 26 : 24;

            if (width > 0)
                items.push_back ({ { Part::row, i, j, {} }, width, section.role == Section::Role::effects ? 1 : section.role == Section::Role::sends ? 2 : 3 });
        }
    }

    const auto room = chainArea.getWidth() - 16;
    auto groups = 0, lastGroup = -1, fixed = 0;

    for (const auto& item : items)
    {
        if (item.group != lastGroup)   { ++groups; lastGroup = item.group; }
        fixed += item.width + 3;
    }

    if (fixed + (groups - 1) * 10 > room && ! items.empty() && items.front().group == 0)   // short of room: the source's word goes first
    {
        fixed -= items.front().width + 3;
        items.erase (items.begin());
        --groups;
    }

    const auto gap = groups > 1 ? jmax (6, (room - fixed) / (groups - 1)) : 0;
    auto x = chainArea.getX() + 8;
    lastGroup = items.empty() ? -1 : items.front().group;

    for (auto& item : items)
    {
        if (item.group != lastGroup)   { x += gap; lastGroup = item.group; }
        const auto height = item.group == 0 ? chainArea.getHeight() : item.group == 1 ? 24 : 24;
        item.part.area = Rectangle<int> (x, chainArea.getCentreY() - height / 2, item.width, height);

        if (item.group == 0)   sourceWordArea = item.part.area;
        else                   parts.push_back (item.part);

        x += item.width + 3;
    }

    // THE BODY: at the left the fader's scale, the fader and the meter; at the right the pan knob and its read-out, the
    // letters, and the level at the foot
    const auto top = chainArea.getBottom() + 12, bottom = h - 10;
    const auto columnWidth = jlimit (44, 64, w / 3);
    const auto column = Rectangle<int> (w - 10 - columnWidth, top, columnWidth, bottom - top);
    levelsArea = Rectangle<int> (10, top, column.getX() - 16, bottom - top);

    if (hasPan)
    {
        const auto knob = jmin (42, columnWidth);
        panBarArea = Rectangle<int> (column.getCentreX() - knob / 2, top, knob, knob);
        panReadArea = Rectangle<int> (column.getX(), panBarArea.getBottom() + 2, columnWidth, 16);
        parts.push_back ({ Part::panReadPart, -1, -1, panReadArea });
        parts.push_back ({ Part::panPart, -1, -1, panBarArea });
    }
    else
    {
        panBarArea = panReadArea = {};
    }

    valueArea = hasFader ? Rectangle<int> (column.getX() - 6, bottom - 26, columnWidth + 6, 26) : Rectangle<int>();
    auto y = (hasPan ? panReadArea.getBottom() : top) + 10;
    const auto letterHeight = jmin (28, jmax (18, (valueArea.getY() - 8 - y - 6) / jmax (1, letters.size())));

    for (int i = 0; i < letters.size(); ++i)
    {
        parts.push_back ({ Part::letter, i, -1, Rectangle<int> (column.getCentreX() - 17, y, 34, letterHeight - 4) });
        y += letterHeight + 2;
    }

    const auto scaleWidth = 26, faderWidth = 24, meterWidth = size == Size::master ? 14 : 12;
    const auto left = levelsArea.getX() + jmax (0, (levelsArea.getWidth() - (scaleWidth + 6 + faderWidth + 4 + meterWidth)) / 2);
    const auto fTop = top + 10, fHeight = jmax (20, bottom - 10 - fTop);
    faderArea = { left + scaleWidth + 6, fTop, faderWidth, fHeight };
    meterArea = { faderArea.getRight() + 4, fTop, meterWidth, fHeight };
    clipArea = { meterArea.getX(), fTop - 7, meterWidth, 4 };

    if (hasMeter)
    {
        parts.push_back ({ Part::clipPart, -1, -1, clipArea.expanded (4, 3) });
        parts.push_back ({ Part::meterPart, -1, -1, meterArea.expanded (3, 0) });
    }

    if (hasFader)
    {
        parts.push_back ({ Part::faderPart, -1, -1, faderArea.expanded (2, 8).withLeft (levelsArea.getX()) });
        parts.push_back ({ Part::valuePart, -1, -1, valueArea });
    }

    parts.push_back ({ Part::platePart, -1, -1, plateArea });
}

void ChannelStrip::paintCard (Graphics& g)
{
    const ScopedValueSetter<bool> inPtLook (pt::painting(), true);
    const auto box = getLocalBounds().toFloat().reduced (0.5f);
    const auto faded = quiet || standby;
    g.setColour (selected ? pt::bg4.interpolatedWith (pt::bg3, 0.5f) : pt::bg3);
    g.fillRoundedRectangle (box, pt::cornerCard);

    if (! wash.isTransparent())
    {
        g.setColour (wash);
        g.fillRoundedRectangle (box, pt::cornerCard);
    }

    {
        // the identity colour along the top, inside the corners
        Path line;
        line.addRoundedRectangle (box.getX(), box.getY(), box.getWidth(), 6.0f, pt::cornerCard, pt::cornerCard, true, true, false, false);
        g.saveState();
        g.reduceClipRegion (box.withHeight (2.5f).toNearestInt());
        g.setColour (identity.withMultipliedAlpha (faded ? 0.5f : 1.0f));
        g.fillPath (line);
        g.restoreState();
    }

    if (selected)
    {
        g.setColour (pt::text1);
        g.drawRoundedRectangle (box.reduced (0.75f), pt::cornerCard, 1.5f);
    }

    // the head: icon, NAME, player
    const auto circle = Rectangle<float> (12.0f, 12.0f, 32.0f, 32.0f);
    g.setColour (pt::bg1);
    g.fillEllipse (circle);

    if (icon)
        pt::drawIcon (g, *icon, circle.reduced (8.0f), identity.withMultipliedAlpha (faded ? 0.5f : 1.0f), 1.7f);

    auto words = Rectangle<int> (52, 11, getWidth() - 60, 34);
    g.setColour (faded ? pt::text3 : pt::text1);
    g.setFont (pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
    g.drawFittedText (name.toUpperCase(), words.removeFromTop (18), Justification::centredLeft, 1, nameSquash);
    g.setColour (pt::text3);
    g.setFont (pt::font (13.0f));
    g.drawText (subName, words, Justification::centredLeft, true);

    // the chain
    g.setColour (pt::bg2);
    g.fillRoundedRectangle (chainArea.toFloat(), pt::cornerControl);
    const auto cy = (float) chainArea.getCentreY();
    const auto wordFont = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);
    std::vector<Rectangle<int>> drawn;

    if (! sourceWordArea.isEmpty())
        for (const auto& section : sections)
            if (section.role == Section::Role::source)
            {
                pt::drawLabel (g, section.title, sourceWordArea, faded ? pt::textOff : pt::text3, Justification::centredLeft, wordFont);
                drawn.push_back (sourceWordArea.withWidth (widthOfText (wordFont, section.title.toUpperCase())));
            }

    for (const auto& part : parts)
        if (part.what == Part::row && chainArea.contains (part.area.getCentre()))
            drawn.push_back (part.area);

    std::sort (drawn.begin(), drawn.end(), [] (const auto& p, const auto& q) { return p.getX() < q.getX(); });

    for (size_t i = 0; i + 1 < drawn.size(); ++i)   // the wires between the parts, an arrowhead into the last
    {
        const auto from = (float) drawn[i].getRight() + 2.0f, to = (float) drawn[i + 1].getX() - 2.0f;

        if (to - from < 3.0f)
            continue;

        g.setColour (pt::tick);
        g.fillRect (from, cy - 0.5f, to - from - (i + 2 == drawn.size() ? 4.0f : 0.0f), 1.0f);

        if (i + 2 == drawn.size())
        {
            Path head;
            head.addTriangle (to - 5.0f, cy - 3.5f, to - 5.0f, cy + 3.5f, to, cy);
            g.fillPath (head);
        }
    }

    for (const auto& part : parts)
    {
        if (part.what != Part::row || ! chainArea.contains (part.area.getCentre()))
            continue;

        const auto& section = sections[(size_t) part.a];
        const auto& row = section.rows.getReference (part.b);
        const auto hover = over == part && row.enabled;
        const auto r = part.area.toFloat();

        if (section.role == Section::Role::effects && row.text.startsWith ("+") && ! row.text.contains ("more"))
        {
            Path outline;
            outline.addRoundedRectangle (r.reduced (1.0f), 5.0f);
            const float dashes[] { 3.0f, 3.0f };
            PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
            g.setColour (hover ? pt::text2 : pt::tick);
            g.fillPath (outline);
            pt::drawIcon (g, pt::Icon::plus, r.withSizeKeepingCentre (12.0f, 12.0f), hover ? pt::text1 : pt::text3, 1.6f);
        }
        else if (section.role == Section::Role::effects)
        {
            g.setColour (hover ? pt::bg5 : pt::bg4);
            g.fillRoundedRectangle (r, 5.0f);

            if (row.text.contains ("more"))
            {
                g.setColour (pt::text2);
                g.setFont (pt::font (11.0f, ui::Weight::bold));
                g.drawText (row.text.upToFirstOccurrenceOf (" ", false, false), part.area, Justification::centred, false);
            }
            else
            {
                const auto on = row.colour == pt::ok;
                pt::drawIcon (g, pt::Icon::effect, r.withSizeKeepingCentre (14.0f, 14.0f).translated (1.0f, 0.0f), on ? pt::text1 : pt::textOff, 1.5f);
                g.setColour (on ? pt::ok : pt::textOff);
                g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre ({ r.getX() + 5.0f, r.getY() + 5.0f }));
            }
        }
        else if (section.role == Section::Role::sends)
        {
            pt::drawKnob (g, r.withSizeKeepingCentre (24.0f, 24.0f), positionOf (row.value), 0.0f, row.enabled, hover || (pressed == part && dragging));
        }
        else
        {
            if (hover && row.kind == Row::Kind::slot)
            {
                g.setColour (pt::bg5);
                g.fillRoundedRectangle (r, 5.0f);
            }

            pt::drawIcon (g, outputIcon, r.withSizeKeepingCentre (17.0f, 17.0f), faded ? pt::textOff : pt::text2, 1.6f);
        }
    }

    // the fader: its scale, the slot and the lit cap
    const auto top = (float) faderArea.getY(), height = (float) faderArea.getHeight();
    const auto yOf = [top, height] (float position) { return std::floor (top + height * (1.0f - position)); };

    if (hasFader && ! faderArea.isEmpty())
    {
        Array<Rectangle<float>> taken;

        for (const auto db : { 0, 12, -12, -24, -36, -60, 6, -6, -48 })
        {
            const auto y = yOf (positionOf ((float) db));
            g.setColour (db == 0 ? pt::text2 : pt::tick);
            g.fillRect (Rectangle<float> ((float) faderArea.getX() - 5.0f, y, 3.0f, 1.0f));
            const auto label = Rectangle<float> ((float) faderArea.getX() - 34.0f, y - 6.0f, 27.0f, 12.0f);
            auto clear = true;

            for (const auto& other : taken)
                clear = clear && ! other.intersects (label);

            if (! clear)
                continue;

            taken.add (label);
            g.setColour (pt::text3);
            g.setFont (pt::numbers (10.5f));
            g.drawText (scaleText (db, true).replace ("-", String::fromUTF8 ("\xe2\x88\x92")), label, Justification::centredRight, false);
        }

        g.setColour (pt::faderSlot);
        g.fillRoundedRectangle (Rectangle<float> ((float) faderArea.getCentreX() - 3.0f, top - 4.0f, 6.0f, height + 8.0f), 3.0f);
        pt::drawFaderCap (g, Rectangle<float> (26.0f, 13.0f).withCentre ({ (float) faderArea.getCentreX(), yOf (positionOf (faderDb)) + 0.5f }),
                          over.what == Part::faderPart || (pressed.what == Part::faderPart && dragging), faderUsable());
    }

    if (hasMeter && ! meterArea.isEmpty())
    {
        shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
        const auto at = standby ? 0.0f : ui::meterPosition (shownLevel);
        const auto m = meterArea.toFloat();
        const auto held = standby ? -1.0f : peak.update (at);
        pt::drawMeter (g, m.withWidth (m.getWidth() * 0.5f - 1.0f), at, true, held, meterDimmed());
        pt::drawMeter (g, m.withLeft (m.getCentreX() + 1.0f), at * 0.97f, true, held, meterDimmed());
        g.setColour (clipped ? pt::rec : pt::bg4);
        g.fillRect (clipArea);
    }

    // the pan knob and its read-out ("C", "L30"; "doubled" or "off" when it takes no change)
    if (hasPan && ! panBarArea.isEmpty())
    {
        pt::drawKnob (g, panBarArea.toFloat(), (pan + 1.0f) * 0.5f, 0.5f, ! panLocked(), panDragging || over.what == Part::panPart);
        const auto flashing = panFlashUntil > 0.0 && Time::getMillisecondCounterHiRes() < panFlashUntil;
        g.setColour (flashing ? pt::text1 : panLocked() ? pt::textOff : panDragging || over.what == Part::panReadPart ? pt::text1 : pt::text2);
        g.setFont (pt::numbers (12.0f, ui::Weight::medium));
        g.drawText (panLocked() ? panShown() : std::abs (pan) < 0.005f ? String ("C") : panText (pan), panReadArea, Justification::centred, false);
    }

    // the letters: M as a speaker, S its letter
    for (const auto& part : parts)
    {
        if (part.what != Part::letter)
            continue;

        const auto& l = letters.getReference (part.a);
        const auto r = part.area.toFloat();
        const auto hover = over == part && l.enabled;
        const auto on = l.state == Letter::on;
        g.setColour (on ? l.lit : l.state == Letter::implied ? l.dim : ! l.enabled ? pt::bg3 : hover ? pt::bg5 : pt::bg4);
        g.fillRoundedRectangle (r, pt::cornerControl);
        const auto ink = on ? (l.lit.getPerceivedBrightness() > 0.62f ? pt::bg0 : Colours::white) : ! l.enabled ? pt::textOff : hover ? pt::text1 : pt::text2;

        if (l.letter == "M")
            pt::drawIcon (g, on ? pt::Icon::speakerMuted : pt::Icon::speakerOn, r.withSizeKeepingCentre (15.0f, 15.0f), ink, 1.6f);
        else
            pt::drawLabel (g, l.letter, part.area, ink, Justification::centred, pt::font (13.0f, ui::Weight::bold));
    }

    // the level, typed as ever
    if (hasFader && ! valueArea.isEmpty() && editor == nullptr)
    {
        g.setColour (over.what == Part::valuePart ? pt::text1 : faded ? pt::text3 : pt::text1);
        g.setFont (pt::numbers (getWidth() < 150 ? 17.0f : 21.0f, ui::Weight::medium));
        g.drawText (decibels (faderDb, false).replace ("-", String::fromUTF8 ("\xe2\x88\x92")), valueArea, Justification::centredRight, false);
    }
}

ChannelStrip::Part ChannelStrip::partAt (Point<int> at) const
{
    for (const auto& part : parts)
        if (part.what != Part::nothing && part.area.contains (at))
            return part;

    return {};
}

Rectangle<int> ChannelStrip::rowArea (int section, int row) const
{
    for (const auto& part : parts)
        if (part.what == Part::row && part.a == section && part.b == row)
            return part.area;

    return card ? Rectangle<int>() : getLocalBounds();   // (a card leaves some rows out of its chain: the send's "+")
}

//==============================================================================
void ChannelStrip::paintRow (Graphics& g)
{
    const auto back = ground();
    g.fillAll (back);

    if (! wash.isTransparent())
    {
        g.setColour (wash);
        g.fillAll();
    }

    const auto faded = quiet || standby;

    // the name
    g.setColour (faded ? ui::text3 : ui::text1);
    g.setFont (ui::font (12.0f, ui::Weight::medium));
    g.drawText (name, plateArea, Justification::centredLeft, true);

    for (const auto& part : parts)
        if (part.what == Part::letter)
            drawLetter (g, part.area, letters.getReference (part.a), over == part);

    if (hasFader && ! faderArea.isEmpty())
    {
        const auto groove = faderArea.toFloat().withSizeKeepingCentre ((float) faderArea.getWidth(), 4.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (groove, ui::corner);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (groove.reduced (0.5f), ui::corner, 1.0f);
        g.setColour (ui::tick);
        g.fillRect ((float) faderArea.getX() + (float) faderArea.getWidth() * positionOf (0.0f), groove.getBottom() + 1.0f, 1.0f, 2.0f);   // where 0 dB is
        const auto x = (float) faderArea.getX() + (float) faderArea.getWidth() * positionOf (faderDb);
        drawFaderCap (g, Rectangle<float> (8.0f, 14.0f).withCentre ({ x, (float) faderArea.getCentreY() }), false,
                      over.what == Part::faderPart || (pressed.what == Part::faderPart && dragging), faderUsable());

        g.setColour (ui::bg0);
        g.fillRoundedRectangle (valueArea.toFloat(), ui::corner);
        g.setColour (over.what == Part::valuePart ? ui::tick : ui::lineSoft);
        g.drawRoundedRectangle (valueArea.toFloat().reduced (0.5f), ui::corner, 1.0f);
        g.setColour (faded ? ui::text2 : ui::text1);
        g.setFont (ui::numbers (11.0f, ui::Weight::medium));
        g.drawText (decibels (faderDb, false), valueArea, Justification::centred, false);
    }

    if (hasMeter && ! meterArea.isEmpty())
    {
        shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
        const auto at = standby ? 0.0f : ui::meterPosition (shownLevel);
        ui::drawMeter (g, meterArea.toFloat(), at, false, standby ? -1.0f : peak.update (at));

        if (quiet && ! standby)   // muted: the meter still moves, dimmed
        {
            g.setColour (ui::bg0.withAlpha (0.55f));
            g.fillRect (meterArea);
        }

        g.setColour (clipped ? ui::rec : ui::bg4);
        g.fillRect (clipArea);
    }

    if (standby)   // not sounding: the row fades back, all but its live light
    {
        g.setColour (back.withAlpha (0.5f));
        g.fillRect (getLocalBounds());
    }

    if (live != Live::none)
    {
        const auto dot = liveArea.toFloat();

        if (live == Live::on)
        {
            g.setColour (liveEnabled ? ui::mon : ui::mon.withAlpha (0.4f));
            g.fillEllipse (dot);
        }
        else
        {
            g.setColour (ui::bg0);
            g.fillEllipse (dot);
            g.setColour (! liveEnabled ? ui::textOff : over.what == Part::livePart ? ui::text2 : ui::tick);
            g.drawEllipse (dot.reduced (0.5f), 1.0f);
        }
    }

    if (selected)
    {
        g.setColour (ui::sel);
        g.drawRect (getLocalBounds(), 1);
    }
}

void ChannelStrip::paint (Graphics& g)
{
    if (size == Size::row)
        return paintRow (g);

    if (card && (size == Size::strip || size == Size::master))
        return paintCard (g);

    const auto panel = size == Size::panel, narrow = compact(), master = size == Size::master;
    const auto back = ground();
    const ScopedValueSetter<bool> inPtLook (pt::painting(), ptLook);   // (the static drawing helpers ask)
    g.fillAll (back);

    // --- the sections
    for (const auto& part : parts)
    {
        if (part.what == Part::nothing)
        {
            g.setColour (ui::lineSoft);
            g.fillRect (part.area);
        }
        else if (part.what == Part::sectionTitle)
        {
            const auto& section = sections[(size_t) part.a];

            if (ptLook)   // the Stage's labels: small, upper case, spaced
                pt::drawLabel (g, section.title, part.area.reduced (4, 0), over == part ? pt::text1 : pt::text3, Justification::centredLeft,
                               pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
            else
            {
                g.setFont (panel ? ui::font (11.0f, ui::Weight::bold) : ui::scale());
                g.setColour (panel ? ui::text2 : over == part ? ui::text1 : ui::text3);
                g.drawText (section.title, part.area.reduced (panel ? 8 : 4, 0), Justification::centredLeft, true);
            }

            if (section.canClose && ! section.open)
                drawChevron (g, { (float) part.area.getRight() - 6.0f, (float) part.area.getCentreY() }, false, ui::text3);
        }
        else if (part.what == Part::row)
        {
            const auto& row = sections[(size_t) part.a].rows.getReference (part.b);
            auto box = part.area;
            const auto hover = over == part && row.enabled;

            if (panel && row.current)
            {
                g.setColour (ui::selRow);
                g.fillRect (box.expanded (8, 1));
            }

            if (panel && row.label.isNotEmpty())
            {
                g.setColour (ui::text3);
                g.setFont (ui::small());
                g.drawText (row.label, box.removeFromLeft (84), Justification::centredLeft, true);
            }

            switch (row.kind)
            {
                case Row::Kind::slot:   drawSlot (g, box, row, narrow, hover); break;
                case Row::Kind::send:   drawSend (g, box, row, narrow, hover || (pressed == part && dragging), pressed == part && dragging); break;

                case Row::Kind::text:
                    g.setColour (! row.colour.isTransparent() ? row.colour : panel ? ui::text1 : ui::text2);
                    g.setFont (panel ? ui::small() : ui::scale());
                    g.drawText (row.text, box.reduced (panel ? 0 : 2, 0), Justification::centredLeft, true);
                    break;

                case Row::Kind::tick:
                {
                    const auto mark = Rectangle<float> (11.0f, 11.0f).withCentre ({ (float) box.getX() + 7.5f, (float) box.getCentreY() + 0.5f });
                    g.setColour (ui::bg0);
                    g.fillRoundedRectangle (mark, ui::corner);
                    g.setColour (! row.enabled ? ui::lineSoft : row.on ? ui::lit : hover ? ui::text3 : ui::tick);
                    g.drawRoundedRectangle (mark, ui::corner, 1.0f);

                    if (row.on)
                    {
                        g.setColour (row.enabled ? ui::lit : ui::textOff);
                        g.fillRect (mark.reduced (3.0f));
                    }

                    g.setColour (row.enabled ? ui::text1 : ui::textOff);
                    g.setFont (ui::small());
                    g.drawText (row.text, box.withTrimmedLeft (18), Justification::centredLeft, true);
                    break;
                }

                case Row::Kind::pan:
                {
                    const auto well = box.toFloat().reduced (0.5f, 1.0f);
                    g.setColour (ui::bg0);
                    g.fillRoundedRectangle (well, ui::corner);
                    g.setColour (ui::lineSoft);
                    g.drawRoundedRectangle (well, ui::corner, 1.0f);
                    g.setColour (ui::tick);
                    g.fillRect (well.getCentreX(), well.getY(), 1.0f, well.getHeight());
                    g.setColour (ui::text1);
                    g.fillRect (well.getX() + 1.0f + (well.getWidth() - 5.0f) * (row.value + 1.0f) * 0.5f, well.getY() + 1.0f, 3.0f, well.getHeight() - 2.0f);
                    break;
                }

                case Row::Kind::meter:
                    ui::drawMeter (g, box.toFloat().withSizeKeepingCentre ((float) box.getWidth(), 5.0f), row.value, false);
                    break;
            }
        }
        else if (part.what == Part::letter)
        {
            drawLetter (g, part.area, letters.getReference (part.a), over == part);
        }
    }

    // --- the fader beside the meter
    if (! panel && ! levelsArea.isEmpty())
    {
        if (! wash.isTransparent() && ! master)   // (from the top of the strip, below any sections: the space above the fader reads as its headroom, not a gap)
        {
            g.setColour (wash);
            g.fillRect (washArea());
        }

        const auto top = (float) faderArea.getY(), height = (float) faderArea.getHeight();
        const auto yOf = [top, height] (float position) { return std::floor (top + height * (1.0f - position)); };

        if (hasFader && size != Size::folder)
        {
            // its scale at its left: signs left off, as on a console, 0 bold; the Song mixer's carries them (06 2.2, revision 2b)
            // (the player tabs carry them too: 12 above 0 and 12 below read alike without, step a's pictures)
            const auto signs = signedScale || ptLook;
            const auto labelWidth = signs ? 24.0f : 20.0f;

            for (const auto db : { 12, 6, 0, -6, -12, -24, -36, -48, -60 })
            {
                const auto y = yOf (positionOf ((float) db));
                g.setColour (db == 0 ? ui::text1 : ui::tick);
                g.fillRect (Rectangle<float> ((float) faderArea.getX() - (db == 0 ? 6.0f : 5.0f), y, db == 0 ? 4.0f : 3.0f, 1.0f));
            }

            // the numbers, most wanted first; one that would touch a number already drawn is left out (on a short fader
            // +6 and -6 crowd 0: the tick stays, the number goes). 0, +12 and -12 are always there, then the lower ones
            if (! narrow)
            {
                Array<Rectangle<float>> drawn;

                for (const auto db : { 0, 12, -12, -24, -36, -48, -60, 6, -6 })
                {
                    const auto y = yOf (positionOf ((float) db));
                    const auto box = Rectangle<float> ((float) faderArea.getX() - 7.0f - labelWidth, y - 6.0f, labelWidth, 12.0f);
                    const auto ink = box.withSizeKeepingCentre (box.getWidth(), 12.0f);   // (the digits and 2 px or more of air each side: closer reads as one smudge)
                    auto clear = true;

                    for (const auto& other : drawn)
                        clear = clear && ! other.intersects (ink);

                    if (! clear && db != 0 && db != 12 && db != -12)
                        continue;

                    drawn.add (ink);
                    g.setColour (db == 0 ? ui::text1 : ui::text3);
                    g.setFont (db == 0 ? ui::numbers (10.0f, ui::Weight::bold) : ui::scale());
                    auto text = scaleText (db, signs);

                    if (ptLook)   // (a true minus sign, as wide as the plus)
                        text = text.replace ("-", String::fromUTF8 ("\xe2\x88\x92"));

                    g.drawText (text, box, Justification::centredRight, false);
                }
            }

            if (ptLook)   // the lit-cap fader (Design/10 3.2): an 8 px slot, a white cap with a glow
            {
                g.setColour (pt::faderSlot);
                g.fillRoundedRectangle (Rectangle<float> ((float) faderArea.getCentreX() - 4.0f, top - 5.0f, 8.0f, height + 10.0f), 4.0f);
                pt::drawFaderCap (g, Rectangle<float> (26.0f, 13.0f).withCentre ({ (float) faderArea.getCentreX(), yOf (positionOf (faderDb)) + 0.5f }),
                                  over.what == Part::faderPart || (pressed.what == Part::faderPart && dragging), faderUsable());
            }
            else
            {
            const auto groove = Rectangle<float> ((float) faderArea.getCentreX() - 2.0f, top - 5.0f, 4.0f, height + 10.0f);
            g.setColour (ui::bg0);
            g.fillRoundedRectangle (groove, ui::corner);
            g.setColour (ui::lineSoft);
            g.drawRoundedRectangle (groove.reduced (0.5f), ui::corner, 1.0f);
            const auto capSize = Rectangle<float> (20.0f, 11.0f);
            drawFaderCap (g, capSize.withCentre ({ (float) faderArea.getCentreX(), yOf (positionOf (faderDb)) + 0.5f }), true,
                          over.what == Part::faderPart || (pressed.what == Part::faderPart && dragging), faderUsable());
            }
        }

        if (hasMeter && size == Size::folder)   // the thin meter: the loudest track inside, as its owner reads it
        {
            shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
            const auto at = standby ? 0.0f : ui::meterPosition (shownLevel);
            drawThinMeter (g, meterArea.toFloat().withTop ((float) clipArea.getY()), at, at, standby ? -1.0f : peak.update (at), clipped, true);

            if (meterDimmed() && ! standby)
            {
                g.setColour (ui::bg0.withAlpha (0.55f));
                g.fillRect (meterArea);
            }
        }
        else if (hasMeter)
        {
            shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
            const auto at = standby ? 0.0f : ui::meterPosition (shownLevel);
            if (ptLook)   // two thin white bars (the louder side shown on both: the strip knows one level)
            {
                const auto m = meterArea.toFloat();
                const auto held = standby ? -1.0f : peak.update (at);
                pt::drawMeter (g, m.withWidth (m.getWidth() * 0.5f - 1.0f), at, true, held);
                pt::drawMeter (g, m.withLeft (m.getCentreX() + 1.0f), at * 0.97f, true, held);
            }
            else
            {
                ui::drawMeter (g, meterArea.toFloat(), at, true, standby ? -1.0f : peak.update (at));
            }

            if (meterDimmed() && ! standby)   // muted, or (before the fader) the fader at the bottom: the meter still moves, at 45%
            {
                g.setColour (ui::bg0.withAlpha (0.55f));
                g.fillRect (meterArea);
            }

            if (meterFaderLine && hasFader)   // before the fader: a line at the fader's level, so the two can be compared
            {
                // across the meter's whole width and 2 px beyond each side (wider than the peak hold, which stays inside),
                // brighter than the scale's ticks (the advocate's pass of 2026-12-08)
                g.setColour (ui::text1);
                g.fillRect (Rectangle<float> ((float) meterArea.getX() - 2.0f, yOf (positionOf (faderDb)), (float) meterArea.getWidth() + 4.0f, 1.0f));
            }

            if (! ptLook)   // (the look: one scale, the fader's, as the mock-up; the meter reads against it)
                ui::drawMeterScale (g, meterArea.toFloat().withX ((float) meterArea.getRight() + 2.0f).withWidth (narrow ? 6.0f : 18.0f), true, true, ! narrow);
            g.setColour (clipped ? ui::rec : ui::bg4);   // (unlit reads as off: neutral, as every unlit light; lit is full record red)
            g.fillRect (clipArea);
        }

        if (controlRows)
            paintControlRows (g);

        // the level as a number that can be typed, and the peak beside it
        if (hasFader && ! valueArea.isEmpty() && ptLook)   // (the look: the value in white, no field round it)
        {
            g.setColour (over.what == Part::valuePart ? pt::text1 : standby || quiet ? pt::text3 : pt::text1);
            g.setFont (pt::numbers (narrow ? 12.0f : 13.0f, ui::Weight::bold));
            g.drawText (decibels (faderDb, false), valueArea, Justification::centred, false);
        }
        else if (hasFader && ! valueArea.isEmpty())
        {
            g.setColour (ui::bg0);
            g.fillRoundedRectangle (valueArea.toFloat(), ui::corner);
            g.setColour (over.what == Part::valuePart ? ui::tick : ui::lineSoft);
            g.drawRoundedRectangle (valueArea.toFloat().reduced (0.5f), ui::corner, 1.0f);
            g.setColour (ui::text1);
            g.setFont (ui::numbers (narrow ? 10.0f : 11.0f, ui::Weight::medium));
            g.drawText (decibels (faderDb, ! narrow && ! readoutCaptions), valueArea, Justification::centred, false);

            if (readoutCaptions)   // a dim "dB" over the level's field (06 2.2 row 8)
                studio::look::drawCaption (g, "dB", valueArea.translated (0, -readoutCaptionHeight).withHeight (readoutCaptionHeight), Justification::centred);
        }

        if (hasMeter && ! peakArea.isEmpty())
        {
            g.setColour (clipped ? ui::rec : ui::text3);
            g.setFont (ui::numbers (10.0f));
            const auto none = readoutCaptions ? "-" + infinity : String ("-");   // (the Song mixer: nothing yet reads as minus infinity)
            g.drawText (peakDb <= -99.0f || standby ? none : peakDb > 0.0f ? "+" + String (peakDb, 1) : String (peakDb, 1), peakArea, Justification::centred, false);

            if (readoutCaptions)
                studio::look::drawCaption (g, "peak", peakArea.translated (0, -readoutCaptionHeight).withHeight (readoutCaptionHeight), Justification::centred);
        }

        if (size == Size::folder && ! arrowArea.isEmpty())   // the arrow and the word for what this strip stands for
        {
            const auto overArrow = over.what == Part::folderPart;
            drawChevron (g, { (float) arrowArea.getX() + 9.0f, (float) arrowArea.getCentreY() }, folderOpen, overArrow ? ui::text1 : ui::text2);
            g.setColour (overArrow ? ui::text1 : ui::text3);
            g.setFont (ui::small());
            g.drawText ("Folder", arrowArea.withTrimmedLeft (17).withTrimmedRight (4), Justification::centredLeft, true);
        }
    }

    // not sounding: everything above the plate fades back
    if (standby && ! panel)
    {
        g.setColour (back.withAlpha (0.58f));
        g.fillRect (bodyArea.withBottom (plateArea.getY()));
    }

    paintNote (g);

    // --- the name plate: the identity colour along its top, the name, and who or what it belongs to
    if (! plateArea.isEmpty())
    {
        auto plate = plateArea;
        g.setColour (ptLook ? (selected ? pt::bg5 : pt::bg3) : selected ? ui::bg5 : master ? ui::bg4 : panel ? ui::bg3 : ui::bg3);
        g.fillRect (plate);

        if (master && ! wash.isTransparent())
        {
            g.setColour (wash.withAlpha (0.2f));
            g.fillRect (plate);
        }

        g.setColour (identity);
        g.fillRect (ptLook ? plate.removeFromTop (3).withTrimmedTop (1).reduced (2, 0) : plate.removeFromTop (3));

        if (selected)
        {
            g.setColour (ptLook ? pt::text1 : ui::sel);
            g.drawRect (plate, 1);
        }

        if (panel)
        {
            g.setColour (ui::lineDark);
            g.fillRect (plateArea.withTop (plateArea.getBottom() - 1));
        }

        const auto faded = quiet || standby;
        auto text = plate.reduced (panel ? 8 : size == Size::master ? 5 : narrow ? 3 : 5, 0);

        if (panel)
        {
            g.setFont (ui::font (13.0f, ui::Weight::bold));
            g.setColour (faded ? ui::text3 : ui::text1);
            auto first = text.withHeight (17).translated (0, 5);
            g.drawText (name, first, Justification::centredLeft, true);
            g.setColour (faded ? ui::textOff.brighter (0.25f) : ui::text3);
            g.setFont (ui::small());
            g.drawFittedText (subName, text.withTop (first.getBottom()).withHeight (15), Justification::centredLeft, 1, 0.85f);
        }
        else
        {
            // the name, on one line or two, never cut short (Design/04 1.4); then the player, with "own" at its right end
            text.removeFromTop (4);
            const auto second = text.removeFromBottom (4 + 15).withTrimmedBottom (4);
            auto lines = nameLinesFor (name, text.getWidth());

            if (lines.isEmpty() || lines.size() > nameLines)   // (it cannot show whole: squeezed as far as the type allows, then an ellipsis)
                lines = { name };

            g.setFont (ptLook ? pt::font (14.0f, ui::Weight::bold) : ui::plateName());
            g.setColour (faded ? ui::text3 : ui::text1);
            auto nameArea = text;

            for (const auto& line : lines)
                g.drawFittedText (line, nameArea.removeFromTop (nameLineHeight), ptLook ? Justification::centred : Justification::centredLeft, 1, nameSquash);

            auto sub = second;
            const auto line = plateLine();

            if (line.tag)
            {
                const auto tagWidth = widthOfText (ui::font (10.0f, ui::Weight::bold), tag) + 8;
                drawTag (g, sub, tag, tagColour.isTransparent() ? identity : tagColour);
                sub.removeFromRight (tagWidth + 3);
            }

            g.setColour (subLink ? (over.what == Part::linkPart ? ui::text1 : ui::text2) : faded ? ui::textOff.brighter (0.25f) : ptLook ? pt::text3 : ui::text2);
            g.setFont (ptLook ? pt::caption() : ui::small());
            const auto words = line.lead.isNotEmpty() ? line.lead + " · " + line.words : line.words;
            g.drawFittedText (words, sub, ptLook && ! line.tag ? Justification::centred : Justification::centredLeft, 1, 0.85f);

            if (subLink)   // a link: underlined, brighter when pointed at (under the words, centred as they are in ptLook)
            {
                const auto w = jmin (widthOfText (ptLook ? pt::caption() : ui::small(), words), sub.getWidth());
                g.fillRect (ptLook && ! line.tag ? sub.getCentreX() - w / 2 : sub.getX(), sub.getBottom() - 1, w, 1);
            }
        }
    }

    if (! groupLine.isTransparent() && ! plateArea.isEmpty() && ! panel)   // inside an open folder: one block under the plates
    {
        g.setColour (groupLine);
        g.fillRect (plateArea.withTop (plateArea.getBottom() - 2));
    }

    // the line between this strip and the next
    if (ptLook)
        return;

    g.setColour (ui::lineDark);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    if (master)
        g.fillRect (0, 0, 1, getHeight());
}

void ChannelStrip::paintNote (Graphics& g)
{
    // --- the state note: two lines, centred, each drawn up to 15% narrower before it would be cut; a link is underlined.
    // Painted after a standby strip's fade, so it is never dimmed (the advocate's pass of 2026-12-08)
    if (! controlRows)
        return;

    const auto lines = noteShown();

    if (! lines.isEmpty())
    {
        const auto room = nameRoomFor (getWidth(), size == Size::master);
        const auto overLink = note.link && over.what == Part::notePart;
        g.setFont (noteFont());
        g.setColour (overLink ? note.colour.brighter (0.35f) : note.colour);

        for (int i = 0; i < lines.size() && i < 2; ++i)
        {
            const auto row = Rectangle<int> (noteArea.getX() + (noteArea.getWidth() - room) / 2, noteArea.getY() + i * 14, room, 14);
            g.drawFittedText (lines[i], row, Justification::centred, 1, nameSquash);

            if (note.link)
            {
                const auto w = jmin (room, roundToInt ((float) widthOfText (noteFont(), lines[i]) * (widthOfText (noteFont(), lines[i]) > room ? nameSquash : 1.0f)));
                g.fillRect (row.getCentreX() - w / 2, row.getBottom() - 1, w, 1);
            }
        }
    }
}

void ChannelStrip::paintControlRows (Graphics& g)
{
    // --- the pan: its read-out (with the row's one "Pan" caption on the first strip), then the bar
    if (hasPan)
    {
        if (panCaption)
        {
            g.setColour (ptLook ? pt::text3 : ui::text3);
            g.setFont (captionFont());
            g.drawText (panCaptionText, captionArea.withTrimmedLeft (3), Justification::centredLeft, false);
        }

        g.setFont (panFont());
        // "Centre" quiet (text-3), a panned value brighter (text-2), so panned strips stand out; pointed at or moving: text-1
        // (doubled reads like off, and flashes bright when a change is tried)
        const auto flashing = panFlashUntil > 0.0 && Time::getMillisecondCounterHiRes() < panFlashUntil;
        g.setColour (flashing ? ui::text1 : panLocked() ? ui::textOff : panDragging || over.what == Part::panReadPart ? ui::text1 : std::abs (pan) < 0.005f ? ui::text3 : ui::text2);

        if (ptLook)
            g.setFont (pt::numbers (11.0f, ui::Weight::medium));
        g.drawText (panShown(), panReadArea, Justification::centred, false);

        studio::look::drawMiniSlider (g, panBarArea.toFloat(), (pan + 1.0f) * 0.5f, true,
                                      ! panLocked() && (panDragging || over.what == Part::panPart), false, ! panLocked());
    }

    // --- a light in the button row (the pinned Mix strip's Lim): the shell's Output master light
    if (light.isNotEmpty() && ! lightArea.isEmpty())
    {
        ui::drawLimLight (g, lightArea, ! lightLit ? ui::LimState::off : lightFilled ? ui::LimState::filled : ui::LimState::outline, light);
    }
}

//==============================================================================
void ChannelStrip::setFader (float db)
{
    if (dragging && pressed.what == Part::faderPart)
        return;

    if (! approximatelyEqual (db, faderDb))
    {
        faderDb = db;
        repaint (levelsArea.getUnion (valueArea));
    }
}

void ChannelStrip::setFaderFromUser (float db)
{
    // never above the top by the user's hand; a level already above it (a migrated song: docs/stage4-plan.md K7) may only come down
    db = std::round (jlimit (lowestDb, jmax (highestDb, jmin (db, faderDb)), db) * 10.0f) / 10.0f;

    if (approximatelyEqual (db, faderDb))
        return;

    faderDb = db;
    repaint (levelsArea.getUnion (valueArea));

    if (onFader != nullptr)
        onFader (db);
}

void ChannelStrip::nudge (float db)
{
    if (faderUsable())
        setFaderFromUser (faderDb + db);
}

void ChannelStrip::setPan (float value)
{
    if (panDragging)
        return;

    if (! approximatelyEqual (value, pan))
    {
        pan = value;
        repaint (panReadArea.getUnion (panBarArea).expanded (6, 2));
    }
}

void ChannelStrip::setPanFromUser (float value)
{
    value = std::round (jlimit (-1.0f, 1.0f, value) * 100.0f) / 100.0f;

    if (approximatelyEqual (value, pan))
        return;

    pan = value;
    repaint (panReadArea.getUnion (panBarArea).expanded (6, 2));

    if (onPan != nullptr)
        onPan (value);
}

void ChannelStrip::nudgePan (float amount)
{
    if (! hasPan)
        return;

    if (panLocked())
    {
        saidPanLocked();
        return;
    }

    setPanFromUser (pan + amount);
}

void ChannelStrip::typePan()
{
    if (! hasPan || panReadArea.isEmpty())
        return;

    if (panLocked())
    {
        saidPanLocked();
        return;
    }

    // a field over the read-out, the value selected; it stays open on what it cannot read
    const auto field = panReadArea.withSizeKeepingCentre (jmin (getWidth() - 6, 60), 16);
    beginTyping ({ Part::panReadPart, -1, -1, field }, panText (pan), [this] (const String& text)
    {
        float value = 0.0f;

        if (hasPan && ! panLocked() && parsePan (text, value))
            setPanFromUser (value);
    },
    [] (const String& text) { float v; return parsePan (text, v); }, "Type C, L 30 or R 30.");
}

void ChannelStrip::saidPanLocked()
{
    if (onMessage != nullptr)
        onMessage (panLockedHelp());

    if (panDoubled && ! panOff)
    {
        panFlashUntil = Time::getMillisecondCounterHiRes() + 600.0;
        repaint (panReadArea.expanded (2));
    }
}

void ChannelStrip::tick()
{
    if (panFlashUntil > 0.0 && Time::getMillisecondCounterHiRes() >= panFlashUntil)
    {
        panFlashUntil = 0.0;
        repaint (panReadArea.expanded (2));
    }

    if (! hasMeter || readLevel == nullptr || size == Size::panel)
        return;

    const auto level = standby ? 0.0f : readLevel();
    const auto db = Decibels::gainToDecibels (level, -100.0f);

    if (db > peakDb + 0.05f)
    {
        peakDb = db;
        repaint (peakArea);
    }

    if (level >= 1.0f && ! clipped)   // full scale: the clip light comes on and stays on
    {
        clipped = true;
        repaint (clipArea.getUnion (peakArea));
    }

    if (! approximatelyEqual (level, shownLevel) || peak.held > ui::meterPosition (level) + 0.001f)
        repaint (meterArea.expanded (1));
}

void ChannelStrip::clearClip()
{
    clipped = false;
    peakDb = -100.0f;
    repaint (clipArea.getUnion (peakArea));
}

//==============================================================================
std::pair<String, String> ChannelStrip::helpFor (const Part& part) const
{
    String title, text;

    switch (part.what)
    {
        case Part::sectionTitle:
            if (sections[(size_t) part.a].canClose)
            {
                const auto& section = sections[(size_t) part.a];
                title = section.helpName.isNotEmpty() ? section.helpName : section.title;
                text = (section.help.isNotEmpty() ? section.help + " " : String()) + "Click to close or open this section.";
            }
            break;

        case Part::row:
            title = sections[(size_t) part.a].rows.getReference (part.b).helpName;
            text = sections[(size_t) part.a].rows.getReference (part.b).help;
            break;

        case Part::letter:
            title = letters.getReference (part.a).helpName;
            text = letters.getReference (part.a).help;
            break;

        case Part::faderPart:
            title = faderHelpName;
            text = dragging ? decibels (faderDb) : faderHelp + " Drag, Shift-drag for fine, double-click for 0 dB, scroll for half-dB steps.";
            break;

        case Part::livePart:
            title = liveHelpName;
            text = liveHelp;
            break;

        case Part::meterPart:
            title = meterHelpName.isNotEmpty() ? meterHelpName : String ("Level");
            text = meterHelp.isNotEmpty() ? meterHelp : String ("How loud this is right now. The white line holds the last peak.");
            break;

        case Part::clipPart:
            title = "Clip light";
            text = "Lit after this channel got too loud and distorted. Click to clear (Option-click: every strip's).";
            break;

        case Part::valuePart:
            title = "Level";
            text = "Click to type a value in dB. Return accepts, Escape cancels.";
            break;

        case Part::peakPart:
            title = "Peak";
            text = "The loudest level since you last cleared it. Click to clear.";
            break;

        case Part::platePart:
            title = name;
            text = plateHelp;
            break;

        case Part::linkPart:
            title = subLinkHelpName;
            text = subLinkHelp;
            break;

        case Part::notePart:
            title = note.helpName;
            text = note.help;
            break;

        case Part::panPart:
        case Part::panCaptionPart:
            title = panOff ? panOffHelpName : panDoubled ? panDoubledHelpName : panHelpName;
            text = panLocked() ? panLockedHelp() : panDragging ? panText (pan) : withPan (panHelp);
            break;

        case Part::panReadPart:
            title = panOff ? panOffHelpName : panDoubled ? panDoubledHelpName : String ("Pan");
            text = panLocked() ? panLockedHelp() : withPan (panReadHelp);
            break;

        case Part::folderPart:
            title = folderHelpName.isNotEmpty() ? folderHelpName : name;
            text = (folderHelp.isNotEmpty() ? folderHelp + " " : String()) + (folderOpen ? "Click to close it" : "Click to open it") + String::fromUTF8 (" \xc2\xb7 Option-click: every folder");
            break;

        case Part::lightPart:
            title = lightHelpName;
            text = lightHelp;
            break;

        case Part::nothing:
            break;
    }

    return { title, text };
}

std::pair<String, String> ChannelStrip::helpOf (const String& what) const
{
    const auto kind = what == "note" ? Part::notePart : what == "pan" ? Part::panPart : what == "panread" ? Part::panReadPart
                    : what == "caption" ? Part::panCaptionPart : what == "light" ? Part::lightPart : what == "meter" ? Part::meterPart
                    : what == "fader" ? Part::faderPart : what == "plate" ? Part::platePart : what == "folder" ? Part::folderPart
                    : what.startsWith ("letter") ? Part::letter : Part::nothing;
    const auto index = what.startsWith ("letter") ? what.getTrailingIntValue() : -1;

    for (const auto& part : parts)
        if (part.what == kind && (kind != Part::letter || part.a == index))
            return helpFor (part);

    return {};
}

void ChannelStrip::setHelpFor (const Part& part)
{
    const auto [title, text] = helpFor (part);
    getProperties().set (ui::helpNameId, title);
    getProperties().set (ui::helpTextId, text);
}

void ChannelStrip::mouseMove (const MouseEvent& e)
{
    const auto now = partAt (e.getPosition());

    if (! (now == over))
    {
        over = now;
        setHelpFor (over);
        setMouseCursor (over.what == Part::linkPart || (over.what == Part::notePart && note.link) ? MouseCursor::PointingHandCursor
                        : over.what == Part::panReadPart && ! panLocked() ? MouseCursor::IBeamCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void ChannelStrip::mouseExit (const MouseEvent&)
{
    if (over.what != Part::nothing)
    {
        over = {};
        repaint();
    }
}

void ChannelStrip::mouseDown (const MouseEvent& e)
{
    endTyping (true);
    pressed = partAt (e.getPosition());
    dragging = moved = false;
    lastDrag = 0;
    travelled = 0.0f;

    if (pressed.what == Part::linkPart)
    {
        if (onSubLink != nullptr)
            onSubLink();

        return;
    }

    if (pressed.what == Part::notePart && note.link)
    {
        if (onNote != nullptr)
            onNote();

        return;
    }

    if (pressed.what == Part::lightPart)
        return;   // (a light, not a button: a click does nothing and selects nothing)

    if (pressed.what == Part::folderPart)
    {
        if (onFolder != nullptr)
            onFolder (e.mods.isAltDown());

        return;
    }

    if (pressed.what == Part::panPart || pressed.what == Part::panReadPart)
    {
        if (panLocked())   // (dragging, scrolling and typing do nothing; a click says why)
        {
            saidPanLocked();
            pressed = {};
            return;
        }

        if (pressed.what == Part::panPart)
        {
            if (e.mods.isAltDown())   // Option-click: centre (as Pro Tools and Logic)
            {
                setPanFromUser (0.0f);
                pressed = {};
                return;
            }

            panAtDown = pan;
        }

        if (onSelect != nullptr)
            onSelect (false);

        return;
    }

    if (pressed.what == Part::livePart)
    {
        if (onLive != nullptr)
            onLive();

        return;
    }

    if (pressed.what == Part::faderPart)
    {
        valueAtDown = faderDb;
    }
    else if (pressed.what == Part::row)
    {
        const auto& row = sections[(size_t) pressed.a].rows.getReference (pressed.b);
        valueAtDown = row.value;

        if (! row.enabled)
            pressed = {};
    }
    else if (pressed.what == Part::letter)
    {
        if (letters.getReference (pressed.a).enabled && onLetter != nullptr)
            onLetter (pressed.a, e.mods);

        return;
    }
    else if (pressed.what == Part::clipPart || pressed.what == Part::peakPart)
    {
        if (e.mods.isAltDown() && onClearAllClips != nullptr)   onClearAllClips();
        else                                                    clearClip();

        return;
    }
    else if (pressed.what == Part::sectionTitle)
    {
        if (sections[(size_t) pressed.a].canClose && onSection != nullptr)
            onSection (pressed.a, e.mods.isAltDown());

        return;
    }

    if (onSelect != nullptr && pressed.what != Part::row)
        onSelect (false);
}

void ChannelStrip::mouseDrag (const MouseEvent& e)
{
    if (pressed.what == Part::panPart)
    {
        // from where it is (no jump to the mouse), across the bar's travel; Shift a quarter as fast; Centre within L6 and R6
        const auto distance = e.getDistanceFromDragStartX() - (card ? e.getDistanceFromDragStartY() : 0);   // (the card's knob: up or right)
        const auto step = distance - lastDrag;
        lastDrag = distance;

        if (! panDragging && std::abs (distance) < 2)
            return;

        panDragging = moved = true;
        travelled += (float) step / (float) (card ? 160 : jmax (20, panBarArea.getWidth() - 6)) * (e.mods.isShiftDown() ? 0.25f : 1.0f);
        auto value = jlimit (-1.0f, 1.0f, panAtDown + travelled * 2.0f);

        if (std::abs (value) < 0.06f)
            value = 0.0f;   // (the Studio pan bar's detent: 3% of the travel)

        setPanFromUser (value);
        setHelpFor (pressed);
        return;
    }

    const auto vertical = pressed.what == Part::faderPart;
    const auto isRow = pressed.what == Part::row;

    if (! vertical && ! isRow)
        return;

    if (isRow)
    {
        const auto kind = sections[(size_t) pressed.a].rows.getReference (pressed.b).kind;

        if (kind != Row::Kind::send && kind != Row::Kind::pan)
            return;
    }

    if (vertical && ! faderUsable())
        return;

    // Each move adds its own share, so holding Shift part-way through makes the rest of the drag fine.
    const auto upright = vertical && size != Size::row;   // (a row's fader lies down)
    const auto distance = upright ? -e.getDistanceFromDragStartY() : e.getDistanceFromDragStartX() - (card && isRow ? e.getDistanceFromDragStartY() : 0);
    const auto step = distance - lastDrag;
    lastDrag = distance;

    if (! dragging && std::abs (distance) < 2)
        return;

    dragging = moved = true;
    const auto length = upright ? (float) jmax (20, faderArea.getHeight()) : vertical ? (float) jmax (20, faderArea.getWidth())
                      : card ? 160.0f : (float) jmax (20, pressed.area.getWidth());
    travelled += (float) step / length * (e.mods.isShiftDown() ? 0.1f : 1.0f);

    if (vertical)
    {
        auto next = dbAt (positionOf (valueAtDown) + travelled);

        if (valueAtDown > highestDb && next >= highestDb - 0.001f)
            next = valueAtDown;   // (from above the top, the cap stays put until it is brought down below it)

        setFaderFromUser (next);
        setHelpFor (pressed);
        return;
    }

    auto& row = sections[(size_t) pressed.a].rows.getReference (pressed.b);
    const auto value = row.kind == Row::Kind::pan ? jlimit (-1.0f, 1.0f, valueAtDown + travelled * 2.0f)
                                                  : std::round (dbAt (positionOf (valueAtDown) + travelled) * 10.0f) / 10.0f;

    if (! approximatelyEqual (value, row.value))
    {
        row.value = value;
        repaint (pressed.area);

        if (onRowValue != nullptr)
            onRowValue (pressed.a, pressed.b, value);
    }
}

void ChannelStrip::mouseUp (const MouseEvent& e)
{
    const auto was = std::exchange (pressed, Part());
    const auto wasMoved = std::exchange (moved, false);
    dragging = false;

    if (was.what == Part::faderPart)
    {
        setHelpFor (was);
        repaint (levelsArea);
        return;
    }

    if (was.what == Part::panPart)
    {
        panDragging = false;
        setHelpFor (was);
        repaint (panReadArea.getUnion (panBarArea).expanded (6, 2));
        return;
    }

    if (was.what == Part::panReadPart && ! wasMoved && was.area.contains (e.getPosition()))
    {
        typePan();
        return;
    }

    if (wasMoved || ! was.area.contains (e.getPosition()))
        return;

    if (was.what == Part::valuePart)
    {
        typeValue();
    }
    else if (was.what == Part::row && e.getNumberOfClicks() < 2)
    {
        const auto& row = sections[(size_t) was.a].rows.getReference (was.b);

        if (row.kind == Row::Kind::send)
        {
            // a click on the number (anywhere, on a narrow strip) opens it for typing
            if (compact() || e.x >= was.area.getRight() - 30)
                beginTyping (was, decibels (row.value, false), [this, was] (const String& text)
                {
                    float db = 0.0f;

                    if (stillThere (was) && parseDecibels (text, db) && onRowValue != nullptr)
                    {
                        sections[(size_t) was.a].rows.getReference (was.b).value = db;
                        onRowValue (was.a, was.b, db);
                    }
                });
        }
        else if (row.kind != Row::Kind::pan && onRow != nullptr)
        {
            onRow (was.a, was.b, false);
        }
    }
}

void ChannelStrip::mouseDoubleClick (const MouseEvent& e)
{
    const auto part = partAt (e.getPosition());

    if (part.what == Part::faderPart)
    {
        if (faderUsable())
            setFaderFromUser (0.0f);
    }
    else if (part.what == Part::panPart)
    {
        if (! panLocked())
            setPanFromUser (0.0f);
    }
    else if (part.what == Part::row)
    {
        auto& row = sections[(size_t) part.a].rows.getReference (part.b);

        if (! row.enabled)
            return;

        if (row.kind == Row::Kind::send || row.kind == Row::Kind::pan)
        {
            endTyping (false);
            row.value = 0.0f;
            repaint (part.area);

            if (onRowValue != nullptr)
                onRowValue (part.a, part.b, 0.0f);
        }
        else if (onRow != nullptr)
        {
            onRow (part.a, part.b, true);
        }
    }
    else if (part.what == Part::platePart || part.what == Part::nothing || part.what == Part::meterPart)
    {
        if (onSelect != nullptr)
            onSelect (true);
    }
}

void ChannelStrip::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& details)
{
    if (partAt (e.getPosition()).what == Part::panPart)
    {
        // 2 for each notch, up or right moving it right (as JUCE's own sliders read the wheel)
        if (details.isInertial)
            return;

        if (panLocked())
        {
            if (panDoubled && ! panOff)
                saidPanLocked();

            return;
        }

        panWheel += (std::abs (details.deltaX) > std::abs (details.deltaY) ? -details.deltaX : details.deltaY) * (details.isReversed ? -1.0f : 1.0f);

        while (std::abs (panWheel) >= 0.08f)
        {
            const auto right = panWheel > 0.0f;
            panWheel += right ? -0.08f : 0.08f;
            setPanFromUser (pan + (right ? 0.02f : -0.02f));
        }

        return;
    }

    // Only over the fader itself, and never from the tail of a flick: scrolling past a strip must not move its level.
    if (partAt (e.getPosition()).what != Part::faderPart || ! faderUsable() || std::abs (details.deltaY) < std::abs (details.deltaX))
    {
        Component::mouseWheelMove (e, details);
        return;
    }

    if (details.isInertial)
        return;

    wheel += details.deltaY * (details.isReversed ? -1.0f : 1.0f);

    while (std::abs (wheel) >= 0.08f)
    {
        const auto up = wheel > 0.0f;
        wheel += up ? -0.08f : 0.08f;
        setFaderFromUser (faderDb + (up ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 0.5f));
    }
}

//==============================================================================
void ChannelStrip::typeValue()
{
    if (! faderUsable() || valueArea.isEmpty())
        return;

    beginTyping ({ Part::valuePart, -1, -1, valueArea }, decibels (faderDb, false), [this] (const String& text)
    {
        float db = 0.0f;

        if (hasFader && parseDecibels (text, db))
            setFaderFromUser (db);
    });
}

void ChannelStrip::beginTyping (const Part& part, const String& text, std::function<void (const String&)> done)
{
    beginTyping (part, text, std::move (done), nullptr, {});
}

void ChannelStrip::beginTyping (const Part& part, const String& text, std::function<void (const String&)> done,
                                std::function<bool (const String&)> valid, const String& invalidMessage)
{
    endTyping (false);
    const auto area = part.area;
    typing = part;
    typed = std::move (done);
    editor = std::make_unique<TextEditor>();
    editor->setFont (ui::numbers (11.0f, ui::Weight::medium));
    editor->setJustification (Justification::centred);
    editor->setIndents (1, 2);
    editor->setColour (TextEditor::backgroundColourId, ui::bg0);
    editor->setColour (TextEditor::outlineColourId, ui::sel);
    editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
    editor->setText (text, false);
    editor->setBounds (area);
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();

    // (the field is put away after the key that ended it has been dealt with, never from inside its own callback)
    const auto finish = [safe = SafePointer<ChannelStrip> (this)] (bool keep)
    {
        MessageManager::callAsync ([safe, keep]
        {
            if (safe != nullptr)
                safe->endTyping (keep);
        });
    };

    typedValid = std::move (valid);
    typedInvalid = invalidMessage;

    // Return on something it cannot read: the field stays, and the help line says what it takes
    editor->onReturnKey = [this, finish]
    {
        if (typedValid != nullptr && editor != nullptr && ! typedValid (editor->getText()))
        {
            if (onMessage != nullptr)
                onMessage (typedInvalid);

            return;
        }

        finish (true);
    };
    editor->onFocusLost = [finish] { finish (true); };
    editor->onEscapeKey = [finish] { finish (false); };
}

void ChannelStrip::endTyping (bool keep)
{
    if (editor == nullptr)
        return;

    const auto text = editor->getText();
    const auto done = std::exchange (typed, nullptr);
    typing = {};
    editor.reset();

    if (keep && done != nullptr)
        done (text);

    repaint();
}

//==============================================================================
LevelFader::LevelFader()
{
    setWantsKeyboardFocus (false);   // (the keyboard belongs to the timeline)
    setMouseClickGrabsKeyboardFocus (false);
}

String LevelFader::valueText() const
{
    // the true number, a level above the fader's top included (docs/stage4-plan.md K7); no unit: the field says what it is.
    // At the bottom, and at the song's floor (-144 dB, a player at -60 or below), "off", as the inspector says it
    if (db <= ChannelStrip::lowestDb + 0.01f)
        return "off";

    const auto rounded = std::round (db * 10.0f) / 10.0f;
    const auto zero = approximatelyEqual (rounded, 0.0f);
    return (rounded > 0.0f && ! zero ? "+" : "") + String (zero ? 0.0f : rounded, 1);
}

void LevelFader::resized()
{
    auto area = getLocalBounds();
    valueArea = showValue ? area.removeFromRight (valueWidth).withSizeKeepingCentre (valueWidth, jmin (ui::smallHeight, area.getHeight())) : Rectangle<int>();

    if (showValue)
        area.removeFromRight (gap);

    faderArea = area.withSizeKeepingCentre (area.getWidth(), jmin (16, area.getHeight()));

    if (editor != nullptr)
        editor->setBounds (valueArea);
}

void LevelFader::setValue (float newDb)
{
    if (dragging || editor != nullptr || approximatelyEqual (newDb, db))
        return;

    db = newDb;
    repaint();
}

void LevelFader::setFromUser (float newDb)
{
    // never above the top by the user's hand; a level already above it (docs/stage4-plan.md K7) may only come down
    newDb = std::round (jlimit (ChannelStrip::lowestDb, jmax (ChannelStrip::highestDb, jmin (newDb, db)), newDb) * 10.0f) / 10.0f;

    if (approximatelyEqual (newDb, db))
        return;

    db = newDb;
    repaint();

    if (onChange != nullptr)
        onChange (newDb);
}

void LevelFader::paint (Graphics& g)
{
    const auto alpha = isEnabled() ? 1.0f : 0.4f;

    if (slim && ! faderArea.isEmpty())
    {
        // a 2 px line, white up to the value from the left, and a small round-cornered cap (the Stage's lit white)
        const auto run = faderArea.toFloat().reduced (5.0f, 0.0f);
        const auto x = run.getX() + run.getWidth() * ChannelStrip::positionOf (db);
        const auto line = run.withSizeKeepingCentre (run.getWidth(), 2.0f);
        const auto active = over == Part::fader || dragging;
        g.setColour (pt::line2);
        g.fillRoundedRectangle (line, 1.0f);
        g.setColour ((automated ? studio::look::stage4::automatedColour (identity) : pt::text3).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (line.withRight (x), 1.0f);
        g.setColour (pt::tick);
        g.fillRect (run.getX() + run.getWidth() * ChannelStrip::positionOf (0.0f), line.getY() - 2.0f, 1.0f, 6.0f);
        const auto cap = Rectangle<float> (6.0f, jmin (12.0f, (float) faderArea.getHeight())).withCentre ({ x, line.getCentreY() });

        if (active && isEnabled())
        {
            g.setColour (Colours::white.withAlpha (0.25f));
            g.fillRoundedRectangle (cap.expanded (2.5f), 3.0f);
        }

        g.setColour ((automated ? studio::look::stage4::automatedColour (identity) : pt::faderCap).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (cap, 2.0f);
        return;
    }

    if (! faderArea.isEmpty())
    {
        // the groove, inset half a cap at each end so the cap's middle stands on the value; a tick where 0 dB is
        const auto run = faderArea.toFloat().reduced ((float) capWidth * 0.5f, 0.0f);
        const auto groove = faderArea.toFloat().withSizeKeepingCentre ((float) faderArea.getWidth(), 4.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (groove, ui::corner);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (groove.reduced (0.5f), ui::corner, 1.0f);
        g.setColour (ui::tick.withMultipliedAlpha (alpha));
        g.fillRect (run.getX() + run.getWidth() * ChannelStrip::positionOf (0.0f), groove.getBottom() + 1.0f, 1.0f, 3.0f);

        const auto x = run.getX() + run.getWidth() * ChannelStrip::positionOf (db);
        const auto cap = Rectangle<float> ((float) capWidth, (float) faderArea.getHeight() - 2.0f).withCentre ({ x, (float) faderArea.getCentreY() });
        const auto active = over == Part::fader || dragging;

        if (automated && isEnabled())   // following its curve: the cap in the track's colour, never amber (05 section 7)
        {
            g.setColour (Colour (0xff0a0a0a));
            g.fillRoundedRectangle (cap.expanded (1.0f), ui::corner);
            g.setColour (studio::look::stage4::automatedColour (identity).brighter (active ? 0.2f : 0.0f));
            g.fillRoundedRectangle (cap, ui::corner - 1.0f);
            g.setColour (ui::bg1);
            g.fillRect (cap.withSizeKeepingCentre (1.0f, cap.getHeight() - 4.0f));
        }
        else
        {
            ChannelStrip::drawFaderCap (g, cap, false, active, isEnabled());
        }
    }

    if (! valueArea.isEmpty() && editor == nullptr)
    {
        const auto field = valueArea.toFloat();
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (field, ui::corner);
        g.setColour (over == Part::value && isEnabled() ? ui::tick : ui::lineSoft);
        g.drawRoundedRectangle (field.reduced (0.5f), ui::corner, 1.0f);
        auto text = valueArea.reduced (3, 0);

        if (automated)   // a small "A" in the track's colour at the field's left
        {
            g.setColour (studio::look::stage4::automatedColour (identity).withMultipliedAlpha (alpha));
            g.setFont (ui::font (8.5f, ui::Weight::bold));
            g.drawText ("A", text.removeFromLeft (8), Justification::centred, false);
        }

        g.setColour ((dragging ? ui::text1 : ui::text1.withAlpha (0.92f)).withMultipliedAlpha (alpha));
        g.setFont (studio::look::stage4::readOut());
        g.drawText (valueText(), text, automated ? Justification::centredRight : Justification::centred, false);
    }
}

LevelFader::Part LevelFader::partAt (Point<int> at) const
{
    if (valueArea.contains (at))                      return Part::value;
    if (faderArea.expanded (0, 4).contains (at))      return Part::fader;
    return Part::none;
}

void LevelFader::setHelp()
{
    const auto part = dragging ? Part::fader : over;
    String name, text;

    if (part == Part::fader)
    {
        name = helpName.isNotEmpty() ? helpName : String ("Level");
        text = dragging ? (db <= ChannelStrip::lowestDb + 0.01f ? String ("off") : valueText() + " dB")
                        : (help.isNotEmpty() ? help + " " : String())
                          + (automated ? "It follows the automation curve; a drag moves the curve's level. " : String())
                          + "Drag, Shift-drag for fine, double-click for 0 dB, scroll for half-dB steps.";
    }
    else if (part == Part::value)
    {
        name = "Level";
        text = "Click to type a value in dB. Return accepts, Escape cancels.";
    }

    getProperties().set (ui::helpNameId, name);
    getProperties().set (ui::helpTextId, text);
}

void LevelFader::mouseMove (const MouseEvent& e)
{
    const auto now = partAt (e.getPosition());

    if (now != over)
    {
        over = now;
        setHelp();
        setMouseCursor (over == Part::value && isEnabled() ? MouseCursor::IBeamCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void LevelFader::mouseExit (const MouseEvent&)
{
    if (over != Part::none)
    {
        over = Part::none;
        repaint();
    }
}

void LevelFader::mouseDown (const MouseEvent& e)
{
    endTyping (true);

    if (slim && e.mods.isAltDown() && isEnabled())   // (slim: Alt-click is 0 dB, as on a console's fader)
    {
        pressed = Part::none;
        return typed (0.0f);
    }

    pressed = isEnabled() ? partAt (e.getPosition()) : Part::none;
    dragging = false;
    lastDrag = 0;
    travelled = 0.0f;
    atDown = db;
}

void LevelFader::mouseDrag (const MouseEvent& e)
{
    if (pressed != Part::fader)
        return;

    // each move adds its own share, so holding Shift part-way through makes the rest of the drag fine
    const auto distance = e.getDistanceFromDragStartX();
    const auto step = distance - lastDrag;
    lastDrag = distance;

    if (! dragging && std::abs (distance) < 2)
        return;

    if (! dragging)
    {
        dragging = true;

        if (onGestureStart != nullptr)
            onGestureStart();
    }

    const auto length = (float) jmax (20, faderArea.getWidth() - capWidth);
    travelled += (float) step / length * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    auto next = ChannelStrip::dbAt (ChannelStrip::positionOf (atDown) + travelled);

    if (atDown > ChannelStrip::highestDb && next >= ChannelStrip::highestDb - 0.001f)
        next = atDown;   // (from above the top, the cap stays put until it is brought down below it)

    setFromUser (next);
    setHelp();
}

void LevelFader::mouseUp (const MouseEvent& e)
{
    const auto was = std::exchange (pressed, Part::none);

    if (std::exchange (dragging, false))
    {
        if (onGestureEnd != nullptr)
            onGestureEnd();

        setHelp();
        repaint();
        return;
    }

    if (was == Part::value && valueArea.contains (e.getPosition()) && e.getNumberOfClicks() < 2)
        typeValue();
}

void LevelFader::typed (float value)
{
    if (! isEnabled())
        return;

    if (onGestureStart != nullptr)  onGestureStart();
    setFromUser (value);
    if (onGestureEnd != nullptr)    onGestureEnd();
}

void LevelFader::mouseDoubleClick (const MouseEvent& e)
{
    if (! isEnabled() || partAt (e.getPosition()) != Part::fader)
        return;

    if (slim && onTypeWanted != nullptr)   // (slim: a double-click types; Alt-click goes back to 0 dB)
        return onTypeWanted();

    if (onGestureStart != nullptr)  onGestureStart();
    setFromUser (0.0f);
    if (onGestureEnd != nullptr)    onGestureEnd();
}

void LevelFader::nudge (float dbBy)
{
    if (! isEnabled())
        return;

    if (! wheeling)
    {
        wheeling = true;

        if (onGestureStart != nullptr)
            onGestureStart();
    }

    setFromUser (db + dbBy);
    startTimer (400);
}

void LevelFader::timerCallback()
{
    stopTimer();

    if (std::exchange (wheeling, false) && onGestureEnd != nullptr)
        onGestureEnd();
}

void LevelFader::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& details)
{
    // only over the fader itself, and never from the tail of a flick: scrolling a list of headers past it must not move it
    if (partAt (e.getPosition()) != Part::fader || ! isEnabled() || std::abs (details.deltaY) < std::abs (details.deltaX))
    {
        Component::mouseWheelMove (e, details);
        return;
    }

    if (details.isInertial)
        return;

    wheel += details.deltaY * (details.isReversed ? -1.0f : 1.0f);

    while (std::abs (wheel) >= 0.08f)
    {
        const auto up = wheel > 0.0f;
        wheel += up ? -0.08f : 0.08f;
        nudge ((up ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 0.5f));
    }
}

void LevelFader::typeValue()
{
    if (! isEnabled() || valueArea.isEmpty())
        return;

    endTyping (false);
    editor = std::make_unique<TextEditor>();
    editor->setFont (studio::look::stage4::readOut());
    editor->setJustification (Justification::centred);
    editor->setIndents (1, 2);
    editor->setColour (TextEditor::backgroundColourId, ui::bg0);
    editor->setColour (TextEditor::textColourId, ui::text1);
    editor->setColour (TextEditor::outlineColourId, ui::sel);
    editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
    editor->setText (valueText(), false);
    editor->setBounds (valueArea);
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();

    // (put away after the key that ended it has been dealt with, never from inside its own callback)
    const auto finish = [safe = SafePointer<LevelFader> (this)] (bool keep)
    {
        MessageManager::callAsync ([safe, keep] { if (safe != nullptr) safe->endTyping (keep); });
    };

    editor->onReturnKey = [this, finish]
    {
        float typed = 0.0f;

        if (editor != nullptr && ! ChannelStrip::parseDecibels (editor->getText(), typed))
        {
            if (onMessage != nullptr)
                onMessage ("Type a level in dB, such as -6 or +2.5.");

            return;
        }

        finish (true);
    };
    editor->onFocusLost = [finish] { finish (true); };
    editor->onEscapeKey = [finish] { finish (false); };
}

void LevelFader::endTyping (bool keep)
{
    if (editor == nullptr)
        return;

    const auto text = editor->getText();
    editor.reset();
    float typed = 0.0f;

    if (keep && ChannelStrip::parseDecibels (text, typed) && ! approximatelyEqual (std::round (typed * 10.0f) / 10.0f, db))
    {
        if (onGestureStart != nullptr)  onGestureStart();
        setFromUser (typed);
        if (onGestureEnd != nullptr)    onGestureEnd();
    }

    repaint();
}

//==============================================================================
// (a test copy only) The Studio's forms of the strip, drawn off screen for Tests/strip_forms.py: the Song mixer's track
// strip (signed scale, "dB" and "peak", sends with their bright edge, pan without the state note), the same with a
// doubled pan, a folder strip open and closed, a track inside an open folder, the Song master, the same track strip with
// every new form off (as the Mixes tab draws it), and the header's level in its states beside a thin meter. Writes
// strip-forms.png (2x) and strip-forms.json.
namespace
{
struct Gallery final : public Component
{
    std::vector<std::unique_ptr<Component>> items;
    std::vector<std::pair<Rectangle<int>, String>> labels;

    template <typename Type>
    Type& add (std::unique_ptr<Type> item, Rectangle<int> bounds, const String& label)
    {
        auto& ref = *item;
        item->setBounds (bounds);
        addAndMakeVisible (*item);
        labels.push_back ({ bounds.withY (bounds.getY() - 18).withHeight (16).withWidth (jmax (bounds.getWidth(), 150)), label });
        items.push_back (std::move (item));
        return ref;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);
        g.setFont (ui::small());
        g.setColour (ui::text3);

        for (const auto& [area, text] : labels)
            g.drawText (text, area, Justification::bottomLeft, false);
    }
};

struct ThinMeters final : public Component
{
    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg2);
        const auto w = 14.0f;
        ChannelStrip::drawThinMeter (g, { 4.0f, 4.0f, w, (float) getHeight() - 8.0f }, 0.62f, 0.55f, 0.7f, false, true);
        ChannelStrip::drawThinMeter (g, { 24.0f, 4.0f, w, (float) getHeight() - 8.0f }, 0.97f, 1.0f, 1.0f, true, true);
        ChannelStrip::drawThinMeter (g, { 44.0f, (float) getHeight() * 0.5f - 7.0f, (float) getWidth() - 48.0f, w }, 0.8f, 0.75f, 0.85f, false, false);
    }
};

ChannelStrip::Letter letterOf (const String& letter, Colour lit, Colour dim, int state = ChannelStrip::Letter::off)
{
    ChannelStrip::Letter l;
    l.letter = letter;
    l.lit = lit;
    l.dim = dim;
    l.state = state;
    l.helpName = letter == "M" ? "Mute" : "Solo";
    return l;
}

void writeStripGallery (const File& folder)
{
    folder.createDirectory();
    Gallery gallery;
    gallery.setSize (1120, 640);
    auto report = std::make_unique<DynamicObject>();
    const auto stripHeight = 430, top = 30;
    int x = 12;

    const auto songStrip = [&] (const String& name, const String& player, Colour identity, float level, bool newForms)
    {
        auto strip = std::make_unique<ChannelStrip>();
        strip->name = name;
        strip->subName = player;
        strip->identity = identity;
        strip->nameLines = 2;
        strip->letters.add (letterOf ("M", ui::mute, ui::muteDim));
        strip->letters.add (letterOf ("S", ui::solo, ui::soloDim));
        strip->controlRows = true;
        strip->noteRow = ! newForms;
        strip->hasPan = true;
        strip->pan = 0.3f;
        strip->panHelpName = "Pan";
        strip->panHelp = "Left or right. Double-click centre.";
        strip->signedScale = newForms;
        strip->readoutCaptions = newForms;
        strip->faderHelpName = name + " level";
        strip->faderHelp = "How loud " + name + " plays in the song.";
        strip->setFader (level);
        strip->readLevel = [level] { return Decibels::decibelsToGain (level - 6.0f); };

        ChannelStrip::Section effects;
        effects.title = "Effects";
        ChannelStrip::Row eq;
        eq.text = "NBandEQ";
        eq.colour = ui::mon;
        ChannelStrip::Row plus;
        plus.text = "+";
        plus.empty = true;
        effects.rows.add (eq);
        effects.rows.add (plus);

        ChannelStrip::Section sends;
        sends.title = "Sends";
        ChannelStrip::Row reverb;
        reverb.kind = ChannelStrip::Row::Kind::send;
        reverb.text = "Reverb";
        reverb.value = -14.5f;
        reverb.edge = newForms;
        sends.rows.add (reverb);
        sends.rows.add (plus);

        strip->sections = { effects, sends };
        return strip;
    };

    const auto describe = [&] (const String& key, const ChannelStrip& s)
    {
        auto o = std::make_unique<DynamicObject>();
        o->setProperty ("panShown", s.panShown());
        o->setProperty ("pan", s.pan);
        o->setProperty ("fader", s.fader());
        o->setProperty ("faderHeight", s.faderBounds().getHeight());
        o->setProperty ("faderEmpty", s.faderBounds().isEmpty());
        o->setProperty ("noteHeight", s.noteBounds().getHeight());
        o->setProperty ("nameIsCut", s.nameIsCut());
        o->setProperty ("plateLine", s.plateLineText());
        o->setProperty ("arrow", ! s.folderArrowBounds().isEmpty());
        o->setProperty ("letters", s.letters.size());
        o->setProperty ("helpFolder", s.helpOf ("folder").first + " | " + s.helpOf ("folder").second);
        o->setProperty ("helpPan", s.helpOf ("pan").first + " | " + s.helpOf ("pan").second);
        report->setProperty (key, var (o.release()));
    };

    // the Song mixer's track strip, and the same with every new form off (as the Mixes tab would draw it)
    auto& track = gallery.add (songStrip ("Electric", "Yash", Colour (0xfff7a64f), -8.0f, true), { x, top, 84, stripHeight }, "Song mixer track");
    x += 84 + 16;
    auto& plain = gallery.add (songStrip ("Electric", "Yash", Colour (0xfff7a64f), -8.0f, false), { x, top, 84, stripHeight }, "Forms off");
    x += 84 + 16;

    // a doubled pan: a change tried says why, and the stored pan is kept
    auto doubledStrip = songStrip ("Electric", "Yash", Colour (0xfff7a64f), -3.0f, true);
    doubledStrip->panDoubled = true;
    doubledStrip->pan = -0.3f;
    doubledStrip->panDoubledHelpName = "Pan (doubled)";
    doubledStrip->panDoubledHelp = "Electric is doubled: it plays on both sides, so it can't be panned. Its pan, {pan}, is kept.";
    String said;
    doubledStrip->onMessage = [&said] (const String& m) { said = m; };
    auto& doubled = gallery.add (std::move (doubledStrip), { x, top, 84, stripHeight }, "Doubled pan");
    doubled.nudgePan (0.2f);
    report->setProperty ("doubledSaid", said);
    report->setProperty ("doubledPanAfterNudge", doubled.pan);
    x += 84 + 16;

    // the folder strip, open and closed, and a track inside the open one
    const auto sectionsTop = track.sectionsHeight();
    const auto folderStrip = [&] (bool open)
    {
        auto strip = std::make_unique<ChannelStrip>();
        strip->size = ChannelStrip::Size::folder;
        strip->name = "Full band takes";
        strip->subName = "5 tracks";
        strip->nameLines = 2;
        strip->hasFader = false;
        strip->folderOpen = open;
        strip->folderHelpName = "Full band takes";
        strip->folderHelp = "Five tracks, shown as one strip. The meter is the loudest track inside.";
        strip->letters.add (letterOf ("M", ui::mute, ui::muteDim));
        strip->letters.add (letterOf ("S", ui::solo, ui::soloDim, ChannelStrip::Letter::implied));
        strip->controlRows = true;
        strip->noteRow = false;
        strip->readoutCaptions = true;
        strip->readLevel = [] { return Decibels::decibelsToGain (-9.0f); };
        strip->reservedTop = sectionsTop;   // (as the Song mixer will: its buttons and meter in line with the track strips')
        return strip;
    };

    int folderClicks = 0;
    auto openFolder = folderStrip (true);
    openFolder->onFolder = [&folderClicks] (bool) { ++folderClicks; };
    auto& folderOpen = gallery.add (std::move (openFolder), { x, top, 84, stripHeight }, "Folder, open");
    x += 84;
    auto inside = songStrip ("Drums", "Mason", Colour (0xffe5647a), -5.0f, true);
    inside->groupLine = ui::text3;
    auto& insideRef = gallery.add (std::move (inside), { x, top, 84, stripHeight }, "");
    x += 84 + 16;
    auto& folderClosed = gallery.add (folderStrip (false), { x, top, 84, stripHeight }, "Folder, closed");
    x += 84 + 16;

    // the Song master: an output strip, 100 px, its S disabled
    auto master = songStrip ("Song master", "To Main mix", ui::text3, 0.0f, true);
    master->size = ChannelStrip::Size::master;
    master->hasPan = true;
    master->pan = 0.0f;
    master->letters.getReference (1).enabled = false;
    master->sections.resize (1);
    auto& masterRef = gallery.add (std::move (master), { x, top, 100, stripHeight }, "Song master");
    x += 100 + 24;

    // the header's level, in its states
    struct FaderCase { String label; float db; bool automated, showValue, enabled; };
    const FaderCase cases[] {
        { "Header level", -5.0f, false, true, true },
        { "Automated", -2.5f, true, true, true },
        { "Above the top (+15 after migration)", 15.0f, false, true, true },
        { "Off", -60.0f, false, true, true },
        { "Song floor (-144)", -144.0f, false, true, true },
        { "Column under 232 px: no number", -8.0f, false, false, true },
        { "Disabled", -4.0f, false, true, false },
    };

    auto faders = std::make_unique<DynamicObject>();
    int y = top;

    for (const auto& c : cases)
    {
        auto fader = std::make_unique<LevelFader>();
        fader->identity = Colour (0xff5fd38d);
        fader->automated = c.automated;
        fader->showValue = c.showValue;
        fader->setEnabled (c.enabled);
        fader->setValue (c.db);
        auto& f = gallery.add (std::move (fader), { x, y, 200, 18 }, c.label);
        faders->setProperty (c.label, f.valueText());
        y += 46;
    }

    // what the user may do to a level above the top: bring it down, never up
    {
        LevelFader f;
        f.setBounds (0, 0, 200, 18);
        int starts = 0, ends = 0;
        f.onGestureStart = [&starts] { ++starts; };
        f.onGestureEnd = [&ends] { ++ends; };
        f.setValue (15.0f);
        f.nudge (0.5f);
        faders->setProperty ("aboveTopNudgedUp", f.valueText());
        f.nudge (-0.5f);
        faders->setProperty ("aboveTopNudgedDown", f.valueText());
        f.setValue (11.8f);
        f.nudge (0.5f);   // (from under the top, up to the top and no further)
        faders->setProperty ("nearTopNudgedUp", f.valueText());
        faders->setProperty ("gestureStarts", starts);
        faders->setProperty ("gestureEndsBeforeTimer", ends);
    }

    report->setProperty ("faders", var (faders.release()));
    gallery.add (std::make_unique<ThinMeters>(), { x, y + 4, 150, 70 }, "Thin meters (header, folder)");

    // the scale's words
    report->setProperty ("scaleSigned", ChannelStrip::scaleText (12, true) + " " + ChannelStrip::scaleText (6, true) + " " + ChannelStrip::scaleText (0, true)
                                          + " " + ChannelStrip::scaleText (-6, true) + " " + ChannelStrip::scaleText (-60, true));
    report->setProperty ("scaleUnsigned", ChannelStrip::scaleText (12, false) + " " + ChannelStrip::scaleText (-6, false) + " " + ChannelStrip::scaleText (-60, false));

    describe ("track", track);
    describe ("plain", plain);
    describe ("doubled", doubled);
    describe ("folderOpen", folderOpen);
    describe ("inside", insideRef);
    describe ("folderClosed", folderClosed);
    describe ("master", masterRef);

    // a click on the folder's arrow
    if (const auto arrow = folderOpen.folderArrowBounds(); ! arrow.isEmpty())
    {
        const auto at = arrow.getCentre().toFloat();
        folderOpen.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          &folderOpen, &folderOpen, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false));
    }

    report->setProperty ("folderClicks", folderClicks);

    // a send held and dragged 12 px right on the Song mixer's track strip (left held for the picture: outlined, its exact value)
    {
        const auto row = track.rowArea (1, 0);
        const auto at = row.getCentre().toFloat(), to = at.translated (12.0f, 0.0f);
        const auto source = Desktop::getInstance().getMainMouseSource();
        const auto now = Time::getCurrentTime();
        float sent = 0.0f;
        track.onRowValue = [&sent] (int, int, float v) { sent = v; };
        track.mouseDown (MouseEvent (source, at, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &track, &track, now, at, now, 1, false));
        track.mouseDrag (MouseEvent (source, at.translated (6.0f, 0.0f), ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &track, &track, now, at, now, 1, true));
        track.mouseDrag (MouseEvent (source, to, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &track, &track, now, at, now, 1, true));
        report->setProperty ("sendAfterDrag", sent);
    }

    for (int i = 0; i < 3; ++i)   // (the meters' held peaks follow a few paints)
        gallery.createComponentSnapshot (gallery.getLocalBounds(), true, 1.0f);

    const auto image = gallery.createComponentSnapshot (gallery.getLocalBounds(), true, 2.0f);
    const auto png = folder.getChildFile ("strip-forms.png");
    png.deleteFile();

    if (auto out = png.createOutputStream())
        PNGImageFormat().writeImageToStream (image, *out);

    folder.getChildFile ("strip-forms.json").replaceWithText (JSON::toString (var (report.release())));
}
}
