#include "GuideCaption.h"

using namespace firstrun;

namespace
{
double now()   { return Time::getMillisecondCounterHiRes(); }

// the caption's type and colours (Design/mockups/first-run-b.html, .cap)
Font labelFont()   { return pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f); }
Font titleFont()   { return pt::font (14.0f, ui::Weight::bold); }
Font lineFont()    { return pt::font (13.0f); }
Font noteFont()    { return pt::font (12.0f); }
Font causeFont()   { return pt::font (12.5f); }
Font trailFont()   { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f); }
Font buttonFont()  { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f); }
Font lightFont()   { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f); }
Font linkFont()    { return pt::font (12.0f, ui::Weight::bold); }

const Colour titleInk { 0xff111111 }, lineInk { 0xff2b2b2b }, labelInk { 0xff6b6b6b }, noteInk { 0xff5c5c5c },
             trailInk { 0xff777777 }, sepInk { 0xffaaaaaa }, okInk { 0xff178a3a }, lightOff { 0xffc4c4c4 }, lightOn { 0xff2fb35a },
             buttonLine { 0xff2a2a2a }, linkLine { 0xff888888 };

constexpr int padTop = 11, padBottom = 12, padSide = 14, buttonHeight = 26, arrowDepth = 9;

AttributedString textOf (const String& text, Font f, Colour c, float lineHeight)
{
    AttributedString a;
    a.setWordWrap (AttributedString::byWord);
    a.setJustification (Justification::topLeft);
    a.setLineSpacing (jmax (0.0f, lineHeight - f.getHeight()));
    a.append (text, f, c);
    return a;
}

int heightOf (const AttributedString& a, int width)
{
    TextLayout layout;
    layout.createLayout (a, (float) width);
    return (int) std::ceil (layout.getHeight());
}

void draw (Graphics& g, const AttributedString& a, Rectangle<int> area)
{
    TextLayout layout;
    layout.createLayout (a, (float) area.getWidth());
    layout.draw (g, area.toFloat());
}

/** A cause's text with K and Space drawn as key caps ("Press K, then Space: ..."): two rows, so it never runs out. */
void drawKeysCause (Graphics& g, Rectangle<int> area)
{
    auto x = (float) area.getX();
    auto y = (float) area.getY() + 8.0f;
    const auto text = [&] (const String& w)
    {
        g.setColour (lineInk);
        g.setFont (causeFont());
        g.drawText (w, Rectangle<float> (x, y - 8.0f, (float) pt::width (causeFont(), w) + 1.0f, 16.0f), Justification::centredLeft, false);
        x += (float) pt::width (causeFont(), w);
    };
    const auto key = [&] (const String& k)
    {
        const auto kf = pt::font (11.0f, ui::Weight::bold);
        const auto kw = jmax (20.0f, (float) pt::width (kf, k) + 10.0f);
        const auto box = Rectangle<float> (x + 2.0f, y - 8.0f, kw, 17.0f);
        g.setColour (Colours::white);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (Colour (0xff9a9a9a));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (titleInk);
        g.setFont (kf);
        g.drawText (k, box, Justification::centred, false);
        x += kw + 4.0f;
    };

    text ("Press "); key ("K"); text (", then "); key ("Space"); text (": you should hear a click.");
    x = (float) area.getX();
    y += 20.0f;
    text ("Press "); key ("Space"); text (" again to stop.");
}

int buttonWidth (const firstrun::Button& b)   { return pt::width (buttonFont(), b.text.toUpperCase()) + 25; }
}

//==============================================================================
String GuideCaption::Content::layoutKey() const
{
    String k;
    k << label << "|" << tick << "|" << title << "|" << line << "|" << note << "|" << (int) blocked << "|" << width << "|" << trail.joinIntoString (">") << "@" << trailAt
      << "|" << (int) showMe << (int) backToList << (int) closable << "|";

    for (auto& l : lights)   k << l.name << ";";
    for (auto& c : causes)   k << c.strong << c.rest << (int) c.seen << (int) c.keys << ";";
    for (auto& b : buttons)  k << b.text << (int) b.main << ";";

    return k;
}

