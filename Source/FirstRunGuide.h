#pragma once

#include "FirstRun.h"
#include "StageControls.h"

//==============================================================================
/** THE SETUP STRIP (Design/11-first-run.md, Revision A; mock-up Design/mockups/first-run.html): docked at the bottom of the
    main window, above the footer, while the band is being set up. One thing to do at a time; Show me opens the screen
    where that setting lives and the Stage rings the control (the window draws the ring: MainComponent::paintOverChildren).
    It sets nothing in the band: its buttons only say what was pressed (onAction), and the window sends the person to the
    control's own home. It keeps only which step is shown and what only the person can say (firstrun::Memory), for this
    run. Message thread only. */
class FirstRunGuide final : public pt::Tipped,
                            private Timer
{
public:
    explicit FirstRunGuide (Engine&);

    static constexpr int fullHeight = 76, compactHeight = 56, foldedHeight = 26, notYetHeight = 150, railHeight = 22;

    void open (bool slideIn);           // at the first step not done (the slide-in only the first time it ever opens)
    void close();
    bool isOpen() const                 { return opened; }
    int heightFor (int windowHeight) const;   // 0 while closed
    bool isCompact() const              { return compact; }

    // what the window gives it
    std::function<Array<int>()> playersInOrder;
    std::function<int()> phonesSeen;
    std::function<String()> missingDevice;
    std::function<void (firstrun::Action, const firstrun::Step&, int causeIndex)> onAction;   // what the window does (Show me, Add player...)
    std::function<void (const firstrun::Step*)> onStepShown;   // another step shown (nullptr: the finished line): the window opens its screen
    std::function<void()> onHeightChanged, onClosed;
    std::function<void (const String&)> onSay;   // a passing line for the help line

    /** What the window rings now, and for whom (Ring::none: nothing). */
    firstrun::Ring ring (int& memberId, int& input) const;
    void ringLost();                    // the ringed thing is not on screen any more (the person left that screen)
    bool pointing() const               { return yourTurn; }
    double ringShownAt() const          { return ringSince; }

    void showStep (int index);          // a rail entry clicked (steps().size(): the finished line)
    void next();
    void back();
    void refreshNow();                  // read the band again at once (after the window did something)
    const std::vector<firstrun::Step>& steps() const   { return all; }
    int shownIndex() const              { return index; }
    const firstrun::Step* shown() const { return index >= 0 && index < (int) all.size() ? &all[(size_t) index] : nullptr; }
    firstrun::Memory& memory()          { return mem; }
    String helpLineExtra() const;       // the compact strip's second sentence, said in the help line instead
    void press (firstrun::Action, int causeIndex = -1);   // as a click on that button would (the test driver too)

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

    struct Hit { Rectangle<int> area; firstrun::Action action = firstrun::Action::none; int cause = -1, railIndex = -1; String name, help; bool main = false, text = false, dim = false; String words; };
    std::vector<Hit> hits;
    const Hit* hitAt (Point<int>) const;

    void paintRail (Graphics&, Rectangle<int>);
    void paintReading (Graphics&, const firstrun::Step&, Rectangle<int>);
    void paintButtons (Graphics&);
    void paintCauses (Graphics&, const firstrun::Step&, Rectangle<int>);
    int lightBar() const { return compact ? 18 : 34; }
    int readingWidth (const firstrun::Step&) const;
    std::vector<firstrun::Button> buttonsShown() const;   // Back, Skip setup, the step's own (or the confirm's, or Done)

    Engine& engine;
    firstrun::Memory mem;
    firstrun::Facts facts;
    std::vector<firstrun::Step> all;
    int index = 0;
    firstrun::Ring causeRing = firstrun::Ring::none;   // a "Not yet" cause's Show me: its ring, and whose
    int causeMember = 0;
    bool opened = false, compact = false, folded = false, confirmingSkip = false, notYetOpen = false, yourTurn = false;
    String shownKey;                    // the step and part shown, as last seen
    firstrun::State shownState = firstrun::State::toDo;
    double tickedAt = 0.0;              // the shown step ticked then (it moves on 1.2 s later)
    double slideStart = 0.0, ringSince = 0.0, factsAt = 0.0;
    bool sliding = false;
    std::set<int> heldOnce;             // plug-in parts already held a moment after ticking
    std::map<int, double> lightSeen[3]; // Hear yourself's lights: when sound last passed each, per player
    Rectangle<int> railArea, bodyArea, textArea, readArea, causesArea, foldArea;
    int railScroll = 0;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FirstRunGuide)
};
