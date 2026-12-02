#pragma once

#include "Engine.h"
#include "SuperiorState.h"

/** The Drum Notes window: which notes play each way of hitting each drum of a member's Superior Drummer kit,
    and "learn": pick a way of hitting a drum, press Learn, hit that pad (or grab that cymbal, for a choke),
    and the note the kit sent plays it from then on. The phone's Notes page does the same (Assets/remote.html).
*/
class DrumNotesPanel final : public Component,
                             private ListBoxModel,
                             private Timer
{
public:
    DrumNotesPanel (Engine&, int memberId);
    ~DrumNotesPanel() override;

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;

    /** Developer aid: starts learning into the first pad of the given kind ("hit" or "choke"). */
    void startLearningFirst (bool choke);

private:
    class PadRow;

    // ListBoxModel: the pieces of the kit
    int getNumRows() override;
    void paintListBoxItem (int row, Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void timerCallback() override;
    void reload (bool force);                // reads the plugin's notes again, and redraws if anything changed
    void showPiece();                        // the selected piece's rows
    void startLearning (int box, const String& pad, bool choke);
    void stopLearning();
    void heard (const DrumHits::Hit&);
    void clearPad (int box, const String& pad);
    void setStatus (const String&, bool problem = false);
    String whoPlays (int note) const;        // "Snare: Center", or empty
    Member* member() const;
    static bool canChoke (const superior::Piece&);

    Engine& engine;
    const int memberId;
    superior::Kit kit;
    Array<superior::PieceMap> maps;
    Array<int> boxes;                        // the list's rows: the kit's places that have something in them
    int selectedBox = -1;
    String shown;                            // what the map looked like when last drawn

    ListBox pieces { "Pieces", this };
    Viewport rowsView;
    Component rowsHolder;
    OwnedArray<PadRow> rows;
    Label titleLabel, presetLabel, statusLabel, heardLabel, hintLabel;

    // learning: which pad, which kind of message, and how many hits Live Room had heard when Learn was pressed
    int learnBox = -1;
    String learnPad;
    bool learnChoke = false;
    int learnAfter = 0, seenUpTo = 0;
    uint32 lastRead = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumNotesPanel)
};
