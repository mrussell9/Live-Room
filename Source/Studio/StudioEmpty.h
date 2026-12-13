#pragma once

#include "Arrange.h"

namespace studio
{
/** A player's name and instrument as the Studio lists them: "Yash  ·  Electric". */
String memberLabel (Engine&, const Member&);

/** What a song with no tracks shows: how to begin, and a button for each player in the room.
    (Moved out of StudioView.cpp in step V0 of docs/stage4-plan.md, unchanged; its new words are a later step's.)
*/
class StudioEmpty final : public Component
{
public:
    explicit StudioEmpty (Arrange&);

    void refresh();                      // after the players in the room changed
    void tick();                         // once per screen refresh (nothing moves in it yet)
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

    std::function<void()> onAddEmptyTrack;   // "Add an empty track": the view opens its add menu

    void resized() override;
    void paint (Graphics&) override;

private:
    Arrange& a;
    OwnedArray<IconButton> buttons;
    IconButton emptyTrackButton { "Empty", {} };
    String shown { "?" };
    int wordsBottom = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioEmpty)
};
}
