#include "FirstRunGuide.h"
#include "Hints.h"
#include "Studio/Studio.h"
#include "Possessive.h"

using namespace firstrun;

namespace
{
double now()   { return Time::getMillisecondCounterHiRes(); }

Font railFont()    { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f); }
Font headFont()    { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.1f); }
Font partFont()    { return pt::font (12.0f, ui::Weight::medium); }

const String dotSep = String::fromUTF8 (" \xc2\xb7 ");

String mark (State s, bool current, bool recording)
{
    if (recording)            return String::fromUTF8 ("\xe2\x97\x8f");   // ●
    if (s == State::done)     return String::fromUTF8 ("\xe2\x9c\x93");   // ✓
    if (s == State::blocked)  return String::fromUTF8 ("\xe2\x97\x8f");
    if (s == State::notNeeded) return String::fromUTF8 ("\xe2\x80\x93");  // –
    return current ? String::fromUTF8 ("\xe2\x97\x8f") : String::fromUTF8 ("\xe2\x97\x8b");   // ● ○
}

/** The part as the rail names it after the current entry, in sentence case: "plug in", "headphones", "take 1". */
String partOnRail (const Step& s)
{
    if (s.recording)
        return s.title.startsWithIgnoreCase ("Recording ") ? s.title.fromFirstOccurrenceOf ("Recording ", false, true) : String();

    switch (s.part)
    {
        case Part::plugIn:     return "plug in";
        case Part::headphones: return "headphones";
        case Part::hear:       return "hear yourself";
        case Part::sound:      return "sound";
        case Part::none:       break;
    }

    return {};
}
}

//==============================================================================
FirstRunGuide::FirstRunGuide (Engine& e)  : engine (e)
{
    setRepaintsOnMouseActivity (true);
    setWantsKeyboardFocus (true);   // (the guide's keyboard home: B5)
    setTitle ("Setting up");
    setVisible (false);
}

int FirstRunGuide::heightFor (int) const   { return opened ? railHeight : 0; }

void FirstRunGuide::open (bool slideIn)
{
    const auto was = opened;
    opened = true;
    confirmingSkip = notYetOpen = hidden = false;
    causeIndex = -1;
    facts = firstrun::facts (engine, missingDevice != nullptr ? missingDevice() : String());
    factsAt = now();
    mem.heard.clear();   // (spec 6: Hear yourself is asked again on every opening)
    mem.bandConfirmed = engine.playerCount() > 0;   // (a band already there, or a launch after quitting half way: on to its players)
    update (true);
    index = -1;
    setIndex (firstNotDone());
    sliding = slideIn && ! systemReducesMotion();
    slideStart = now();
    setVisible (true);
    startTimerHz (30);

    if (! was && onHeightChanged != nullptr)
        onHeightChanged();
}

void FirstRunGuide::close()
{
    if (! opened)
        return;

    opened = false;
    stopTimer();
    setVisible (false);

    if (onHeightChanged != nullptr)
        onHeightChanged();

    if (onClosed != nullptr)
        onClosed();
}

//==============================================================================
int FirstRunGuide::firstNotDone (int from) const
{
    for (int i = from; i < (int) all.size(); ++i)
        if (all[(size_t) i].state == State::toDo || all[(size_t) i].state == State::blocked)
            if (all[(size_t) i].kind != Kind::phones || from > 0)   // (the phone app is optional: not where it opens)
                return i;

    return (int) all.size();   // (everything done: the finished line)
}

String FirstRunGuide::stepKey (const Step* s) const
{
    if (s == nullptr)
        return "finished";

    return kindWord (s->kind) + ":" + String (s->playerId) + ":" + partWord (s->part) + ":" + String (s->memberId);
}

void FirstRunGuide::setIndex (int i, bool announce)
{
    i = jlimit (0, (int) all.size(), i);
    const auto changed = i != index;
    index = i;
    confirmingSkip = notYetOpen = false;
    hidden = false;           // (× hides the caption until the next step: B2)
    causeIndex = -1;
    hopIndex = -1;
    tickedAt = 0.0;
    shownKey = stepKey (shown());
    shownState = shown() != nullptr ? shown()->state : State::done;

    // a later step shown: the band is as it is (spec 4.2)
    if (auto* s = shown(); s != nullptr && (int) s->kind > (int) Kind::band && engine.playerCount() > 0)
        mem.bandConfirmed = true;

    ringSince = now();
    layoutParts();
    repaint();

    if (changed && announce && onStepShown != nullptr)
        onStepShown (shown());

    if (onHeightChanged != nullptr)
        onHeightChanged();
}

