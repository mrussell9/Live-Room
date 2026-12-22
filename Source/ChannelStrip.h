#pragma once

#include "MainComponent.h"
#include "StageLook.h"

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
        one 26 px line, left to right a live light, the name, a meter lying down with its clip light; folder is the
        Studio's Song mixer strip for a folder (Design/06-studio-lower.md 2.5): no sound of its own, so no fader, pan
        or sections: the arrow that opens and closes it, M and S, a thin meter (the loudest track inside, given by
        readLevel) and the plate.
    */
    enum class Size { strip, master, panel, row, folder };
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
        bool edge = false;         // send: its bar ends in a bright edge (brighter when pointed at), and while dragged the row
                                   // has the selection outline and its number in bright text (the Song mixer, 06 section 5)
        String tag;                // send: "own" (Mixer and Stage inspector) on the listener's own channels
        String helpName, help;
    };

    struct Section
    {
        enum class Role { none, source, effects, sends, output };
        Role role = Role::none;    // the card's chain (below) draws each section as its part of the chain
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
    String name, subName;                // the plate's two lines (subName: a state, "standby", or a plain second line)
    String subLead;                      // the player's name before subName on the plate's second line, dropped first when the line is short (the group head names the player)
    String tag;                          // a small filled tag after the name ("own" on the listener's own channels, in the Mixer and the Stage inspector)
    Colour tagColour;                    // its colour (transparent: the identity colour)
    Colour identity { ui::text3 };       // the stripe along the plate (and the tag's colour)
    bool selected = false;
    bool ptLook = false;                 // drawn in the player-tab Stage's look (StageLook.h): charcoal, a lit white cap, a white meter
    bool standby = false;                // not sounding: everything but the plate is dimmed and the meter is off
    bool standbyKeepsFader = false;      // on standby the fader still sets its level (drawn dimmed): the Mixes tab, the one home of levels
    bool quiet = false;                  // muted: the name and the meter are dimmed
    Colour wash;                         // a tint behind the fader and meter (whose mix is being edited); on a master strip, over the whole strip
    Colour groupGround;                  // (ptLook) the strip's ground when its group is drawn as one block (a song's Our takes and parts, Design/04 R1)
    std::vector<Section> sections;
    Array<Letter> letters;
    bool hasFader = true, hasMeter = true;
    bool hasPlate = true;                // a panel without its name plate (the Stage's inspector shows the names itself)
    int reservedTop = 0;                 // room kept above the buttons though it has fewer sections, so a row of strips keeps its faders in line
    String faderHelpName, faderHelp, plateHelp, meterHelp, meterHelpName;   // (meterHelpName: empty for "Level")
    int nameLines = 1;                   // how many lines the plate keeps for the channel's name (1 or 2: the Mixes tab gives every strip the same, so faders line up)
    bool subLink = false;                // the plate's second line is a link (unused on the Mixes tab since the state note took "muted for everyone")
    String subLinkHelpName, subLinkHelp;

    /*  THE ROWS ABOVE THE FADER (the Mixes tab, Design/04 1.4, revision of 2026-12-08). With controlRows on, a strip or
        master strip keeps, directly above its fader and from the top: a state note (30 px: two lines of words), the pan
        (32 px: its read-out, the bar, 4 px) and the button row (24 px: the letters, or a light). They never shrink or
        move away from the fader; the fader takes all the height they leave (no 500 px cap here), and shortens to 80 px at least. Every
        strip of a row keeps them, blank where it has nothing, so the faders stay in line. */
    bool controlRows = false;
    static constexpr int noteHeight = 30, panReadHeight = 14, panBarHeight = 14, panGap = 4, buttonRowHeight = 24;
    static constexpr int controlsHeight = noteHeight + panReadHeight + panBarHeight + panGap + buttonRowHeight;   // 86

    /** The state note: two lines (12 pt semibold, centred), each drawn up to 15% narrower before it would be cut; where
        the long form does not fit, the short form (never an ellipsis). A link is underlined and calls onNote. */
    struct Note
    {
        StringArray lines, shortLines;
        Colour colour;
        bool link = false;
        String helpName, help;
    };
    Note note;
    StringArray noteShown() const;       // the lines as drawn: the long form, else the short form (empty: no note)
    bool noteIsCut() const;              // (a test copy) whether even the form drawn cannot show whole
    std::function<void()> onNote;        // the note, when it is a link, was clicked

    /** The pan: a read-out ("Centre", "L30", "R100"; "off") over the Studio's pan bar. Drag (Shift: a quarter as fast,
        resting on Centre within L6 and R6), double-click or Option-click for Centre, scroll 2 per notch, click the
        read-out to type. Off (the mix plays from one output): the bar disabled, the read-out "off", the value kept.
        In the help texts "{pan}" stands for the value as read. */
    bool hasPan = false;
    float pan = 0.0f;                    // -1 left .. 0 centre .. +1 right
    bool panOff = false;
    bool panCaption = false;             // the first strip of the row: "Pan" at the left of its read-out line
    String panHelpName, panHelp, panReadHelp, panOffHelpName, panOffHelp;
    std::function<void (float pan)> onPan;
    static String panText (float pan);   // "Centre", "L30", "R100"
    static bool parsePan (const String& typed, float& pan);   // C, Centre, 0; L30, L 30, R30; -100..100; L or R alone
    void setPan (float);                 // shows a value, unless the bar is being dragged
    void nudgePan (float amount);        // moves it by that much (Option-Left / Right), as a drag would
    void typePan();                      // opens the read-out for typing (Option-Return)
    String panShown() const;             // the read-out as drawn ("off" when off)
    bool panIsCut() const;               // (a test copy) whether the read-out (and the caption) cannot show whole

    /** A light in the button row (the pinned Mix strip's Lim): the shell's Output master light, the same drawing. Not a button. */
    String light;
    bool lightLit = false;
    bool lightFilled = false;            // lit and filled (the words show too); lit alone: an orange outline
    String lightHelpName, lightHelp;

    /** The meter of a player's mix is before the fader (Design/04 1.4.5): a 1 px line crosses it at the fader cap's
        height, and it is drawn at 45% while the fader is at the bottom. meterDim: drawn at 45% anyway (muted in this mix). */
    bool meterFaderLine = false;
    bool meterDim = false;
    bool meterDimmed() const              { return meterDim || (quiet && ! standby) || (meterFaderLine && hasFader && faderDb <= lowestDb + 0.01f); }
    float meterNow() const                { return readLevel != nullptr ? readLevel() : 0.0f; }

    /** What the help line says over a part, as name and text (for the test hooks: note, pan, panread, letter, light, meter). */
    std::pair<String, String> helpOf (const String& part) const;
    Rectangle<int> noteBounds() const     { return noteArea; }
    Rectangle<int> panBarBounds() const   { return panBarArea; }
    Rectangle<int> panReadBounds() const  { return panReadArea; }
    Rectangle<int> letterBounds (int letter) const;
    Rectangle<int> lightBounds() const    { return lightArea; }
    bool isTyping() const                 { return editor != nullptr; }
    String typingText() const             { return editor != nullptr ? editor->getText() : String(); }
    void setTypingText (const String& t)  { if (editor != nullptr) editor->setText (t, false); }
    std::function<void (const String&)> onMessage;   // something for the help line that is not under the pointer ("Type C, L 30 or R 30.")

    /** A row's live light: none (a microphone, always on), hollow (on standby: click to make it live) or on. */
    enum class Live { none, hollow, on };
    Live live = Live::none;
    bool liveEnabled = true;             // false: drawn disabled (while a take is recorded); a click still reaches onLive, which says why
    String liveHelpName, liveHelp;

    /*  THE SONG MIXER'S FORMS (Design/06-studio-lower.md 2.2 to 2.5, revisions 2b to 2d). Each is off by default, so a
        strip that does not ask for it (every strip of the Mixes tab and the Stage) is laid out and drawn as before. */
    bool signedScale = false;            // the fader's scale with its signs: "+12 +6 0 -6 -12 -24 ... -inf" (the meter's stays unsigned)
    bool readoutCaptions = false;        // a dim "dB" over the level and "peak" over the peak; the level without its unit, so "-12.0" fits
    static constexpr int readoutCaptionHeight = 12;
    bool noteRow = true;                 // with controlRows: false leaves out the state note's 30 px (the Song mixer has no state note)
    int controlsHeightNow() const        { return (noteRow ? noteHeight : 0) + panReadHeight + panBarHeight + panGap + buttonRowHeight; }

    /** A doubled recording's pan, or a doubled channel's (glossary "doubled (pan)"): it plays on both sides, so the read-out
        says "doubled" and the bar is drawn disabled at the stored value, which is kept. A drag, a click, the wheel or typing
        changes nothing: the read-out flashes and onMessage says why (panDoubledHelp). */
    bool panDoubled = false;
    String panDoubledHelpName, panDoubledHelp;
    static constexpr const char* panDoubledText = "doubled";

    /** The folder strip's arrow (Size::folder): open shows the tracks inside after it. Option-click: every folder. */
    bool folderOpen = true;
    String folderHelpName, folderHelp;
    std::function<void (bool everyFolder)> onFolder;
    Rectangle<int> folderArrowBounds() const   { return arrowArea; }

    /** A track inside an open folder: a 2 px line in this colour under its plate, so the group reads as one block (06 2.2). */
    Colour groupLine;

    /** A thin meter (Design/02-direction.md section 4: the same law and colours as every meter, no numbers): two bars of
        `bar` px with 1 px between them, the held peak, and the clip light at its top (vertical) or right end, red once
        latched. For the folder strip and the Studio's track headers. One level for both bars where only one is known. */
    static void drawThinMeter (Graphics&, Rectangle<float> area, float left, float right, float peak, bool clipped, bool vertical, float bar = 3.0f);

    /*  THE CARD (the Song mixer, Design/05-studio.md Revision S1). A strip or master strip drawn as a card: the identity
        colour along its top, the icon, NAME and player; then the chain in one row, left to right, from its sections (by
        their role): the source's title as a word, each effect a block with its light (a click: what its row does), "+" for
        another, each send a knob (dragged as its row), the output an icon (a menu where its row is one); then the fader
        with its scale and the meter at the left, and at the right the pan knob with its read-out, the letters (M as a
        speaker) and the level, typed as ever. Gestures and callbacks are the strip's own. A folder strip is never a card. */
    bool card = false;
    std::optional<pt::Icon> icon;        // the card's icon (an instrument, a bus, the Song master)
    pt::Icon outputIcon = pt::Icon::mix; // the chain's last part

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
    static String scaleText (int db, bool withSign);         // a fader scale's number: "12" or "+12", "6" or "-6", the sign for nothing at -60
    static bool parseDecibels (const String& typed, float& db);

    // --- the parts, for anything else that draws one (a grid of sends, a track header)
    static void drawLetter (Graphics&, Rectangle<int>, const Letter&, bool over);
    static void drawSlot (Graphics&, Rectangle<int>, const Row&, bool narrow, bool over);
    static void drawSend (Graphics&, Rectangle<int>, const Row&, bool narrow, bool over, bool dragging = false);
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
        enum What { nothing, sectionTitle, row, letter, faderPart, meterPart, clipPart, valuePart, peakPart, platePart, livePart, linkPart,
                    notePart, panPart, panReadPart, panCaptionPart, lightPart, folderPart };
        What what = nothing;
        int a = -1, b = -1;                // section and row, or which letter
        Rectangle<int> area;
        bool operator== (const Part& o) const   { return what == o.what && a == o.a && b == o.b; }
    };

    void layout();
    void layoutRow();
    void layoutCard();
    void paintCard (Graphics&);
    Rectangle<int> chainArea, sourceWordArea;
    void paintRow (Graphics&);
    void paintNote (Graphics&);
    void paintControlRows (Graphics&);
    Part partAt (Point<int>) const;
    void setHelpFor (const Part&);
    std::pair<String, String> helpFor (const Part&) const;
    void setPanFromUser (float);
    String withPan (const String& text) const   { return text.replace ("{pan}", panText (pan)); }
    void beginTyping (const Part& what, const String& text, std::function<void (const String&)> done, std::function<bool (const String&)> valid, const String& invalidMessage);
    void setFaderFromUser (float db);
    void beginTyping (const Part& what, const String& text, std::function<void (const String&)> done);
    void endTyping (bool keep);
    bool stillThere (const Part&) const;   // whether a part held from before still exists after contentChanged
    bool faderUsable() const              { return hasFader && size != Size::folder && (! standby || standbyKeepsFader); }
    bool panLocked() const                { return panOff || panDoubled; }   // the bar takes no change: off (one output) or doubled
    String panLockedHelp() const          { return withPan (panOff ? panOffHelp : panDoubledHelp); }   // (one output wins, as the read-out)
    void saidPanLocked();                 // a change was tried on a locked pan: onMessage says why, and a doubled read-out flashes
    double panFlashUntil = 0.0;
    int sectionRowHeight() const          { return size == Size::panel ? 22 : ui::smallHeight; }
    Colour ground() const;

    std::vector<Part> parts;
    Rectangle<int> plateArea, levelsArea, faderArea, meterArea, clipArea, valueArea, peakArea, bodyArea, liveArea;
    Rectangle<int> noteArea, panReadArea, panBarArea, buttonArea, lightArea, captionArea, arrowArea;
    bool panDragging = false;
    float panAtDown = 0.0f, panWheel = 0.0f;
    std::function<bool (const String&)> typedValid;
    String typedInvalid;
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

