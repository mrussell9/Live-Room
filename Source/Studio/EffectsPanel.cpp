#include "EffectsPanel.h"
#include "../Engine.h"

namespace studio
{
namespace
{
int idOf (const ValueTree& v)                              { return (int) numberIn (v, ids::id); }
int widthOf (const String& t, const Font& f)               { return GlyphArrangement::getStringWidthInt (f, t) + 1; }
int buttonWidth (const IconButton& b)                      { return widthOf (b.label, ui::body()) + 22; }

/** An effect's light: on, off, still loading, or not working. */
void drawLight (Graphics& g, Point<float> centre, bool off, bool loading, bool broken)
{
    const auto r = Rectangle<float> (8.0f, 8.0f).withCentre (centre);

    if (off && ! broken)
    {
        g.setColour (ui::text3);
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        return;
    }

    g.setColour (broken ? ui::bad : loading ? ui::text3 : ui::ok);
    g.fillEllipse (r);
}

const char* const notWhileRecording = "Recording. Press Stop to change effects.";

var boxOf (Rectangle<int> r)
{
    auto* o = new DynamicObject();
    o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
    return var (o);
}
}

//==============================================================================
/** What a folded effect and the open one's title share: which effect, how it is, and the two things to click. */
class EffectsPanel::Fold : public Component, public SettableTooltipClient
{
public:
    explicit Fold (EffectsPanel& p) : panel (p)   { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); setRepaintsOnMouseActivity (true); }

    void set (int effectId, const String& newName, bool isOff, const String& problem)
    {
        id = effectId;
        name = newName;
        off = isOff;
        loading = problem.startsWith ("Loading");
        broken = problem.isNotEmpty() && ! loading;
        setTitle (name + (off ? ", off" : "") + (broken ? ", " + problem : String()));
        setTooltip (name + (broken ? ": " + problem : off ? String (" is off") : String()) + ". Click: open it. Click its light: on or off. Right-click: more");
        repaint();
    }

    virtual Rectangle<int> lightArea() const       { return getLocalBounds().withHeight (28); }
    virtual void clicked()                         { panel.open (id); }

    void mouseUp (const MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()) || e.mods.isPopupMenu())
            return;

        if (lightArea().contains (e.getMouseDownPosition()))   panel.toggle (id);
        else                                                   clicked();
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            panel.showMenuFor (id, this);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (isMouseOver() ? ui::bg4 : ui::bg3);
        g.setColour (ui::lineDark);
        g.fillRect (getWidth() - 1, 0, 1, getHeight());
        drawLight (g, lightArea().toFloat().getCentre().translated (-0.5f, 0.0f), off, loading, broken);

        // the name runs down the column, from under the light
        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::rotation (MathConstants<float>::halfPi).translated ((float) getWidth() - 1.0f, 0.0f));
        g.setColour (off ? ui::text3 : ui::text1);
        g.setFont (ui::body());
        g.drawText (name, Rectangle<int> (30, 0, getHeight() - 36, getWidth() - 1), Justification::centredLeft, true);
    }

    EffectsPanel& panel;
    int id = 0;
    String name;
    bool off = false, loading = false, broken = false;
};

/** The open effect, in the header: its light, its name, and a menu behind the name. */
class EffectsPanel::Title final : public Fold
{
public:
    explicit Title (EffectsPanel& p) : Fold (p)    {}
    Rectangle<int> lightArea() const override      { return getLocalBounds().withWidth (24); }
    void clicked() override                        { panel.showMenuFor (id, this); }
    int idealWidth() const                         { return 24 + widthOf (name, ui::strong()) + (off ? 6 + widthOf ("off", ui::small()) : 0) + 22; }

    void paint (Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour (isMouseOver() ? ui::bg5 : ui::control);
        g.fillRoundedRectangle (area.toFloat().reduced (0.5f), ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), ui::corner, 1.0f);
        drawLight (g, lightArea().toFloat().getCentre(), off, loading, broken);
        auto text = area.withTrimmedLeft (24).withTrimmedRight (20);

