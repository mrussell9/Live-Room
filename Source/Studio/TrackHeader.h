#pragma once

#include "Arrange.h"
#include "../ChannelStrip.h"

namespace studio
{
/** A small flat slider for a track's volume or pan: drag sideways, double-click to put it back. */
class MiniSlider final : public Component,
                         public SettableTooltipClient
{
public:
    MiniSlider (double minimum, double maximum, double restingValue, bool fromCentre);

    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void setValue (double);

    double value = 0.0;
    std::function<void()> onDragStart, onDrag, onDragEnd;   // one undo step from start to end
    std::function<String (double)> textFor;
    double skew = 1.0;                   // above 1 gives the upper part of the range more room
    bool automated = false;              // it is following an automation curve: its thumb is amber

private:
    double proportion() const;
    const double low, high, resting;
    const bool centred;
    double valueAtDown = 0.0;
    bool dragging = false;
};

//==============================================================================
class HeaderList;

/** One track's header (Design/05-studio.md section 4), reflowed by its height; nothing shrinks, rows appear:
      Small (under 44 px)   colour stripe · name · player and kind · R M S · meter with clip light
      Medium (44 to 65)     row 2 adds: take lanes with their count · the Dry / MIDI disclosure · automation · the level
                            (LevelFader: drag, Shift fine, double-click 0 dB, wheel, the number typed; hidden under 232 px)
      Large (66 and over)   row 3 adds a grey reading of where the sound comes from ("Input 3 · Neural Amp Modeler")
    A MIDI track has no level: it plays through its player's plugin, and row 2 says so. A folder is one row: its triangle,
    name, M and S, and on the band's folder the take chooser. The Song master (pinned at the foot by HeaderList) has M,
    its level and its meter.

    The level, M and S go through Arrange::setTrackMix, the one door that stays open during a take (docs/stage4-plan.md
    1.2): each drag, double-click, run of the wheel or typed value of the level is one undo step. R, the name, the height,
    the menu and moving the track are locked while recording. The meter shows the level Arrange::tick keeps (one reader).
*/
class TrackHeader final : public Component,
                          public SettableTooltipClient,
                          public DragAndDropTarget
{
public:
    TrackHeader (Arrange&, HeaderList&, const ValueTree& track);
    ~TrackHeader() override;

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    bool reordering = false;
    static constexpr int iconSize = 26;  // the player's icon in its dark circle (Revision S1)             // being dragged up or down the list
    void refresh();                      // after the track or the band changed
    void tick();                         // follows the meter, the clip light and an automated level
    void clearClip();

    // an effect dragged from the browser ("effect:<identifier>") lands on this track
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    enum class Size { small, medium, large };
    Size size() const;
    String kindLine() const;             // "Yash · wet · doubled", "folder · 3 tracks", "to Main mix"
    String reading() const;              // row 3, or a MIDI track's row 2: "Input 3 · Neural Amp Modeler", "Level: Mason's Main mix (Mixes tab)"
    StringArray readings() const;        // the same, longest first, then shorter ones for a narrow header (the first is the whole sentence)
    String through() const;              // a MIDI track's row 3: what it plays through ("Mason · Superior Drummer 3")
    std::pair<Rectangle<int>, Rectangle<int>> takeButtons (const SubLane&) const;   // a take lane's play button and Use this take
    var describe() const;                // for a test copy

    ValueTree track;
    int mainHeight = 44;                 // the part beside the clips; lanes open beneath it make the header taller
    int indent = 0;                      // a track inside a folder: its name stands in, the stripe stays at the left

private:
    class Letter;
    Member* member() const;
    const TrackRow* row() const;
    int id() const                       { return (int) numberIn (track, ids::id); }
    bool isFolder() const                { return textIn (track, ids::kind) == "folder"; }
    bool isMidi() const                  { return textIn (track, ids::kind) == "midi"; }
    bool isMaster() const                { return a.project.isMaster (track); }
    bool isBus() const                   { return a.project.isBus (track) && ! isMaster(); }
    bool isBandFolder() const;
    bool hasEffects() const;             // an audio track (wet or dry): its sound can pass through plugins of its own
    bool hasLevel() const                { return ! isFolder() && ! isMidi(); }
    bool canArm() const                  { return ! isFolder() && ! a.project.isBus (track) && ! a.project.hasBacking (track); }   // (an imported song's tracks record nothing: no R, U2)
    void showMenu();
    void showEffectsMenu();
    void showBandTakeMenu();
    void showAutomationMenu();
    void rename();
    void setMix (const Identifier& property, const var& value, bool sameGesture = false);
    void toggleForAll (const Identifier& property, bool on, bool onlyThis);   // Opt-click: every track; Cmd-click S: only this one

    Arrange& a;
    HeaderList& list;
    std::unique_ptr<Letter> armButton, muteButton, soloButton, hearButton;   // (hear: Hear it, on audio tracks with an input; Design/05-studio.md T3)
    bool isAudioTrack() const;           // a track of no one that records an input of its own (Project::takesInput)
    float meterGain() const;             // what the meter shows: the input while an audio track is armed, else its playback
    IconButton openButton { "Folder", icons::chevron(), "Shows or hides the tracks inside" },
               previousTake { "Previous take", icons::chevronLeft(), "The band take before this one" },
               nextTake { "Next take", icons::chevronRight(), "The band take after this one" },
               takeChooser { "Band take", {}, "Which take of the whole band is heard. Arrows previous / next · Menu choose, rename, delete" },
               takesButton { "Take lanes", icons::layers(), "Shows them under the track so you can choose the best parts. Shift A" },
               copyButton { "Dry copy", {}, "Shows the plain recording kept under this track. Muted, so you hear the amp. Click show or hide" },
               autoButton { "Automation", icons::curve(), "Shows the volume curve under the track. A" };
    LevelFader fader;
    bool levelGesture = false;           // a gesture of the level is going on: its later changes join its undo step
    std::unique_ptr<TextEditor> nameBox;
    Rectangle<int> nameArea, kindArea, readingArea, throughArea, meterArea, lightArea;
    Rectangle<int> iconArea, chainArea, chainHit, statusArea;   // Revision S1: the player's icon, the small chain and its word
    std::unique_ptr<TextEditor> levelEditor;   // the slim level's typed value (a double-click on it)
    void typeLevel();
    bool hovered = false;                // the pointer is over it (its take lanes, automation and Dry buttons show)
    String statusWord() const;           // "Silent" when its MIDI plays through no plugin; empty when all is well
    // what separating made (Design/05-studio.md U5)
    ValueTree importInside() const;      // a folder: the import whose tracks it holds (invalid if none)
    bool isPartsFolder() const;          // "Parts of Everlong": holds its import's Original
    String partOffFor() const;           // "Off for Mason", "Off for Yash, Mike", "Off for 3 players"; empty for none
    StringArray partOffNames() const;
    void chainClicked();
    mutable String shownReading;         // the wording last drawn (a test copy)
    int takesShown = 0;                  // how many takes the take-lanes button counts
    int helpShown = 0;                   // the hover help of a part of the header (1 the clip light, 2 the reading, 3 a take's play, 4 Use this take), 0 its own
    float shownLevel = -1.0f, shownPeak = 0.0f;
    ui::PeakHold peak;
    bool clipped = false, dropping = false, lockedShown = false;
    bool resizing = false;
    int heightAtDown = 0;
};

/** The column of headers, scrolled up and down with the lanes, and the Song master's header pinned at its foot
    (05 section 4.5: always visible while the rest scrolls). */
class HeaderList final : public Component
{
public:
    explicit HeaderList (Arrange&);

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;   // the line that shows where a dragged track would land
    void resized() override               { layOut(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void rebuild();                      // the list of tracks changed
    void refresh();                      // something about them changed
    void layOut();                       // rows moved (scrolling, heights)
    void tick();
    void clearClips();                   // every clip light (Opt-click on one)

    int masterHeight() const;            // the pinned row's height (0: no Song master)
    void setChosen (int trackId);        // the track chosen last (its header is drawn selected)
    int chosen() const                   { return chosenTrack; }
    var describe() const;

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;
    std::function<void()> onShowMixer;                   // the track menu's "In the Song mixer"
    std::function<void (int trackId)> onShowEffects;     // ... "Effects"
    std::function<void (int trackId)> onShowInput;       // an audio track's chain: its INPUT block (Design/05-studio.md T4)
    std::function<void (int memberId)> onOpenOnStage;    // ... "Open on the Stage"

private:
    Arrange& a;
    OwnedArray<TrackHeader> headers;
    std::unique_ptr<TrackHeader> master;
    int chosenTrack = 0;
};
}
