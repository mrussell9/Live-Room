#pragma once

#include "MainComponent.h"

/*  THE PLAYER-TAB STAGE'S LOOK (Design/10-player-tabs.md section 3; the C++ twin of Design/mockups/tokens-tabs.css, the
    same names). Flat charcoal, white line icons, uppercase labels, knobs as a dark face with a thin white value arc,
    thin white meters; colour only where it means something. For the new Stage, its top bar and its footer; the Studio
    keeps ui:: until it is restyled. Drawing only: nothing here reads or changes the engine. */
namespace pt
{
// surfaces: neutral charcoal
const Colour bg0 { 0xff0d0d0d };   // footer bar; meter and fader slots
const Colour bg1 { 0xff141414 };   // the tab row
const Colour bg2 { 0xff1b1b1b };   // the body: top bar, page row, content; the selected tab
const Colour bg3 { 0xff222222 };   // panels
const Colour bg4 { 0xff2b2b2b };   // fields, buttons, unselected tabs
const Colour bg5 { 0xff353535 };   // hover, pressed, the selected row
// lines
const Colour line  { 0xff2a2a2a };
const Colour line2 { 0xff3a3a3a };
const Colour tick  { 0xff4a4a4a };
// text and icons
const Colour text1   { 0xfff2f2f2 };
const Colour text2   { 0xffbdbdbd };
const Colour text3   { 0xff8a8a8a };
const Colour textOff { 0xff555555 };
// meanings
const Colour ok   { 0xff3fd26b };
const Colour rec  { 0xffff3b30 };
const Colour mute { 0xff4c8dff };
const Colour warn { 0xffff9f2e };
// a stretch of time or a band of things chosen (the Studio): white, faint; its edge is a 1 px text1 line
const Colour selFill { 0x1af2f2f2 };
// meters
const Colour meterWell { 0xff0a0a0a };
const Colour meter     { 0xffe9e9e9 };
const Colour meterHot  { 0xffffb35c };
const Colour meterClip { 0xffff3b30 };
const Colour meterPeak { 0xffffffff };
// knobs and faders
const Colour knobFace  { 0xff2a2a2a };
const Colour knobTrack { 0xff3a3a3a };
const Colour knobValue { 0xfff2f2f2 };
const Colour faderSlot { 0xff090909 };
const Colour faderCap  { 0xfff4f4f4 };

// sizes
constexpr int topHeight = 52, tabsHeight = 64, pagesHeight = 96, footHeight = 28, controlHeight = 30;
constexpr float cornerControl = 6.0f, cornerCard = 8.0f;

/** The identity colour of an instrument (only as a 2 px line and on its icon). */
inline Colour identity (InstrumentType type, bool source = false)
{
    if (source) return Colour (0xff8e95a8);

    switch (type)
    {
        case InstrumentType::drums:  return Colour (0xffe5677f);
        case InstrumentType::guitar: return Colour (0xfff2a44e);
        case InstrumentType::bass:   return Colour (0xff4f9bf2);
        case InstrumentType::keys:   return Colour (0xffb38bee);
        case InstrumentType::vocals: return Colour (0xff5fd193);
    }

    return Colour (0xff8e95a8);
}

// type (the mock-up's px; ui::font adds its type step)
inline Font font (float px, ui::Weight w = ui::Weight::regular)   { return ui::font (px - ui::typeStep, w); }
inline Font label()    { return pt::font (12.0f, ui::Weight::bold).withExtraKerningFactor (0.04f); }    // LABELS, uppercase
inline Font caption()  { return pt::font (11.0f, ui::Weight::medium); }
inline Font body()     { return pt::font (13.0f); }
inline Font value()    { return pt::font (13.0f, ui::Weight::bold); }
inline Font name()     { return pt::font (14.0f, ui::Weight::medium); }
inline Font tabName()  { return pt::font (13.0f, ui::Weight::bold).withExtraKerningFactor (0.08f); }   // uppercase
inline Font title()    { return pt::font (20.0f, ui::Weight::bold).withExtraKerningFactor (0.10f); }   // uppercase
inline Font big()      { return ui::numbers (27.0f, ui::Weight::medium); }
inline Font numbers (float px, ui::Weight w = ui::Weight::regular)   { return ui::numbers (px - ui::typeStep, w); }

inline int width (const Font& f, const String& s)   { return (int) std::ceil (GlyphArrangement::getStringWidth (f, s)); }

/** Upper-case words in a label's type. */
inline void drawLabel (Graphics& g, const String& text, Rectangle<int> area, Colour c = text1, Justification j = Justification::centredLeft, Font f = label())
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (text.toUpperCase(), area, j, true);
}