void FirstRunGuide::showStep (int i)
{
    if (i == index && hidden)   // (the entry painted light: a click shows the caption again)
    {
        hidden = false;
        ringSince = now();
        repaint();

        if (onHeightChanged != nullptr)
            onHeightChanged();

        return;
    }

    setIndex (i);
}

void FirstRunGuide::next()
{
    if (index >= (int) all.size())
        return;

    // the next one not done after this one; none left after it: the finished line, which names any left undone
    auto to = firstNotDone (index + 1);

    if (to == index)
        to = index + 1;

    setIndex (to);
}

void FirstRunGuide::back()   { if (index > 0) setIndex (index - 1); }

void FirstRunGuide::refreshNow()   { update (true); }

//==============================================================================
void FirstRunGuide::update (bool force)
{
    if (! opened)
        return;

    const auto t = now();

    if (force || t - factsAt > 1000.0)   // (the device list asks the system: once a second)
    {
        facts = firstrun::facts (engine, missingDevice != nullptr ? missingDevice() : String());
        factsAt = t;
    }

    const auto order = playersInOrder != nullptr ? playersInOrder() : Array<int>();
    firstrun::observe (engine, mem, order);
    const auto previousKind = shown() != nullptr ? shown()->kind : Kind::phones;
    const auto previousPlayer = shown() != nullptr ? shown()->playerId : 0;
    const auto wasFinished = index >= (int) all.size();
    all = firstrun::steps (engine, mem, facts, order, phonesSeen != nullptr ? phonesSeen() : 0);

    // the same step kept shown when the rail grows or shrinks (a player added in front, or taken out)
    if (! wasFinished)
    {
        auto found = -1;

        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].kind == previousKind && all[(size_t) i].playerId == (previousKind == Kind::player ? previousPlayer : all[(size_t) i].playerId))
                found = i;

        if (found >= 0)
            index = found;
        else if (previousKind == Kind::player)   // (that player is gone: the Band step)
            index = 1;

        index = jlimit (0, (int) all.size(), index);
    }
    else
    {
        index = (int) all.size();
    }

    // a take started while the guide is open (from a phone too): its recording form (spec 6)
    for (int i = 0; i < (int) all.size(); ++i)
        if (all[(size_t) i].recording && index != i)
        {
            setIndex (i);
            break;
        }

    auto* s = shown();
    const auto key = stepKey (s);

    // a plug-in part that has just ticked stays a moment (until Next, while too loud or too quiet: spec 3b)
    if (s != nullptr && s->kind == Kind::player && key != shownKey && shownKey.startsWith ("player:" + String (s->playerId) + ":plugIn:"))
    {
        const auto member = shownKey.fromLastOccurrenceOf (":", false, false).getIntValue();

        if (member != 0 && ! heldOnce.count (member) && mem.soundSeen.count (member))
        {
            heldOnce.insert (member);
            mem.holdMember = member;
            mem.holdSince = t;
            auto* m = engine.find (member);
            mem.holdUntilNext = m != nullptr && m->inputClipped;
            all = firstrun::steps (engine, mem, facts, order, phonesSeen != nullptr ? phonesSeen() : 0);
            s = shown();
        }
    }

    const auto resting = isMouseOver (true) || (pointerOnCaption != nullptr && pointerOnCaption());

    if (mem.holdMember != 0 && ! mem.holdUntilNext && t - mem.holdSince > 1200.0 && ! resting)
    {
        mem.holdMember = 0;
        all = firstrun::steps (engine, mem, facts, order, phonesSeen != nullptr ? phonesSeen() : 0);
        s = shown();
    }

    // which input lights: asked only for the plug-in part shown, with the rail on screen and its caption not hidden (asking
    // meters every input for two seconds: realtime-rules 3.12; the architect's narrowing (a) of 3.17)
    if (s != nullptr && s->wantsLitInput && index >= 0 && index < (int) all.size())
    {
        auto& shownStep = all[(size_t) index];
        shownStep.readingInput = isShowing() && ! hidden ? firstrun::litInput (engine) : -1;
    }

    const auto newKey = stepKey (s);

    if (newKey != shownKey)
    {
        shownKey = newKey;
        ringSince = t;
        notYetOpen = false;
        hidden = false;
        causeIndex = -1;
        hopIndex = -1;
    }

    // a step that ticks moves on by itself 1.2 s later, unless the pointer is on the caption or the rail (B9). Play back
    // stays: its caption then points to where takes live, with Next
    if (s != nullptr)
    {
        const auto state = s->state;

        if (state == State::done && shownState != State::done && ! wasFinished)
            tickedAt = t;

        shownState = state;

        if (tickedAt > 0.0 && t - tickedAt > 1200.0 && ! resting && ! confirmingSkip && s->kind != Kind::playBack)
        {
            tickedAt = 0.0;

            if (s->kind == Kind::band)   // (That's everyone: the first player)
                setIndex (index + 1);
            else
                next();
        }
    }

    layoutParts();
    repaint();
}