String GuideCaption::sideWord (Side s)
{
    switch (s)
    {
        case Side::below: return "below";
        case Side::above: return "above";
        case Side::right: return "right";
        case Side::left:  return "left";
        case Side::none:  break;
    }

    return "none";
}

//==============================================================================
GuideCaption::GuideCaption()
{
    setOpaque (false);
    setWantsKeyboardFocus (false);            // (never focusable: the rail is the guide's keyboard home, B5)
    setMouseClickGrabsKeyboardFocus (false);
    setRepaintsOnMouseActivity (true);
    setInterceptsMouseClicks (true, false);
    getProperties().set ("liveroom.composeInShots", true);   // (a test copy's pictures draw it where it floats: StudioTest.cpp, shot)
    setTitle ("Setup guide");
    setVisible (false);
}

GuideCaption::~GuideCaption() = default;

void GuideCaption::setContent (const Content& c)
{
    auto lightsChanged = c.lights.size() != words.lights.size();

    for (size_t i = 0; ! lightsChanged && i < c.lights.size(); ++i)
        lightsChanged = c.lights[i].on != words.lights[i].on || c.lights[i].red != words.lights[i].red;

    const auto key = c.layoutKey();
    const auto laidWidth = words.width;   // (layOut may have widened it: kept while the words are the same)
    words = c;

    if (key == shownKey)
        words.width = laidWidth;

    if (key != shownKey)
    {
        shownKey = key;
        layOut();
        repaint();
    }
    else if (lightsChanged)
    {
        repaint();
    }
}