/** The value read-out of a knob or meter: the number in white, the unit small and grey. */
inline void drawValue (Graphics& g, const String& number, const String& unit, Rectangle<int> area, Justification j, Font numberFont = pt::numbers (14.0f, ui::Weight::medium), Colour c = text1)
{
    const auto unitFont = caption();
    const auto w = width (numberFont, number) + (unit.isNotEmpty() ? 2 + width (unitFont, unit) : 0);
    auto r = area.withSizeKeepingCentre (w, area.getHeight());

    if (j.testFlags (Justification::left))        r.setX (area.getX());
    else if (j.testFlags (Justification::right))  r.setX (area.getRight() - w);

    g.setColour (c);
    g.setFont (numberFont);
    g.drawText (number, r.removeFromLeft (width (numberFont, number)), Justification::centredLeft, false);

    if (unit.isNotEmpty())
    {
        r.removeFromLeft (2);
        g.setColour (text3);
        g.setFont (unitFont);
        g.drawText (unit, r.withTrimmedTop (roundToInt ((numberFont.getHeight() - unitFont.getHeight()) * 0.35f)), Justification::centredLeft, false);
    }
}

/** A knob: a dark disc, a 270-degree grey track, a white value arc from `zero` (0..1 of the travel; 0.5 for values that
    sit either side of nothing) and a white pointer line. */