void FirstRunGuide::timerCallback()
{
    ++ticks;

    if (ticks % 8 == 0)   // (four times a second: spec 4)
        update();

    // Hear yourself's lights: green while sound has passed each in the last two seconds (read at the window's rate)
    if (auto* s = shown(); s != nullptr && s->reading == Reading::lights)
        if (auto* p = engine.find (s->playerId))
            if (auto* m = engine.find (s->memberId))
            {
                const float levels[3] { m->inputLevel > 0.0f ? m->inputLevel : (m->isInstrumentPlugin() ? m->sendLevel : 0.0f), m->sendLevel, s->lastIsMain ? engine.masterLevel : p->mixMeter };

                for (int i = 0; i < 3; ++i)
                    if (levels[i] > soundFloor)
                        lightSeen[i][p->id] = now();
            }

    if (sliding && now() - slideStart > 300.0)
        sliding = false;

    if (sliding)
        repaint();
}

//==============================================================================
std::vector<FirstRunGuide::Target> FirstRunGuide::targets() const
{
    if (! opened || confirmingSkip)
        return {};

    auto* s = shown();

    if (s == nullptr)   // (the finished line: nothing in the window to point at, B7)
        return { { Ring::railEntry, 0, -1, "above" } };

    const auto member = s->kind == Kind::player && (s->part == Part::plugIn || (s->part == Part::hear && s->tooLoud)) ? s->memberId : s->playerId;

    if (notYetOpen && causeIndex >= 0 && causeIndex < (int) s->causes.size())
    {
        const auto& c = s->causes[(size_t) causeIndex];
        return { { c.ring, c.memberId != 0 ? c.memberId : s->playerId, -1, "right,left,below,above" } };
    }

    std::vector<Target> list;

    for (auto& h : s->hops)
        list.push_back ({ h.ring, h.ring == Ring::playerTab ? s->playerId : member, s->readingInput, h.sides });

    if (list.empty())
        list.push_back ({ Ring::railEntry, 0, -1, "above" });

    return list;
}

void FirstRunGuide::setHop (int h)
{
    if (h != hopIndex)
    {
        hopIndex = h;
        ringSince = now();
    }
}

bool FirstRunGuide::captionWanted() const   { return opened && ! hidden && ! confirmingSkip; }

Ring FirstRunGuide::ring (int& memberId, int& input) const
{
    memberId = input = 0;
    const auto t = targets();

    if (! captionWanted() || t.empty())
        return Ring::none;

    const auto& x = t[(size_t) jlimit (0, (int) t.size() - 1, hopIndex < 0 ? (int) t.size() - 1 : hopIndex)];
    memberId = x.memberId;
    input = x.input;
    return x.ring;
}

String FirstRunGuide::labelOf (const Step* s) const
{
    if (s == nullptr)
        return "Setting up";

    String k = "Setting up" + dotSep + "Step " + String (index + 1) + dotSep + s->rail;

    if (s->kind == Kind::player && s->part != Part::none)
        k << dotSep << partOnRail (*s);

    if (s->kind == Kind::phones)
        k << dotSep << "optional";

    return k;
}

std::vector<GuideCaption::Light> FirstRunGuide::lights (const Step& s) const
{
    std::vector<GuideCaption::Light> l;
    const auto t = now();
    const String names[3] { s.tooLoud ? String ("Too loud") : String ("Coming in"), s.middleLight, s.lastLight };

    for (int i = 0; i < 3; ++i)
    {
        const auto on = lightSeen[i].count (s.playerId) && t - lightSeen[i][s.playerId] < 2000.0;
        l.push_back ({ names[i], on, i == 0 && s.tooLoud });
    }

    return l;
}

