#pragma once
#include <map>

#if LIVEROOM_STAGE_LIVE

#include "Engine.h"
#include "StageLive.h"

/*  THE LIVE ROOM IN THE STAGE (docs/stage-photoreal-plan.md section 9; phase L0, the prototype).

    Only in a build with CMake's LIVEROOM_STAGE_LIVE on, and only in a test copy (LIVEROOM_DATA_DIR set) started with
    LIVEROOM_STAGE_LIVE=<folder of the exported room>. Without both, the Stage is exactly as it was.

    It covers the Stage's room with the engine's view (plan 9.1, embedding B: a Metal view inside the window) and lays
    one transparent piece of Live Room's own interface over it, to find out whether B holds. L0 has no picking, no
    tags that mean anything and no pedalboard: it is driven by the test's `do stagetab liveroom ...` lines (test()).

    Everything here is on the message thread. A plugin's parameter is read with getValue() from the timer and set
    inside a gesture, as the phones' `param` does (realtime-rules 3.3); the engine's render thread is never waited for. */
class StageLiveView final : public Component,
                            private Timer
{
public:
    StageLiveView (Engine&, const File& folder);
    ~StageLiveView() override;

    /** The folder named by LIVEROOM_STAGE_LIVE in a test copy; File() anywhere else. */
    static File folderFromEnvironment();

    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    /** `do stagetab liveroom <words>`:
          view <name> [seconds]        cut (no seconds) or move to one of the study's views
          pose <x> <y> <z> <heading> <pitch> <lens mm> [seconds]
          tier <0|1|2|auto>            how much is drawn; auto follows recording, heat and late audio
          shot <file.png>              what the engine drew, exactly
          screenshot <file.png>        the window as the window server shows it, Metal view and overlay included
          windowshot <file.png>        the window as Live Room paints it, with the engine's picture set into its place and the overlay over it
          stats <file.json> [reset]    the engine's counters
          bind <control> <instrument id> <parameter name>     a part of the model follows a plugin parameter
          turn <control> <0..1>        sets that parameter, as a hand on the knob would (one gesture)
          control <control> <0..1>     moves the part alone, with no plugin
          overlay <on|off>             the piece of interface laid over the room */
    String test (const StringArray& words);

private:
    class Overlay;
    struct Binding { String control; int memberId = 0; String parameter; AudioProcessor* source = nullptr; AudioProcessorParameter* found = nullptr; float shown = -1.0f; };

    void timerCallback() override;
    void place();
    bool poseOf (const String& view, stage::Pose&) const;
    AudioProcessorParameter* parameterOf (Binding&);

    Engine& engine;
    std::unique_ptr<stage::Live> live;
    NSViewComponent host;
    std::unique_ptr<Overlay> overlay;
    var study, cameras;
    Array<Binding> bindings;
    bool overlayOn() const   { return overlayWanted; }
    bool overlayWanted = true;
    int manualTier = -1, lateSeen = 0, lateHold = 0;
    std::map<String, std::vector<stage::Box>> testKeep;      // (tests: what a view must hold whole, until the export's cameras say)
    int cheapMovesOverride = -1;            // (tests: 0 never, 1 always, -1 the rule: whenever there is a player)
    String heading { "Whole room" };
};

#endif