inline void drawKnob (Graphics& g, Rectangle<float> area, float position, float zero = 0.0f, bool enabled = true, bool over = false)
{
    const auto size = jmin (area.getWidth(), area.getHeight());
    const auto box = area.withSizeKeepingCentre (size, size);
    const auto c = box.getCentre();
    const auto stroke = jmax (2.0f, size / 22.0f);
    const auto r = size * 0.5f - stroke;
    const auto start = MathConstants<float>::pi * 0.75f, travel = MathConstants<float>::pi * 1.5f;   // (from 7:30 round to 4:30; JUCE angles run clockwise from 12)
    const auto at = [&] (float p) { return -start + travel * jlimit (0.0f, 1.0f, p); };

    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, at (0.0f), at (1.0f), true);
    g.setColour (knobTrack);
    g.strokePath (track, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));

    const auto face = box.reduced (stroke * 2.6f);
    g.setColour (over && enabled ? knobFace.brighter (0.12f) : knobFace);
    g.fillEllipse (face);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawEllipse (face.reduced (0.5f), 1.0f);

    const auto colour = enabled ? knobValue : textOff;

    if (std::abs (position - zero) > 0.002f)
    {
        Path value;
        value.addCentredArc (c.x, c.y, r, r, 0.0f, at (jmin (zero, position)), at (jmax (zero, position)), true);
        g.setColour (colour);
        g.strokePath (value, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // the pointer runs from the centre out to the face's edge, so even a small knob reads as a hand pointing at a value,
    // never as a dash (a minus sign) beside the centre (step a's pictures: In the Main mix at 0 dB read as "-")
    const auto angle = at (position);
    const auto outer = face.getWidth() * 0.5f - 1.0f;
    const auto thickness = jmax (2.0f, stroke * 0.9f);
    g.setColour (colour);
    g.drawLine (Line<float> (c, c.getPointOnCircumference (outer, angle)), thickness);
    g.fillEllipse (Rectangle<float> (thickness * 2.0f, thickness * 2.0f).withCentre (c));
}

/** A white-outline toggle pill (on: filled; `onColour` for a meaning, as blue for mute). */
inline void drawToggle (Graphics& g, Rectangle<float> area, bool on, Colour onColour = text1, bool enabled = true)
{
    const auto box = area.withSizeKeepingCentre (34.0f, 20.0f);
    const auto colour = enabled ? (on ? onColour : text2) : textOff;
    g.setColour (on ? onColour.withAlpha (enabled ? 1.0f : 0.4f) : bg0);
    g.fillRoundedRectangle (box, 10.0f);
    g.setColour (colour);
    g.drawRoundedRectangle (box.reduced (0.75f), 10.0f - 0.75f, 1.5f);
    const auto knob = Rectangle<float> (12.0f, 12.0f).withCentre ({ on ? box.getRight() - 10.0f : box.getX() + 10.0f, box.getCentreY() });
    g.setColour (on ? bg0 : colour);
    g.fillEllipse (knob);
}

/** Where a level stands on a meter: linear in dB from -60 to 0. */
inline float meterAt (float gain)   { return ui::meterPosition (gain); }

/** The white meter: white up to 6 dB below full scale, amber above, red in the top dB; a peak line. */
inline void drawMeter (Graphics& g, Rectangle<float> bar, float position, bool vertical, float peak = -1.0f, bool dim = false)
{
    g.setColour (meterWell);
    g.fillRect (bar);
    const auto hot = 1.0f - 6.0f / 60.0f, clip = 1.0f - 1.0f / 60.0f;

    const auto zone = [&] (float from, float to, Colour colour)
    {
        to = jmin (to, position);

        if (to <= from)
            return;

        g.setColour (dim ? colour.withAlpha (0.45f) : colour);
        g.fillRect (vertical ? bar.withTop (bar.getBottom() - bar.getHeight() * to).withBottom (bar.getBottom() - bar.getHeight() * from)
                             : bar.withLeft (bar.getX() + bar.getWidth() * from).withRight (bar.getX() + bar.getWidth() * to));
    };

    zone (0.0f, hot, meter);
    zone (hot, clip, meterHot);
    zone (clip, 1.0f, meterClip);

    if (peak > 0.005f)
    {
        g.setColour (meterPeak);
        g.fillRect (vertical ? Rectangle<float> (bar.getX(), bar.getBottom() - bar.getHeight() * peak, bar.getWidth(), 1.0f)
                             : Rectangle<float> (bar.getX() + bar.getWidth() * peak - 1.0f, bar.getY(), 1.5f, bar.getHeight()));
    }
}

/** The lit-cap fader's cap. */
inline void drawFaderCap (Graphics& g, Rectangle<float> cap, bool active, bool enabled)
{
    if (enabled)
    {
        g.setColour (Colours::white.withAlpha (active ? 0.35f : 0.18f));
        g.fillRoundedRectangle (cap.expanded (3.0f), 4.0f);
    }

    g.setColour (enabled ? faderCap : text3);
    g.fillRoundedRectangle (cap, 2.0f);
    g.setColour (bg5);
    g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 8.0f, 1.0f));   // (one line across: where the level reads)
}

/** A panel: bg3 with an 8 px corner. */
inline void drawPanel (Graphics& g, Rectangle<int> area, Colour fill = bg3)
{
    g.setColour (fill);
    g.fillRoundedRectangle (area.toFloat(), cornerCard);
}

/** A button of the look: a dark field with uppercase words (outlined: a line round it). */
inline void drawButton (Graphics& g, Rectangle<int> area, const String& text, bool enabled, bool over, bool outlined = true, bool lit = false, Colour textColour = text1)
{
    const auto box = area.toFloat().reduced (0.5f);

    if (lit)
    {
        g.setColour (text1);
        g.fillRoundedRectangle (box, cornerControl);
    }
    else if (outlined || over)
    {
        g.setColour (over && enabled ? bg5 : bg4.withAlpha (outlined ? 1.0f : 0.0f));
        g.fillRoundedRectangle (box, cornerControl);
    }

    if (outlined && ! lit)
    {
        g.setColour (line2);
        g.drawRoundedRectangle (box, cornerControl, 1.0f);
    }

    drawLabel (g, text, area, ! enabled ? textOff : lit ? bg0 : textColour, Justification::centred);
}