void GuideCaption::layOut()
{
    hits.clear();
    buttonAreas.clear();
    causeAreas.clear();
    causeLinks.clear();
    showMeArea = backArea = {};

    const auto left = words.blocked ? 18 : padSide;

    // Show me alone goes at the right end of the trail line: a caption a little wider (up to 380) to hold both on one
    // line, never narrower than it was given
    if (words.showMe && words.buttons.empty() && ! words.backToList && ! words.trail.isEmpty() && words.width >= 300)
    {
        auto trailW = 0;

        for (int i = 0; i < words.trail.size(); ++i)
            trailW += (i > 0 ? 18 : 0) + 2 + pt::width (i == words.trailAt ? pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f) : trailFont(),
                                                        words.trail[i].toUpperCase());

        const auto needed = left + trailW + 16 + pt::width (linkFont(), "Show me") + 4 + padSide;
        words.width = jlimit (words.width, jmax (words.width, 380), needed);
    }

    const auto inner = words.width - left - padSide;
    auto y = padTop;

    labelArea = { left, y, inner - 18, 14 };
    y += 14 + 3;

    const auto title = textOf (words.title, titleFont(), titleInk, 19.0f);
    const auto th = heightOf (title, inner - 18);
    titleArea = { left, y, inner - 18, th };
    y += th;

    lineArea = {};

    if (words.line.isNotEmpty())
    {
        y += 3;
        const auto lh = heightOf (textOf (words.line, lineFont(), lineInk, 18.0f), inner);
        lineArea = { left, y, inner, lh };
        y += lh;
    }

    lightsArea = {};

    if (! words.lights.empty())
    {
        y += 8;
        const auto h = (int) words.lights.size() * 15 + ((int) words.lights.size() - 1) * 4;
        lightsArea = { left, y, inner, h };
        y += h;
    }

    causesArea = {};

    if (! words.causes.empty())
    {
        y += 8;
        const auto top = y;

        for (size_t i = 0; i < words.causes.size(); ++i)
        {
            const auto& c = words.causes[i];
            const auto linkW = c.seen ? pt::width (linkFont(), "Show me") + 10 : 0;
            const auto textW = inner - 15 - linkW;
            int h = 16;

            if (c.keys)
            {
                h = 38;
            }
            else
            {
                AttributedString a;
                a.setWordWrap (AttributedString::byWord);
                a.setLineSpacing (16.0f - causeFont().getHeight());
                if (c.strong.isNotEmpty()) a.append (c.strong, pt::font (12.5f, ui::Weight::bold), titleInk);
                a.append (c.rest, causeFont(), lineInk);
                h = jmax (16, heightOf (a, textW));
            }

            causeAreas.push_back ({ left + 15, y, textW, h });
            causeLinks.push_back (c.seen ? Rectangle<int> (left + inner - linkW + 10, y, linkW - 10, 16) : Rectangle<int>());

            if (c.seen)
            {
                Hit hit;
                hit.area = causeLinks.back().expanded (3, 2);
                hit.action = Action::showMe;
                hit.cause = (int) i;
                hit.name = "Show me";
                hit.help = "Opens the screen where this is set and points at it. Nothing is changed for you.";
                hits.push_back (hit);
            }

            y += h + 5;
        }

        y -= 5;
        causesArea = { left, top, inner, y - top };
    }

    noteArea = {};

    if (words.note.isNotEmpty())
    {
        y += 6;
        const auto nh = heightOf (textOf (words.note, noteFont(), noteInk, 16.0f), inner);
        noteArea = { left, y, inner, nh };
        y += nh;
    }

    trailArea = {};
    auto showMeOnTrail = false;

    if (! words.trail.isEmpty())
    {
        y += 8;
        trailArea = { left, y, inner, 15 };

        // Show me alone: at the right end of the trail line, not on a row of its own (review: no blank row)
        if (words.showMe && words.buttons.empty() && ! words.backToList)
        {
            auto trailW = 0;

            for (int i = 0; i < words.trail.size(); ++i)
                trailW += (i > 0 ? 18 : 0) + 2 + pt::width (i == words.trailAt ? pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f) : trailFont(),
                                                            words.trail[i].toUpperCase());

            const auto linkW = pt::width (linkFont(), "Show me") + 4;

            if (trailW + 16 + linkW <= inner)
            {
                showMeOnTrail = true;
                showMeArea = { left + inner - linkW, y - 5, linkW, 25 };
                Hit hit;
                hit.area = showMeArea;
                hit.action = Action::showMe;
                hit.name = "Show me";
                hit.help = "Does the clicks for you, to the place where this is done. Nothing is changed for you.";
                hits.push_back (hit);
            }
        }

        y += 15;
    }

    buttonsArea = {};

    if (! words.buttons.empty() || (words.showMe && ! showMeOnTrail) || words.backToList)
    {
        y += 10;
        auto x = left;
        auto rowTop = y;
        const auto linkW = words.showMe && ! showMeOnTrail ? pt::width (linkFont(), "Show me") + 4 : 0;

        if (words.backToList)
        {
            const String back = String::fromUTF8 ("\xe2\x80\xb9 Back to the list");
            backArea = { x, y, pt::width (linkFont(), back) + 4, buttonHeight };
            Hit hit;
            hit.area = backArea;
            hit.action = Action::backToList;
            hit.name = "Back to the list";
            hit.help = "The list of things to check again.";
            hits.push_back (hit);
            x = backArea.getRight() + 12;
        }

        for (auto& b : words.buttons)
        {
            const auto w = buttonWidth (b);

            if (x > left && x + w > left + inner - linkW)
            {
                x = left;
                y += buttonHeight + 8;
            }

            buttonAreas.push_back ({ x, y, w, buttonHeight });
            Hit hit;
            hit.area = buttonAreas.back();
            hit.action = b.action;
            hit.name = b.text;
            hit.help = b.action == Action::heard ? "Only you can tell: Live Room can see sound going out, not reaching your ears."
                     : b.action == Action::next ? "The next step (this one may be left as it is)."
                     : String();
            hits.push_back (hit);
            x += w + 8;
        }

        if (words.showMe && ! showMeOnTrail)
        {
            showMeArea = { left + inner - linkW, y, linkW, buttonHeight };
            Hit hit;
            hit.area = showMeArea;
            hit.action = Action::showMe;
            hit.name = "Show me";
            hit.help = "Does the clicks for you, to the place where this is done. Nothing is changed for you.";
            hits.push_back (hit);
        }

        y += buttonHeight;
        buttonsArea = { left, rowTop, inner, y - rowTop };
    }

    closeArea = {};

    if (words.closable)
    {
        closeArea = { words.width - 8 - 18, 7, 18, 18 };
        Hit hit;
        hit.area = closeArea.expanded (3);
        hit.action = Action::hide;
        hit.name = "Hide this for now";
        hit.help = words.hideHelp;
        hits.push_back (hit);
    }

    panelHeight = y + padBottom;
}

