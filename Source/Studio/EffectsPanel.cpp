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
        g.setColour (pt::text3);
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        return;
    }

    g.setColour (broken ? pt::rec : loading ? pt::text3 : pt::ok);
    g.fillEllipse (r);
}

Path expandIcon()   // two corners pulled apart: more room
{
    Path p;
    p.startNewSubPath (9.5f, 2.5f); p.lineTo (13.5f, 2.5f); p.lineTo (13.5f, 6.5f);
    p.startNewSubPath (13.5f, 2.5f); p.lineTo (9.0f, 7.0f);
    p.startNewSubPath (6.5f, 13.5f); p.lineTo (2.5f, 13.5f); p.lineTo (2.5f, 9.5f);
    p.startNewSubPath (2.5f, 13.5f); p.lineTo (7.0f, 9.0f);
    return icons::stroked (p);
}

Path ownWindowIcon()   // a window with its title bar
{
    Path p;
    p.addRoundedRectangle (2.0f, 3.0f, 12.0f, 10.0f, 1.5f);
    p.startNewSubPath (2.0f, 6.0f); p.lineTo (14.0f, 6.0f);
    return icons::stroked (p, 1.4f);
}

const Font cardLabel()   { return pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f); }
const Font cardWords()   { return pt::font (14.0f, ui::Weight::medium); }

/** A card of the chain: dark, rounded; a small spaced label over its words. */
void drawCard (Graphics& g, Rectangle<int> r, bool hover, bool chosen = false)
{
    g.setColour (chosen ? pt::bg4 : hover ? pt::bg4 : pt::bg3);
    g.fillRoundedRectangle (r.toFloat(), pt::cornerCard);

    if (chosen)
    {
        g.setColour (pt::text2);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), pt::cornerCard, 1.0f);
    }
}

void drawCardWords (Graphics& g, Rectangle<int> r, const String& label, const String& words, Colour ink, const String& after = {})
{
    auto top = r.withHeight (r.getHeight() / 2).withTrimmedBottom (1);
    auto bottom = r.withTrimmedTop (r.getHeight() / 2 + 1);
    pt::drawLabel (g, label, top, pt::text3, Justification::bottomLeft, cardLabel());
    g.setFont (cardWords());
    g.setColour (ink);
    const auto w = jmin (bottom.getWidth(), widthOf (words, cardWords()));
    g.drawText (words, bottom.removeFromLeft (w).withHeight (18), Justification::centredLeft, true);

    if (after.isNotEmpty())
    {
        g.setColour (pt::text3);
        g.setFont (pt::numbers (12.0f));
        g.drawText (after, bottom.withTrimmedLeft (6).withHeight (18), Justification::centredLeft, true);
    }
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

    virtual Rectangle<int> lightArea() const       { return getLocalBounds().withWidth (24); }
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

    virtual bool chosen() const                    { return false; }

    /** Revision S1: a card in the chain: its light, the effect icon (one for every effect: which kind a plugin is, is not
        known), its name spaced over the plugin's own. */
    int idealWidth() const
    {
        return jlimit (110, 230, 46 + jmax (widthOf (name.toUpperCase(), cardLabel()) + 12, widthOf (info, cardWords())) + 12);
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds();
        drawCard (g, r, isMouseOver(), chosen());
        drawLight (g, { 14.0f, (float) r.getCentreY() }, off, loading, broken);
        pt::drawIcon (g, pt::Icon::effect, Rectangle<float> (24.0f, (float) r.getCentreY() - 9.0f, 18.0f, 18.0f), off ? pt::text3 : pt::text1, 1.5f);
        drawCardWords (g, r.withTrimmedLeft (48).withTrimmedRight (8).reduced (0, 10), name, broken ? String ("Not working") : info, off || broken ? pt::text3 : pt::text1);
    }

    EffectsPanel& panel;
    int id = 0;
    String name, info;   // (info: the plugin's own name, "AUDelay")
    bool off = false, loading = false, broken = false;
};

