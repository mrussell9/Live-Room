#pragma once

#include "MainComponent.h"

//==============================================================================
/** THE SHARED CHANNEL STRIP (Design/02-direction.md, section 6.1): one component for every channel of every
    mixer. From the top: sections of rows that open and close (input, effects, sends, output...), the lit
    letter buttons, a fader with its scale at its left beside a meter with its scale at its right (a held peak,
    and a clip light that stays on until it is clicked), the level as a number that can be typed and the peak
    as a number, and the name plate with the identity colour along its top.

    It knows nothing of the engine: whoever owns it fills in what it shows (the public values below, then
    contentChanged) and is told through the callbacks what the user did. Everything is drawn here, with plain
    rectangles, so a row of strips costs one component each.

    The gestures are the same on every strip: drag a fader (Shift for fine), double-click it for 0 dB, click
    the number to type one, scroll over the fader for half-dB steps; drag a send sideways; click the clip light
    to put it out (Option-click for every strip's).
*/
class ChannelStrip final : public Component
{
public:
    /** strip is a channel, laid out by its own width (the Mixes tab gives every strip the same width, 64 to 160 px;
        from compactWidth down the scales are ticks only, the peak read-out goes and the name is cut short with an
        ellipsis); master is a mix's own strip (one shade lighter, a wider meter); panel is the same rows laid out as
        an inspector, with no fader, the name at the top; row is the compact strip of the Stage's markers and lists:
        one 26 px line, left to right a live light, the name, a meter lying down with its clip light.
    */
    enum class Size { strip, master, panel, row };
    static constexpr int minStripWidth = 64, maxStripWidth = 160, compactWidth = 80, masterWidth = 100, panelWidth = 264, rowHeight = 26, nameLineHeight = 17;
    bool compact() const          { return size == Size::strip && getWidth() <= compactWidth; }

    /** One line of a section. */
    struct Row
    {
        enum class Kind { slot, send, text, tick, pan, meter };
        Kind kind = Kind::slot;
        String text;               // slot: what is in it; send: where it goes; text: the words; tick: its label
        String label;              // in a panel: the caption at the row's left
        Colour colour;             // slot: its light (transparent for none); send: the identity stripe; text: the words' colour (transparent for the usual)
        float value = 0.0f;        // send: dB; pan: -1 to 1; meter: 0 to 1
        bool on = false;           // tick: ticked
        bool empty = false;        // slot: nothing in it
        bool enabled = true;
        bool menu = false;         // slot: it opens a menu (drawn with a small arrow)
        bool current = false;      // panel: the row that speaks of what is being edited
        String tag;                // send: "own" (Mixer and Stage inspector) on the listener's own channels
        String helpName, help;
    };

    struct Section
    {
        String title;
        String helpName, help;     // what the help line says over its title (else only that it opens and closes)
        bool open = true, canClose = true;
        Array<Row> rows;
    };

    /** A letter button (M, S, R, I): unlit, lit in its colour, or dim when the state comes from elsewhere. */
    struct Letter
    {
        enum State { off, on, implied };
        String letter;
        Colour lit, dim;
        int state = off;
        bool enabled = true;
        String helpName, help;
    };

    ChannelStrip();

    // --- what it shows
    Size size = Size::strip;
    String name, subName;                // the plate's two lines (subName: a state, "standby", "muted for everyone", or a plain second line)
    String subLead;                      // the player's name before subName on the plate's second line, dropped first when the line is short (the group head names the player)
    String tag;                          // a small filled tag after the name ("own" on the listener's own channels, in the Mixer and the Stage inspector)
    Colour tagColour;                    // its colour (transparent: the identity colour)
    Colour identity { ui::text3 };       // the stripe along the plate (and the tag's colour)
    bool selected = false;
    bool standby = false;                // not sounding: everything but the plate is dimmed and the meter is off
    bool standbyKeepsFader = false;      // on standby the fader still sets its level (drawn dimmed): the Mixes tab, the one home of levels
    bool quiet = false;                  // muted: the name and the meter are dimmed
    Colour wash;                         // a tint behind the fader and meter (whose mix is being edited); on a master strip, over the whole strip
    std::vector<Section> sections;
    Array<Letter> letters;
    bool hasFader = true, hasMeter = true;
    bool hasPlate = true;                // a panel without its name plate (the Stage's inspector shows the names itself)
    int reservedTop = 0;                 // room kept above the buttons though it has fewer sections, so a row of strips keeps its faders in line
    String faderHelpName, faderHelp, plateHelp, meterHelp;
    int nameLines = 1;                   // how many lines the plate keeps for the channel's name (1 or 2: the Mixes tab gives every strip the same, so faders line up)
    bool subLink = false;                // the plate's second line is a link (Mixes: "muted for everyone" leads to the Stage)
    String subLinkHelpName, subLinkHelp;

    /** A row's live light: none (a microphone, always on), hollow (on standby: click to make it live) or on. */
    enum class Live { none, hollow, on };
    Live live = Live::none;
    bool liveEnabled = true;             // false: drawn disabled (while a take is recorded); a click still reaches onLive, which says why
    String liveHelpName, liveHelp;

    /** Call after changing the sections, the size or which parts it has: lays it out again and redraws. */
    void contentChanged();
    void setFader (float db);            // moves the fader, unless it is being dragged
    float fader() const                  { return faderDb; }
    void tick();                         // call regularly: follows the level, the held peak and the clip light
    void clearClip();
    bool isClipped() const               { return clipped; }
    void typeValue();                    // opens the level's number for typing
    void nudge (float db);               // moves the fader by that much, as the arrow keys do
    Rectangle<int> rowArea (int section, int row) const;   // where a row is drawn (for placing a menu)
    int sectionsHeight() const           { return sectionsEnd; }   // how much its sections take (in a panel: all it needs)
    Rectangle<int> faderBounds() const   { return faderArea; }     // where the fader runs (for a test, and for placing things beside it)
    Rectangle<int> washArea() const;     // where the wash is drawn (empty for none)