GuideCaption::Content FirstRunGuide::caption() const
{
    GuideCaption::Content c;
    auto* s = shown();

    if (! captionWanted())
        return c;

    c.label = labelOf (s);
    c.hideHelp = s != nullptr ? "Hide this for now. Click " + s->rail.toUpperCase() + " under Setting up, at the bottom of the window, to show it again."
                              : String ("Hide this for now. Click SETTING UP, at the bottom of the window, to show it again.");

    if (s == nullptr)   // the finished line (4.7), on the rail
    {
        c.title = finishedTitle (engine, all);
        c.line = finishedLine (engine, facts);

        if (c.line.isEmpty())
            c.line = String::fromUTF8 ("Press Record take whenever you want to record. Help \xe2\x80\xba Set up the band... brings this guide back.");

        c.buttons = { { "Done", Action::done, true } };
        return c;
    }

    c.blocked = s->state == State::blocked;
    c.width = s->width;

    if ((tickedAt > 0.0 && s->state == State::done) || s->partHeld)
        c.tick = String::fromUTF8 ("\xe2\x9c\x93") + (s->tickWord.isNotEmpty() ? " " + s->tickWord : String());

    // Not yet: the list grows in the caption (B8); a cause's Show me moves it to that control, with Back to the list
    if (notYetOpen)
    {
        c.width = 360;
        c.title = "Not hearing it? Check these";

        if (causeIndex >= 0 && causeIndex < (int) s->causes.size())
        {
            const auto& cause = s->causes[(size_t) causeIndex];
            c.line = (cause.strong + cause.rest).trim();
            c.backToList = true;
            c.buttons = { { "Yes, I hear it", Action::heard, true } };
            return c;
        }

        c.lights = lights (*s);

        for (auto& cause : s->causes)
            c.causes.push_back ({ cause.strong, cause.rest, cause.seen, cause.keys });

        c.buttons = { { "Close the list", Action::closeList }, { "Yes, I hear it", Action::heard, true } };
        return c;
    }

    const auto last = (int) s->hops.size() - 1;
    const auto h = jlimit (0, jmax (0, last), hopIndex < 0 ? last : hopIndex);
    const auto atTarget = h >= last;
    auto trailed = ! s->hops.empty();

    for (auto& hop : s->hops)
        trailed = trailed && hop.word.isNotEmpty();

    c.title = s->title;
    c.line = atTarget || s->hops[(size_t) h].line.isEmpty() ? s->line : s->hops[(size_t) h].line;

    if (atTarget || ! trailed)
        c.note = s->extra;

    // the trail line on a hop, and at the target of a trail of three (B2, mock-up states 4 to 8)
    if (trailed && (! atTarget || s->hops.size() >= 3))
    {
        for (auto& hop : s->hops)
            c.trail.add (hop.word);

        c.trailAt = h;
    }

    c.showMe = trailed && ! atTarget;   // (a text link, on hops only: B4)

    if (atTarget && s->reading == Reading::lights)
        c.lights = lights (*s);

    c.buttons = s->buttons;
    return c;
}

GuideCaption::Content FirstRunGuide::windowCaption (Ring r) const
{
    GuideCaption::Content c;
    auto* s = shown();

    if (! captionWanted() || s == nullptr)
        return c;

    c.label = labelOf (s);
    c.hideHelp = "Hide this for now. Click " + s->rail.toUpperCase() + " under Setting up, at the bottom of the window, to show it again.";
    c.blocked = s->state == State::blocked;

    if (r == Ring::audioList && s->kind == Kind::interface)
    {
        c.title = "Choose the interface";
        c.line = "Click its name. Not listed? Check its USB cable and that it is switched on.";
    }
    else if (r == Ring::phonesCode && s->kind == Kind::phones)
    {
        c.title = "Scan this with your phone";
        c.line = "Put your phone on the same Wi-Fi as this Mac, then point its camera at the code.";
        c.buttons = s->buttons;
    }

    return c;
}

GuideCaption::Content FirstRunGuide::studioCaption (bool fromPlayBack) const
{
    GuideCaption::Content c;
    auto* s = shown();

    if (! captionWanted())
        return c;

    c.label = labelOf (s);
    c.hideHelp = "Hide this for now. Click " + (s != nullptr ? s->rail.toUpperCase() : String ("SETTING UP")) + " under Setting up, at the bottom of the window, to show it again.";

    if (fromPlayBack)
    {
        const auto take = "Take " + String (jmax (1, engine.studio().bandTakeCount()));
        c.title = take + " is kept here";
        c.line = take + " is kept here, under Full band takes. Click Stage to go back to the band.";
        return c;
    }

    c.title = s != nullptr ? s->title : finishedTitle (engine, all);
    c.line = "This is done on the Stage. Click Stage to go there.";
    return c;
}