//==============================================================================
GuideCaption::Placement GuideCaption::place (Rectangle<int> ring, const StringArray& sides, const Array<Rectangle<int>>& keepClear, Rectangle<int> window, Point<int> size)
{
    constexpr int gap = 10, edge = 8, corner = 16;
    const auto w = size.x, h = size.y;
    const auto cx = ring.getCentreX(), cy = ring.getCentreY();
    const auto clampX = [&] (int x) { return jmax (window.getX() + edge, jmin (window.getRight() - w - edge, x)); };
    const auto clampY = [&] (int y) { return jmax (window.getY() + edge, jmin (window.getBottom() - h - edge, y)); };

    const auto sideOf = [] (const String& s) { return s == "above" ? Side::above : s == "right" ? Side::right : s == "left" ? Side::left : Side::below; };

    const auto at = [&] (Side side, bool strict) -> std::optional<Placement>
    {
        Placement p;
        p.side = side;
        int x = 0, y = 0;

        switch (side)
        {
            case Side::below: x = clampX (cx - w / 2); y = ring.getBottom() + gap; break;
            case Side::above: x = clampX (cx - w / 2); y = ring.getY() - gap - h; break;
            case Side::right: x = ring.getRight() + gap; y = clampY (ring.getY() - 14); break;
            case Side::left:  x = ring.getX() - gap - w; y = clampY (ring.getY() - 14); break;
            case Side::none:  break;
        }

        if (strict)
        {
            if (side == Side::below && y + h > window.getBottom() - edge)   return {};
            if (side == Side::above && y < window.getY() + edge)            return {};
            if (side == Side::right && x + w > window.getRight() - edge)    return {};
            if (side == Side::left && x < window.getX() + edge)             return {};

            const auto along = (side == Side::below || side == Side::above) ? cx - x : cy - y;
            const auto length = (side == Side::below || side == Side::above) ? w : h;

            if (along < corner || along > length - corner)
                return {};
        }

        p.panel = { x, y, w, h };

        if (strict)
            for (auto& k : keepClear)
                if (p.panel.intersects (k))
                    return {};

        if (! strict)   // (no side fitted: the first, pulled inside the window)
            p.panel.setPosition (clampX (p.panel.getX()), clampY (p.panel.getY()));

        const auto along = (side == Side::below || side == Side::above) ? cx - p.panel.getX() : cy - p.panel.getY();
        p.arrowAt = jlimit (corner, ((side == Side::below || side == Side::above) ? w : h) - corner, along);
        return p;
    };

    for (auto& s : sides)
        if (auto p = at (sideOf (s.trim()), true))
            return *p;

    auto p = *at (sideOf (sides.isEmpty() ? String ("below") : sides[0].trim()), false);
    p.fitted = false;
    return p;
}

void GuideCaption::setPlacement (const Placement& p, Point<int> origin)
{
    placed = p;
    setBounds (p.panel.translated (origin.x, origin.y).expanded (margin));
    repaint();
}

void GuideCaption::fadeIn()
{
    if (systemReducesMotion())
    {
        setAlpha (1.0f);
        return;
    }

    fadeStart = now();
    setAlpha (0.0f);
    startTimerHz (60);
}

void GuideCaption::timerCallback()
{
    const auto k = (float) jlimit (0.0, 1.0, (now() - fadeStart) / 180.0);
    setAlpha (k);

    if (k >= 1.0f)
        stopTimer();
}

void GuideCaption::resized()   {}

Rectangle<int> GuideCaption::panelLocal() const   { return { margin, margin, words.width, panelHeight }; }

bool GuideCaption::hitTest (int x, int y)
{
    return panelLocal().expanded (2).contains (x, y);
}

