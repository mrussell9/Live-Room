#pragma once

#include "Arrange.h"

/** The piano roll: one MIDI clip's notes, opened in a pane under the arrange view.

    WHY A PANE BELOW, NOT A WINDOW OR A WHOLE SCREEN. It shares the arrange view's time axis: the same zoom
    and scroll, the same ruler, grid and playhead, its notes directly under the clip they belong to. So what is
    being edited is always seen against the rest of the song, and there is one way to move through time, not two.

    DOWN THE LEFT, as wide as the track headers so the two line up: a keyboard, or for a drum kit one row for
    each drum that the kit has or the clip uses, by name ("Snare", "Hi-hat  open"). The names come from the
    kit in the drummer's plugin when it can be read, and from the General MIDI drum list when it can't.

    UNDER THE NOTES: how hard each was hit (drag a stem; with several selected they move together), then a
    thin lane each for cymbal chokes and for every controller the clip holds (the hi-hat pedal is CC 4).

    Every edit goes through the Project's functions, one undo step for each gesture.
*/
namespace studio
{
class PianoRoll final : public Component
{
public:
    explicit PianoRoll (Arrange&);

    void open (int clipId);              // shows that clip (0 or a clip that isn't MIDI: shows nothing)
    void refresh();                      // the project changed
    int shownClip() const                { return clipId; }
    void setPlayhead (int64 position);

    /** After the view scrolled or zoomed sideways: only the part that runs along the timeline is painted again.
        (The names down the left have not changed, and painting them would join up with the lanes above into one
        large area that takes in the track headers too: see StudioView.h on how the system merges what is painted.)
    */
    void repaintTimeArea()               { repaint (look::headerWidth, stripHeight, getWidth() - look::headerWidth, getHeight() - stripHeight); }

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMagnify (const MouseEvent&, float) override;
    bool keyPressed (const KeyPress&) override;   // called by the Studio while this pane is the one being worked in

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;   // sideways and zooming belong to the arrange view
    std::function<void (const MouseEvent&, float)> onMagnify;
    std::function<void()> onClose, onActive;

    // the edits, also reached from the keyboard
    void deleteSelected();
    void duplicateSelected();
    void selectAll();
    void nudge (int steps, int rows);
    void quantise();
    double strength = 1.0;               // how far quantise moves a note towards the grid: 1 is all the way

    struct PaintStats { int paints = 0; double totalMs = 0.0, slowestMs = 0.0; };
    PaintStats stats;                    // how long drawing takes, for the developer's read-out

    /** For the developer's test driver: where everything is. */
    var describe();

    static constexpr int stripHeight = 26, rowHeight = 14, velocityHeight = 62, eventHeight = 20;

private:
    struct Note { ValueTree node; int64 t = 0, length = 0; int note = 60, velocity = 100, channel = 1; bool selected = false, wasSelected = false; };
    struct Event { ValueTree node; int64 t = 0; int lane = 0, value = 0, d1 = 0; };
    struct EventLane { String name; bool choke = false; int number = 0; };
    enum class Drag { none, pending, move, resize, band, velocity, event, drawing };

    Rectangle<int> gridArea() const;
    Rectangle<int> velocityArea() const;
    Rectangle<int> eventArea (int lane) const;
    int64 origin() const;                // where the clip's own time zero sits on the timeline
    double xOf (int64 t) const           { return (double) gridArea().getX() + a.xOf (origin() + t); }
    int64 tAt (float x) const            { return a.sampleAt ((double) x - gridArea().getX()) - origin(); }
    int rowOf (int note) const;          // -1 if the note has no row
    int noteOfRow (int row) const;
    int yOfRow (int row) const           { return gridArea().getY() + row * rowHeight - scrollY; }
    Rectangle<float> rectOf (const Note&) const;
    int noteAt (Point<int>, bool* onEdge = nullptr) const;   // index into notes, or -1
    int64 gridStep() const;
    void select (const Array<ValueTree>&);
    void syncSelection();                // marks each note selected or not, after the selection changed
    std::pair<size_t, size_t> visibleNotes() const;   // the run of notes that are in view
    Note preview (const Note&) const;
    void readNames();
    void audition (int note, int velocity);
    void setScroll (int y);
    void showStrengthMenu();

    Arrange& a;
    int clipId = 0;
    ValueTree clip, track;
    bool drums = false;
    std::vector<Note> notes;
    std::vector<Event> events;
    std::vector<EventLane> eventLanes;
    std::vector<int> rows;               // the note each row stands for, top to bottom
    std::map<int, String> names;         // drum names by note
    String namesFrom;                    // where they came from, for the strip
    Array<ValueTree> selected;
    bool selectionDirty = false;
    int64 longest = 0;                   // the longest note, for finding what is in view
    ValueTree selectedEvent;
    int scrollY = 0;
    bool scrolledToNotes = false;

    Drag drag = Drag::none;
    Point<int> downAt;
    Note grabbed;
    int64 dragT = 0;                     // move: how far in time. resize: how much longer
    int dragRows = 0, dragVelocity = 0;
    bool dragCopy = false, removeOnUp = false, shiftAtDown = false;
    Rectangle<int> band;
    int64 eventT = 0;

    IconButton quantiseButton { "Quantise", {}, "Move the selected notes (or all of them) onto the grid (Q)" },
               strengthButton { "Strength", {}, "How far Quantise moves a note towards the grid" },
               closeButton { "Close", icons::minus(), "Close the piano roll (Escape)" },
               foldButton { "Fold", {}, "Show a row for every drum in the kit, or only for the drums this clip plays" };
    bool fold = true;                    // a kit shows only the drums the clip plays
    struct Line;                         // the playhead: a sliver of a component, moved without repainting the notes
    std::unique_ptr<Component> line;
};
}
