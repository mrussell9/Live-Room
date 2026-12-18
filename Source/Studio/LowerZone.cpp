#include "LowerZone.h"

namespace studio
{
namespace
{
Path upArrow()   // the chevron turned over: "open the zone"
{
    auto p = icons::chevron();
    p.applyTransform (AffineTransform::rotation (MathConstants<float>::pi, 8.0f, 8.0f));
    return p;
}

Path maximiseIcon()   // two corners pulled outwards
{
    Path line;
    line.startNewSubPath (3.5f, 7.0f);  line.lineTo (3.5f, 3.5f);  line.lineTo (7.0f, 3.5f);
    line.startNewSubPath (9.0f, 12.5f); line.lineTo (12.5f, 12.5f); line.lineTo (12.5f, 9.0f);
    line.startNewSubPath (3.5f, 3.5f);  line.lineTo (6.5f, 6.5f);
    line.startNewSubPath (12.5f, 12.5f); line.lineTo (9.5f, 9.5f);
    return icons::stroked (line, 1.4f);
}

String helpOf (LowerZone::Tab t)
{
    switch (t)
    {
        case LowerZone::Tab::mixer:    return "Levels of the recorded song. What the band hears live is on the Stage. X";
        case LowerZone::Tab::editor:   return "The notes of a MIDI clip: double-click one to open it here. E";
        case LowerZone::Tab::effects:  return "The effects of the track you clicked, each with its own controls. D";
        case LowerZone::Tab::none:     break;
    }

    return {};
}
}

//==============================================================================
/** One tab of the zone's bar: its name and, dim, its key. */
class LowerZone::TabButton final : public Component
{
public:
    TabButton (LowerZone& z, Tab t)  : zone (z), tab (t)
    {
        getProperties().set (ui::helpNameId, nameOf (t));
        getProperties().set (ui::helpTextId, helpOf (t));
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    static Font nameFont()   { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f); }   // (the Stage's tab names)

    int idealWidth() const
    {
        return pt::width (nameFont(), nameOf (tab).toUpperCase()) + GlyphArrangement::getStringWidthInt (ui::small(), keyOf (tab)) + 36;
    }

    void paint (Graphics& g) override
    {
        const auto current = zone.showing() == tab;
        const auto over = isMouseOver();

        // the Stage's tabs: the name in upper case, the one showing in white with a white line along its top
        if (current || over)
        {
            g.setColour (current ? pt::bg2 : pt::bg4);
            g.fillRect (getLocalBounds());
        }

        if (current)
        {
            g.setColour (pt::text1);
            g.fillRect (0, 0, getWidth(), 2);
        }

        auto area = getLocalBounds().reduced (12, 0);
        const auto name = nameOf (tab).toUpperCase();
        const auto nameWidth = pt::width (nameFont(), name) + 1;
        pt::drawLabel (g, name, area.removeFromLeft (nameWidth), current || over ? pt::text1 : pt::text3, Justification::centredLeft, nameFont());
        area.removeFromLeft (5);
        g.setFont (ui::small());
        g.setColour (pt::text3.withAlpha (0.7f));
        g.drawText (keyOf (tab), area.withWidth (area.getWidth() + 8), Justification::centredLeft, false);
    }

    void mouseEnter (const MouseEvent&) override   { repaint(); }
    void mouseExit (const MouseEvent&) override    { repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        if (zone.onShow != nullptr)
            zone.onShow (tab, e.mods.isShiftDown());
    }

    LowerZone& zone;
    const Tab tab;
};

//==============================================================================
/** The zone's bar: the tabs, then (at the right) maximise and open or close. It lies in front of the occupant.
    (The effects panel has no grip of its own since step V9: EffectsPanel::grip is 0.) */
class LowerZone::Bar final : public Component
{
public:
    explicit Bar (LowerZone& z)  : zone (z) {}

    void paint (Graphics& g) override
    {
        g.fillAll (pt::bg1);
        g.setColour (pt::line);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        if (zone.active() && zone.isOpen())
        {
            g.setColour (pt::text3);   // the focused panel's line (02 section 7; white is the tab's own)
            g.fillRect (0, 0, getWidth(), 1);
        }
    }