//==============================================================================
/** The line icons (drawn for Live Room on a 24 grid, scaled to the area; 1.75 px at 24). */
enum class Icon { input, plugins, mix, output, speaker, guitar, acoustic, bass, drums, keys, voice, source, plus, more, headphones, phone, settings, metronome, scene, chevronLeft, chevronRight, chevronDown, window, check, play, stop,
                  socket, amp, diBox, module, speakerOn, speakerMuted, moreMe, midi, headphonesOff, band, power, expand, wave, person, turnBack,
                  effect, delay, reverb, compressor, eq, drive, close, lock };

inline void drawIcon (Graphics& g, Icon icon, Rectangle<float> area, Colour colour, float stroke = 1.75f)
{
    const auto size = jmin (area.getWidth(), area.getHeight());
    const auto box = area.withSizeKeepingCentre (size, size);
    const auto k = size / 24.0f;
    const auto P = [&] (float x, float y) { return Point<float> (box.getX() + x * k, box.getY() + y * k); };
    Path p;
    bool fill = false;

    const auto rect = [&] (float x, float y, float w, float h, float r) { p.addRoundedRectangle (P (x, y).x, P (x, y).y, w * k, h * k, r * k); };
    const auto line = [&] (float x1, float y1, float x2, float y2) { p.startNewSubPath (P (x1, y1)); p.lineTo (P (x2, y2)); };
    const auto circle = [&] (float x, float y, float r) { p.addEllipse (P (x - r, y - r).x, P (x - r, y - r).y, 2 * r * k, 2 * r * k); };
    const auto arc = [&] (float x, float y, float r, float from, float to) { p.addCentredArc (P (x, y).x, P (x, y).y, r * k, r * k, 0.0f, from, to, true); };
    const auto pi = MathConstants<float>::pi;

    switch (icon)
    {
        case Icon::input:      // a jack plug lying down: the tip, the sleeve, the lead
            line (2, 12, 6, 12); rect (6, 9, 4, 6, 1); rect (10, 10, 6, 4, 0.5f); line (16, 12, 19, 12); line (19, 10.5f, 19, 13.5f); line (19, 12, 22, 12);
            break;
        case Icon::plugins:    // three modules side by side, each with a knob
            rect (2.5f, 5, 6, 14, 1); rect (9.5f, 5, 5, 14, 1); rect (15.5f, 5, 6, 14, 1);
            circle (5.5f, 9, 1.4f); circle (12, 9, 1.2f); circle (18.5f, 9, 1.4f);
            line (5.5f, 13, 5.5f, 16); line (12, 13, 12, 16); line (18.5f, 13, 18.5f, 16);
            break;
        case Icon::mix:        // three faders
            line (6, 3, 6, 21); line (12, 3, 12, 21); line (18, 3, 18, 21);
            rect (4, 13, 4, 3, 0.8f); rect (10, 7, 4, 3, 0.8f); rect (16, 11, 4, 3, 0.8f);
            break;
        case Icon::output:
        case Icon::headphones: // a headband and two cups
            arc (12, 13, 8, -pi * 0.5f, pi * 0.5f); rect (3, 13, 4, 7, 1.5f); rect (17, 13, 4, 7, 1.5f);
            break;
        case Icon::speaker:    // a cabinet with a woofer and a tweeter
            rect (5, 2.5f, 14, 19, 2); circle (12, 7.5f, 1.8f); circle (12, 15, 3.6f);
            break;
        case Icon::guitar:     // a body and a neck going up to the right
        case Icon::acoustic:
            circle (8, 16, 4.6f); circle (11.5f, 12.5f, 3.2f); line (13, 11, 20.5f, 3.5f); line (19, 2.5f, 21.5f, 5);
            if (icon == Icon::acoustic) circle (9, 15, 1.4f); else line (6.5f, 17.5f, 9.5f, 14.5f);
            break;
        case Icon::bass:       // a longer neck, a smaller body
            circle (7, 17, 4); circle (10, 14, 2.8f); line (11.5f, 12.5f, 21.5f, 2.5f); line (20, 1.8f, 22.5f, 4.3f); line (5, 19, 8, 16);
            break;
        case Icon::drums:      // a drum seen from the front, two sticks
            p.addEllipse (P (4, 8).x, P (4, 8).y, 16 * k, 5 * k); line (4, 10.5f, 4, 18); line (20, 10.5f, 20, 18);
            arc (12, 18, 8, pi * 0.5f, pi * 1.5f); line (8, 2.5f, 11, 8.5f); line (16, 2.5f, 13, 8.5f);
            break;
        case Icon::keys:       // a keyboard
            rect (2, 6, 20, 12, 1.5f); line (6, 6, 6, 18); line (10, 6, 10, 18); line (14, 6, 14, 18); line (18, 6, 18, 18);
            break;
        case Icon::voice:      // a microphone
            rect (9, 2.5f, 6, 11, 3); arc (12, 10, 6, pi * 0.5f, pi * 1.5f); line (12, 16, 12, 21); line (8.5f, 21, 15.5f, 21);
            break;
        case Icon::source:     // a tablet with a note
            rect (5, 2.5f, 14, 19, 2); circle (10.5f, 15, 1.8f); line (12.3f, 15, 12.3f, 8); line (12.3f, 8, 15, 9);
            break;
        case Icon::plus:       line (12, 5, 12, 19); line (5, 12, 19, 12); break;
        case Icon::more:       circle (12, 5.5f, 1.3f); circle (12, 12, 1.3f); circle (12, 18.5f, 1.3f); fill = true; break;
        case Icon::phone:      rect (7, 2.5f, 10, 19, 2); line (10.5f, 18.5f, 13.5f, 18.5f); break;
        case Icon::settings:   circle (12, 12, 3); for (int i = 0; i < 8; ++i) { const auto a = (float) i * pi / 4.0f; line (12 + 6 * std::sin (a), 12 - 6 * std::cos (a), 12 + 9 * std::sin (a), 12 - 9 * std::cos (a)); } circle (12, 12, 6); break;
        case Icon::metronome:  p.startNewSubPath (P (8, 21)); p.lineTo (P (10, 3)); p.lineTo (P (14, 3)); p.lineTo (P (16, 21)); p.closeSubPath(); line (12, 15, 17, 6); break;
        case Icon::scene:      line (8, 6, 20, 6); line (8, 12, 20, 12); line (8, 18, 20, 18); circle (4.5f, 6, 0.8f); circle (4.5f, 12, 0.8f); circle (4.5f, 18, 0.8f); break;
        case Icon::chevronLeft:  line (15, 5, 8, 12); line (8, 12, 15, 19); break;
        case Icon::chevronRight: line (9, 5, 16, 12); line (16, 12, 9, 19); break;
        case Icon::chevronDown:  line (6, 9, 12, 15); line (12, 15, 18, 9); break;
        case Icon::window:     rect (3, 4, 18, 16, 2); line (3, 8.5f, 21, 8.5f); break;
        case Icon::check:      line (4, 12.5f, 9.5f, 18); line (9.5f, 18, 20, 6); break;
        case Icon::play:       p.addTriangle (P (7, 4), P (19, 12), P (7, 20)); fill = true; break;
        case Icon::stop:       rect (6, 6, 12, 12, 1); fill = true; break;
        // (Revision E's chain: Design/mockups/simple.html)
        case Icon::socket:     circle (12, 12, 8.5f); circle (12, 12, 3); break;   // an input or output socket, seen from the front
        case Icon::amp:        // an amp head: three knobs, a grille
            rect (2.5f, 4, 19, 16, 2); circle (6.5f, 7.5f, 0.9f); circle (9.5f, 7.5f, 0.9f); circle (12.5f, 7.5f, 0.9f);
            line (2.5f, 10.5f, 21.5f, 10.5f); line (5.5f, 13.8f, 18.5f, 13.8f); line (5.5f, 16.8f, 18.5f, 16.8f);
            break;
        case Icon::diBox:      rect (2.5f, 7, 19, 10, 2); circle (7, 12, 1.8f); circle (17, 12, 1.8f); line (8.8f, 12, 15.2f, 12); break;
        case Icon::module:     rect (2.5f, 6, 19, 12, 2); line (6, 9.5f, 6, 14.5f); line (9, 9.5f, 9, 14.5f); circle (14.5f, 12, 1.8f); circle (18.5f, 12, 1.2f); break;
        case Icon::speakerOn:
        case Icon::speakerMuted:
            p.startNewSubPath (P (3.5f, 9)); p.lineTo (P (7.5f, 9)); p.lineTo (P (12.5f, 5)); p.lineTo (P (12.5f, 19)); p.lineTo (P (7.5f, 15)); p.lineTo (P (3.5f, 15)); p.closeSubPath();
            if (icon == Icon::speakerMuted)   { line (15.5f, 9.5f, 20.5f, 14.5f); line (20.5f, 9.5f, 15.5f, 14.5f); }
            else                              { arc (13, 12, 3.6f, pi * 0.25f, pi * 0.75f); arc (13, 12, 7.2f, pi * 0.25f, pi * 0.75f); }
            break;
        case Icon::moreMe:     circle (9, 7.5f, 3.4f); arc (9, 21, 7, -pi * 0.5f, pi * 0.5f); line (18.5f, 14, 18.5f, 3.5f); line (15.5f, 6.5f, 18.5f, 3.5f); line (18.5f, 3.5f, 21.5f, 6.5f); break;
        case Icon::midi:       circle (12, 12, 9); circle (7.2f, 12.5f, 0.8f); circle (8.6f, 8.2f, 0.8f); circle (12, 6.6f, 0.8f); circle (15.4f, 8.2f, 0.8f); circle (16.8f, 12.5f, 0.8f); line (10.5f, 18, 13.5f, 18); break;
        case Icon::headphonesOff:
            arc (12, 13, 8, -pi * 0.5f, pi * 0.5f); rect (3, 13, 4, 7, 1.5f); rect (17, 13, 4, 7, 1.5f); line (3, 3, 21, 21);
            break;
        case Icon::band:       rect (3, 3, 7.5f, 7.5f, 1.5f); rect (13.5f, 3, 7.5f, 7.5f, 1.5f); rect (3, 13.5f, 7.5f, 7.5f, 1.5f); rect (13.5f, 13.5f, 7.5f, 7.5f, 1.5f); break;
        case Icon::power:      arc (12, 13, 7.5f, pi * 0.22f, pi * 1.78f); line (12, 3, 12, 11); break;
        case Icon::expand:     line (14, 4, 20, 4); line (20, 4, 20, 10); line (20, 4, 13.5f, 10.5f); line (4, 14, 4, 20); line (4, 20, 10, 20); line (4, 20, 10.5f, 13.5f); break;
        case Icon::wave:
            p.startNewSubPath (P (1.5f, 12));
            for (int i = 1; i <= 42; ++i) { const auto x = 1.5f + (float) i * 0.5f; p.lineTo (P (x, 12.0f - 4.5f * std::sin ((x - 1.5f) / 21.0f * pi * 4.0f))); }
            break;
        case Icon::person:     circle (12, 8, 4); arc (12, 22, 8, -pi * 0.5f, pi * 0.5f); break;
        case Icon::turnBack:   arc (12, 12, 7.5f, -pi * 0.9f, pi * 0.55f); line (5, 6, 4.4f, 10.6f); line (4.4f, 10.6f, 8.8f, 9.6f); break;
        // an instrument's effects (Design/mockups/chain-left.html): a pedal, and the kinds a name tells
        case Icon::effect:     rect (5, 3, 14, 18, 2.5f); circle (12, 8.5f, 2.5f); rect (8.5f, 14.5f, 7, 3.5f, 1); break;
        case Icon::delay:      line (3, 6, 3, 18); line (8, 8, 8, 16); line (12.5f, 9.5f, 12.5f, 14.5f); line (16.5f, 10.5f, 16.5f, 13.5f); line (20, 11.3f, 20, 12.7f); break;
        case Icon::reverb:     circle (5, 12, 1.4f); arc (5, 12, 5, pi * 0.25f, pi * 0.75f); arc (5, 12, 9.5f, pi * 0.28f, pi * 0.72f); arc (5, 12, 14, pi * 0.3f, pi * 0.7f); break;
        case Icon::compressor: line (12, 2.5f, 12, 9); line (8.5f, 6, 12, 9.5f); line (15.5f, 6, 12, 9.5f); line (4, 12, 20, 12);
                               line (12, 21.5f, 12, 15); line (8.5f, 18, 12, 14.5f); line (15.5f, 18, 12, 14.5f); break;
        case Icon::eq:         line (6, 4, 6, 20); line (12, 4, 12, 20); line (18, 4, 18, 20); rect (4, 13, 4, 3, 1); rect (10, 7, 4, 3, 1); rect (16, 11, 4, 3, 1); break;
        case Icon::drive:      p.startNewSubPath (P (3, 15)); p.lineTo (P (7, 15)); p.lineTo (P (9, 7)); p.lineTo (P (15, 7)); p.lineTo (P (17, 15)); p.lineTo (P (21, 15)); break;
        case Icon::close:      line (6, 6, 18, 18); line (18, 6, 6, 18); break;
        case Icon::lock:       rect (5.5f, 11, 13, 10, 2); arc (12, 11, 4, -pi * 0.5f, pi * 0.5f); line (8, 11, 8, 8.5f); line (16, 11, 16, 8.5f); break;
    }

    g.setColour (colour);

    if (fill)  g.fillPath (p);
    else       g.strokePath (p, PathStrokeType (stroke * jmax (0.75f, k), PathStrokeType::curved, PathStrokeType::rounded));
}

