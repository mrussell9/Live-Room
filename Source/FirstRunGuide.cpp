#include "FirstRunGuide.h"
#include "Hints.h"
#include "Studio/Studio.h"
#include "Possessive.h"

using namespace firstrun;

namespace
{
double now()   { return Time::getMillisecondCounterHiRes(); }

void dot (Graphics& g, Point<float> centre, Colour c, float size = 7.0f, bool glow = false)
{
    if (glow)
    {
        g.setColour (c.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (size + 6.0f, size + 6.0f).withCentre (centre));
    }

    g.setColour (c);
    g.fillEllipse (Rectangle<float> (size, size).withCentre (centre));
}

Font titleFont()   { return pt::font (14.0f, ui::Weight::bold); }
Font lineFont()    { return pt::font (13.0f); }
Font railFont()    { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.05f); }

String mark (State s, bool current, bool recording)
{
    if (recording)            return String::fromUTF8 ("\xe2\x97\x8f");   // ●
    if (s == State::done)     return String::fromUTF8 ("\xe2\x9c\x93");   // ✓
    if (s == State::blocked)  return String::fromUTF8 ("\xe2\x97\x8f");
    if (s == State::notNeeded) return String::fromUTF8 ("\xe2\x80\x93");  // –
    return current ? String::fromUTF8 ("\xe2\x97\x8f") : String::fromUTF8 ("\xe2\x97\x8b");   // ● ○
}

float positionOfDb (float db)   { return jlimit (0.0f, 1.0f, 1.0f + db / 40.0f); }   // (-40 to 0 dB, as the INPUT window's meter)
}

//==============================================================================
FirstRunGuide::FirstRunGuide (Engine& e)  : engine (e)
{
    setRepaintsOnMouseActivity (true);
    setWantsKeyboardFocus (true);
    setVisible (false);
}

int FirstRunGuide::heightFor (int windowHeight) const
{
    if (! opened)
        return 0;

    if (folded)
        return foldedHeight;

    if (notYetOpen && ! confirmingSkip)
        return notYetHeight;

    return windowHeight < 760 ? compactHeight : fullHeight;
}

