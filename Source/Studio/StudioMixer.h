#pragma once

#include "Arrange.h"

/** The song's mixer: a pane under the tracks with one channel strip for each track, bus and the master, side by
    side. A strip has what the track's header has (volume, pan, mute, solo, a meter), with the fader upright, and
    shows the track's effects, where it plays into and what it sends to; a click on those opens the same menus
    the header has. It changes the same project the headers do, so the two always agree.

    (This is the SONG's mixer: the Studio's tracks. The Mixer tab beside the Stage is the live room's.)
*/
namespace studio
{
class MixerPane final : public Component
{
public:
    explicit MixerPane (Arrange&);
    ~MixerPane() override;

    void paint (Graphics&) override;
    void resized() override;
    void refresh();                      // the project changed
    void tick();                         // meters, and faders that follow automation
    std::function<void()> onClose;

    static constexpr int preferredHeight = 330;

private:
    class Strip;
    class Fader;
    void rebuild();

    Arrange& a;
    Viewport viewport;
    Component strips;
    OwnedArray<Strip> list;
    Array<int> shownIds;
    IconButton closeButton { "Close", icons::cross(), "Close the mixer" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPane)
};
}