        if (off)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText ("off", text.removeFromRight (widthOf ("off", ui::small()) + 2), Justification::centredRight, false);
        }

        g.setColour (off ? ui::text2 : ui::text1);
        g.setFont (ui::strong());
        g.drawText (name, text, Justification::centredLeft, true);
        Path arrow;
        const auto c = area.removeFromRight (20).toFloat().getCentre();
        arrow.addTriangle (c.x - 3.5f, c.y - 1.5f, c.x + 3.5f, c.y - 1.5f, c.x, c.y + 2.5f);
        g.setColour (ui::text2);
        g.fillPath (arrow);
    }
};

/** The top edge: drag it for another height, double-click for the one the plugin needs. */
class EffectsPanel::Grip final : public Component, public SettableTooltipClient
{
public:
    explicit Grip (EffectsPanel& p) : panel (p)
    {
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag up or down: more or less room. Double-click: as high as the effect needs");
        setRepaintsOnMouseActivity (true);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (isMouseOverOrDragging() ? ui::bg5 : ui::lineDark);
    }

    void mouseDown (const MouseEvent&) override          { panel.heightAtDown = panel.getHeight(); startY = -1; }
    void mouseDoubleClick (const MouseEvent&) override   { panel.dragged = 0; setBigger (false); }

    void mouseDrag (const MouseEvent& e) override
    {
        if (startY < 0)
            startY = e.getMouseDownScreenY();

        if (std::abs (e.getScreenY() - startY) < 2 && panel.dragged == 0)
            return;

        panel.dragged = jmax (smallest, panel.heightAtDown + startY - e.getScreenY());
        setBigger (false);
    }

private:
    void setBigger (bool on)
    {
        panel.bigger = on;
        panel.refresh();

        if (panel.onHeight != nullptr)
            panel.onHeight();
    }

    EffectsPanel& panel;
    int startY = -1;
};

//==============================================================================
EffectsPanel::EffectsPanel (Arrange& arrange)  : a (arrange), place (PluginPlace::make (arrange.engine))
{
    setTitle ("Effects");
    title = std::make_unique<Title> (*this);
    gripBar = std::make_unique<Grip> (*this);

    if (place != nullptr)
    {
        addChildComponent (*place);
        place->onChange = [this]
        {
            if (! isOpen)
                return;

            resized();
            repaint();

            if (dragged == 0 && ! bigger && onHeight != nullptr)
                onHeight();   // (its size is known now, or is another)
        };
    }

    for (auto* bar : { &down, &across })
    {
        bar->setAutoHide (false);
        bar->getProperties().set ("bright", true);
        bar->addListener (this);
        addChildComponent (bar);
    }

    down.setTitle ("More of the plugin, above and below");
    across.setTitle ("More of the plugin, to the left and right");
    addChildComponent (*title);
    addAndMakeVisible (*gripBar);

    for (auto* b : { &biggerButton, &windowButton, &firstAction, &secondAction })
    {
        b->outlined = true;
        addChildComponent (b);
    }

    biggerButton.onClick = [this]
    {
        bigger = ! bigger;
        refresh();

        if (onHeight != nullptr)
            onHeight();
    };
    windowButton.label = "Own window";
    windowButton.onClick = [this]
    {
        if (const auto id = openId(); id != 0)
        {
            if (place != nullptr)
                place->setEffect (nullptr, {});   // (one view to a plugin: this one goes first)

            told = 0;
            a.daw.openEffect (id);
            refresh();
        }
    };
    addAndMakeVisible (closeButton);
    closeButton.iconSize = 12.0f;
    closeButton.onClick = [this] { if (onClose != nullptr) onClose(); };
    addChildComponent (addButton);
    addButton.iconSize = 12.0f;
    addButton.onClick = [this] { addEffect (&addButton); };

    firstAction.onClick = [this]
    {
        switch (stateNow())
        {
            case State::none:        addEffect (&firstAction); break;
            case State::ownWindow:   a.daw.openEffect (openId()); break;   // (to the front)
            case State::failed:
                if (! a.locked() && a.daw.loadEffectAgain (openId()))
                    if (const auto still = a.daw.effectStatus (openId()); still.isNotEmpty() && ! still.startsWith ("Loading"))
                        a.say ("Tried again. " + still.trimCharactersAtEnd (".") + ".");   // (it failed at once, with the same words here: the press must be seen to do something)
                break;
            case State::midi:        if (auto* m = player(); m != nullptr && onOpenOnStage != nullptr) onOpenOnStage (m->id); break;
            default:                 break;
        }
    };
    secondAction.onClick = [this]
    {
        if (stateNow() == State::ownWindow)
        {
            a.daw.closeEffectWindow (openId());
            refresh();
        }
        else if (stateNow() == State::failed && ! a.locked())
        {
            a.daw.removeEffect (openId());
        }
    };

    a.daw.onEffectGoing = [this] (int id)
    {
        if (told == id && place != nullptr)
        {
            told = 0;
            place->setEffect (nullptr, {});
        }
    };
}