//==============================================================================
/** THE LEVEL ON A STUDIO TRACK HEADER (Design/05-studio.md 4.1 and 4.2): a horizontal fader with the level as a number
    beside it, the same value as the track's Song mixer strip. The law, the cap and the gestures are the channel strip's:
    drag (from where it is: no jump to the pointer), Shift-drag fine (a tenth), double-click for 0 dB, the wheel for half-dB
    steps over the fader itself (a tenth with Shift), a click on the number to type one (Return accepts, Escape cancels).
    A level above the fader's top (+12 dB, a migrated song can hold up to +24) puts the cap at the top and the true number
    in the field.

    Automated (05 section 7): the cap is drawn in the track's own colour, not amber, and the field carries a small "A", so
    a drag reads as an offset. Disabled (setEnabled): drawn dim, takes nothing.

    It knows nothing of the song: its owner calls setValue and is told through onChange; onGestureStart and onGestureEnd
    frame one drag, one double-click, one run of the wheel or one typed value, so the owner can make each one undo step.
*/
class LevelFader final : public Component, private Timer
{
public:
    LevelFader();

    void setValue (float db);              // shows a value, unless it is being dragged or typed
    float value() const                    { return db; }

    bool automated = false;
    Colour identity { ui::text3 };         // the track's colour: the cap's while automated
    bool showValue = true;                 // false: the fader alone (a header column narrower than 232 px); call resized() after
    bool slim = false;                     // a thin line with a small cap (the Studio's track headers, Revision S1): no value
    std::function<void()> onTypeWanted;    // slim: a double-click asks for a level to be typed (its owner shows the field); Alt-click: 0 dB
    void typed (float db);                 // a level typed elsewhere, as one gesture
    String helpName, help;                 // what the help line says over the fader ("Vocals · Yash level", "How loud ...")