Rectangle<int> FirstRunGuide::railEntryArea() const
{
    for (auto& h : hits)
        if (h.railIndex == (index >= (int) all.size() ? -2 : index))
            return h.area;

    return {};
}

String FirstRunGuide::helpLine() const
{
    auto* s = shown();

    if (! opened || confirmingSkip)
        return {};

    if (hidden)
        return (s != nullptr ? s->title : String ("The band is set up")) + ". Click " + (s != nullptr ? s->rail.toUpperCase() : String ("SETTING UP")) + " under Setting up to show it again.";

    return s != nullptr ? s->helpLine : String();
}

Action FirstRunGuide::mainAction() const
{
    if (confirmingSkip)
        return Action::confirmSkip;

    const auto c = caption();

    for (auto& b : c.buttons)
        if (b.main)
            return b.action;

    if (c.buttons.size() == 1)
        return c.buttons.front().action;

    if (c.showMe)
        return Action::showMe;

    return Action::none;
}

bool FirstRunGuide::offersNext() const
{
    auto* s = shown();
    return s != nullptr && (s->state == State::done || s->state == State::notNeeded || s->mayLeave);
}

//==============================================================================
void FirstRunGuide::resized()   { layoutParts(); }

void FirstRunGuide::layoutParts()
{
    hits.clear();
    auto r = getLocalBounds();
    r.removeFromLeft (16);
    r.removeFromRight (10);

    // SETTING UP (a hit: the finished line's caption stands on it)
    {
        Hit h;
        h.area = r.removeFromLeft (pt::width (headFont(), "SETTING UP") + 4);
        h.railIndex = -2;
        h.name = "Setting up";
        h.help = "The setup guide's steps. Click one to see where it is done.";
        hits.push_back (h);
        r.removeFromLeft (8);
    }

    // the right end: Back · Skip setup · Next ›, or the Skip question
    const auto textButton = [&] (const String& words, Action a, const String& help, bool main = false, bool outlined = false)
    {
        const auto w = pt::width (railFont(), words.toUpperCase()) + (outlined ? 22 : 16);
        Hit h;
        h.area = r.removeFromRight (w);

        if (outlined)
            h.area = h.area.withSizeKeepingCentre (w, 22);

        h.action = a;
        h.name = words;
        h.help = help;
        h.words = words;
        h.main = main;
        hits.push_back (h);
        r.removeFromRight (outlined ? 6 : 0);
    };

    if (confirmingSkip)
    {
        textButton ("Skip", Action::confirmSkip, String::fromUTF8 ("Closes the guide. Help \xe2\x80\xba Set up the band... brings it back."), true, true);
        textButton ("Keep going", Action::keepGoing, "Back to the step you were on.", false, true);
        r.removeFromRight (6);
        Hit ask;
        ask.words = String::fromUTF8 ("Skip setup? Help \xe2\x80\xba Set up the band... brings it back any time.");
        ask.area = r.removeFromRight (jmin (r.getWidth(), pt::width (pt::font (13.0f, ui::Weight::medium), ask.words) + 6));
        ask.name = "Skip setup?";
        hits.push_back (ask);
        entriesArea = {};
        return;
    }

    if (offersNext())
        textButton (String::fromUTF8 ("Next \xe2\x80\xba"), Action::next, "The next step.", true);

    textButton ("Skip setup", Action::skip, String::fromUTF8 ("Close the guide. Help \xe2\x80\xba Set up the band... brings it back."));
    textButton ("Back", Action::back, "The step before (it undoes nothing).");
    r.removeFromRight (12);
    entriesArea = r;

    // the rail's entries: each a word with its mark; the current one with its part ("● MIKE · plug in")
    auto x = r.getX() - railScroll;

    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& s = all[(size_t) i];
        const auto part = i == index ? partOnRail (s) : String();
        const auto w = 9 + 12 + 6 + pt::width (railFont(), s.rail.toUpperCase())
                     + (part.isNotEmpty() ? pt::width (partFont(), dotSep + part) + 2 : 0)
                     + (s.kind == Kind::phones ? 6 + pt::width (pt::font (11.0f, ui::Weight::medium), "optional") : 0) + 9;
        Hit h;
        h.area = { x, 0, w, getHeight() };
        h.railIndex = i;
        h.name = s.rail;
        h.help = s.railHelp.isNotEmpty() ? s.railHelp : s.title + ". Click to see it.";
        hits.push_back (h);
        x += w;
    }

    // the shown entry kept in sight (scrolled sideways at about ten players)
    for (auto& h : hits)
        if (h.railIndex == index)
        {
            const auto over = h.area.getRight() - entriesArea.getRight();

            if (over > 0)                                                            { railScroll += over; return layoutParts(); }
            if (h.area.getX() < entriesArea.getX() && railScroll > 0)               { railScroll = jmax (0, railScroll - (entriesArea.getX() - h.area.getX())); return layoutParts(); }
            break;
        }
}