    /*  The name plate (strip and master): the identity stripe, the channel's name in plateName type on one or two
        lines, then the player's name (or "standby", "muted for everyone") with the "own" tag at its right end. A name
        is never cut short: a single word too long is drawn up to 15% narrower, and words that do not fit one line take
        two (the owner of the strips gives every strip two lines then). */
    static constexpr float nameSquash = 0.85f;
    static int plateHeightFor (int lines)  { return 3 + 4 + lines * nameLineHeight + 15 + 4; }
    static int nameRoomFor (int stripWidth, bool master = false) { return stripWidth - 1 - 2 * (master ? 5 : stripWidth <= compactWidth ? 3 : 5); }
    static StringArray nameLinesFor (const String& name, int room);   // the name as drawn: one line, two, or (cut) nothing fits
    static int linesNeeded (const String& name, int stripWidth)       { return nameLinesFor (name, nameRoomFor (stripWidth)).size() > 1 ? 2 : 1; }
    bool nameIsCut() const;              // (a test copy) whether the plate cannot show its whole name in nameLines lines

    /*  The plate's second line as drawn (Design/04 1.4): the player's name (subLead), then the state (subName), then the
        "own" tag. Nothing is cut short: the player's name goes first when the line is short, then "own" if "standby" or
        "muted for everyone" needs the room; "own" alone stands for the player on their own channels. */
    struct PlateLine { String lead, words; bool tag = false; bool cut = false; };
    PlateLine plateLine() const;
    String plateLineText() const;        // (a test copy) the line as read: "John · standby", "own", "standby own"
    Rectangle<int> plateBounds() const   { return plateArea; }

    // --- what the user did
    std::function<float()> readLevel;                                    // the level for the meter, as a gain (1 = full scale)
    std::function<void (float db)> onFader;
    std::function<void (int section, int row, bool doubleClick)> onRow;  // a slot, tick or line of text was clicked
    std::function<void (int section, int row, float value)> onRowValue;  // a send or pan was moved
    std::function<void (int section, bool everyStrip)> onSection;        // a section's title was clicked (Option: on every strip)
    std::function<void (int letter, const ModifierKeys&)> onLetter;
    std::function<void (bool doubleClick)> onSelect;                     // clicked anywhere that is not a control
    std::function<void()> onClearAllClips;
    std::function<void()> onLive;                                        // the live light was clicked
    std::function<void()> onSubLink;                                     // the plate's second line, when it is a link, was clicked

    // --- the law every fader and send bar follows: 6 dB for each twelfth of its travel, +12 dB at the top, off at the bottom
    static constexpr float lowestDb = -60.0f, highestDb = 12.0f;
    static float positionOf (float db)   { return (jlimit (lowestDb, highestDb, db) - lowestDb) / (highestDb - lowestDb); }
    static float dbAt (float position)   { return lowestDb + (highestDb - lowestDb) * jlimit (0.0f, 1.0f, position); }
    static String decibels (float db, bool unit = true);    // "-4.0 dB", and the sign for nothing at all at the bottom
    static bool parseDecibels (const String& typed, float& db);

    // --- the parts, for anything else that draws one (a grid of sends, a track header)
    static void drawLetter (Graphics&, Rectangle<int>, const Letter&, bool over);
    static void drawSlot (Graphics&, Rectangle<int>, const Row&, bool narrow, bool over);
    static void drawSend (Graphics&, Rectangle<int>, const Row&, bool narrow, bool over);
    static void drawTag (Graphics&, Rectangle<int> area, const String& tag, Colour);    // (right-aligned in the area)
    static void drawFaderCap (Graphics&, Rectangle<float> cap, bool vertical, bool active, bool enabled = true);

    void paint (Graphics&) override;
    void resized() override               { layout(); }
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;

private:
    struct Part
    {
        enum What { nothing, sectionTitle, row, letter, faderPart, meterPart, clipPart, valuePart, peakPart, platePart, livePart, linkPart };
        What what = nothing;
        int a = -1, b = -1;                // section and row, or which letter
        Rectangle<int> area;
        bool operator== (const Part& o) const   { return what == o.what && a == o.a && b == o.b; }
    };

    void layout();
    void layoutRow();
    void paintRow (Graphics&);
    Part partAt (Point<int>) const;
    void setHelpFor (const Part&);
    void setFaderFromUser (float db);
    void beginTyping (const Part& what, const String& text, std::function<void (const String&)> done);
    void endTyping (bool keep);
    bool stillThere (const Part&) const;   // whether a part held from before still exists after contentChanged
    bool faderUsable() const              { return hasFader && (! standby || standbyKeepsFader); }
    int sectionRowHeight() const          { return size == Size::panel ? 22 : ui::smallHeight; }
    Colour ground() const;

    std::vector<Part> parts;
    Rectangle<int> plateArea, levelsArea, faderArea, meterArea, clipArea, valueArea, peakArea, bodyArea, liveArea;
    Part over, pressed, typing;          // (typing: what the open number field is for)
    float faderDb = 0.0f, valueAtDown = 0.0f, travelled = 0.0f, wheel = 0.0f;
    int lastDrag = 0, sectionsEnd = 0;
    bool dragging = false, moved = false;
    float shownLevel = -1.0f, peakDb = -100.0f;
    ui::PeakHold peak;
    bool clipped = false;
    std::unique_ptr<TextEditor> editor;
    std::function<void (const String&)> typed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStrip)
};