void FirstRunGuide::open (bool slideIn)
{
    const auto was = opened;
    opened = true;
    folded = confirmingSkip = notYetOpen = yourTurn = false;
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
    yourTurn = false;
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
    yourTurn = false;
    causeRing = Ring::none;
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

void FirstRunGuide::showStep (int i)   { setIndex (i); }

void FirstRunGuide::next()
{
    if (index >= (int) all.size())
        return;

    // the next one not done after this one; none left after it: the first not done; none at all: the finished line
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

    if (mem.holdMember != 0 && ! mem.holdUntilNext && t - mem.holdSince > 1200.0 && ! isMouseOver (true))
    {
        mem.holdMember = 0;
        all = firstrun::steps (engine, mem, facts, order, phonesSeen != nullptr ? phonesSeen() : 0);
        s = shown();
    }

    // which input lights: asked only for the plug-in part shown, with the strip on screen and unfolded (asking meters every
    // input for two seconds: realtime-rules 3.12; the architect's narrowing (a) of 3.17)
    if (s != nullptr && s->wantsLitInput && index >= 0 && index < (int) all.size())
    {
        auto& shownStep = all[(size_t) index];
        shownStep.readingInput = isShowing() && ! folded ? firstrun::litInput (engine) : -1;
        shownStep.reading = shownStep.readingInput >= 0 ? Reading::inputMeter : Reading::none;
    }

    const auto newKey = stepKey (s);

    if (newKey != shownKey)
    {
        shownKey = newKey;
        yourTurn = false;   // (another part: its own line, and Show me again)
        causeRing = Ring::none;
        ringSince = t;
        notYetOpen = false;
    }

    // a step that ticks moves on by itself 1.2 s later, unless the pointer is on the strip (spec 2.1)
    if (s != nullptr)
    {
        const auto state = s->state;

        if (state == State::done && shownState != State::done && ! wasFinished)
            tickedAt = t;

        shownState = state;

        if (tickedAt > 0.0 && t - tickedAt > 1200.0 && ! isMouseOver (true) && ! confirmingSkip)
        {
            tickedAt = 0.0;

            if (s->kind == Kind::band)   // (That's everyone: the first player, their tab opened)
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
    else
        repaint (readArea);   // the readings move at the window's rate

    if (sliding && now() - slideStart > 300.0)
        sliding = false;

    if (sliding)
        repaint();
}

//==============================================================================
Ring FirstRunGuide::ring (int& memberId, int& input) const
{
    auto* s = shown();
    memberId = input = 0;

    if (! opened || s == nullptr || confirmingSkip)
        return Ring::none;

    if (! (yourTurn || s->ringAlways) || (s->ring == Ring::none && causeRing == Ring::none))
        return Ring::none;

    if (s->state == State::done && s->kind != Kind::band)
        return Ring::none;   // (it goes when the step ticks)

    memberId = s->kind == Kind::player ? (s->part == Part::plugIn ? s->memberId : s->playerId) : s->playerId;
    input = s->readingInput;

    if (yourTurn && causeRing != Ring::none)
    {
        memberId = causeMember;
        return causeRing;
    }

    return s->ring;
}

void FirstRunGuide::ringLost()
{
    if (yourTurn)
    {
        yourTurn = false;
        causeRing = Ring::none;
        layoutParts();
        repaint();
    }
}

String FirstRunGuide::helpLineExtra() const
{
    auto* s = shown();
    return opened && compact && s != nullptr && ! confirmingSkip ? s->extra : String();
}

//==============================================================================
std::vector<firstrun::Button> FirstRunGuide::buttonsShown() const
{
    std::vector<firstrun::Button> b;

    if (confirmingSkip)
        return { { "Keep going", Action::keepGoing }, { "Skip", Action::confirmSkip, true } };

    auto* s = shown();

    if (s == nullptr)
        return { { "Done", Action::done, true } };

    b.push_back ({ "Back", Action::back, false, true });
    b.push_back ({ "Skip setup", Action::skip, false, true });

    for (auto button : s->buttons)
    {
        if (notYetOpen && button.action == Action::notYet)
            continue;

        b.push_back (button);
    }

    // a step done while the pointer waits on the strip: its main button reads Next (spec 2.1)
    if (s->state == State::done && ! b.empty() && b.back().main && b.back().action != Action::next && tickedAt > 0.0)
        b.push_back ({ "Next", Action::next, true }), b[b.size() - 2].main = false;

    // a step that may be left undone, or the phone app: Next offered beside
    if (s->state == State::notNeeded && (b.empty() || b.back().action != Action::next))
    {
        for (auto& x : b) x.main = false;
        b.push_back ({ "Next", Action::next, true });
    }

    return b;
}

int FirstRunGuide::readingWidth (const Step& s) const
{
    switch (s.reading)
    {
        case Reading::device:     return pt::width (lineFont(), s.readingText) + 20;
        case Reading::inputMeter: return compact ? 200 : 270;
        case Reading::notes:      return 140;
        case Reading::lights:
        {
            // (the three pills as paint draws them: their words measured, so TO MIKE'S HEADPHONES is never cut)
            const auto lf = railFont().withExtraKerningFactor (0.06f);
            const String names[3] { s.tooLoud ? String ("Too loud") : String ("Coming in"), s.middleLight, s.lastLight };
            auto w = 2 * 16;

            for (auto& n : names)
                w += 10 + lightBar() + 7 + pt::width (lf, n.toUpperCase()) + 12;

            return w;
        }
        case Reading::song:       return pt::width (lineFont(), s.readingText) + 8;
        case Reading::clock:      return 90;
        case Reading::phones:     return pt::width (lineFont(), s.readingText) + 8;
        case Reading::playing:    return 90;
        case Reading::none:       break;
    }

    return s.readingText.isNotEmpty() ? pt::width (lineFont(), s.readingText) + 8 : 0;
}

void FirstRunGuide::resized()   { layoutParts(); }

void FirstRunGuide::layoutParts()
{
    hits.clear();
    auto r = getLocalBounds();
    compact = getParentComponent() != nullptr && getParentComponent()->getHeight() < 760 && ! folded;
    railArea = bodyArea = textArea = readArea = causesArea = foldArea = {};

    if (folded)
    {
        foldArea = r;
        Hit h;
        h.area = r;
        h.action = Action::fold;
        h.name = "Setup guide";
        h.help = "Click to open the setup guide again.";
        hits.push_back (h);
        return;
    }

    if (! compact)
        railArea = r.removeFromTop (railHeight);

    auto body = notYetOpen && ! confirmingSkip ? r.removeFromTop (54) : r;
    causesArea = r;
    bodyArea = body;

    // the rail's entries
    if (! railArea.isEmpty())
    {
        auto x = railArea.getX() + 16 + pt::width (railFont().withExtraKerningFactor (0.1f), "SETTING UP") + 14 - railScroll;

        for (int i = 0; i <= (int) all.size(); ++i)
        {
            if (i == (int) all.size())
                break;

            const auto& s = all[(size_t) i];
            const auto words = s.rail.toUpperCase();
            const auto w = 10 + 12 + 6 + pt::width (railFont(), words) + (s.kind == Kind::phones ? 6 + pt::width (pt::font (11.0f, ui::Weight::medium), "optional") : 0) + 10;
            Hit h;
            h.area = { x, railArea.getY(), w, railArea.getHeight() };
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
                const auto over = h.area.getRight() - (railArea.getRight() - 16);

                if (over > 0)                                                        { railScroll += over; return layoutParts(); }
                if (h.area.getX() < railArea.getX() + 120 && railScroll > 0)          { railScroll = jmax (0, railScroll - (railArea.getX() + 120 - h.area.getX())); return layoutParts(); }
                break;
            }
    }

    // the body: [count] title and line | reading | buttons | fold
    body.removeFromLeft (compact ? 14 : 20);
    body.removeFromRight (12);
    foldArea = body.removeFromRight (26).withSizeKeepingCentre (26, 26);
    {
        Hit h;
        h.area = foldArea;
        h.action = Action::fold;
        h.name = "Fold";
        h.help = "Folds the setup guide to one line, for the whole height. Click the line to open it again.";
        hits.push_back (h);
    }
    body.removeFromRight (10);

    const auto buttons = buttonsShown();

    for (int i = (int) buttons.size() - 1; i >= 0; --i)
    {
        const auto& b = buttons[(size_t) i];
        const auto words = b.text.toUpperCase();
        const auto w = pt::width (pt::label(), words) + (b.text_ ? 8 : 28);
        Hit h;
        h.area = body.removeFromRight (w).withSizeKeepingCentre (w, pt::controlHeight);
        h.action = b.action;
        h.main = b.main;
        h.text = b.text_;
        h.words = b.text;
        h.name = b.text;
        h.dim = b.action == Action::showMe && (engine.studio().isRecording() || engine.studio().isCountingIn()) && shown() != nullptr && shown()->kind != Kind::record;
        h.help = b.action == Action::showMe ? "Opens the screen where this is set and rings the control. Nothing is changed for you."
               : b.action == Action::skip ? String::fromUTF8 ("Close the guide. Help \xe2\x80\xba Set up the band... brings it back.")
               : b.action == Action::heard ? "Only you can tell: Live Room can see sound going out, not reaching your ears."
               : b.action == Action::back ? "The step before (it undoes nothing)."
               : String();
        hits.push_back (h);
        body.removeFromRight (i > 0 && buttons[(size_t) i - 1].text_ && ! b.text_ ? 18 : 10);
    }

    if (auto* s = shown(); s != nullptr && ! confirmingSkip)
    {
        const auto rw = readingWidth (*s);

        if (rw > 0)
        {
            readArea = body.removeFromRight (jmin (rw, jmax (0, body.getWidth() - 260)));
            body.removeFromRight (22);
        }
    }

    if (compact)
        body.removeFromLeft (70);   // ("3 OF 8" and its dots)

    textArea = body;

    // "Not yet": each cause the engine sees has its Show me
    if (notYetOpen && ! confirmingSkip)
        if (auto* s = shown())
        {
            auto c = causesArea.reduced (20, 0).withTrimmedBottom (12);
            const auto colW = (c.getWidth() - 40) / 2;

            for (int i = 0; i < (int) s->causes.size(); ++i)
            {
                const auto cell = Rectangle<int> (c.getX() + (i % 2) * (colW + 40), c.getY() + (i / 2) * 24, colW, 24);

                if (s->causes[(size_t) i].seen)
                {
                    Hit h;
                    h.area = cell.withLeft (cell.getRight() - 70);
                    h.action = Action::showMe;
                    h.cause = i;
                    h.name = "Show me";
                    h.help = "Opens the screen where this is set and rings it.";
                    hits.push_back (h);
                }
            }
        }
}

const FirstRunGuide::Hit* FirstRunGuide::hitAt (Point<int> p) const
{
    for (auto& h : hits)
        if (h.area.contains (p) && (h.railIndex < 0 || railArea.contains (p)))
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

    auto* s = shown();
    const auto blocked = s != nullptr && s->state == State::blocked && ! confirmingSkip;
    g.setColour (pt::bg3);
    g.fillRect (getLocalBounds());
    g.setColour (pt::line);
    g.fillRect (0, 0, getWidth(), 1);

    if (blocked)
    {
        g.setColour (pt::warn);
        g.fillRect (0, 0, 3, getHeight());
    }

    const auto mouse = getMouseXYRelative();
    const auto over = [&] (Rectangle<int> a) { return isMouseOver (true) && a.contains (mouse); };

    if (folded)
    {
        auto r = getLocalBounds().reduced (16, 0);
        const auto count = jmin (index + 1, (int) all.size()) ;
        pt::drawLabel (g, "Setting up", r.removeFromLeft (pt::width (railFont(), "SETTING UP") + 2), pt::text2, Justification::centredLeft, railFont().withExtraKerningFactor (0.1f));
        r.removeFromLeft (12);
        g.setColour (pt::text2);
        g.setFont (pt::font (12.0f));
        const auto countWords = index >= (int) all.size() ? String ("Done") : String (count) + " of " + String ((int) all.size());
        g.drawText (countWords, r.removeFromLeft (pt::width (pt::font (12.0f), countWords) + 4), Justification::centredLeft, false);
        r.removeFromLeft (12);
        auto show = r.removeFromRight (70);
        g.setColour (pt::text1);
        g.drawText (s != nullptr ? s->title : String ("The band is set up."), r, Justification::centredLeft, true);
        pt::drawLabel (g, "Show", show.withTrimmedRight (18), over (getLocalBounds()) ? pt::text1 : pt::text2, Justification::centredRight);
        const auto up = show.removeFromRight (14).toFloat().withSizeKeepingCentre (12.0f, 12.0f);
        Graphics::ScopedSaveState flip (g);
        g.addTransform (AffineTransform::rotation (MathConstants<float>::pi, up.getCentreX(), up.getCentreY()));   // (the chevron, pointing up)
        pt::drawIcon (g, pt::Icon::chevronDown, up, pt::text2, 1.6f);
        return;
    }

    if (! railArea.isEmpty())
    {
        g.setColour (pt::line);
        g.fillRect (0, railArea.getBottom() - 1, getWidth(), 1);
        paintRail (g, railArea.withTrimmedBottom (1));
    }

    // the count, compact (the rail folded into the body's left end)
    if (compact)
    {
        auto c = bodyArea.withTrimmedLeft (14).withWidth (60);
        const auto shownNumber = jmin (index + 1, (int) all.size());
        pt::drawLabel (g, String (shownNumber) + " of " + String ((int) all.size()), c.withTrimmedBottom (c.getHeight() / 2).withTrimmedTop (6), pt::text2, Justification::bottomLeft,
                       railFont().withExtraKerningFactor (0.08f));

        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& st = all[(size_t) i];
            const auto colour = i == index ? pt::text1 : st.state == State::done ? pt::ok : st.state == State::blocked ? pt::warn : pt::bg5;
            dot (g, { (float) c.getX() + 3.0f + 10.0f * (float) (i % 6), (float) c.getCentreY() + 8.0f + 9.0f * (float) (i / 6) }, colour, 6.0f);
        }
    }

    // title and line
    {
        String title, line;

        if (confirmingSkip)
        {
            title = "Skip setup?";
            line = String::fromUTF8 ("Help \xe2\x80\xba Set up the band... brings it back any time.");
        }
        else if (s == nullptr)
        {
            title = finishedTitle (engine, all);
            line = finishedLine (engine, facts);

            if (line.isEmpty())
                line = String::fromUTF8 ("Press Record take whenever you want to record. Help \xe2\x80\xba Set up the band... brings this guide back.");
        }
        else
        {
            title = s->title;
            line = yourTurn && s->yourTurn.isNotEmpty() ? s->yourTurn : notYetOpen ? String ("Not yet? Check these, top first.") : s->line;

            if (s->extra.isNotEmpty() && ! compact && ! notYetOpen)   // (compact: the second sentence is said in the help line)
                line << "\n" << s->extra;
        }

        auto t = textArea;
        const auto lines = jmin (compact ? 2 : 2, jmax (1, (int) std::ceil (pt::width (lineFont(), line.replace ("\n", " ")) / jmax (1.0f, (float) t.getWidth())) + (line.contains ("\n") ? 1 : 0)));
        const auto block = 18 + lines * 17;
        t = t.withSizeKeepingCentre (t.getWidth(), jmin (t.getHeight(), block));
        g.setColour (pt::text1);
        g.setFont (titleFont());
        g.drawText (title, t.removeFromTop (18), Justification::centredLeft, true);
        g.setColour (pt::text2);
        g.setFont (lineFont());
        AttributedString words;
        words.setJustification (Justification::topLeft);
        words.setWordWrap (AttributedString::byWord);
        words.setLineSpacing (1.0f);
        words.append (line, lineFont(), pt::text2);
        TextLayout layout;
        layout.createLayout (words, (float) t.getWidth());

        // at most two lines (the third, if any, is cut with an ellipsis)
        if (layout.getNumLines() > 2)
        {
            auto text = line;

            while (text.length() > 10)
            {
                text = text.dropLastCharacters (4).trimEnd() + String::fromUTF8 ("\xe2\x80\xa6");
                AttributedString shorter (words);
                shorter.clear();
                shorter.append (text, lineFont(), pt::text2);
                layout.createLayout (shorter, (float) t.getWidth());

                if (layout.getNumLines() <= 2)
                    break;

                text = text.dropLastCharacters (1);
            }
        }

        layout.draw (g, t.toFloat());
    }

    if (s != nullptr && ! confirmingSkip && ! readArea.isEmpty())
        paintReading (g, *s, readArea);

    paintButtons (g);

    // fold
    pt::drawIcon (g, pt::Icon::chevronDown, foldArea.toFloat().withSizeKeepingCentre (14.0f, 14.0f), over (foldArea) ? pt::text1 : pt::text3, 1.6f);

    if (notYetOpen && s != nullptr && ! confirmingSkip)
        paintCauses (g, *s, causesArea);
}

void FirstRunGuide::paintRail (Graphics& g, Rectangle<int> r)
{
    Graphics::ScopedSaveState save (g);
    pt::drawLabel (g, "Setting up", r.withTrimmedLeft (16).withWidth (pt::width (railFont().withExtraKerningFactor (0.1f), "SETTING UP") + 6), pt::text2, Justification::centredLeft, railFont().withExtraKerningFactor (0.1f));
    g.reduceClipRegion (r.withTrimmedLeft (16 + pt::width (railFont().withExtraKerningFactor (0.1f), "SETTING UP") + 8));
    const auto mouse = getMouseXYRelative();

    for (auto& h : hits)
    {
        if (h.railIndex < 0)
            continue;

        const auto& s = all[(size_t) h.railIndex];
        const auto current = h.railIndex == index;
        auto a = h.area;

        if (current)
        {
            g.setColour (pt::bg2);
            g.fillRect (a);
        }

        const auto recording = s.recording;
        const auto colour = recording ? pt::text1 : s.state == State::blocked ? pt::warn : current ? pt::text1 : s.state == State::done ? pt::text2
                          : s.state == State::notNeeded ? pt::textOff : (isMouseOver (true) && a.contains (mouse) ? pt::text1 : pt::text3);
        const auto markColour = recording ? pt::rec : s.state == State::done ? pt::ok : s.state == State::blocked ? pt::warn : colour;
        a.removeFromLeft (10);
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
                g.fillRect (a.getX(), h.area.getBottom() - 3, w, 2);
            }

        if (s.kind == Kind::phones)
        {
            g.setColour (pt::textOff);
            g.setFont (pt::font (11.0f, ui::Weight::medium));
            g.drawText ("optional", a.withTrimmedLeft (w + 6), Justification::centredLeft, false);
        }
    }
}

void FirstRunGuide::paintButtons (Graphics& g)
{
    const auto mouse = getMouseXYRelative();

    for (auto& h : hits)
    {
        if (h.railIndex >= 0 || h.cause >= 0 || h.action == Action::fold || h.words.isEmpty())
            continue;

        const auto over = isMouseOver (true) && h.area.contains (mouse) && ! h.dim;

        if (h.text)
        {
            pt::drawLabel (g, h.words, h.area, over ? pt::text1 : pt::text2, Justification::centred);
            continue;
        }

        if (h.main)
        {
            g.setColour (h.dim ? pt::bg5 : over ? Colours::white : pt::text1);
            g.fillRoundedRectangle (h.area.toFloat().reduced (0.5f), pt::cornerControl);
            pt::drawLabel (g, h.words, h.area, h.dim ? pt::textOff : pt::bg1, Justification::centred);
            continue;
        }

        pt::drawButton (g, h.area, h.words, ! h.dim, over, true);
    }
}

void FirstRunGuide::paintReading (Graphics& g, const Step& s, Rectangle<int> r)
{
    auto& studio = engine.studio();
    const auto t = now();
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (r);

    switch (s.reading)
    {
        case Reading::device:
        {
            dot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, pt::ok, 7.0f, true);
            g.setColour (pt::text1);
            g.setFont (lineFont());
            g.drawText (s.readingText, r.withTrimmedLeft (16), Justification::centredLeft, true);
            break;
        }
        case Reading::inputMeter:
        {
            auto* m = engine.find (s.memberId);
            const auto chosen = m != nullptr && m->inputChannel >= 0 && studio::Studio::notChosen (*m).isEmpty();
            const auto input = chosen ? m->inputChannel : s.readingInput;
            const auto level = chosen ? m->inputLevel : input >= 0 ? studio.inputLevel (input) : 0.0f;
            const auto clipped = chosen ? m->inputClipped : input >= 0 && studio.inputClipped (input);
            auto a = r;
            pt::drawLabel (g, input >= 0 ? "In " + String (input + 1) : String ("In"), a.removeFromLeft (40), pt::text3, Justification::centredLeft, pt::caption());
            const auto clip = a.removeFromRight (14).withSizeKeepingCentre (14, 14).toFloat();
            a.removeFromRight (10);
            const auto bar = a.withSizeKeepingCentre (a.getWidth(), 6).toFloat();
            g.setColour (pt::meterWell);
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (Colour (0xff3a3f45));   // AIM, -18 to -6 dB (as the INPUT window's bracket)
            g.fillRoundedRectangle (bar.withLeft (bar.getX() + bar.getWidth() * positionOfDb (-18.0f)).withRight (bar.getX() + bar.getWidth() * positionOfDb (-6.0f)).expanded (0.0f, 3.0f), 2.0f);
            const auto at = positionOfDb (Decibels::gainToDecibels (level, -100.0f));
            g.setColour (at > positionOfDb (-1.0f) ? pt::meterClip : at > positionOfDb (-6.0f) ? pt::meterHot : pt::meter);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * at), 3.0f);
            g.setColour (clipped ? pt::meterClip : Colour (0xff3a1512));
            g.fillEllipse (clip);
            break;
        }
        case Reading::notes:
        {
            auto* m = engine.find (s.memberId);
            const auto arriving = m != nullptr && m->sendLevel > soundFloor;
            dot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, arriving ? pt::ok : pt::textOff, 7.0f, arriving);
            g.setColour (arriving ? pt::text1 : pt::text3);
            g.setFont (lineFont());
            g.drawText (arriving ? "Notes arriving" : "No notes yet", r.withTrimmedLeft (16), Justification::centredLeft, true);
            break;
        }
        case Reading::lights:
        {
            auto* p = engine.find (s.playerId);
            auto* m = engine.find (s.memberId);

            if (p == nullptr || m == nullptr)
                break;

            // (the third: the player's own mix, or the Main mix when there is none: one pair of outputs, Engine::updateRouting)
            const float levels[3] { m->inputLevel > 0.0f ? m->inputLevel : (m->isInstrumentPlugin() ? m->sendLevel : 0.0f), m->sendLevel, s.lastIsMain ? engine.masterLevel : p->mixMeter };
            const String names[3] { s.tooLoud ? String ("Too loud") : String ("Coming in"), s.middleLight, s.lastLight };
            auto a = r;
            const auto lf = railFont().withExtraKerningFactor (0.06f);

            for (int i = 0; i < 3; ++i)
            {
                if (levels[i] > soundFloor)
                    lightSeen[i][p->id] = t;

                const auto on = lightSeen[i].count (p->id) && t - lightSeen[i][p->id] < 2000.0;   // green while sound has passed in the last two seconds
                const auto w = 10 + lightBar() + 7 + pt::width (lf, names[i].toUpperCase()) + 12;
                auto pill = a.removeFromLeft (w).withSizeKeepingCentre (w, 24);
                g.setColour (pt::bg2);
                g.fillRoundedRectangle (pill.toFloat(), 5.0f);
                pill.removeFromLeft (10);
                const auto bar = pill.removeFromLeft (lightBar()).withSizeKeepingCentre (lightBar(), 5).toFloat();
                g.setColour (pt::meterWell);
                g.fillRoundedRectangle (bar, 2.5f);

                const auto red = i == 0 && s.tooLoud;   // (the clip mark is on: TOO LOUD, red, whatever the level now)

                if (on || red)
                {
                    g.setColour (red ? pt::rec : pt::ok);
                    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (red ? 1.0f : jmax (0.25f, pt::meterAt (levels[i])))), 2.5f);
                }

                pill.removeFromLeft (7);
                pt::drawLabel (g, names[i], pill, red ? pt::rec : on ? pt::ok : pt::text3, Justification::centredLeft, lf);

                if (i < 2)
                {
                    g.setColour (pt::textOff);
                    g.setFont (pt::font (13.0f));
                    g.drawText (String::fromUTF8 ("\xe2\x80\xba"), a.removeFromLeft (16), Justification::centred, false);
                }
            }
            break;
        }
        case Reading::song:
        {
            const auto song = s.readingText.fromFirstOccurrenceOf ("Song: ", false, false);
            auto a = r;
            pt::drawLabel (g, "Song:", a.removeFromLeft (pt::width (pt::caption(), "SONG:") + 6), pt::text3, Justification::centredLeft, pt::caption());
            g.setColour (pt::text1);
            g.setFont (lineFont());
            g.drawText (song, a, Justification::centredLeft, true);
            break;
        }
        case Reading::clock:
        {
            const auto rate = engine.deviceManager.getCurrentAudioDevice() != nullptr ? engine.deviceManager.getCurrentAudioDevice()->getCurrentSampleRate() : 48000.0;
            const auto seconds = (int) ((double) studio.position() / jmax (1.0, rate));
            dot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, pt::rec, 8.0f, true);
            g.setColour (pt::rec);
            g.setFont (pt::numbers (14.0f, ui::Weight::medium));
            g.drawText (String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2), r.withTrimmedLeft (16), Justification::centredLeft, false);
            break;
        }
        case Reading::playing:
        {
            dot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, pt::ok, 7.0f, true);
            g.setColour (pt::text1);
            g.setFont (lineFont());
            g.drawText ("Playing", r.withTrimmedLeft (16), Justification::centredLeft, false);
            break;
        }
        case Reading::phones:
        case Reading::none:
        {
            g.setColour (s.reading == Reading::phones ? pt::text1 : pt::text2);
            g.setFont (lineFont());
            g.drawText (s.readingText, r, Justification::centredLeft, true);
            break;
        }
    }
}