EffectsPanel::~EffectsPanel()
{
    a.daw.onEffectGoing = nullptr;
    a.daw.setEffectInPanel (0);

    if (place != nullptr)
    {
        place->onChange = nullptr;
        place->setEffect (nullptr, {});
    }
}

//==============================================================================
ValueTree EffectsPanel::track() const             { return trackId != 0 ? a.project.trackWithId (trackId) : ValueTree(); }

Array<ValueTree> EffectsPanel::effects() const
{
    const auto t = track();
    return t.isValid() && textIn (t, ids::kind) == "audio" ? a.project.effectsOf (t) : Array<ValueTree>();
}

int EffectsPanel::openId() const
{
    const auto all = effects();
    const auto kept = openOn.find (trackId);

    if (kept != openOn.end())
        for (auto& e : all)
            if (idOf (e) == kept->second)
                return kept->second;

    return all.isEmpty() ? 0 : idOf (all.getReference (0));
}

Member* EffectsPanel::player() const
{
    const auto uid = textIn (track(), ids::member);

    if (uid.isNotEmpty())
        for (auto* m : a.engine.members)
            if (m->uid == uid)
                return m;

    return nullptr;
}

EffectsPanel::State EffectsPanel::stateNow() const
{
    const auto t = track();

    if (! t.isValid())
        return State::noTrack;

    const auto kind = textIn (t, ids::kind);

    if (kind == "midi")     return State::midi;
    if (kind != "audio")    return State::folder;

    const auto id = openId();

    if (id == 0)                          return State::none;
    if (a.daw.effectInOwnWindow (id))     return State::ownWindow;

    const auto status = a.daw.effectStatus (id);
    return status.isEmpty() ? State::plugin : status.startsWith ("Loading") ? State::loading : State::failed;
}

String EffectsPanel::signature() const
{
    String s;
    s << trackId << "|" << textIn (track(), ids::name) << "|" << (int) stateNow() << "|" << openId() << "|" << (int) a.locked (false) << "|" << (int) bigger;

    for (auto& e : effects())
        s << "|" << idOf (e) << textIn (e, ids::name) << (int) flagIn (e, ids::bypass) << a.daw.effectStatus (idOf (e));

    if (auto* m = player())
        s << "|" << m->name << (m->plugin ? m->plugin->name : String());

    return s;
}

void EffectsPanel::showTrack (int id)
{
    if (trackId != id)
    {
        trackId = id;
        refresh();

        if (isOpen && onHeight != nullptr)
            onHeight();
    }
}

void EffectsPanel::showEffect (int id, int effectId)
{
    trackId = id;

    if (effectId != 0)
        openOn[id] = effectId;

    refresh();

    if (isOpen && onHeight != nullptr)
        onHeight();
}

void EffectsPanel::open (int effectId)            { showEffect (trackId, effectId); }

void EffectsPanel::songChanged()
{
    openOn.clear();
    trackId = 0;
    refresh();
}

void EffectsPanel::setOpen (bool now)
{
    isOpen = now;
    setVisible (now);
    refresh();
}

void EffectsPanel::setOnScreen (bool now)
{
    onScreen = now;
    tellPlace();
}

void EffectsPanel::setCovered (bool now)
{
    if (std::exchange (covered, now) != now && place != nullptr)
        now ? place->cover ("sheet") : place->uncover ("sheet");
}