/** The open effect's card in the chain: drawn chosen, joined to the window below; its name opens its menu. */
class EffectsPanel::Title final : public Fold
{
public:
    explicit Title (EffectsPanel& p) : Fold (p)    {}
    void clicked() override                        { panel.showMenuFor (id, this); }
    bool chosen() const override                   { return true; }
};

//==============================================================================
EffectsPanel::EffectsPanel (Arrange& arrange)  : a (arrange), place (PluginPlace::make (arrange.engine))
{
    setTitle ("Effects");
    title = std::make_unique<Title> (*this);
    inputPanel = std::make_unique<InputPanel> (a);
    addChildComponent (*inputPanel);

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

    for (auto* b : { &firstAction, &secondAction })
    {
        b->outlined = true;
        addChildComponent (b);
    }

    biggerButton.icon = expandIcon();
    windowButton.icon = ownWindowIcon();

    for (auto* b : { &previousButton, &nextButton, &biggerButton, &windowButton })
    {
        b->quiet = true;
        addChildComponent (b);
    }

    previousButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (1); };

    biggerButton.onClick = [this]
    {
        bigger = ! bigger;
        refresh();

        if (onHeight != nullptr)
            onHeight();
    };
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
    addChildComponent (addButton);
    addChildComponent (menuAnchor);
    addButton.iconSize = 14.0f;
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

bool EffectsPanel::inputShown() const
{
    const auto t = track();

    if (! trackinput::isAudioTrack (a, t))
        return false;

    const auto chosen = inputOn.find (trackId);
    return chosen != inputOn.end() && chosen->second;   // (only when chosen: New track, a click on INPUT, Choose input; T1, T4)
}

int EffectsPanel::openId() const
{
    if (inputShown())
        return 0;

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
    if (inputShown())       return State::input;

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

    if (const auto t = track(); trackinput::isAudioTrack (a, t))
        s << "|in" << (int) inputShown() << a.project.inputOf (t) << "," << a.project.inputRightOf (t) << "," << (int) a.project.monitorOf (t)
          << (int) flagIn (t, ids::armed) << (int) a.daw.trackInputHeard (trackId) << a.daw.trackInputProblem (trackId) << a.daw.interfaceInputs()
          << "|" << a.daw.trackInputDelay (trackId) << "|" << (int) a.daw.isRecording() << "|" << a.engine.members.size();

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
    {
        openOn[id] = effectId;
        inputOn[id] = false;
    }

    refresh();

    if (isOpen && onHeight != nullptr)
        onHeight();
}

void EffectsPanel::open (int effectId)            { showEffect (trackId, effectId); }

void EffectsPanel::showInput (int id)
{
    trackId = id;
    inputOn[id] = true;
    refresh();

    if (isOpen && onHeight != nullptr)
        onHeight();
}

void EffectsPanel::songChanged()
{
    openOn.clear();
    inputOn.clear();
    trackId = 0;
    refresh();
}

void EffectsPanel::setOpen (bool now)
{
    isOpen = now;

    if (! now)
        tellPlace();   // (the effect is handed back while the place is still showing: no picture is taken of it, to be thrown away)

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

    if (isOpen && inputPanel->isVisible())
        inputPanel->tick();

    if (isOpen && ! sourceCard.isEmpty() && trackinput::isAudioTrack (a, track()))
    {
        const auto now = ui::meterPosition (a.daw.trackInputLevel (trackId));

        if (std::abs (now - sourceLevel) > 0.004f)
        {
            sourceLevel = now;
            repaint (sourceCard);
        }
    }
}