void FirstRunGuide::paintCauses (Graphics& g, const Step& s, Rectangle<int> r)
{
    auto c = r.reduced (20, 0).withTrimmedBottom (12);
    const auto colW = (c.getWidth() - 40) / 2;
    const auto mouse = getMouseXYRelative();

    for (int i = 0; i < (int) s.causes.size(); ++i)
    {
        const auto& cause = s.causes[(size_t) i];
        auto cell = Rectangle<int> (c.getX() + (i % 2) * (colW + 40), c.getY() + (i / 2) * 24, colW, 24);

        if (cause.seen)
            dot (g, { (float) cell.getX() + 4.0f, (float) cell.getCentreY() }, pt::warn, 7.0f);

        cell.removeFromLeft (16);

        if (cause.seen)
        {
            const auto link = cell.removeFromRight (70);
            const auto over = isMouseOver (true) && link.contains (mouse);
            g.setColour (over ? pt::text1 : pt::text2);
            g.setFont (lineFont());
            g.drawText ("Show me", link, Justification::centredRight, false);
            g.fillRect (link.getRight() - pt::width (lineFont(), "Show me"), link.getCentreY() + 8, pt::width (lineFont(), "Show me"), 1);
        }

        AttributedString words;
        words.setWordWrap (AttributedString::none);

        if (cause.keys)   // "Press K, then Space": the keys drawn as key caps
        {
            auto x = (float) cell.getX();
            const auto y = (float) cell.getCentreY();
            const auto text = [&] (const String& w)
            {
                g.setColour (pt::text2);
                g.setFont (lineFont());
                g.drawText (w, Rectangle<float> (x, y - 9.0f, (float) pt::width (lineFont(), w) + 1.0f, 18.0f), Justification::centredLeft, false);
                x += (float) pt::width (lineFont(), w);
            };
            const auto key = [&] (const String& k)
            {
                const auto kw = jmax (20.0f, (float) pt::width (pt::font (11.0f, ui::Weight::bold), k) + 10.0f);
                const auto box = Rectangle<float> (x + 2.0f, y - 9.0f, kw, 18.0f);
                g.setColour (pt::bg4);
                g.fillRoundedRectangle (box, 4.0f);
                g.setColour (pt::line2);
                g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
                g.setColour (pt::text1);
                g.setFont (pt::font (11.0f, ui::Weight::bold));
                g.drawText (k, box, Justification::centred, false);
                x += kw + 4.0f;
            };
            text ("Press "); key ("K"); text (", then "); key ("Space"); text (": you should hear a click. Press "); key ("Space"); text (" again to stop.");
            continue;
        }

        if (cause.strong.isNotEmpty())
            words.append (cause.strong, pt::font (13.0f, ui::Weight::medium), pt::text1);

        words.append (cause.rest, lineFont(), pt::text2);
        words.setJustification (Justification::centredLeft);
        words.draw (g, cell.toFloat());
    }
}