void EffectsPanel::setDragging (bool now)
{
    if (std::exchange (dragging, now) != now && place != nullptr)
        now ? place->cover ("drag") : place->uncover ("drag");
}

void EffectsPanel::tick()
{
    if (isOpen && signature() != shownSignature)
        refresh();
}

void EffectsPanel::tellPlace()
{
    if (place == nullptr)
        return;

    const auto id = isOpen && stateNow() == State::plugin ? openId() : 0;
    place->setVisible (id != 0);

    if (id != told)
    {
        told = id;
        place->setEffect (id != 0 ? a.daw.effectProcessor (id) : nullptr, id != 0 ? "effect " + String (id) : String());
    }

    a.daw.setEffectInPanel (id);   // (what is changed in it is kept with the song)
    place->setAtRest (isOpen && onScreen);
}

void EffectsPanel::refresh()
{
    const auto t = track();

    if (trackId != 0 && ! t.isValid())
        trackId = 0;

    const auto state = stateNow();
    const auto name = textIn (t, ids::name);
    const auto all = effects();
    const auto openNow = openId();
    const auto editable = ! pretendTake && ! a.locked (false);
    shownSignature = signature();

    // the folded ones are kept from one time to the next: this may be called from a click on one of them
    const auto wanted = jmax (0, all.size() - 1);

    while (folds.size() > wanted)
        folds.removeLast();

    while (folds.size() < wanted)
        addAndMakeVisible (folds.add (new Fold (*this)));

    title->setVisible (openNow != 0);
    auto next = 0;
    String openName;

    for (auto& e : all)
    {
        const auto id = idOf (e);
        auto& part = id == openNow ? static_cast<Fold&> (*title) : *folds[next++];
        part.set (id, effectName (e), flagIn (e, ids::bypass), a.daw.effectStatus (id));

        if (id == openNow)
            openName = effectName (e);
    }

    if (openNow != 0)
        title->setTooltip (openName + (title->off ? " is off" : "") + ". Click: turn it off, move or remove it. Click its light: on or off");

    heading.clear();
    sentence.clear();
    firstAction.label.clear();
    secondAction.label.clear();

    switch (state)
    {
        case State::noTrack:
            heading = "No track chosen";
            sentence = "Click a track to see its effects here.";
            break;

        case State::folder:
            heading = name + " is a folder";
            sentence = "Click a track inside it to see that track's effects.";
            break;

        case State::none:
            heading = "No effects on " + name + ".";
            sentence = editable ? String() : notWhileRecording;
            firstAction.label = "Add effect";
            break;

        case State::loading:
            heading = "Opening " + openName + "...";
            break;

        case State::failed:
            heading = openName + " is not working.";
            sentence = a.daw.effectStatus (openNow) + ". The track plays without it.";
            firstAction.label = "Load it again";
            secondAction.label = "Remove it";
            break;

        case State::ownWindow:
            heading = openName + " is in its own window.";
            firstAction.label = "Bring it to the front";
            secondAction.label = "Show it here";
            break;

        case State::midi:
            if (auto* m = player())
            {
                auto* who = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
                const auto whose = who != nullptr ? who->name : m->name;

                if (! m->plugin)
                {
                    heading = whose + " has no plugin for this track yet.";
                    firstAction.label = "Choose one on the Stage";
                }
                else
                {
                    const auto superior = m->plugin->name.containsIgnoreCase ("Superior Drummer");
                    heading = superior ? m->plugin->name + " needs more room." : m->plugin->name + " plays this track.";
                    sentence = superior ? String() : "It is " + whose + "'s plugin.";
                    firstAction.label = "Open it on the Stage";
                }
            }
            else
            {
                heading = name + " is silent.";
                sentence = "A MIDI track plays through its player's plugin, and its player is not in the band.";
            }
            break;

        case State::plugin:
            break;
    }

    if (sentence.endsWith (".."))
        sentence = sentence.dropLastCharacters (1);

    firstAction.setVisible (firstAction.label.isNotEmpty());
    firstAction.setTitle (firstAction.label);
    firstAction.setEnabled (state == State::ownWindow || state == State::midi || editable);
    secondAction.setVisible (secondAction.label.isNotEmpty());
    secondAction.setTitle (secondAction.label);
    secondAction.setEnabled (state == State::ownWindow || editable);
    recordingText = editable || all.isEmpty() ? String() : String (notWhileRecording);   // (beside the title, where Add effect has gone grey)
    biggerButton.label = bigger ? "Smaller" : "Bigger";
    biggerButton.setTitle (biggerButton.label);
    biggerButton.setTooltip (bigger ? "Back to the height the effect needs" : "As much room as there is, with this track still in sight");
    biggerButton.setVisible (true);
    windowButton.setVisible (state == State::plugin);
    addButton.setVisible (! all.isEmpty());
    addButton.setEnabled (editable);
    tellPlace();
    resized();
    repaint();
}