const FirstRunGuide::Hit* FirstRunGuide::hitAt (Point<int> p) const
{
    for (auto& h : hits)
        if (h.area.contains (p) && (h.railIndex < 0 || h.railIndex == -2 || entriesArea.contains (p)))
            return &h;

    return nullptr;
}

//==============================================================================
void FirstRunGuide::paint (Graphics& g)
{
    if (sliding)   // rises from behind the footer, 250 ms, ease-out (spec 2.3): only the first time it ever opens
    {
        const auto k = jlimit (0.0, 1.0, (now() - slideStart) / 250.0);
        const auto eased = 1.0 - std::pow (1.0 - k, 3.0);
        g.fillAll (pt::bg2);
        g.addTransform (AffineTransform::translation (0.0f, (float) getHeight() * (float) (1.0 - eased)));
    }

    g.setColour (pt::bg3);
    g.fillRect (getLocalBounds());
    g.setColour (pt::line);
    g.fillRect (0, 0, getWidth(), 1);

    if (auto* s = shown(); s != nullptr && s->state == State::blocked && ! confirmingSkip)
    {
        g.setColour (pt::warn);
        g.fillRect (0, 0, 3, getHeight());
    }

    paintRail (g);
}

void FirstRunGuide::paintRail (Graphics& g)
{
    const auto mouse = getMouseXYRelative();
    const auto overArea = [&] (Rectangle<int> a) { return isMouseOver (true) && a.contains (mouse); };

    for (auto& h : hits)
    {
        if (h.railIndex == -2)
        {
            pt::drawLabel (g, "Setting up", h.area, pt::text2, Justification::centredLeft, headFont());
            continue;
        }

        if (h.railIndex >= 0)
            continue;

        if (h.action == Action::none)   // the Skip question
        {
            g.setColour (pt::text1);
            g.setFont (pt::font (13.0f, ui::Weight::medium));
            g.drawText (h.words, h.area, Justification::centredRight, true);
            continue;
        }

        if (confirmingSkip)   // Keep going (outlined) and Skip (filled), 22 pt
        {
            if (h.main)
            {
                g.setColour (overArea (h.area) ? Colours::white : pt::text1);
                g.fillRoundedRectangle (h.area.toFloat(), 4.0f);
                pt::drawLabel (g, h.words, h.area, pt::bg1, Justification::centred, railFont());
            }
            else
            {
                g.setColour (overArea (h.area) ? pt::bg4 : pt::bg3);
                g.fillRoundedRectangle (h.area.toFloat(), 4.0f);
                g.setColour (pt::line2);
                g.drawRoundedRectangle (h.area.toFloat().reduced (0.75f), 4.0f, 1.5f);
                pt::drawLabel (g, h.words, h.area, pt::text1, Justification::centred, railFont());
            }

            continue;
        }

        pt::drawLabel (g, h.words, h.area, overArea (h.area) || h.main ? pt::text1 : pt::text2, Justification::centred, railFont());
    }

    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (entriesArea);

    for (auto& h : hits)
    {
        if (h.railIndex < 0)
            continue;

        const auto& s = all[(size_t) h.railIndex];
        const auto current = h.railIndex == index;
        const auto lit = current && hidden;   // (× pressed: the entry is painted the caption's light, B2, state 21)
        auto a = h.area;

        if (lit)
        {
            g.setColour (GuideCaption::paper);
            g.fillRect (a);
        }
        else if (current)
        {
            g.setColour (pt::bg2);
            g.fillRect (a);
        }

        const auto recording = s.recording;
        auto colour = recording ? pt::text1 : s.state == State::blocked ? pt::warn : current ? pt::text1 : s.state == State::done ? pt::text2
                    : s.state == State::notNeeded ? pt::textOff : (overArea (a) ? pt::text1 : pt::text3);
        auto markColour = recording ? pt::rec : s.state == State::done ? pt::ok : s.state == State::blocked ? pt::warn : colour;

        if (lit)
            colour = markColour = GuideCaption::ink;

        a.removeFromLeft (9);
        g.setColour (markColour);
        g.setFont (pt::font (12.0f, ui::Weight::bold));
        g.drawText (mark (s.state, current, recording), a.removeFromLeft (12), Justification::centred, false);
        a.removeFromLeft (6);
        const auto words = s.rail.toUpperCase();
        const auto w = pt::width (railFont(), words);
        pt::drawLabel (g, words, a.withWidth (w + 2), colour, Justification::centredLeft, railFont());

        if (s.kind == Kind::player)
            if (auto* p = engine.find (s.playerId))
            {
                g.setColour (pt::identity (p->type, p->source));
                g.fillRect (a.getX(), h.area.getBottom() - 4, w, 2);
            }

        auto rest = a.withTrimmedLeft (w + 2);

        if (const auto part = current ? partOnRail (s) : String(); part.isNotEmpty())
        {
            g.setColour (lit ? Colour (0xff444444) : pt::text2);
            g.setFont (partFont());
            g.drawText (dotSep.trimStart() + part, rest.withTrimmedLeft (4), Justification::centredLeft, false);
            rest.removeFromLeft (pt::width (partFont(), dotSep + part) + 2);
        }

        if (s.kind == Kind::phones)
        {
            g.setColour (lit ? Colour (0xff444444) : pt::textOff);
            g.setFont (pt::font (11.0f, ui::Weight::medium));
            g.drawText ("optional", rest.withTrimmedLeft (6), Justification::centredLeft, false);
        }
    }
}