    std::function<void (float db)> onChange;
    std::function<void()> onGestureStart, onGestureEnd;
    std::function<void (const String&)> onMessage;

    static constexpr int valueWidth = 44, gap = 6, capWidth = 9;
    Rectangle<int> faderBounds() const     { return faderArea; }
    Rectangle<int> valueBounds() const     { return valueArea; }
    String valueText() const;              // the number as drawn ("-5.0", "+15.0", "-inf" as the infinity sign)

    void typeValue();
    bool isTyping() const                  { return editor != nullptr; }
    void setTypingText (const String& t)   { if (editor != nullptr) editor->setText (t, false); }
    void endTyping (bool keep);
    void nudge (float dbBy);               // as one wheel step would

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void enablementChanged() override      { repaint(); }

private:
    enum class Part { none, fader, value };
    Part partAt (Point<int>) const;
    void setFromUser (float);
    void setHelp();
    void timerCallback() override;        // a run of the wheel ends 400 ms after its last step: one gesture

    Rectangle<int> faderArea, valueArea;
    float db = 0.0f, atDown = 0.0f, travelled = 0.0f, wheel = 0.0f;
    int lastDrag = 0;
    Part over = Part::none, pressed = Part::none;
    bool dragging = false, wheeling = false;
    std::unique_ptr<TextEditor> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelFader)
};