bool GuideCaption::pointerIsOver() const   { return isShowing() && isMouseOver (true); }

const GuideCaption::Hit* GuideCaption::hitAt (Point<int> p) const
{
    p -= panelLocal().getPosition();

    for (auto& h : hits)
        if (h.area.contains (p))
            return &h;

    return nullptr;
}

void GuideCaption::mouseMove (const MouseEvent& e)
{
    auto* h = hitAt (e.getPosition());
    setTip (h != nullptr ? h->name : String ("Setup guide"), h != nullptr ? h->help : String ("One thing to do at a time, beside the place where it is done."));
    repaint();
}

void GuideCaption::mouseExit (const MouseEvent&)   { repaint(); }

void GuideCaption::mouseUp (const MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown())
        return;

    if (auto* h = hitAt (e.getPosition()); h != nullptr && onPress != nullptr)
        onPress (h->action, h->cause);
}

//==============================================================================
void GuideCaption::paint (Graphics& g)
{
    const auto panel = panelLocal().toFloat();
    const auto side = placed.side;
    const auto at = (float) placed.arrowAt;

    // the arrow: a triangle on the side facing the control, its base on the panel's edge
    Path arrow;

    switch (side)
    {
        case Side::below: arrow.addTriangle (panel.getX() + at - 9.0f, panel.getY() + 0.5f, panel.getX() + at + 9.0f, panel.getY() + 0.5f, panel.getX() + at, panel.getY() - arrowDepth); break;
        case Side::above: arrow.addTriangle (panel.getX() + at - 9.0f, panel.getBottom() - 0.5f, panel.getX() + at + 9.0f, panel.getBottom() - 0.5f, panel.getX() + at, panel.getBottom() + arrowDepth); break;
        case Side::right: arrow.addTriangle (panel.getX() + 0.5f, panel.getY() + at - 9.0f, panel.getX() + 0.5f, panel.getY() + at + 9.0f, panel.getX() - arrowDepth, panel.getY() + at); break;
        case Side::left:  arrow.addTriangle (panel.getRight() - 0.5f, panel.getY() + at - 9.0f, panel.getRight() - 0.5f, panel.getY() + at + 9.0f, panel.getRight() + arrowDepth, panel.getY() + at); break;
        case Side::none:  break;
    }

    // the shadow of a floating thing (02-direction 3.3), painted here: never the window's own
    {
        Path shape;
        shape.addRoundedRectangle (panel, 6.0f);
        DropShadow (Colours::black.withAlpha (0.55f), 18, { 0, 7 }).drawForPath (g, shape);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (panel.expanded (0.5f), 6.5f, 1.0f);
    }

    g.setColour (paper);
    g.fillRoundedRectangle (panel, 6.0f);

    if (! arrow.isEmpty())
        g.fillPath (arrow);

    if (words.blocked)   // a blocked step: a 4 pt amber left edge (--pt-warn)
    {
        Graphics::ScopedSaveState save (g);
        Path clip;
        clip.addRoundedRectangle (panel, 6.0f);
        g.reduceClipRegion (clip);
        g.setColour (pt::warn);
        g.fillRect (panel.withWidth (4.0f));
    }

    Graphics::ScopedSaveState save (g);
    g.setOrigin (panelLocal().getPosition());
    const auto mouse = getMouseXYRelative() - panelLocal().getPosition();
    const auto over = [&] (Rectangle<int> a) { return isMouseOver (true) && a.contains (mouse); };

    // the label, with the tick for the moment before the guide moves on
    {
        auto text = words.label.toUpperCase();
        const auto dot = String::fromUTF8 (" \xc2\xb7 ");

        // a narrow caption: "SETTING UP · " goes first (the rail's head says it), so the step and the part stay whole
        if (pt::width (labelFont(), text) > labelArea.getWidth() && text.contains (dot))
            text = text.fromFirstOccurrenceOf (dot, false, false);

        g.setColour (labelInk);
        g.setFont (labelFont());
        g.drawText (text, labelArea, Justification::centredLeft, true);

        if (words.tick.isNotEmpty())
        {
            const auto x = labelArea.getX() + pt::width (labelFont(), text) + 8;
            g.setColour (okInk);
            g.drawText (words.tick.toUpperCase(), labelArea.withLeft (x), Justification::centredLeft, true);
        }
    }

    draw (g, textOf (words.title, titleFont(), titleInk, 19.0f), titleArea);

    if (! lineArea.isEmpty())
        draw (g, textOf (words.line, lineFont(), lineInk, 18.0f), lineArea);

    // Hear yourself's three lights, stacked (B2: the one reading that moves into the caption)
    if (! lightsArea.isEmpty())
    {
        auto y = lightsArea.getY();

        for (auto& l : words.lights)
        {
            const auto dotArea = Rectangle<float> (9.0f, 9.0f).withCentre ({ (float) lightsArea.getX() + 4.5f, (float) y + 7.5f });
            const auto colour = l.red ? pt::rec : l.on ? lightOn : lightOff;

            if (l.on || l.red)
            {
                g.setColour (colour.withAlpha (0.35f));
                g.fillEllipse (dotArea.expanded (2.5f));
            }

            g.setColour (colour);
            g.fillEllipse (dotArea);
            g.setColour (l.red ? pt::rec : l.on ? titleInk : trailInk);
            g.setFont (lightFont());
            g.drawText (l.name.toUpperCase(), Rectangle<int> (lightsArea.getX() + 17, y, lightsArea.getWidth() - 17, 15), Justification::centredLeft, true);
            y += 19;
        }
    }

    // Not yet's causes: those Live Room can see (an amber dot, Show me), then those it cannot
    for (size_t i = 0; i < words.causes.size() && i < causeAreas.size(); ++i)
    {
        const auto& c = words.causes[i];
        const auto a = causeAreas[i];
        g.setColour (c.seen ? pt::warn : Colour (0xffaaaaaa));
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) a.getX() - 11.0f, (float) a.getY() + 8.0f }));

        if (c.keys)
        {
            drawKeysCause (g, a);
        }
        else
        {
            AttributedString s;
            s.setWordWrap (AttributedString::byWord);
            s.setLineSpacing (16.0f - causeFont().getHeight());
            if (c.strong.isNotEmpty()) s.append (c.strong, pt::font (12.5f, ui::Weight::bold), titleInk);
            s.append (c.rest, causeFont(), lineInk);
            draw (g, s, a);
        }

        if (c.seen && ! causeLinks[i].isEmpty())
        {
            const auto link = causeLinks[i];
            g.setColour (titleInk);
            g.setFont (linkFont());
            g.drawText ("Show me", link, Justification::centredRight, false);
            g.setColour (over (link.expanded (3, 2)) ? titleInk : linkLine);
            g.fillRect (link.getRight() - pt::width (linkFont(), "Show me"), link.getBottom() - 1, pt::width (linkFont(), "Show me"), 1);
        }
    }

    if (! noteArea.isEmpty())
        draw (g, textOf (words.note, noteFont(), noteInk, 16.0f), noteArea);

    // the trail: MIKE'S TAB › INPUT › THE SOCKET, where it is now in bold
    if (! trailArea.isEmpty())
    {
        auto x = trailArea.getX();

        for (int i = 0; i < words.trail.size(); ++i)
        {
            if (i > 0)
            {
                g.setColour (sepInk);
                g.setFont (trailFont());
                const auto sep = String::fromUTF8 ("\xe2\x80\xba");
                g.drawText (sep, Rectangle<int> (x + 4, trailArea.getY(), 10, 15), Justification::centred, false);
                x += 18;
            }

            const auto word = words.trail[i].toUpperCase();
            const auto f = i == words.trailAt ? pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f) : trailFont();
            const auto w = pt::width (f, word);
            g.setColour (i == words.trailAt ? titleInk : trailInk);
            g.setFont (f);
            g.drawText (word, Rectangle<int> (x, trailArea.getY(), w + 2, 15), Justification::centredLeft, false);

            if (i == words.trailAt)   // (bold in the mock-up's heavier weight: a line under it, as this font has no heavier one)
            {
                g.setColour (titleInk);
                g.fillRect (x, trailArea.getBottom(), w, 1);
            }

            x += w + 2;
        }
    }

    // the buttons: outlined, but for the answers only the person can give (Yes, I hear it, Fix, Done: filled)
    for (size_t i = 0; i < words.buttons.size() && i < buttonAreas.size(); ++i)
    {
        const auto& b = words.buttons[i];
        const auto a = buttonAreas[i].toFloat();
        const auto o = over (buttonAreas[i]);

        if (b.main)
        {
            g.setColour (o ? Colours::black : ink);
            g.fillRoundedRectangle (a, 4.0f);
            g.setColour (Colour (0xfff2f2f2));
        }
        else
        {
            if (o)
            {
                g.setColour (Colour (0xffdcdcdc));
                g.fillRoundedRectangle (a, 4.0f);
            }

            g.setColour (buttonLine);
            g.drawRoundedRectangle (a.reduced (0.75f), 4.0f, 1.5f);
            g.setColour (ink);
        }

        g.setFont (buttonFont());
        g.drawText (b.text.toUpperCase(), a, Justification::centred, false);
    }

    const auto link = [&] (Rectangle<int> a, const String& text, Justification j)
    {
        g.setColour (ink);
        g.setFont (linkFont());
        g.drawText (text, a, j, false);
        const auto w = pt::width (linkFont(), text);
        const auto x = j == Justification::centredRight ? a.getRight() - w : a.getX();
        g.setColour (over (a) ? ink : linkLine);
        g.fillRect (x, a.getCentreY() + 8, w, 1);
    };

    if (! showMeArea.isEmpty())
        link (showMeArea, "Show me", Justification::centredRight);

    if (! backArea.isEmpty())
        link (backArea, String::fromUTF8 ("\xe2\x80\xb9 Back to the list"), Justification::centredLeft);

    // × : hide this for now
    if (! closeArea.isEmpty())
    {
        if (over (closeArea.expanded (3)))
        {
            g.setColour (Colour (0xffd6d6d6));
            g.fillRoundedRectangle (closeArea.toFloat(), 3.0f);
        }

        const auto c = closeArea.toFloat().reduced (5.0f);
        g.setColour (over (closeArea.expanded (3)) ? titleInk : trailInk);
        g.drawLine ({ c.getTopLeft(), c.getBottomRight() }, 1.4f);
        g.drawLine ({ c.getTopRight(), c.getBottomLeft() }, 1.4f);
    }
}

