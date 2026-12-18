#pragma once

#include "Arrange.h"

class ChannelStrip;

/** The Song mixer (Design/06-studio-lower.md section 2): the Song mixer tab of the lower zone, one shared channel strip
    (ChannelStrip, Design/02-direction.md 6.1) for each track as the timeline shows them, in the same order; a folder is
    a narrow strip of its own (the arrow, M, S, a thin meter of the loudest track inside) followed by its tracks while it
    is open. The buses and the Song master are pinned at the right and do not scroll. A MIDI track has no strip: it plays
    through its player's plugin at that player's level in the Main mix, so a fader on it would back nothing.

    A strip, from the top: its source (Wet, Dry, Bus, Song master, out 3/4), its effects (a click opens the Effects tab
    on one; "+" adds one), its sends (dragged or typed to any level; "+" adds one), its output (hidden until shown), pan
    ("doubled" on a doubled recording, which takes no change), M and S, the fader and meter with their scales, the level
    (typed) and the held peak, and the plate: the name, then the player. Level, pan, mute and solo go through
    Arrange::setTrackMix, so they work during a take as the headers' do; everything else is refused while recording.

    A section's title opens or closes that section on every strip at once; when the zone is too short for a 120 px
    fader, Effects and then Sends close by themselves and open again when there is room.

    (This is the SONG's mixer: the Studio's tracks. The Mixes tab beside the Stage is the live room's.)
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
    std::function<void()> onClose;       // (kept for the view; the zone's bar has the close)
    std::function<void()> onRecordTake, onNewTrack;   // the empty mixer's two buttons

    static constexpr int preferredHeight = 330;
    static constexpr int trackWidth = 84, wideWidth = 100;   // folders (and, before Revision S1, tracks); buses and the Song master
    static constexpr int cardMin = 150, cardMax = 300, pinnedCardWidth = 172, cardGap = 10;   // Revision S1: the cards

    var describe();                      // for a test copy: every strip, where it is, what it shows

private:
    struct Strip;
    enum class Sec { source, effects, sends, output };
    void rebuild();
    void fill (Strip&);
    void layOutStrips();
    Strip* stripFor (int trackId);
    String plateName (const ValueTree& track, const TrackRow* row) const;
    String playerOf (const ValueTree& track) const;

    Arrange& a;
    Viewport viewport;
    Component strips, pinned;
    std::vector<std::unique_ptr<Strip>> list;
    String shownKey;
    bool showEffects = true, showSends = true, showOutput = false;   // as the user left them
    bool effectsShut = false, sendsShut = false;                     // closed for want of room
    bool tight = false;                                              // too short even for the closed sections: none shown
    bool wasRecording = false;                                       // (tick: refresh when a take starts or ends)
    size_t washedCount = 0;
    IconButton recordButton { "Record take", {}, "Record a take of what is armed, or of the band" },
               newTrackButton { "New track", {}, "Add a track to the song" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPane)
};
}