void EffectsPanel::tellPlace()
{
    if (place == nullptr)
        return;

    const auto id = isOpen && stateNow() == State::plugin ? openId() : 0;

    if (id == 0 && told != 0)   // given back before it is hidden: hiding a place that still shows an effect takes its picture
    {
        told = 0;
        place->setEffect (nullptr, {});
    }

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
    const auto wanted = openNow == 0 ? all.size() : jmax (0, all.size() - 1);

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
        part.info = textIn (e, ids::name);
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
        case State::input:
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
    biggerButton.setName (bigger ? "Smaller" : "Bigger");
    biggerButton.setTitle (biggerButton.getName());
    biggerButton.setToggleState (bigger, dontSendNotification);
    biggerButton.setTooltip (bigger ? "Back to the height the effect needs" : "As much room as there is, with this track still in sight");
    biggerButton.setVisible (state != State::input);
    windowButton.setVisible (state == State::plugin);
    previousButton.setVisible (openNow != 0 && all.size() > 1);
    nextButton.setVisible (openNow != 0 && all.size() > 1);
    previousButton.setEnabled (all.size() > 1 && idOf (all.getReference (0)) != openNow);
    nextButton.setEnabled (all.size() > 1 && idOf (all.getLast()) != openNow);
    addButton.setVisible (t.isValid() && textIn (t, ids::kind) == "audio");
    addButton.setEnabled (editable);
    inputPanel->setVisible (isOpen && state == State::input);

    if (state == State::input)
    {
        inputPanel->pretendTake = pretendTake;
        inputPanel->setTrack (trackId);
    }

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

void EffectsPanel::step (int by)
{
    const auto all = effects();

    for (int i = 0; i < all.size(); ++i)
        if (idOf (all.getReference (i)) == openId() && isPositiveAndBelow (i + by, all.size()))
            return open (idOf (all.getReference (i + by)));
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
    // what the plugin asks for, and the bar across under it when it is wider than its place and cannot be made narrower
    // (else that bar would take 10 px of its height and a bar down the side would follow)
    if (place != nullptr && stateNow() == State::plugin && place->wantedSize().y > 0)
        needed = place->wantedSize().y + (place->mostScroll().x > 0 ? barWidth : 0);

    // the INPUT panel: its four cards (Design/05-studio.md T4), whatever an effect needed before
    const auto wants = stateNow() == State::input ? chainHeight + 10 + 262 - header : needed > 0 ? needed : 340;
    const auto usual = jlimit (smallest, jmax (smallest, windowHeight * 56 / 100), grip + header + wants);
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

void EffectsPanel::layChain()
{
    // Revision S1: the track, its source, its effects (the open one chosen), "+", its send, level and pan, its output,
    // left to right as the sound passes; short of room the track's own card goes first, then the cards narrow
    const auto t = track();
    const auto state = stateNow();
    headArea = sourceCard = sendCard = levelCard = outputCard = {};
    chainOrder.clear();
    const auto all = effects();
    const auto openNow = openId();
    auto before = 0;

    while (before < all.size() && idOf (all.getReference (before)) != openNow)
        ++before;

    std::vector<Component*> effectCards;

    for (int i = 0; i < folds.size() && i < before; ++i)   effectCards.push_back (folds[i]);
    if (title->isVisible())                                effectCards.push_back (title.get());
    for (int i = before; i < folds.size(); ++i)            effectCards.push_back (folds[i]);

    if (! t.isValid())
    {
        for (auto* c : effectCards)
            c->setBounds ({});
        return;
    }

    const auto inChain = state != State::folder;
    const auto hasSends = ! a.project.sendsOf (t).isEmpty();
    enum What { head, source, effect, add, send, level, output };
    struct Item { What what; int width, least; Component* c; };
    std::vector<Item> items;
    items.push_back ({ head, 170, 0, nullptr });

    if (inChain)
    {
        items.push_back ({ source, trackinput::isAudioTrack (a, t) ? 200 : 150, 96, nullptr });

        for (auto* c : effectCards)
            items.push_back ({ effect, static_cast<Fold*> (c)->idealWidth(), 96, c });

        if (addButton.isVisible())
            items.push_back ({ add, 44, 36, &addButton });

        if (hasSends)
            items.push_back ({ send, 160, 104, nullptr });

        items.push_back ({ level, 140, 104, nullptr });
        items.push_back ({ output, 160, 104, nullptr });
    }

    const auto row = Rectangle<int> (12, 14, getWidth() - 24, chainHeight - 26);
    auto gap = 22;
    const auto total = [&]
    {
        auto sum = 0;
        for (auto& i : items) sum += i.width;
        return sum + gap * jmax (0, (int) items.size() - 1);
    };

    if (total() > row.getWidth() && items.size() > 1)
        items.erase (items.begin());   // (the track's name is in the tab's bar and on its header)

    for (auto pass = 0; pass < 40 && total() > row.getWidth(); ++pass)
    {
        auto changed = false;

        for (auto& i : items)
            if (i.width > i.least)   { i.width = jmax (i.least, i.width - 8); changed = true; }

        if (! changed)
        {
            if (gap > 10)   gap -= 4;
            else            break;
        }
    }

    auto x = row.getX();

    for (auto& i : items)
    {
        const auto r = Rectangle<int> (x, row.getY(), i.width, row.getHeight());
        x += i.width + gap;

        switch (i.what)
        {
            case head:     headArea = r; continue;   // (no wire into the track's own card)
            case source:   sourceCard = r; break;
            case effect:   i.c->setBounds (r); break;
            case add:      i.c->setBounds (r.withSizeKeepingCentre (i.width, row.getHeight())); break;
            case send:     sendCard = r; break;
            case level:    levelCard = r; break;
            case output:   outputCard = r; break;
        }

        chainOrder.push_back (r);
    }

    if (items.empty() || items.front().what != head)
        headArea = {};
}

void EffectsPanel::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (chainHeight);
    layChain();

    // the open effect's window: its bar (on / off, its name; the effect before and after, more room, its own window),
    // then the plugin's view
    frameArea = area.reduced (12, 0).withTrimmedBottom (10);
    auto frame = frameArea;
    barArea = frame.removeFromTop (barHeight);
    auto bar = barArea.reduced (12, 0);
    const auto put = [&bar] (Component& c, int width) { c.setBounds (bar.removeFromRight (width).withSizeKeepingCentre (width, 32)); bar.removeFromRight (6); };

    if (windowButton.isVisible())    put (windowButton, 36);
    put (biggerButton, 36);

    if (nextButton.isVisible())
    {
        bar.removeFromRight (6);
        put (nextButton, 32);
        put (previousButton, 32);
    }

    recordingArea = recordingText.isNotEmpty() ? bar.removeFromRight (jmin (widthOf (recordingText, ui::body()) + 12, bar.getWidth() / 2)) : Rectangle<int>();
    switchArea = title->isVisible() ? bar.removeFromLeft (40).withSizeKeepingCentre (40, 22) : Rectangle<int>();
    nameArea = bar.withTrimmedLeft (12);
    body = frame;

    layPlace();
    inputPanel->setBounds (frameArea);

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
    g.fillAll (pt::bg2);
    const auto t = track();

    // the wires, an arrow into each card
    for (size_t i = 0; i + 1 < chainOrder.size(); ++i)
    {
        const auto from = (float) chainOrder[i].getRight() + 3.0f, to = (float) chainOrder[i + 1].getX() - 3.0f;
        const auto y = (float) chainOrder[i].getCentreY();

        if (to - from < 6.0f)
            continue;

        g.setColour (pt::tick);
        g.fillRect (from, y - 0.5f, to - from - 4.0f, 1.0f);
        Path head;
        head.addTriangle (to - 5.0f, y - 3.5f, to - 5.0f, y + 3.5f, to, y);
        g.fillPath (head);
    }

    if (t.isValid())
    {
        const Member* who = player();
        const auto master = a.project.isMaster (t), bus = a.project.isBus (t) && ! master;
        const auto kind = textIn (t, ids::kind);
        const auto midi = kind == "midi", dry = textIn (t, ids::source) == "dry";
        String whoName;

        if (who != nullptr)
        {
            auto* holder = who->ownerId != 0 ? a.engine.find (who->ownerId) : who;
            whoName = holder != nullptr ? holder->name : who->name;
        }

        const auto audioTrack = trackinput::isAudioTrack (a, t);
        const auto sourceWord = master ? String ("All") : bus ? String ("In") : midi ? String ("MIDI") : dry ? String ("Dry")
                              : who != nullptr ? String ("Wet")
                              : audioTrack ? trackinput::chainWords (a.engine, a.project.inputOf (t), a.project.inputRightOf (t))
                              : String ("Audio");

        if (! headArea.isEmpty())   // the track: its icon, NAME, player and what it is
        {
            const auto circle = headArea.withWidth (36).withSizeKeepingCentre (36, 36).toFloat();
            g.setColour (pt::bg1);
            g.fillEllipse (circle);
            pt::drawIcon (g, master ? pt::Icon::mix : bus ? pt::Icon::module : who != nullptr ? pt::iconFor (*who) : audioTrack ? pt::Icon::socket : pt::Icon::wave,
                          circle.reduced (9.0f), look::colourOf (t), 1.7f);
            auto words = headArea.withTrimmedLeft (46).reduced (0, 10);
            g.setColour (pt::text1);
            g.setFont (pt::font (16.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
            g.drawFittedText (textIn (t, ids::name).toUpperCase(), words.removeFromTop (words.getHeight() / 2), Justification::bottomLeft, 1, 0.8f);
            g.setColour (pt::text3);
            g.setFont (pt::font (13.0f));
            g.drawText (whoName.isNotEmpty() ? whoName + " " + String::fromUTF8 ("\xc2\xb7") + " " + sourceWord.toLowerCase() : sourceWord, words, Justification::centredLeft, true);
        }

        if (! sourceCard.isEmpty() && trackinput::isAudioTrack (a, t))
        {
            // the INPUT block (Design/05-studio.md T4): the socket, INPUT with headphones while heard, the input, a meter
            const auto chosen = inputShown();
            const auto left = a.project.inputOf (t), right = a.project.inputRightOf (t);
            const auto problem = a.daw.trackInputProblem (trackId);
            const auto missing = left >= 0 && problem.isNotEmpty();
            drawCard (g, sourceCard, hovered == Card::source, false);

            if (chosen)
            {
                g.setColour (pt::bg3);
                g.fillRoundedRectangle (sourceCard.toFloat(), pt::cornerCard);
                g.setColour (pt::text2);
                g.fillRoundedRectangle (sourceCard.toFloat().withHeight (2.0f).reduced (6.0f, 0.0f), 1.0f);
            }

            pt::drawIcon (g, pt::Icon::socket, Rectangle<float> ((float) sourceCard.getX() + 12.0f, (float) sourceCard.getCentreY() - 11.0f, 22.0f, 22.0f), pt::text2, 1.5f);
            auto words = sourceCard.withTrimmedLeft (44).withTrimmedRight (10).reduced (0, 10);
            const auto meter = words.removeFromRight (jmin (64, words.getWidth() / 3)).withSizeKeepingCentre (jmin (64, words.getWidth() / 3), 8);
            const auto label = String ("Input");
            const auto value = left < 0 ? String ("No input") : trackinput::chainWords (a.engine, left, right);
            drawCardWords (g, words, label, value, missing ? pt::warn : left < 0 ? pt::text2 : pt::text1);

            if (a.daw.trackInputHeard (trackId))
            {
                const auto lw = pt::width (cardLabel(), label.toUpperCase());
                pt::drawIcon (g, pt::Icon::headphones, Rectangle<float> ((float) words.getX() + (float) lw + 6.0f, (float) words.getCentreY() - 15.0f, 13.0f, 13.0f), pt::ok, 1.6f);
            }

            if (! meter.isEmpty())   // two thin bars: what comes in, before the effects
            {
                const auto bar = meter.toFloat();
                for (int i = 0; i < 2; ++i)
                {
                    const auto r = Rectangle<float> (bar.getX(), bar.getY() + (float) i * 5.0f, bar.getWidth(), 3.0f);
                    g.setColour (pt::meterWell);
                    g.fillRect (r);
                    g.setColour (pt::meter);
                    g.fillRect (r.withWidth (r.getWidth() * (left < 0 || missing ? 0.0f : sourceLevel)));
                }
            }
        }
        else if (! sourceCard.isEmpty())
        {
            drawCard (g, sourceCard, hovered == Card::source && midi);
            pt::drawIcon (g, midi ? pt::Icon::midi : bus || master ? pt::Icon::input : pt::Icon::wave,
                          Rectangle<float> ((float) sourceCard.getX() + 12.0f, (float) sourceCard.getCentreY() - 10.0f, 20.0f, 20.0f), pt::text2, 1.5f);
            const auto words = midi ? (who != nullptr && who->plugin ? who->plugin->name : String ("No plugin"))
                             : whoName.isNotEmpty() ? whoName : bus ? String ("Sends, outputs") : master ? String ("Every track") : String ("Recording");
            drawCardWords (g, sourceCard.withTrimmedLeft (42).withTrimmedRight (8).reduced (0, 10), sourceWord, words,
                           midi && (who == nullptr || ! who->plugin) ? pt::warn : pt::text1);
        }

        if (addButton.isVisible())   // the place for the next effect: a dashed card
        {
            Path outline;
            outline.addRoundedRectangle (addButton.getBounds().toFloat().reduced (0.5f), pt::cornerCard);
            const float dashes[] { 4.0f, 3.0f };
            PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
            g.setColour (pt::line2.brighter (0.3f));
            g.fillPath (outline);
        }

        if (! sendCard.isEmpty())
        {
            const auto sends = a.project.sendsOf (t);
            drawCard (g, sendCard, hovered == Card::send);
            pt::drawIcon (g, pt::Icon::output, Rectangle<float> ((float) sendCard.getX() + 12.0f, (float) sendCard.getCentreY() - 10.0f, 20.0f, 20.0f), pt::text2, 1.5f);
            const auto& first = sends.getReference (0);
            drawCardWords (g, sendCard.withTrimmedLeft (42).withTrimmedRight (8).reduced (0, 10), sends.size() > 1 ? "Sends " + String (sends.size()) : String ("Send"),
                           textIn (first.bus, ids::name), pt::text1, look::decibels (first.gainDb).upToFirstOccurrenceOf (" ", false, false));
        }

        if (! levelCard.isEmpty())
        {
            drawCard (g, levelCard, false);
            const auto db = look::decibels ((double) t.getProperty (ids::gainDb));
            drawCardWords (g, levelCard.reduced (14, 10), master ? String ("Level") : String ("Level ") + String::fromUTF8 ("\xc2\xb7") + " Pan",
                           master ? db : db + "  " + look::panText ((double) t.getProperty (ids::pan)), pt::text1);
        }

        if (! outputCard.isEmpty())
        {
            const auto into = a.project.outputOf (t);
            drawCard (g, outputCard, hovered == Card::output);
            pt::drawIcon (g, master ? pt::Icon::speaker : pt::Icon::mix,
                          Rectangle<float> ((float) outputCard.getX() + 12.0f, (float) outputCard.getCentreY() - 10.0f, 20.0f, 20.0f), pt::text2, 1.5f);
            drawCardWords (g, outputCard.withTrimmedLeft (42).withTrimmedRight (8).reduced (0, 10), "Output",
                           master ? String ("Main mix") : into.isValid() ? textIn (into, ids::name) : a.project.masterTrack().isValid() ? String ("Song master") : String ("Main mix"),
                           pt::text1);
        }
    }

    if (stateNow() == State::input)   // the INPUT panel draws its own frame: only the join to the chosen block
    {
        g.setColour (pt::bg3);
        g.fillRect (Rectangle<int> (sourceCard.getX(), sourceCard.getBottom() - 8, sourceCard.getWidth(), frameArea.getY() - sourceCard.getBottom() + 10));
        return;
    }

    // the window: its bar joined to the chosen card above, then the place for the plugin
    g.setColour (pt::bg1);
    g.fillRoundedRectangle (frameArea.toFloat(), pt::cornerCard);
    g.setColour (pt::bg3);
    g.fillRoundedRectangle (barArea.toFloat(), pt::cornerCard);
    g.fillRect (barArea.withTrimmedTop (barArea.getHeight() / 2));

    if (title->isVisible() && ! title->getBounds().isEmpty())
    {
        const auto tb = title->getBounds();
        g.setColour (pt::bg3);
        g.fillRect (Rectangle<int> (tb.getX() + 8, tb.getBottom() - 2, tb.getWidth() - 16, barArea.getY() - tb.getBottom() + 2));
    }

    if (title->isVisible() && ! switchArea.isEmpty())
    {
        const auto on = ! title->off;
        const auto sw = switchArea.toFloat();
        g.setColour (on ? pt::ok : pt::bg5);
        g.fillRoundedRectangle (sw, sw.getHeight() * 0.5f);
        g.setColour (on ? Colours::white : pt::text2);
        g.fillEllipse (Rectangle<float> (sw.getHeight() - 6.0f, sw.getHeight() - 6.0f).withCentre ({ on ? sw.getRight() - sw.getHeight() * 0.5f : sw.getX() + sw.getHeight() * 0.5f, sw.getCentreY() }));

        auto words = nameArea;
        pt::drawIcon (g, pt::Icon::effect, words.removeFromLeft (20).toFloat().withSizeKeepingCentre (18.0f, 18.0f), on ? pt::text1 : pt::text3, 1.5f);
        words.removeFromLeft (10);
        g.setColour (on ? pt::text1 : pt::text2);
        g.setFont (pt::font (16.0f, ui::Weight::bold));
        const auto w = jmin (words.getWidth(), widthOf (title->name, pt::font (16.0f, ui::Weight::bold)));
        g.drawText (title->name, words.removeFromLeft (w), Justification::centredLeft, true);
        const auto e = a.project.effectWithId (title->id);
        const auto kind = textIn (e, ids::plugin).startsWith ("AudioUnit") ? String ("AU") : String ("VST3");
        g.setColour (pt::text3);
        g.setFont (pt::font (13.0f));
        g.drawText (title->info + " " + String::fromUTF8 ("\xc2\xb7") + " " + kind + (title->off ? String (" ") + String::fromUTF8 ("\xc2\xb7") + " off" : String()),
                    words.withTrimmedLeft (10), Justification::centredLeft, true);
    }
    else if (t.isValid() && heading.isEmpty())
    {
        g.setColour (pt::text2);
        g.setFont (pt::font (14.0f));
        g.drawText (textIn (t, ids::name), nameArea, Justification::centredLeft, true);
    }

    if (! recordingArea.isEmpty())
    {
        g.setColour (pt::text2);
        g.setFont (ui::body());
        g.drawText (recordingText, recordingArea, Justification::centredRight, true);
    }

    if (heading.isNotEmpty())
    {
        auto text = messageArea;
        g.setColour (pt::text1);
        g.setFont (ui::title());
        g.drawText (heading, text.removeFromTop (20), Justification::centred, true);
        g.setColour (pt::text2);
        g.setFont (ui::body());
        g.drawText (sentence, text.removeFromTop (20), Justification::centred, true);
    }
}

EffectsPanel::Card EffectsPanel::cardAt (Point<int> p) const
{
    if (switchArea.expanded (4).contains (p) && title->isVisible())   return Card::onOff;
    if (headArea.contains (p))     return Card::head;
    if (sourceCard.contains (p))   return Card::source;
    if (sendCard.contains (p))     return Card::send;
    if (levelCard.contains (p))    return Card::level;
    if (outputCard.contains (p))   return Card::output;
    return Card::none;
}

void EffectsPanel::mouseMove (const MouseEvent& e)
{
    const auto now = cardAt (e.getPosition());
    const auto routable = textIn (track(), ids::kind) == "audio" && ! a.project.isBus (track());
    const auto clickable = now == Card::onOff || (now == Card::source && (stateNow() == State::midi || trackinput::isAudioTrack (a, track())))
                        || ((now == Card::send || now == Card::output) && routable);
    setMouseCursor (clickable ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    if (std::exchange (hovered, clickable ? now : Card::none) != hovered)
        repaint();
}

void EffectsPanel::mouseExit (const MouseEvent&)
{
    if (std::exchange (hovered, Card::none) != Card::none)
        repaint();
}

void EffectsPanel::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;

    const auto card = cardAt (e.getPosition());
    const auto t = track();

    if (card == Card::onOff)
    {
        toggle (title->id);
    }
    else if (card == Card::source && trackinput::isAudioTrack (a, t))
    {
        showInput (trackId);
    }
    else if (card == Card::source && stateNow() == State::midi)
    {
        if (auto* m = player(); m != nullptr && onOpenOnStage != nullptr)
            onOpenOnStage (m->id);
    }
    else if (card == Card::send || card == Card::output)
    {
        menuAnchor.setBounds (card == Card::send ? sendCard : outputCard);
        showRoutingMenu (a, t, &menuAnchor);
    }
}

String EffectsPanel::getTooltip()
{
    const auto t = track();
    const auto name = textIn (t, ids::name);

    switch (cardAt (getMouseXYRelative()))
    {
        case Card::onOff:    return title->name + (title->off ? " is off. Click to turn it on" : " is on. Click to turn it off");
        case Card::head:     return name + ": the track whose effects these are. Click another track to see its own";
        case Card::source:   if (trackinput::isAudioTrack (a, t))
                                 return "Input. What " + name + " records and how you hear it. Click choose";
                             return stateNow() == State::midi ? "What plays " + name + ": its player's plugin. Click to open it on the Stage"
                                                              : "What comes into " + name + "'s effects, from the left";
        case Card::send:     return "What " + name + " also sends to a bus. Click to change it";
        case Card::level:    return name + "'s level and pan. Change them on its header or in the Song mixer";
        case Card::output:   return "Where " + name + " plays into. Click to change it";
        case Card::none:     break;
    }

    return {};
}

//==============================================================================
var EffectsPanel::describe() const
{
    static const char* const states[] = { "noTrack", "folder", "midi", "none", "loading", "failed", "ownWindow", "plugin", "input" };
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
    o->setProperty ("bar", boxOf (barArea));
    o->setProperty ("cards", [this]
    {
        auto* c = new DynamicObject();
        c->setProperty ("head", boxOf (headArea)); c->setProperty ("source", boxOf (sourceCard)); c->setProperty ("send", boxOf (sendCard));
        c->setProperty ("level", boxOf (levelCard)); c->setProperty ("output", boxOf (outputCard)); c->setProperty ("switch", boxOf (switchArea));
        return var (c);
    }());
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

    for (auto* b : { &biggerButton, &windowButton, &previousButton, &nextButton, &addButton, &firstAction, &secondAction })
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
    o->setProperty ("inputShown", inputShown());
    o->setProperty ("input", inputPanel->isVisible() ? inputPanel->describe() : var());
    return var (o);
}

String EffectsPanel::test (const StringArray& w)
{
    const auto rest = w.joinIntoString (" ", 1);

    if (w[0] == "press")
    {
        for (auto* b : { &biggerButton, &windowButton, &previousButton, &nextButton, &addButton, &firstAction, &secondAction })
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
    if (w[0] == "inputblock")   { showInput (trackId); return {}; }
    if (w[0] == "input")    { StringArray r (w); r.remove (0); return inputPanel->test (r); }
    if (w[0] == "take")     { pretendTake = w[1] == "on"; refresh(); return {}; }
    if (w[0] == "light")    { toggle (w[1].getIntValue()); return {}; }
    if (w[0] == "height")   { dragged = w[1].getIntValue(); bigger = false; refresh(); if (onHeight != nullptr) onHeight(); return {}; }
    if (w[0] == "scroll")   { down.setCurrentRangeStart (w[2].getIntValue(), sendNotificationSync); across.setCurrentRangeStart (w[1].getIntValue(), sendNotificationSync); return {}; }
    if (w[0] == "place")    { StringArray r (w); r.remove (0); return place != nullptr ? place->test (r) : String ("no place\n"); }

    return "effects: " + w.joinIntoString (" ") + "?\n";
}
}
