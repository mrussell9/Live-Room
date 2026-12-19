#pragma once

#include "Arrange.h"

namespace studio
{
/** THE INSPECTOR (key I, the left side panel; Design/05-studio.md section 9, revision 2d). Readings that explain the
    track that is chosen, and the clip chosen on it; the home of the track's colour and nothing else (it holds no
    fader: the level is the header's and the Song mixer's, pan, effects, sends and output the Song mixer's).

    The view draws its bar ("Inspector", I) and gives it the body below. From the top:
      Plate              the colour, the name (double-click to rename), R M S, one sentence on what the track is
      Take               "Take 3 of 3 · today 20:02", the ways the instrument was kept (wet as heard, dry plain or the
                         MIDI notes), each playing or muted; Take lanes
      Where it comes from    player, input, sound (read from the room, changed on the Stage); Open on the Stage
      In the song        level and pan, effects, plays into, sends; on a wet track "Recorded at Yash's Main mix level,
                         -3.0 dB" (where its own level started: docs/stage4-plan.md 1.1); Song mixer X, Effects D
      Colour             its colour (by hand, as Settings > Appearance asks; otherwise where it comes from)
      Clip               start and length, gain, fades; Split at playhead, Remove fades
    Each section's title opens and closes it. A level at or under -60 dB (the song's floor is -144) reads "off".

    Which track: the one given to showTrack (the view gives it the track whose header was clicked last), else the one
    whose effects are in the panel (Arrange::panelTrack), else the track of the first chosen clip. A clip chosen on
    that track shows in Clip.
    The owner calls refresh() when Arrange says anything changed, and gives it the links below; a link that is not
    given is not drawn. Not built yet, and so not drawn: Hear dry / Hear wet (step M4), "doubled" (M3).
*/
class StudioInspector final : public Component
{
public:
    explicit StudioInspector (Arrange&);
    ~StudioInspector() override;

    void refresh();                      // after the song, the tracks or the selection changed
    void tick();                         // once per screen refresh, for anything that moves
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

    void showTrack (int trackId);        // the track the person chose (0: none; then as above)
    int trackShown() const               { return shownTrack; }

    // --- the links (each drawn only when given)
    std::function<void()> onShowMixer;                   // Song mixer X
    std::function<void (int trackId)> onShowEffects;     // Effects D, on this track
    std::function<void (int trackId)> onShowInput;       // Choose input: an audio track's INPUT block (Design/05-studio.md T6)
    std::function<void (int memberId)> onOpenOnStage;    // Open on the Stage, on this player

    void paint (Graphics&) override;
    void resized() override;

    struct Content;                      // (what scrolls: the readings and their buttons)

private:
    Arrange& a;
    int chosenTrack = 0, shownTrack = 0, shownClip = 0;
    std::map<String, bool> closed;       // sections closed by their titles (kept while the app runs)
    Viewport viewport;
    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioInspector)
};

/** The words the inspector uses for a level: "-3.0 dB", "+2.5 dB", and "off" at or under -60 dB (silent: the song keeps
    -144 dB as its floor). */
String inspectorLevel (double db);
}
