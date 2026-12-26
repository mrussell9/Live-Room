#pragma once

#include "ChannelStrip.h"
#include "PlayerNeeds.h"
#include "FirstRun.h"

//==============================================================================
/** WHAT THE WINDOW ASKS OF "THE STAGE TAB" (docs/stage-tabs-plan.md 3.2), answered by the player tabs (StageTabs.h,
    Design/10-player-tabs.md). The old room Stage that also answered it went with step c1.

    Everything here is message-thread only, as each Stage is. */
class StageView : public Component
{
public:
    ~StageView() override = default;

    virtual void refresh() = 0;
    virtual void tick() = 0;
    virtual void select (int memberId) = 0;          // a player or one of their instruments (0: nobody)
    virtual int selected() const = 0;
    virtual int openPlayer() const = 0;              // whose screen or tab is open (0: none)
    virtual Array<int> playersInOrder() const = 0;
    virtual needs::Take take() const = 0;
    virtual void goToFix (const needs::Need&) = 0;
    virtual void makeLive (int memberId) = 0;
    virtual String idleHelp() const = 0;
    virtual bool pluginMayShow() const = 0;
    virtual void saveNewScene() = 0;
    virtual void updateScene() = 0;
    virtual String test (const StringArray& words) = 0;
    virtual void openFromStudio (int memberId) = 0;
    virtual void showAddSheet() = 0;
    virtual void added (int memberId) = 0;
    virtual bool recordingNow() const = 0;

    virtual void showMix (int /*playerId*/, bool /*output*/) {}   // that player's tab (0: the Main mix) on Mix, or Output
    virtual int footerLeftWidth() const                    { return 0; }   // the footer's left part the Stage draws (0: no footer)
    virtual Rectangle<int> sceneBarArea() const            { return {}; }  // where the Stage's scene bar stands in the top bar

    /** THE SETUP GUIDE (Design/11-first-run.md 2.2): where the control a step names is, in the Stage's own coordinates, while
        it is on screen (empty: not shown now, so no ring). memberId: the player or instrument it is for; input: a socket. */
    virtual Rectangle<int> ringArea (firstrun::Ring, int /*memberId*/, int /*input*/) const   { return {}; }
    /** ...and the readings beside it that the caption must not cover (Design/11-first-run.md B3: its own readings, the
        chain's blocks, the players' tabs), in the Stage's coordinates. */
    virtual Array<Rectangle<int>> keepClear (firstrun::Ring, int /*memberId*/) const   { return {}; }
    /** Where a plugin's own view is live in the Stage (a native view above all we paint, B7), or empty. */
    virtual Rectangle<int> livePluginArea() const          { return {}; }
    virtual void renamePlayerNow (int /*playerId*/) {}   // the tab menu's Rename, for the guide's Give them a name...
    int bottomReserve = 0;             // the setup guide's rail, above the footer (the Stage's pages stop above it)
    bool guideShown = false;           // the setup guide is open
    bool guideQuietAdd = false;        // the Interface step is blocked: the empty Band page's Add player is drawn outlined (B6)

    /** A small panel pointing at its button: inside the window, or in a window of its own while a plugin, which is above
        everything we draw, may be under it (Design/03-stage.md S5). */
    static void callOut (std::unique_ptr<Component> content, Component& from, Component& window, bool ownWindow)
    {
        if (ownWindow)   CallOutBox::launchAsynchronously (std::move (content), from.getScreenBounds(), nullptr);
        else             CallOutBox::launchAsynchronously (std::move (content), window.getLocalArea (&from, from.getLocalBounds()), &window);
    }

    int toolbarRightReserve = 0;       // room left free at the toolbar's right end for Record take
    int toolbarRightReserveNoCaption = 0;
    std::function<void()> onRightNarrow;
    virtual bool wantsNoCaption() const                    { return false; }

    // what the window does for it
    std::function<void (const String&)> onMessage;
    std::function<void()> onAudioSettings;
    std::function<void (int memberId)> onDrumNotes, onSelectionChanged;
    std::function<void (int playerId, bool withOutputMenu)> onOpenMix;
    std::function<void()> onHatPedal, onShowPhones, onBackToStudio;
    std::function<void (Component* from)> onMidiMonitor;
};