    LowerZone& zone;
};

//==============================================================================
LowerZone::LowerZone (Arrange& arrange)
    : mixer (arrange), pianoRoll (arrange), effects (arrange), a (arrange)
{
    addChildComponent (mixer);
    addChildComponent (pianoRoll);
    addChildComponent (effects);

    for (auto* c : std::initializer_list<Component*> { &mixer, &pianoRoll, &effects })
        c->addMouseListener (&watch, true);

    barStrip = std::make_unique<Bar> (*this);
    addAndMakeVisible (*barStrip);

    for (const auto t : { Tab::mixer, Tab::editor, Tab::effects })
        barStrip->addAndMakeVisible (tabs.add (new TabButton (*this, t)));

    barStrip->addAndMakeVisible (maxButton);
    barStrip->addAndMakeVisible (openButton);
    maxButton.icon = maximiseIcon();
    maxButton.iconSize = 14.0f;
    maxButton.onClick = [this] { if (onShow != nullptr && isOpen()) onShow (tab, true); };
    openButton.iconSize = 14.0f;
    openButton.onClick = [this] { if (onShow != nullptr) onShow (isOpen() ? Tab::none : last, false); };

    getProperties().set (ui::helpNameId, "Lower zone");
    getProperties().set (ui::helpTextId, "Drag the line up or down to make it taller or shorter. Double-click it: its usual height");
    hint = "Double-click a MIDI clip to see its notes here.";
    showOccupant();
}

LowerZone::~LowerZone()
{
    for (auto* c : std::initializer_list<Component*> { &mixer, &pianoRoll, &effects })
        c->removeMouseListener (&watch);
}

String LowerZone::nameOf (Tab t)
{
    switch (t)
    {
        case Tab::mixer:    return "Song mixer";
        case Tab::editor:   return "Editor";
        case Tab::effects:  return "Effects";
        case Tab::none:     break;
    }

    return {};
}

String LowerZone::keyOf (Tab t)
{
    switch (t)
    {
        case Tab::mixer:    return "X";
        case Tab::editor:   return "E";
        case Tab::effects:  return "D";
        case Tab::none:     break;
    }

    return {};
}

bool LowerZone::offers (Tab t) const
{
    return t != Tab::effects || effects.available();
}

//==============================================================================
void LowerZone::setShowing (Tab t)
{
    if (! offers (t))
        t = Tab::none;

    if (t != Tab::none)
        last = t;
    else
        max = false;

    if (std::exchange (tab, t) != t)
    {
        showOccupant();

        if (onChanged != nullptr)
            onChanged();
    }
}

void LowerZone::setMaximised (bool on)
{
    max = on && isOpen();
    maxButton.setToggleState (max, dontSendNotification);
}

void LowerZone::setActive (bool on)
{
    if (std::exchange (focused, on) != on)
        barStrip->repaint();
}

void LowerZone::showOccupant()
{
    mixer.setVisible (tab == Tab::mixer);
    pianoRoll.setVisible (tab == Tab::editor && pianoRoll.shownClip() != 0);
    // (the effects panel shows and hides itself when the Studio view tells it it is open: EffectsPanel::setOpen)

    for (auto* t : tabs)
        t->setVisible (offers (t->tab));

    openButton.icon = isOpen() ? icons::chevron() : upArrow();
    openButton.setTooltip (isOpen() ? "Close the lower zone (the key of the tab that is showing)" : "Open the lower zone on " + nameOf (last));
    maxButton.setVisible (isOpen());
    maxButton.setToggleState (maximised(), dontSendNotification);
    resized();
    repaint();
}

int LowerZone::windowHeight() const
{
    auto* top = getTopLevelComponent();
    return top != nullptr && top != this ? top->getHeight() : 900;
}

int LowerZone::defaultHeight (int window) const
{
    return jmax (smallest, roundToInt ((float) window * share));
}

int LowerZone::heightIn (int window, int whole, int mostForEffects) const
{
    const auto closed = divider + barHeight;

    if (! isOpen())
        return closed;

    if (max)
        return whole;

    int h;

    if (const auto kept = heights.find (tab); kept != heights.end())
        h = kept->second;
    else if (tab == Tab::effects)   // as high as the panel asks (EffectsPanel::grip, 0 since V9, kept in the sum)
        h = closed - EffectsPanel::grip + effects.heightIn (window, jmax (0, mostForEffects - (closed - EffectsPanel::grip)));
    else
        h = defaultHeight (window);

    return jlimit (jmin (closed + 60, whole), jmax (closed, whole), h);
}

//==============================================================================
void LowerZone::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (divider);
    barArea = area.removeFromTop (barHeight);
    body = area;
    barStrip->setBounds (barArea);
    layOutBar();

