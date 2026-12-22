#pragma once

#include "Arrange.h"
#include "Studio.h"

namespace studio
{
/** A player's name and instrument as the Studio lists them: "Yash  ·  Electric". */
String memberLabel (Engine&, const Member&);

/** The words of the Studio's own Record take button, everywhere it is drawn (the toolbar and the empty song): "Record
    take · Band", "Record take · 2 tracks"; `narrow` gives only the target ("Band"), for a narrow toolbar. One function,
    so the two never say different things (docs/stage4-plan.md V2 and V10). */
String recordTakeWords (const Studio::RecordTarget&, bool narrow = false);

/** The orange sign beside it when a band take would leave someone out: "1 left out", "2 left out"; empty for none. */
String leftOutWords (const Studio::RecordTarget&);

/** One left-out instrument and why, as the Studio says it: "Mason's vocals: no input chosen". */
String leftOutReason (const Studio::RecordTarget::LeftOut&);

/** What the help line's right end says while the song has never been saved (05 section 14). */
inline String notSavedYetWords()   { return "Not saved yet: your first take saves the song."; }

/** WHAT A SONG WITH NO TRACKS SHOWS (Design/05-studio.md section 14, frames i and j; docs/stage4-plan.md V10).
    In the middle of the lanes:
        Nothing recorded in this song yet
        one sentence on what a take keeps
        [● Record take · Band  R]            Studio::recordTake()
        Will record:  | Mason · Drums  | Yash · Electric ...        Studio::recordTarget(), in their colours
        [● 1 left out]  Mason's vocals: no input chosen  [Choose on the Stage]
        Click on · 1 bar count-in · 120 bpm · Space stops
        [New track...]                       only once a take has been recorded into the song
    With nobody in the band (Design/05-studio.md T1): NOBODY IN THE BAND YET, two cards side by side, ON YOUR OWN (New
    track: an audio track on the first input no live player uses, armed, its INPUT open below) and WITH THE BAND (Go to
    Stage), then the click, count-in and tempo a first take uses.
    Choose on the Stage and Go to Stage call the view's onOpenOnStage with no player: the Stage, whole room, where the
    player's own orange sign says what to choose. It looks itself again four times a second while it is showing
    (who is in the room, their inputs, the click and count-in change elsewhere). */
class StudioEmpty final : public Component,
                          private Timer
{
public:
    explicit StudioEmpty (Arrange&);
    ~StudioEmpty() override;

    void refresh();                      // after anything it shows may have changed
    void tick();                         // once per screen refresh (nothing moves in it)
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

    std::function<void()> onAddEmptyTrack;   // "New track...": the view opens its add menu
    std::function<void()> onNewAudioTrack;   // nobody in the band: ON YOUR OWN's New track
    std::function<void()> onImport;          // "Play along to a song: Import audio... or drop it here" (U2)

    void resized() override;
    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;
    void visibilityChanged() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;

private:
    struct Player { String label; Colour colour; Rectangle<int> area; };

    /** Revision S1: a card per instrument that will play: its colour, icon, PLAYER, a light and the instrument, then what
        a take keeps of it ("Wet · Dry", "Wet · MIDI") or, when it will not be recorded, why and "Fix on the Stage". */
    struct Card
    {
        int memberId = 0;
        String player, instrument, kept, why;
        Colour colour;
        pt::Icon icon = pt::Icon::wave;
        bool problem = false;
        Rectangle<int> area, link;
    };

    /** The big round Record take button (its words under it are drawn by the view). */
    struct RoundRecord final : public Button
    {
        RoundRecord() : Button ("Record take")   { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); }
        String label;
        bool nobodyShown = false;
        void paintButton (Graphics&, bool over, bool down) override;
    };

    Arrange& a;
    RoundRecord recordButton;
    IconButton ownTrackButton { "New track", {} }, goStageButton { "Go to Stage", {} };
    Rectangle<int> ownCard, bandCard;   // nobody in the band: the two ways in
    IconButton stageButton { "Choose on the Stage", {} },
               newTrackButton { "New track", {} },
               clickButton { "Click", icons::metronome(), "The click while recording. K" },
               countInButton { "Count-in", {}, "Bars of click before recording starts. Click to choose" };
    std::vector<Card> cards;
    Rectangle<int> tempoArea, importArea;
    IconButton importButton { "Import audio...", {} };
    int overLink = -1;
    String shown { "?" };
    bool nobody = false, saved = false, recorded = false;
    String title, sentence, leftOutSign, plan;
    StringArray reasons;
    std::vector<Player> players;
    Rectangle<int> titleArea, sentenceArea, willArea, signArea, reasonArea, planArea;

    void timerCallback() override   { refresh(); }
    void openStage();
    String signature() const;
    bool hasRecorded() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioEmpty)
};
}