//==============================================================================
void FirstRunGuide::mouseMove (const MouseEvent& e)
{
    auto* h = hitAt (e.getPosition());
    setTip (h != nullptr ? h->name : String ("Setup guide"), h != nullptr ? h->help : String ("One thing to do at a time. Show me takes you to where it is set."));
    repaint();
}

void FirstRunGuide::mouseExit (const MouseEvent&)   { repaint(); }

void FirstRunGuide::mouseUp (const MouseEvent& e)
{
    auto* h = hitAt (e.getPosition());

    if (h == nullptr)
        return;

    if (h->railIndex >= 0)
        return showStep (h->railIndex);

    if (! h->dim)
        press (h->action, h->cause);
}

bool FirstRunGuide::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::escapeKey)
    {
        if (confirmingSkip)   press (Action::keepGoing);
        else if (auto* p = getParentComponent())   p->grabKeyboardFocus();   // (never skips or closes: spec 7)

        return true;
    }

    if (key == KeyPress::returnKey)
    {
        for (auto& h : hits)
            if (h.main && ! h.dim)
            {
                press (h.action);
                return true;
            }
    }

    return false;
}

void FirstRunGuide::press (Action a, int cause)
{
    auto* s = shown();
    const auto step = s != nullptr ? *s : Step();

    switch (a)
    {
        case Action::next:         if (mem.holdMember != 0) { mem.holdMember = 0; update (true); return; } next(); return;
        case Action::back:         back(); return;
        case Action::skip:         confirmingSkip = true; layoutParts(); repaint(); if (onHeightChanged) onHeightChanged(); return;
        case Action::keepGoing:    confirmingSkip = false; layoutParts(); repaint(); if (onHeightChanged) onHeightChanged(); return;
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
        case Action::fold:         folded = ! folded; layoutParts(); repaint(); if (onHeightChanged) onHeightChanged(); return;
        case Action::notYet:       notYetOpen = true; layoutParts(); repaint(); if (onHeightChanged) onHeightChanged(); return;
        case Action::heard:
            mem.heard.insert (step.playerId);
            notYetOpen = false;
            update (true);
            if (onHeightChanged) onHeightChanged();
            return;
        case Action::thatsEveryone:
            mem.bandConfirmed = true;
            update (true);
            setIndex (index + 1);   // the first player, their tab opened
            return;
        case Action::carryOn:      mem.withoutInterface = true; update (true); return;
        case Action::notNow:       mem.phonesNotNow = true; update (true); return;
        case Action::showMe:
            yourTurn = true;
            ringSince = now();
            causeRing = cause >= 0 && cause < (int) step.causes.size() ? step.causes[(size_t) cause].ring : Ring::none;
            causeMember = cause >= 0 && cause < (int) step.causes.size() ? step.causes[(size_t) cause].memberId : 0;
            layoutParts();
            repaint();
            break;
        default: break;
    }

    if (onAction != nullptr)
        onAction (a, step, cause);

    update (true);
}

//==============================================================================
var FirstRunGuide::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("open", opened);
    o->setProperty ("folded", folded);
    o->setProperty ("compact", compact);
    o->setProperty ("confirmingSkip", confirmingSkip);
    o->setProperty ("notYet", notYetOpen);
    o->setProperty ("yourTurn", yourTurn);
    o->setProperty ("index", index);
    o->setProperty ("height", getHeight());
    o->setProperty ("flag", ui::hints::get (engine.dataFolder(), "firstRun"));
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
        r->setProperty ("yourTurnLine", s.yourTurn);
        r->setProperty ("ring", ringWord (s.ring));
        r->setProperty ("recording", s.recording);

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

    for (auto& b : buttonsShown())
        shownButtons.add (b.text);

    o->setProperty ("shownButtons", shownButtons);
    return var (o);
}