/** The icon for an instrument. */
inline Icon iconFor (const Member& m)
{
    if (m.source)                              return Icon::source;

    switch (m.type)
    {
        case InstrumentType::drums:  return Icon::drums;
        case InstrumentType::guitar: return m.isAcoustic() ? Icon::acoustic : Icon::guitar;
        case InstrumentType::bass:   return Icon::bass;
        case InstrumentType::keys:   return Icon::keys;
        case InstrumentType::vocals: return Icon::voice;
    }

    return Icon::guitar;
}

/** The icon for an effect, from its plugin's name and kind (a pedal when the name says nothing). */
inline Icon iconForEffect (const PluginDescription& d)
{
    const auto words = (d.name + " " + d.category + " " + d.descriptiveName).toLowerCase();
    const auto has = [&] (std::initializer_list<const char*> list) { for (auto* w : list) if (words.contains (w)) return true;  return false; };

    if (has ({ "delay", "echo", "tape" }))                               return Icon::delay;
    if (has ({ "reverb", "verb", "hall", "plate", "room", "spring" }))   return Icon::reverb;
    if (has ({ "comp", "limit", "squeez", "dynamics" }))                 return Icon::compressor;
    if (has ({ "eq", "equal", "filter", "tone" }))                       return Icon::eq;
    if (has ({ "drive", "dist", "fuzz", "boost", "sat" }))               return Icon::drive;
    return Icon::effect;
}

/** A component tree drawn in this look by the app's LookAndFeel (BandLook, Main.cpp): its JUCE buttons, switches, menus,
    fields and sliders (the Studio, 2026-12-17: "the same new style as the stage"). Set on the tree's top; read going up. */
inline const Identifier treeId { "ptLook" };
inline void markTree (Component& c)   { c.getProperties().set (treeId, true); }
inline bool inTree (const Component* c)
{
    for (; c != nullptr; c = c->getParentComponent())
        if (c->getProperties()[treeId])
            return true;

    return false;
}

/** While a pt strip is painting, ChannelStrip and ui::drawMeter draw in this look (set by ChannelStrip::paint when its
    `ptLook` is on; message thread only). */
inline bool& painting()   { static bool on = false; return on; }
}