//==============================================================================
void FirstRunGuide::mouseMove (const MouseEvent& e)
{
    auto* h = hitAt (e.getPosition());
    setTip (h != nullptr ? h->name : String ("Setting up"), h != nullptr ? h->help : String ("The setup guide's steps. Click one to see where it is done."));
    repaint();
}

void FirstRunGuide::mouseExit (const MouseEvent&)   { repaint(); }

void FirstRunGuide::mouseUp (const MouseEvent& e)
{
    auto* h = hitAt (e.getPosition());

    if (h == nullptr)
        return;

    if (h->railIndex == -2)
        return showStep (index >= (int) all.size() ? (int) all.size() : index);

    if (h->railIndex >= 0)
        return showStep (h->railIndex);

    if (h->action != Action::none)
        press (h->action);
}

bool FirstRunGuide::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::escapeKey)
    {
        if (confirmingSkip)   press (Action::keepGoing);
        else if (auto* p = getParentComponent())   p->grabKeyboardFocus();   // (never skips or closes: spec 7)

        return true;
    }

    if (key == KeyPress::returnKey)   // the caption's main button (or its only one): B5
    {
        if (const auto a = mainAction(); a != Action::none)
        {
            press (a);
            return true;
        }
    }

    return false;
}

void FirstRunGuide::press (Action a, int cause)
{
    auto* s = shown();
    const auto step = s != nullptr ? *s : Step();
    const auto relayout = [this] { layoutParts(); repaint(); if (onHeightChanged) onHeightChanged(); };

    switch (a)
    {
        case Action::next:         if (mem.holdMember != 0) { mem.holdMember = 0; update (true); return; } next(); return;
        case Action::back:         back(); return;
        case Action::skip:         confirmingSkip = true; relayout(); return;   // (asked in the rail; the caption and ring hide: B5)
        case Action::keepGoing:    confirmingSkip = false; ringSince = now(); relayout(); return;
        case Action::confirmSkip:
            ui::hints::set (engine.dataFolder(), "firstRun", "skipped");
            close();

            if (onSay != nullptr)
                onSay (String::fromUTF8 ("Help \xe2\x80\xba Set up the band... brings the setup guide back."));
            return;
        case Action::done:
            ui::hints::set (engine.dataFolder(), "firstRun", "finished");
            close();
            return;
        case Action::hide:         hidden = true; relayout(); return;
        case Action::notYet:       notYetOpen = true; causeIndex = -1; relayout(); return;
        case Action::closeList:    notYetOpen = false; causeIndex = -1; ringSince = now(); relayout(); return;
        case Action::backToList:   causeIndex = -1; ringSince = now(); relayout(); return;
        case Action::heard:
            mem.heard.insert (step.playerId);
            notYetOpen = false;
            causeIndex = -1;
            update (true);
            if (onHeightChanged) onHeightChanged();
            return;
        case Action::thatsEveryone:
            mem.bandConfirmed = true;
            update (true);
            setIndex (index + 1);   // (the first player)
            return;
        case Action::carryOn:      mem.withoutInterface = true; update (true); return;
        case Action::notNow:       mem.phonesNotNow = true; update (true); return;
        case Action::showMe:
            ringSince = now();

            if (notYetOpen && cause >= 0 && cause < (int) step.causes.size())
                causeIndex = cause;

            break;
        default: break;
    }

    if (onAction != nullptr)
        onAction (a, step, cause);

    update (true);

    if (onHeightChanged != nullptr)
        onHeightChanged();
}