    mixer.setBounds (body);
    pianoRoll.setBounds (body);
    effects.setBounds (body.withTop (body.getY() - EffectsPanel::grip));   // (grip 0 since V9: right under the bar)
    barStrip->toFront (false);
}

void LowerZone::layOutBar()
{
    auto area = barArea.withZeroOrigin();
    auto x = 0;

    for (auto* t : tabs)
        if (t->isVisible())
        {
            t->setBounds (x, 0, t->idealWidth(), area.getHeight() - 1);
            x += t->getWidth();
        }

    openButton.setBounds (area.removeFromRight (30).withSizeKeepingCentre (26, 18));
    maxButton.setBounds (area.removeFromRight (28).withSizeKeepingCentre (24, 18));
    contextArea = area.withLeft (x + 10);
}

void LowerZone::paint (Graphics& g)
{
    // the divider: a dark line with a short grip in its middle
    g.setColour (pt::bg2);
    g.fillRect (0, 0, getWidth(), divider);
    g.setColour (pt::bg0);
    g.fillRect (0, 0, getWidth(), 1);
    g.setColour (pt::tick);
    g.fillRect (getWidth() / 2 - 14, 2, 28, 1);

    if (! body.isEmpty())
    {
        g.setColour (pt::bg2);
        g.fillRect (body);

        if (tab == Tab::editor && pianoRoll.shownClip() == 0)
        {
            g.setColour (pt::text3);
            g.setFont (ui::body());
            g.drawText (hint, body, Justification::centred, true);
        }
    }
}