//==============================================================================
void EffectsPanel::toggle (int effectId)
{
    if (! a.locked())
        a.daw.setEffectBypassed (effectId, ! flagIn (a.project.effectWithId (effectId), ids::bypass));
}

void EffectsPanel::showMenuFor (int effectId, Component* target)
{
    const auto all = effects();
    auto at = -1;

    for (int i = 0; i < all.size(); ++i)
        if (idOf (all.getReference (i)) == effectId)
            at = i;

    if (at < 0 || a.locked())
        return;

    enum { openIt = 1, onOff, earlier, later, remove };
    PopupMenu menu;
    menu.addSectionHeader (effectName (all.getReference (at)));

    if (effectId != openId())
        menu.addItem (openIt, "Open");

    menu.addItem (onOff, flagIn (all.getReference (at), ids::bypass) ? "Turn on" : "Turn off");
    menu.addSeparator();
    menu.addItem (earlier, "Move earlier", at > 0);
    menu.addItem (later, "Move later", at < all.size() - 1);
    menu.addSeparator();
    menu.addItem (remove, "Remove");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe = SafePointer<EffectsPanel> (this), effectId] (int result)
    {
        if (safe == nullptr || result <= 0 || ! safe->a.project.effectWithId (effectId).isValid() || safe->a.locked())
            return;

        auto& daw = safe->a.daw;

        if (result == openIt)        safe->open (effectId);
        else if (result == onOff)    safe->toggle (effectId);
        else if (result == remove)   daw.removeEffect (effectId);
        else                         daw.moveEffect (effectId, result == earlier ? -1 : 1);
    });
}

void EffectsPanel::addEffect (Component* target)
{
    if (const auto t = track(); t.isValid())
        showAddEffectMenu (a, t, target);
}

//==============================================================================
int EffectsPanel::heightIn (int windowHeight, int most) const
{
    if (place != nullptr && stateNow() == State::plugin && place->wantedSize().y > 0)
        needed = place->wantedSize().y;

    const auto usual = jlimit (smallest, jmax (smallest, windowHeight * 56 / 100), grip + header + (needed > 0 ? needed : 340));
    return jmax (jmin (smallest, most), jmin (most, bigger ? most : dragged > 0 ? dragged : usual));
}

void EffectsPanel::layPlace()
{
    if (place == nullptr)
        return;

    // the plugin's whole size, as far as it is out of sight now: a bar takes room of its own, for nothing can be drawn over a plugin
    const auto most = isOpen && stateNow() == State::plugin ? place->mostScroll() : Point<int>();
    const Point<int> whole (most.x > 0 ? place->getWidth() + most.x : 0, most.y > 0 ? place->getHeight() + most.y : 0);
    auto showDown = whole.y > body.getHeight();
    const auto showAcross = whole.x > body.getWidth() - (showDown ? barWidth : 0);
    showDown = showDown || (showAcross && whole.y > body.getHeight() - barWidth);

    auto area = body;
    auto foot = showAcross ? area.removeFromBottom (barWidth) : Rectangle<int>();
    const auto side = showDown ? area.removeFromRight (barWidth) : Rectangle<int>();
    down.setVisible (showDown);
    across.setVisible (showAcross);
    down.setBounds (side);
    across.setBounds (foot.withWidth (jmin (foot.getWidth(), area.getWidth())));
    place->setBounds (area);

    const auto at = place->scrolled();
    down.setRangeLimits (0.0, jmax (1, whole.y), dontSendNotification);
    down.setCurrentRange (at.y, area.getHeight(), dontSendNotification);
    down.setSingleStepSize (24.0);
    across.setRangeLimits (0.0, jmax (1, whole.x), dontSendNotification);
    across.setCurrentRange (at.x, area.getWidth(), dontSendNotification);
    across.setSingleStepSize (24.0);
}

