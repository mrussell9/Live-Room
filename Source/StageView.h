#pragma once

#include "ChannelStrip.h"
#include "PlayerNeeds.h"

//==============================================================================
/** WHAT THE WINDOW ASKS OF "THE STAGE TAB" (docs/stage-tabs-plan.md 3.2). Two Stages answer it until step c1: the room
    (StagePanel.h) and the player tabs (StageTabs.h, Design/10-player-tabs.md). Which one is made is asked once, at start
    (stageTabsOn); only one is ever constructed, so there is never a second plugin place.

    Everything here is message-thread only, as each Stage is. */
class StageView : public Component
{
public:
    ~StageView() override = default;

    /** Which Stage this copy shows: LIVEROOM_STAGE=tabs or room; with neither, the constant in StageTabs.cpp. */
    static bool stageTabsOn();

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

    // only the old Stage has these: the room (gone with c1)
    virtual void showRoomPicker()                          {}
    virtual bool refusedSceneShown() const                 { return false; }
    virtual void showAddSaved (const String&)              {}

    // the new Stage's own (the window asks; the old one answers as it always did)
    virtual void showMix (int /*playerId*/, bool /*output*/) {}   // that player's tab (0: the Main mix) on Mix, or Output
    virtual int footerLeftWidth() const                    { return 0; }   // the footer's left part the Stage draws (0: no footer)
    virtual Rectangle<int> sceneBarArea() const            { return {}; }  // where the Stage's scene bar stands in the top bar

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