//==============================================================================
var GuideCaption::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("label", words.label);
    o->setProperty ("tick", words.tick);
    o->setProperty ("title", words.title);
    o->setProperty ("line", words.line);
    o->setProperty ("note", words.note);
    o->setProperty ("blocked", words.blocked);
    o->setProperty ("width", words.width);
    o->setProperty ("height", panelHeight);
    o->setProperty ("side", sideWord (placed.side));
    o->setProperty ("fitted", placed.fitted);
    o->setProperty ("arrowAt", placed.arrowAt);
    Array<var> trail, buttons, lights, causes;

    for (auto& t : words.trail)    trail.add (t);
    for (auto& b : words.buttons)  { auto* x = new DynamicObject(); x->setProperty ("text", b.text); x->setProperty ("filled", b.main); buttons.add (var (x)); }
    for (auto& l : words.lights)   lights.add (l.name + (l.red ? " (red)" : l.on ? " (on)" : ""));
    for (auto& c : words.causes)   causes.add (c.strong + c.rest + (c.seen ? " [Show me]" : ""));

    o->setProperty ("route", trail);
    o->setProperty ("routeAt", words.trailAt);
    o->setProperty ("buttons", buttons);
    o->setProperty ("showMe", words.showMe);
    o->setProperty ("backToList", words.backToList);
    o->setProperty ("lights", lights);
    o->setProperty ("causes", causes);
    o->setProperty ("hideHelp", words.hideHelp);
    o->setProperty ("focusable", getWantsKeyboardFocus());
    return var (o);
}