void EffectsPanel::scrollBarMoved (ScrollBar*, double)
{
    if (place != nullptr)
        place->setScroll ({ across.isVisible() ? roundToInt (across.getCurrentRangeStart()) : 0, down.isVisible() ? roundToInt (down.getCurrentRangeStart()) : 0 });
}

void EffectsPanel::resized()
{
    auto area = getLocalBounds();
    gripBar->setBounds (area.removeFromTop (grip));
    auto bar = area.removeFromTop (header).withTrimmedBottom (1).reduced (8, 0);
    const auto put = [&bar] (Component& c, int width) { c.setBounds (bar.removeFromRight (width).withSizeKeepingCentre (width, ui::controlHeight)); bar.removeFromRight (ui::gap); };
    put (closeButton, ui::controlHeight);

    if (windowButton.isVisible())
        put (windowButton, buttonWidth (windowButton));

    put (biggerButton, jmax (widthOf ("Smaller", ui::body()), widthOf ("Bigger", ui::body())) + 22);
    recordingArea = recordingText.isNotEmpty() ? bar.removeFromRight (jmin (widthOf (recordingText, ui::body()) + 12, bar.getWidth() / 2)) : Rectangle<int>();
    const auto name = widthOf (textIn (track(), ids::name), ui::title()) + 14;
    const auto titleWidth = title->isVisible() ? title->idealWidth() : 0;
    nameArea = bar.removeFromLeft (jmin (name, jmax (60, bar.getWidth() - jmin (titleWidth, 160) - 12)));
    bar.removeFromLeft (12);
    title->setBounds (bar.removeFromLeft (jmin (bar.getWidth(), titleWidth)).withSizeKeepingCentre (jmin (bar.getWidth() + titleWidth, titleWidth), ui::controlHeight)
                          .getIntersection (getLocalBounds()));

    // the chain, left to right as the sound passes: folded, the open one, folded, and the place for the next
    const auto all = effects();
    const auto openNow = openId();
    auto before = 0;

    while (before < all.size() && idOf (all.getReference (before)) != openNow)
        ++before;

    for (int i = 0; i < folds.size() && i < before; ++i)
        folds[i]->setBounds (area.removeFromLeft (folded));

    if (addButton.isVisible())
        addButton.setBounds (area.removeFromRight (folded).withHeight (folded).reduced (3));

    for (int i = folds.size(); --i >= before;)
        folds[i]->setBounds (area.removeFromRight (folded));

    body = area;

    layPlace();

    // a message stands in the middle, its buttons under it
    const auto lines = 20 + (sentence.isNotEmpty() ? 20 : 0);
    const auto buttons = firstAction.isVisible() ? 12 + ui::controlHeight : 0;
    messageArea = body.withSizeKeepingCentre (jmax (0, body.getWidth() - 24), lines + buttons);
    auto row = messageArea.withTrimmedTop (lines + 12);
    const auto w1 = buttonWidth (firstAction), w2 = secondAction.isVisible() ? buttonWidth (secondAction) : 0;
    row = row.withSizeKeepingCentre (w1 + (w2 > 0 ? ui::gap + w2 : 0), ui::controlHeight);
    firstAction.setBounds (row.removeFromLeft (w1));
    secondAction.setBounds (row.removeFromRight (w2));
}

void EffectsPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    const auto bar = Rectangle<int> (0, grip, getWidth(), header);
    g.setColour (ui::bg3);
    g.fillRect (bar);
    g.setColour (ui::lineDark);
    g.fillRect (bar.withTop (bar.getBottom() - 1));

    if (const auto t = track(); t.isValid())
    {
        g.setColour (look::colourOf (t));
        g.fillRect (nameArea.withWidth (3).withSizeKeepingCentre (3, 16));
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (textIn (t, ids::name), nameArea.withTrimmedLeft (10), Justification::centredLeft, true);
    }

    if (! recordingArea.isEmpty())
    {
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (recordingText, recordingArea, Justification::centredLeft, true);
    }

    if (addButton.isVisible())
    {
        g.setColour (ui::bg2);
        g.fillRect (addButton.getBounds().expanded (3).withBottom (getHeight()));
    }

    if (heading.isNotEmpty())
    {
        auto text = messageArea;
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (heading, text.removeFromTop (20), Justification::centred, true);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (sentence, text.removeFromTop (20), Justification::centred, true);
    }
}

//==============================================================================
var EffectsPanel::describe() const
{
    static const char* const states[] = { "noTrack", "folder", "midi", "none", "loading", "failed", "ownWindow", "plugin" };
    auto* o = new DynamicObject();
    o->setProperty ("available", available());
    o->setProperty ("open", isOpen);
    o->setProperty ("track", trackId);
    o->setProperty ("effect", openId());
    o->setProperty ("state", states[(int) stateNow()]);
    o->setProperty ("heading", heading);
    o->setProperty ("sentence", sentence);
    o->setProperty ("recording", recordingText);
    o->setProperty ("bigger", bigger);
    o->setProperty ("covered", covered);
    o->setProperty ("dragging", dragging);
    o->setProperty ("bounds", boxOf (getBounds()));
    o->setProperty ("body", boxOf (body));
    Array<var> chain, buttons;

    for (auto* f : folds)
    {
        auto* x = new DynamicObject();
        x->setProperty ("id", f->id);
        x->setProperty ("name", f->name);
        x->setProperty ("off", f->off);
        x->setProperty ("rect", boxOf (f->getBounds()));
        chain.add (var (x));
    }

    for (auto* b : { &biggerButton, &windowButton, &closeButton, &addButton, &firstAction, &secondAction })
        if (b->isVisible())
        {
            auto* x = new DynamicObject();
            x->setProperty ("text", b->label.isNotEmpty() ? b->label : b->getName());
            x->setProperty ("enabled", b->isEnabled());
            x->setProperty ("rect", boxOf (b->getBounds()));
            buttons.add (var (x));
        }

    o->setProperty ("folds", chain);
    o->setProperty ("buttons", buttons);
    o->setProperty ("title", title->isVisible() ? title->name : String());
    o->setProperty ("titleOff", title->isVisible() && title->off);
    o->setProperty ("titleRect", boxOf (title->getBounds()));
    o->setProperty ("place", place != nullptr ? place->describe() : var());
    o->setProperty ("bars", String (down.isVisible() ? "down" : "") + (across.isVisible() ? " across" : ""));
    o->setProperty ("placeShown", place != nullptr && place->isVisible());
    return var (o);
}

String EffectsPanel::test (const StringArray& w)
{
    const auto rest = w.joinIntoString (" ", 1);

    if (w[0] == "press")
    {
        for (auto* b : { &biggerButton, &windowButton, &closeButton, &addButton, &firstAction, &secondAction })
            if (b->isVisible() && (b->label == rest || (b->label.isEmpty() && b->getName() == rest)))
            {
                if (! b->isEnabled())
                    return "cannot be pressed: " + rest + "\n";

                b->onClick();
                return {};
            }

        return "nothing called " + rest + "\n";
    }

    if (w[0] == "fold")     { open (w[1].getIntValue()); return {}; }
    if (w[0] == "take")     { pretendTake = w[1] == "on"; refresh(); return {}; }
    if (w[0] == "light")    { toggle (w[1].getIntValue()); return {}; }
    if (w[0] == "height")   { dragged = w[1].getIntValue(); bigger = false; refresh(); if (onHeight != nullptr) onHeight(); return {}; }
    if (w[0] == "scroll")   { down.setCurrentRangeStart (w[2].getIntValue(), sendNotificationSync); across.setCurrentRangeStart (w[1].getIntValue(), sendNotificationSync); return {}; }
    if (w[0] == "place")    { StringArray r (w); r.remove (0); return place != nullptr ? place->test (r) : String ("no place\n"); }

    return "effects: " + w.joinIntoString (" ") + "?\n";
}
}