//==============================================================================
var FirstRunGuide::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("open", opened);
    o->setProperty ("confirmingSkip", confirmingSkip);
    o->setProperty ("notYet", notYetOpen);
    o->setProperty ("hidden", hidden);
    o->setProperty ("captionWanted", captionWanted());
    o->setProperty ("hop", hopIndex);
    o->setProperty ("causeShown", causeIndex);
    o->setProperty ("index", index);
    o->setProperty ("height", getHeight());
    o->setProperty ("flag", ui::hints::get (engine.dataFolder(), "firstRun"));
    o->setProperty ("railNext", offersNext());
    Array<var> rail;

    for (auto& s : all)
    {
        auto* r = new DynamicObject();
        r->setProperty ("kind", kindWord (s.kind));
        r->setProperty ("rail", s.rail);
        r->setProperty ("state", stateWord (s.state));
        r->setProperty ("part", partWord (s.part));
        r->setProperty ("player", s.playerId);
        r->setProperty ("member", s.memberId);
        r->setProperty ("title", s.title);
        r->setProperty ("line", s.line);
        r->setProperty ("extra", s.extra);
        r->setProperty ("ring", ringWord (s.ring));
        r->setProperty ("recording", s.recording);
        Array<var> hops;

        for (auto& h : s.hops)
            hops.add (ringWord (h.ring));

        r->setProperty ("hops", hops);

        if (s.reading == Reading::lights)   // (Hear yourself: the three lights' words, and which pass sound now)
        {
            r->setProperty ("lights", Array<var> { s.tooLoud ? "Too loud" : "Coming in", s.middleLight, s.lastLight });
            r->setProperty ("tooLoud", s.tooLoud);
            Array<var> on;

            if (auto* p = engine.find (s.playerId))
                if (auto* m = engine.find (s.memberId))
                {
                    on.add ((m->inputLevel > 0.0f ? m->inputLevel : (m->isInstrumentPlugin() ? m->sendLevel : 0.0f)) > soundFloor);
                    on.add (m->sendLevel > soundFloor);
                    on.add ((s.lastIsMain ? engine.masterLevel : p->mixMeter) > soundFloor);
                }

            r->setProperty ("lightsOn", on);
        }

        Array<var> buttons;

        for (auto& b : s.buttons)
            buttons.add (b.text);

        r->setProperty ("buttons", buttons);
        rail.add (var (r));
    }

    o->setProperty ("steps", rail);
    o->setProperty ("finished", index >= (int) all.size());
    o->setProperty ("finishedTitle", finishedTitle (engine, all));
    int member = 0, input = 0;
    o->setProperty ("ring", ringWord (ring (member, input)));
    Array<var> shownButtons;

    for (auto& b : caption().buttons)
        shownButtons.add (b.text);

    o->setProperty ("shownButtons", shownButtons);   // (the caption's)
    std::vector<std::pair<int, String>> right;   // (the rail's buttons, left to right)

    for (auto& h : hits)
        if (h.railIndex < 0 && h.railIndex != -2 && h.action != Action::none)
            right.push_back ({ h.area.getX(), h.words });

    std::sort (right.begin(), right.end());
    Array<var> railButtons;

    for (auto& b : right)
        railButtons.add (b.second);

    o->setProperty ("railButtons", railButtons);
    o->setProperty ("helpLine", helpLine());
    return var (o);
}
