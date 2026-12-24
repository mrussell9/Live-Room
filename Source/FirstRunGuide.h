#pragma once

#include "FirstRun.h"
#include "GuideCaption.h"

//==============================================================================
/** THE SETUP GUIDE'S RAIL (Design/11-first-run.md Revision B, B5; mock-up Design/mockups/first-run-b.html): one 30 pt row
    docked above the footer while the band is set up: SETTING UP, the steps (the current one with its part), and at the
    right Back, Skip setup, Next. Each step's words are in a caption beside the control where it is done (GuideCaption,
    which the window places); this keeps which step is shown, what the caption says and what only the person can say
    (firstrun::Memory), for this run. It is the guide's keyboard home: Return here presses the caption's main button.
    It sets nothing in the band: its buttons and the caption's only say what was pressed (onAction), and the window sends
    the person to the control's own home. Message thread only. */
class FirstRunGuide final : public pt::Tipped,
                            private Timer
{
public:
    explicit FirstRunGuide (Engine&);

    static constexpr int railHeight = 30;

    void open (bool slideIn);           // at the first step not done (the slide-in only the first time it ever opens)
    void close();
    bool isOpen() const                 { return opened; }
    int heightFor (int windowHeight) const;   // 0 while closed

    // what the window gives it
    std::function<Array<int>()> playersInOrder;
    std::function<int()> phonesSeen;
    std::function<String()> missingDevice;
    std::function<bool()> pointerOnCaption;   // the pointer rests on the caption (the guide waits before moving on)
    std::function<void (firstrun::Action, const firstrun::Step&, int causeIndex)> onAction;   // what the window does (Show me, Fix...)
    std::function<void (const firstrun::Step*)> onStepShown;   // another step shown (nullptr: the finished line)
    std::function<void()> onHeightChanged, onClosed;
    std::function<void (const String&)> onSay;   // a passing line for the help line

    /** One thing the caption may sit on: a hop of the shown step's trail (its target last), a Not yet cause's control,
        or the rail entry. memberId: the player or instrument it is for; input: a socket. */
    struct Target { firstrun::Ring ring = firstrun::Ring::none; int memberId = 0, input = -1; String sides; };
    std::vector<Target> targets() const;   // in trail order; empty: no caption now
    void setHop (int hopIndex);         // the window found the caption's place: this hop (targets()'s index)
    int hop() const                     { return hopIndex; }

    bool captionWanted() const;         // open, not hidden by ×, not asking Skip setup?
    bool captionHidden() const          { return hidden; }
    GuideCaption::Content caption() const;   // what the caption says at the hop set
    /** The caption a window of its own draws inside itself (B7): Audio settings (Ring::audioList), Room and phones
        (Ring::phonesCode). Empty content: none. */
    GuideCaption::Content windowCaption (firstrun::Ring) const;
    GuideCaption::Content studioCaption (bool fromPlayBack) const;   // the one on the Stage pill, in the Studio (B4)
    Rectangle<int> railEntryArea() const;   // the shown step's entry (the finished line: SETTING UP), in this component
    String helpLine() const;            // the footer's line while the guide is open (B3)
    firstrun::Ring ring (int& memberId, int& input) const;   // (the target at the hop set, for the dump)
    double shownSince() const           { return ringSince; }   // a step, part or hop shown then (the ring pulses again)

    void showStep (int index);          // a rail entry clicked (steps().size(): the finished line)
    void next();
    void back();
    void refreshNow();                  // read the band again at once (after the window did something)
    const std::vector<firstrun::Step>& steps() const   { return all; }
    int shownIndex() const              { return index; }
    const firstrun::Step* shown() const { return index >= 0 && index < (int) all.size() ? &all[(size_t) index] : nullptr; }
    firstrun::Memory& memory()          { return mem; }
    void press (firstrun::Action, int causeIndex = -1);   // as a click on that button would (the caption's, the rail's, the test driver's)
    bool notYetShown() const            { return notYetOpen; }
    int causeShown() const              { return causeIndex; }
    bool confirming() const             { return confirmingSkip; }

    /** Developer aid (do guide dump): the rail, the step shown, its words, buttons and ring. */
    var describe() const;

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    bool keyPressed (const KeyPress&) override;

private:
    void timerCallback() override;
    void update (bool force = false);
    void layoutParts();
    int firstNotDone (int from = 0) const;
    void setIndex (int, bool announce = true);
    String stepKey (const firstrun::Step*) const;
    String labelOf (const firstrun::Step*) const;   // "SETTING UP · STEP 3 · MIKE · PLUG IN"
    std::vector<GuideCaption::Light> lights (const firstrun::Step&) const;
    firstrun::Action mainAction() const;            // the caption's main button, or its only one (Return on the rail)
    bool offersNext() const;

    struct Hit { Rectangle<int> area; firstrun::Action action = firstrun::Action::none; int railIndex = -1; String name, help, words; bool main = false; };
    std::vector<Hit> hits;
    const Hit* hitAt (Point<int>) const;
    void paintRail (Graphics&);

    Engine& engine;
    firstrun::Memory mem;
    firstrun::Facts facts;
    std::vector<firstrun::Step> all;
    int index = 0;
    int hopIndex = -1;
    int causeIndex = -1;                // a "Not yet" cause's Show me: the caption on that control
    bool opened = false, confirmingSkip = false, notYetOpen = false, hidden = false;
    String shownKey;                    // the step and part shown, as last seen
    firstrun::State shownState = firstrun::State::toDo;
    double tickedAt = 0.0;              // the shown step ticked then (it moves on 1.2 s later)
    double slideStart = 0.0, ringSince = 0.0, factsAt = 0.0;
    bool sliding = false;
    std::set<int> heldOnce;             // plug-in parts already held a moment after ticking
    mutable std::map<int, double> lightSeen[3]; // Hear yourself's lights: when sound last passed each, per player
    Rectangle<int> entriesArea;
    int railScroll = 0;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FirstRunGuide)
};