//==============================================================================
// THE DIVIDER
void LowerZone::mouseMove (const MouseEvent& e)
{
    setMouseCursor (e.y < divider + 1 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
}

void LowerZone::mouseDown (const MouseEvent& e)
{
    draggingDivider = e.y < divider + 1;
    closeOnUp = false;

    if (draggingDivider)
    {
        heightAtDown = getHeight();
        wholeAtDown = jmax (getHeight(), getParentHeight());
    }
}

void LowerZone::mouseDrag (const MouseEvent& e)
{
    if (! draggingDivider || e.getDistanceFromDragStartY() == 0)
        return;

    const auto closed = divider + barHeight;
    const auto wanted = heightAtDown - e.getDistanceFromDragStartY();
    const auto lowest = jmin (smallest, wholeAtDown);
    closeOnUp = wanted < lowest - 60;

    if (! isOpen())
    {
        if (wanted < closed + 40 || onShow == nullptr)
            return;

        onShow (last, false);   // dragged up from closed: it opens on its last tab
    }

    max = false;
    maxButton.setToggleState (false, dontSendNotification);
    heights[tab] = jlimit (lowest, jmax (lowest, wholeAtDown), wanted);

    if (onLayout != nullptr)
        onLayout();
}

void LowerZone::mouseUp (const MouseEvent&)
{
    if (draggingDivider)
    {
        draggingDivider = false;

        if (closeOnUp && isOpen() && onShow != nullptr)
        {
            heights.erase (tab);   // (opened again, it comes back at its usual height)
            onShow (Tab::none, false);
        }

        if (onChanged != nullptr)
            onChanged();
    }
}

void LowerZone::mouseDoubleClick (const MouseEvent& e)
{
    if (e.y >= divider + 1 || ! isOpen())
        return;

    heights.erase (tab);   // back to its usual height
    max = false;
    maxButton.setToggleState (false, dontSendNotification);

    if (onLayout != nullptr)   onLayout();
    if (onChanged != nullptr)  onChanged();
}

//==============================================================================
void LowerZone::writeTo (XmlElement& xml) const
{
    xml.setAttribute ("zone", tab == Tab::mixer ? "mixer" : tab == Tab::editor ? "editor" : tab == Tab::effects ? "effects" : "closed");
    xml.setAttribute ("zoneLast", last == Tab::editor ? "editor" : last == Tab::effects ? "effects" : "mixer");

    for (const auto t : { Tab::mixer, Tab::editor, Tab::effects })
        if (const auto kept = heights.find (t); kept != heights.end())
            xml.setAttribute (nameOf (t).removeCharacters (" ").toLowerCase() + "Height", kept->second);
}

void LowerZone::readFrom (const XmlElement& xml)
{
    const auto read = [] (const String& word) { return word == "editor" ? Tab::editor : word == "effects" ? Tab::effects : word == "mixer" ? Tab::mixer : Tab::none; };
    last = read (xml.getStringAttribute ("zoneLast", "mixer"));

    if (last == Tab::none)
        last = Tab::mixer;

    heights.clear();

    for (const auto t : { Tab::mixer, Tab::editor, Tab::effects })
        if (const auto h = xml.getIntAttribute (nameOf (t).removeCharacters (" ").toLowerCase() + "Height", 0); h > 0)
            heights[t] = h;

    showOccupant();
}

String LowerZone::savedTab (const XmlElement& xml)
{
    return xml.getStringAttribute ("zone", "closed");
}

//==============================================================================
void LowerZone::refresh()
{
    if (tab == Tab::editor)
        showOccupant();   // (a clip opened or closed in the editor)
}

void LowerZone::tick()
{
}

void LowerZone::describe (DynamicObject& into) const
{
    const auto rect = [] (Rectangle<int> r)
    {
        auto* o = new DynamicObject();
        o->setProperty ("x", r.getX());
        o->setProperty ("y", r.getY());
        o->setProperty ("w", r.getWidth());
        o->setProperty ("h", r.getHeight());
        return var (o);
    };

    const auto onParent = [this] (Rectangle<int> r) { return r + getPosition(); };

    into.setProperty ("visible", isVisible());
    into.setProperty ("tab", isOpen() ? nameOf (tab) : String ("closed"));
    into.setProperty ("last", nameOf (last));
    into.setProperty ("maximised", maximised());
    into.setProperty ("active", focused);
    into.setProperty ("bounds", rect (getBounds()));
    into.setProperty ("bar", rect (onParent (barArea)));
    into.setProperty ("body", rect (onParent (body)));
    Array<var> shown, kept;

    for (auto* t : tabs)
        if (t->isVisible())
        {
            auto* o = new DynamicObject();
            o->setProperty ("name", nameOf (t->tab));
            o->setProperty ("rect", rect (onParent (t->getBounds() + barArea.getPosition())));
            o->setProperty ("help", t->getProperties()[ui::helpTextId]);
            shown.add (var (o));
        }

    for (const auto& [t, h] : heights)
    {
        auto* o = new DynamicObject();
        o->setProperty ("tab", nameOf (t));
        o->setProperty ("height", h);
        kept.add (var (o));
    }

    into.setProperty ("tabs", shown);
    into.setProperty ("heights", kept);
    into.setProperty ("occupant", mixer.isVisible() ? "Song mixer" : pianoRoll.isVisible() ? "Editor" : effects.isVisible() ? "Effects" : "");
    into.setProperty ("occupantRect", rect (onParent (mixer.isVisible() ? mixer.getBounds() : pianoRoll.isVisible() ? pianoRoll.getBounds() : effects.isVisible() ? effects.getBounds() : Rectangle<int>())));
    into.setProperty ("hint", tab == Tab::editor && pianoRoll.shownClip() == 0 ? hint : String());
    into.setProperty ("maxButton", maxButton.isVisible());
    into.setProperty ("defaultHeight", defaultHeight (windowHeight()));
}
}
