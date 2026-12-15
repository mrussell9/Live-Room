#pragma once

#include "Engine.h"
#include "Remote.h"
#include "PlayerNeeds.h"

namespace ui
{
/*  THE DESIGN TOKENS (Design/02-direction.md, section 3; the same names as Design/mockups/tokens.css).
    Everything on screen takes its colours, sizes and type from here. Surfaces are neutral greys with no tint;
    colour is kept for meaning: red is record, armed or clipping, yellow is solo, blue is mute, green is
    signal or running, orange is a warning. Player and instrument colours (Studio/Project.cpp) are identity,
    and appear only as stripes and clip fills.
*/
// surfaces
const Colour bg0 { 0xff121212 };   // wells: meter and fader slots, fields, timeline lanes
const Colour bg1 { 0xff1a1a1a };   // content background
const Colour bg2 { 0xff222222 };   // panels, strips, track headers
const Colour bg3 { 0xff2a2a2a };   // bars, panel headers, name plates, menus
const Colour bg4 { 0xff353535 };   // resting controls
const Colour bg5 { 0xff424242 };   // hover, pressed, selected strip plate
// lines
const Colour lineDark { 0xff0c0c0c };   // 1 px between panels and strips
const Colour lineSoft { 0xff303030 };   // 1 px inside a panel
const Colour lineCtl  { 0xff171717 };   // the outline of a control
const Colour tick     { 0xff5a5a5a };   // scale ticks, bar lines
// text
const Colour text1     { 0xffe8e8e8 };  // names, values
const Colour text2     { 0xffb4b4b4 };  // labels, unlit letters
const Colour text3     { 0xff8c8c8c };  // units, scale numbers, secondary lines
const Colour textOff   { 0xff5c5c5c };  // disabled
const Colour textOnLit { 0xff141414 };  // on any lit (filled) button
// the neutral "lit": a switch that is on and has no meaning colour, the current tab's line, a dialog's main button
const Colour lit      { 0xffd2d2d2 };
const Colour litHover { 0xffe4e4e4 };
// state colours, the same everywhere: lit, and dim (implied or half-lit)
const Colour rec  { 0xffe5352b }, recDim  { 0xff5e211d };   // record, armed, clip
const Colour solo { 0xfff0c52e }, soloDim { 0xff5f4f17 };
const Colour mute { 0xff3f7fe8 }, muteDim { 0xff1e3a66 };
const Colour mon  { 0xff3fbf5f }, monDim  { 0xff1f4a2b };   // input monitoring, playing, signal present
const Colour ok   { 0xff3fbf5f }, warn { 0xffe8862e }, bad { 0xffe5352b };   // a judged status
const Colour dangerText { 0xfff08a82 };                     // the words on a button that removes something
// meters
const Colour meterLo { 0xff36b556 }, meterMid { 0xffe2cf38 }, meterHi { 0xffe8572e }, meterPeak { 0xfff2f2f2 };
// selection and focus: an outline, a translucent band or a row highlight, never a filled button
const Colour sel { 0xff62c8e8 }, selFill { 0x2962c8e8 }, selRow { 0xff2f3b40 };

// The names the code used before the redesign, kept so each still means one token.
const Colour background = bg1;
const Colour panel      = bg2;
const Colour card       = bg2;
const Colour control    = bg4;
const Colour well       = bg0;
const Colour line       = lineSoft;
const Colour text       = text1;
const Colour dimText    = text3;
const Colour red        = rec;
const Colour green      = mon;

enum class Weight { regular, medium, bold };

/** The one typeface used everywhere, in point sizes. THE FONT IS CHOSEN HERE AND NOWHERE ELSE: the design asks
    for Inter, which is not installed, so this is the Mac's own interface font; swap the name to change it.
    Its digits are not all one width, so numbers that change in place use `numbers` below.
*/
/*  THE TYPE STEP. Every size written in the code (the tokens below, and the few sizes passed to font() and numbers()
    directly) is the 2026-12-07 scale; this many points are added to each of them here, so the whole app's type
    moves together. Owner's review, 2026-12-08: "most fonts everywhere could be slightly bigger", so 1 point.
*/
constexpr float typeStep = 1.0f;

inline Font font (float points, Weight weight = Weight::regular)
{
   #if JUCE_WINDOWS
    // Windows: Segoe UI, the system's own interface font (owner, 2026-12-15). It has no Medium face (Regular,
    // Semibold, Bold), so medium is its Semibold and bold its Bold.
    static const char* const styles[] { "Regular", "Semibold", "Bold" };
    return Font (FontOptions().withName ("Segoe UI").withStyle (styles[(int) weight]).withPointHeight (points + typeStep));
   #else
    static const char* const styles[] { "Regular", "Medium", "Semibold" };
    return Font (FontOptions().withName (".AppleSystemUIFont").withStyle (styles[(int) weight]).withPointHeight (points + typeStep));
   #endif
}

/** For read-outs whose digits must not jiggle as they change (levels, times, tempo): fixed-width digits. */
inline Font numbers (float points, Weight weight = Weight::regular)
{
   #if JUCE_WINDOWS
    // (Segoe UI's digits are all one width already)
    static const char* const styles[] { "Regular", "Semibold", "Bold" };
    return Font (FontOptions().withName ("Segoe UI").withStyle (styles[(int) weight]).withPointHeight (points + typeStep));
   #else
    static const char* const styles[] { "Regular", "Medium", "Bold" };
    return Font (FontOptions().withName ("Helvetica Neue").withStyle (styles[(int) weight]).withPointHeight (points + typeStep));
   #endif
}

/*  The type scale (with the step: 12 to 14 points; sentence case everywhere, no letter-spaced capitals). A title
    names a window or panel, a heading names a thing (a player, a track, a strip), strong text is for buttons and
    values, body for fields, menus and sentences, small for secondary lines, a caption labels a column or a group of
    controls, and scale is only for the numbers beside meters and faders (half a step only: they stand in narrow
    gutters). plateName is a Mixes strip's channel name, a step above the rest so a fader says what it is at a glance.
*/
inline Font title()     { return font (13.0f, Weight::bold); }       // 14
inline Font heading()   { return font (13.0f, Weight::bold); }       // 14
inline Font strong()    { return font (11.0f, Weight::medium); }     // 12
inline Font body()      { return font (12.0f); }                     // 13
inline Font small()     { return font (11.0f); }                     // 12
inline Font caption()   { return font (11.0f); }                     // 12
inline Font scale()     { return numbers (10.0f - typeStep * 0.5f); }   // 10.5
inline Font plateName() { return font (13.0f, Weight::bold); }       // 14

constexpr float corner = 2.0f;        // corner radius of every control (menus and windows: 3; panels: none)
constexpr float cornerLarge = 3.0f;
constexpr int controlHeight = 22;     // height of every button, menu and field
constexpr int smallHeight = 18;       // letter buttons, slots, small fields
constexpr int largeHeight = 26;       // transport buttons, Record take
constexpr int shellHeight = 36, toolbarHeight = 32, helpHeight = 22;   // the bars of the window
constexpr int gap = 6;                // the spacing unit between neighbouring controls

/*  A control can ask the look-and-feel (BandLook, in Main.cpp) to draw it differently from the default:
    buttons: "primary" (a dialog's main button), "ghost", "danger", "flat", "tab", "nav", "previous", "next",
             "transport", "play", "record", "gear";
    tick boxes: "pill" (a neutral lit switch), "mute" (blue), "solo" (yellow), "arm" (red), "live" (green).
*/
inline const Identifier styleId { "style" };
inline void setStyle (Component& c, const char* style)   { c.getProperties().set (styleId, style); }
inline String styleOf (const Component& c)               { return c.getProperties()[styleId].toString(); }

/*  The hover-help line along the bottom of the window shows a name and a sentence for what is under the
    pointer. A control's tooltip is its sentence; setHelp gives it a name too (and a fuller sentence, if wanted).
*/
inline const Identifier helpNameId { "helpName" }, helpTextId { "help" };
inline void setHelp (Component& c, const String& name, const String& text = {})
{
    c.getProperties().set (helpNameId, name);

    if (text.isNotEmpty())
        c.getProperties().set (helpTextId, text);
}

/** How far along a meter a level reaches: linear in dB from -60 (nothing) to 0 (full), as every meter is drawn. */
inline float meterPosition (float gain)   { return jlimit (0.0f, 1.0f, 1.0f + Decibels::gainToDecibels (gain, -100.0f) / 60.0f); }

/** The shared level meter: a dark slot filled green up to -12 dB, yellow to -3 and red above, with a thin
    line at `peak` (the held peak, 0..1 like `level`; negative for none). Plain rectangles only, since many
    of these repaint thirty times a second.
*/
inline void drawMeter (Graphics& g, Rectangle<float> bar, float level, bool vertical, float peak = -1.0f)
{
    g.setColour (bg0);
    g.fillRect (bar);

    const auto zone = [&] (float from, float to, Colour colour)
    {
        to = jmin (to, level);

        if (to <= from)
            return;

        g.setColour (colour);
        g.fillRect (vertical ? bar.withTop (bar.getBottom() - bar.getHeight() * to).withBottom (bar.getBottom() - bar.getHeight() * from)
                             : bar.withLeft (bar.getX() + bar.getWidth() * from).withRight (bar.getX() + bar.getWidth() * to));
    };

    zone (0.0f, 0.8f, meterLo);
    zone (0.8f, 0.95f, meterMid);
    zone (0.95f, 1.0f, meterHi);

    if (peak > 0.005f)
    {
        g.setColour (meterPeak);
        g.fillRect (vertical ? Rectangle<float> (bar.getX(), bar.getBottom() - bar.getHeight() * peak, bar.getWidth(), 1.0f)
                             : Rectangle<float> (bar.getX() + bar.getWidth() * peak - 1.0f, bar.getY(), 1.0f, bar.getHeight()));
    }
}

/** The limiter light, "Lim" (the shell's Output and the Mixes tab's pinned Mix strip draw it alike): off, dark; lit
    while the limiter holds the output down at all, an orange outline with orange letters; filled orange only while it
    is too loud (3 dB or more, held 3 s: Member::tooLoudDb, tooLoudHoldMs), which is when the Mixes tab also says
    "Too loud: lower Mix level" (the advocate's pass of 2026-12-08: a filled light with no words alarmed). */
enum class LimState { off, outline, filled };

inline void drawLimLight (Graphics& g, Rectangle<int> area, LimState state, const String& text = "Lim")
{
    const auto box = area.toFloat().reduced (0.5f);
    g.setColour (state == LimState::filled ? warn : bg0);
    g.fillRoundedRectangle (box, corner);
    g.setColour (state == LimState::off ? lineSoft : warn);
    g.drawRoundedRectangle (box, corner, 1.0f);
    g.setColour (state == LimState::filled ? textOnLit : state == LimState::outline ? warn : textOff);
    g.setFont (font (10.0f, Weight::bold));
    g.drawText (text, area, Justification::centred, false);
}

/** The dB scale beside a meter (0, 6, 12, 18, 24, 36, 48, 60, without signs, as on a console): ticks and
    numbers along `area`, which runs the meter's length beside it. For a vertical meter the ticks touch the
    edge nearest the meter (`ticksAtLeft`); for a horizontal one the scale sits underneath.
*/
inline void drawMeterScale (Graphics& g, Rectangle<float> area, bool vertical, bool ticksAtLeft = true, bool numbers = true)
{
    g.setFont (scale());

    for (const auto db : { 0, 6, 12, 18, 24, 36, 48, 60 })
    {
        const auto at = 1.0f - (float) db / 60.0f;
        g.setColour (tick);

        if (vertical)
        {
            const auto y = area.getBottom() - area.getHeight() * at;
            g.fillRect (ticksAtLeft ? area.getX() : area.getRight() - 3.0f, y - 0.5f, 3.0f, 1.0f);

            // a number that would stand closer than 12 px to a more wanted one is left out (0, then the lower ones, then
            // 12, 18 and 6), so a short meter's top does not read as one smudge; its tick stays
            const auto crowded = [&]
            {
                const auto yOf = [&] (int other) { return area.getBottom() - area.getHeight() * (1.0f - (float) other / 60.0f); };

                for (const auto before : { 0, 60, 48, 36, 24, 12, 18, 6 })
                {
                    if (before == db)
                        return false;

                    if (std::abs (yOf (before) - y) < 12.0f)
                        return true;
                }

                return false;
            };

            if (numbers && ! crowded())
            {
                g.setColour (text3);
                g.drawText (String (db), ticksAtLeft ? Rectangle<float> (area.getX() + 5.0f, y - 6.0f, area.getWidth() - 5.0f, 12.0f)
                                                     : Rectangle<float> (area.getX(), y - 6.0f, area.getWidth() - 5.0f, 12.0f),
                            ticksAtLeft ? Justification::centredLeft : Justification::centredRight, false);
            }
        }
        else if (db != 18 && (db != 6 || area.getWidth() > 110.0f))
        {
            const auto x = area.getX() + area.getWidth() * at;
            g.fillRect (x - 0.5f, area.getY(), 1.0f, 2.0f);

            if (numbers)
            {
                g.setColour (text3);
                g.drawText (String (db), Rectangle<float> (x - 10.0f, area.getY() + 2.0f, 20.0f, area.getHeight() - 2.0f), Justification::centred, false);
            }
        }
    }
}

/** A held peak for a meter: rises at once, stays for three seconds, then falls away. */
struct PeakHold
{
    float update (float position)
    {
        const auto now = Time::getMillisecondCounter();

        if (position >= held)                { held = position; since = now; }
        else if (now - since > 3000)         held = jmax (position, held - 0.02f);

        return held;
    }

    float held = 0.0f;
    uint32 since = 0;
};
}

class RoomComponent;
void showCredits();                  // Live Room > Credits... (Credits.cpp; Design/03-stage.md P10)
String creditsText();                // its words, as plain text (a test copy)
namespace stage::proof { class Art; }
namespace stage { class Art; struct Piece; }
class RecordBandControl;
class MixerPanel;
class StagePanel;
namespace studio { class StudioView; }

//==============================================================================
/** One band member standing in the room: draggable, selectable, double-click to open the plugin. */
class MemberComponent final : public Component
{
public:
    MemberComponent (RoomComponent&, int memberId);

    void paint (Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;

    const int memberId;
    Rectangle<float> spriteArea;                       // set by the room when it lays members out
    float floorY = 0.0f;                               // where it stands, for drawing front-most things on top

private:
    RoomComponent& room;
    Point<float> posAtDragStart;
    int stationId = 0;                                 // the member this belongs to (itself, or its owner)
    bool dragged = false;
};

//==============================================================================
class RoomComponent final : public Component,
                            private Timer
{
public:
    explicit RoomComponent (Engine&);
    ~RoomComponent() override;

    void paint (Graphics&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void paintOverChildren (Graphics& g) override   { if (paintAbove != nullptr) paintAbove (g); }
    void resized() override           { layoutMembers(); }
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;

    void sync();                      // match the member components to the engine's band
    void layoutMembers();
    void select (int memberId);
    void pick (int memberId);         // something of a member's was clicked: an instrument, its amp, its mat (0: bare floor)
    Rectangle<float> matOf (int ownerId) const;     // the patch of floor a player's gear stands on (empty if none)
    Rectangle<float> imageArea() const;             // where the room picture is drawn
    Point<float> constrain (Point<float> pos) const;
    /** The Stage's marker lane starts at this y (the room's own): gear is drawn no lower than 12 px above it. The
        stored positions are not changed. -1: no lane. True if it changed (the band was laid out again). */
    bool setFloorLimit (float y);
    void setHover (int ownerId)       { if (hoverId != ownerId || (art != nullptr && hoverOwner != ownerId)) { hoverId = ownerId; hoverOwner = art != nullptr ? ownerId : hoverOwner; repaint(); } }   // a player's entry is pointed at: their gear is outlined
    Point<float> standPoint (int ownerId) const;    // where a player stands across the picture (their tag; the old room: their mat), for the strip's order

    Engine& engine;
    int selectedId = 0, hoverId = 0;
    std::function<void()> onSelectionChanged, onLayout;
    std::function<void (int memberId)> onPick;         // (without it, a click selects the player)
    std::function<void (int memberId, Component* target)> onActivate, onContextMenu;
    std::function<void (Graphics&)> paintAbove;        // drawn over the gear, under whatever sits over the room (the Stage's leaders, under its markers)

    /*  THE PHOTOREAL ROOM (Design/03-stage.md revision P; StageArt.h; drawn by StageRoom.cpp). In a test copy with
        LIVEROOM_STAGE_ART set, the room is the rendered plate with the band's gear composited in place: no member
        components, no mats, no backline. Players stand at places; their gear is outlined from its own shape; name tags
        mark who stands where; a free place is offered under the pointer; a player is moved by dragging to a place. */
    bool photoreal() const            { return art != nullptr; }
    std::function<void (const String& place)> onOffer;                 // a free place clicked: Add player, for that place
    std::function<void (int ownerId, const String& place)> onMoveTo;   // a drop on a place that takes them (a move or a swap)
    std::function<void (int ownerId)> onPoint;                         // the pointer is over a player's gear or tag (0: nobody): the strip lights their entry
    std::function<Colour (int ownerId)> identityOf, warningOf;         // a tag's stripe, and its dot (transparent: none)
    std::function<bool()> canAdd;                                      // false while a take is recorded: free places offer nothing
    std::function<String (int ownerId)> warningTextOf;                 // their warning lines, for VoiceOver ("No input chosen")
    std::function<void (int ownerId, Rectangle<int> screenArea)> onMove;   // VoiceOver's Move on a place: Stands at, there
    /** P11: Tab and Shift Tab step through the places in strip order (free ones too), Return or Space acts on the focused
        one; VoiceOver sees a group "Room" with one element per place. */
    bool keyPressed (const KeyPress&) override;
    void focusLost (FocusChangeType) override;
    void focusGained (FocusChangeType) override;
    std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override;
    StringArray placesInOrder() const;                                 // every place, in strip order (across the picture, nearer first)
    String placeDescription (const String& place) const;               // VoiceOver's words for a place
    void activatePlace (const String& place);                          // Return, Space, or VoiceOver's press: select, or Add player
    String focusedPlace;                                               // the place Tab is on (empty: none)
    Point<float> lastPointer { -1.0f, -1.0f };
    std::function<String (int ownerId, const String& place)> refusalOf;   // why a player cannot be dropped at a place ("Mason plays drums.")
    int selectedMemberId = 0;                                          // the selected instrument (selectedId is its player)
    /** The Add player sheet: every free place it could seat its player at lit, `chosen` with the 2 pt edge and an offer
        reading `label` (empty places: nothing lit). */
    void lightPlaces (const StringArray& places, const String& chosen, const String& label);
    /** Stands at's highlighted row: that place lit as a drop target, the player there outlined; and the player's own
        place with its dashed edge while the menu is open (empty: nothing). */
    void lightMenuPlace (int ownerId, const String& place);
    void flashTag (int ownerId);                                       // a player who just took a place: their tag lit for about 1 s
    /** A player's screen covers the room from lookAway to lookAgain: what of the players' gear is new or other since then
        gets a 2 pt outline once, fading over 1.5 s, as soon as the room shows it (T4). */
    void lookAway();
    void lookAgain();
    bool dragging() const             { return dragOwner != 0 && dragStarted; }
    void cancelDrag();
    Point<int> bareFloor() const;                                      // (a test copy) a point on bare floor: no gear, tag or free place
    var describe() const;                                              // a test copy's dump: crop, pieces, tags, timing and memory
    String artTest (const StringArray& words);                        // a test copy's verbs for the room (StagePanel::test, "room ...")
    Rectangle<float> masterToView (Rectangle<float> master) const;
    Point<float> masterToView (Point<float> master) const;
    StringArray dragTakes() const;    // while dragging: every place that would take the dragged player (M2)
    StringArray dragOffers() const;   // ...and of those, the free ones with no gear of their own (front mics): they show their offer
    std::optional<Point<float>> placePoint (const String& place) const;   // where a place's tag stands, in the room (none: no art, or no such place)


private:
    struct Mat { int ownerId; Rectangle<float> area; bool visible; };

    float floorLimit = -1.0f;
    OwnedArray<MemberComponent> components;
    Array<Mat> mats;                  // the patch of floor each member's gear stands on

    struct BackAmp { int memberId, ownerId; Image image; Rectangle<float> area; bool standby; Image head; Rectangle<float> headArea; };
    Array<BackAmp> backAmps;          // the backline: every amp, against the back wall, drawn behind everyone
    int draggedAmp = 0;               // the instrument whose amp is being dragged along the wall, if any
    float ampStartX = 0.0f;
    bool ampMoved = false;

    // the photoreal room (StageRoom.cpp)
    std::unique_ptr<stage::Art> art;
    std::vector<stage::Piece> pieces;                 // the band on the spots, as last asked for
    std::shared_ptr<const void> shownFrame, fadingFrame;   // (stage::Art::Frame) the composite drawn, and the one it replaces while it fades in
    double fadeStarted = 0.0;
    Rectangle<int> askedSize;                          // the room area the last composite was asked for (points), and its scale
    float askedScale = 0.0f;
    double resizedAt = 0.0;

    struct Tag { int ownerId; String place; Rectangle<float> box; bool floats; String text; };
    OwnedArray<Component> placeElements;               // VoiceOver's elements, one per place (invisible to the mouse)
    void layoutPlaceElements();
    void focusPlace (const String& place);
    std::vector<Tag> tags;                             // in-room players' name tags, as last drawn (nearest last)
    int hoverOwner = 0, hoverMember = 0, hoverPiece = -1;
    String hoverFree;                                  // a free place under the pointer (offered)
    StringArray litPlaces;                             // the Add player sheet's places
    String litChosen, litLabel;
    int menuOwner = 0;                                 // Stands at's menu is open for this player...
    String menuPlace;                                  // ...with this place highlighted
    std::map<int, double> flashes;                     // tags lit since (ms)
    bool away = false;                                 // a player's screen covers the room...
    std::vector<stage::Piece> leftWith, news;          // ...which looked like this before; and what is outlined because it changed
    double newsStarted = 0.0, newsAsked = 0.0;         // (ms; started 0: waiting for the picture that has it)
    int downOwner = 0, downMember = 0, dragOwner = 0;
    String downFree;
    bool dragStarted = false;
    Point<float> dragAt;
    String dragTarget;
    int dragSwap = 0;

    void artLayout();                                  // the band changed, or the size: ask for a composite if what is wanted differs
    void artPaint (Graphics&);
    void artTimer();
    void timerCallback() override     { artTimer(); }
    void layoutTags();
    void pointAt (Point<float>);                       // what is under a point: sets hover*, the help line, the cursor
    struct Hit { int ownerId = 0, memberId = 0, piece = -1; String freePlace; bool tag = false; };
    Hit hitAt (Point<float>) const;
    Rectangle<double> currentCrop() const;
    void dragTo (Point<float>);
    bool acceptsDrop (int ownerId, const String& place, int* swapWith = nullptr) const;
    void artMouseDown (const MouseEvent&);
    void artMouseDrag (const MouseEvent&);
    void artMouseUp (const MouseEvent&);
};

//==============================================================================
/** Plugin, input, volume and mute for one audio channel: a member's instrument, or their microphone. */
class ChannelControls final
{
public:
    ChannelControls (Component& parent, Engine&, std::function<Member*()> target);

    void refresh();                    // hides itself when its target doesn't exist

    ComboBox pluginBox, inputBox;
    TextButton openButton { "Open plugin" };
    ToggleButton muteButton { "Mute" };
    Slider volume { Slider::LinearHorizontal, Slider::TextBoxRight };

private:
    Engine& engine;
    std::function<Member*()> target;
    Array<PluginDescription> choices;
    StringArray midiChoices;           // the MIDI devices in the input menu, in its order
    static constexpr int firstPair = 300, secondSingle = 500, secondPair = 600;   // (a stereo pair of the interface's inputs; the second audio device's channels, and its pairs)
    static constexpr int noInput = 1, firstInput = 2, noMidiDevice = 1000, everyMidiDevice = 1001, firstMidiDevice = 1002;   // the input menu's item numbers
};

//==============================================================================
/** The MIDI monitor: a live list of everything arriving from the connected MIDI devices. */
class MidiMonitor final : public Component,
                          private Timer
{
public:
    explicit MidiMonitor (Engine&);

    void resized() override;

private:
    void timerCallback() override;

    Engine& engine;
    TextEditor list;
    TextButton clearButton { "Clear" }, copyButton { "Copy" };
    Label hint;
    int shown = -1;
};

//==============================================================================
/** The Hi-hat Pedal window, for a kit played over MIDI: where the pedal is, and a rolling picture of every
    position it sent and every hit, coloured by whether the position came on its own or with a hit. It answers
    "does this kit report the pedal while it moves?" (see HatTrace).
*/
class HatPedalPanel final : public Component,
                            private Timer
{
public:
    explicit HatPedalPanel (Engine&);

    void paint (Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    static constexpr double span = 20.0;   // seconds across the picture

    Engine& engine;
    std::vector<HatTrace::Event> events;
    double shownUntil = 0.0;               // the picture's right-hand edge (now, unless paused)
    int shown = -1;
    Rectangle<int> barArea, plotArea, legendArea;
    Label verdict, hint;
    TextButton pauseButton { "Pause" }, clearButton { "Clear" }, copyButton { "Copy" };
};

//==============================================================================
/** Shows how to open the phone remote: its web address, and a QR code to scan. */
class RemotePanel final : public Component
{
public:
    explicit RemotePanel (Remote&);

    void paint (Graphics&) override;
    void resized() override;

private:
    void refresh();

    Remote& remote;
    String address;
    Image code;

    // This copy of Live Room as a room that phones join: its name, whether other rooms' phones are told
    // about it, and a password if it should have one.
    TextEditor nameBox, passwordBox;
    ToggleButton listedButton { "Show this room in the list on phones" };
    TextButton clearPassword { "Remove" };
    Rectangle<int> codeArea, nameLabel, passwordLabel, noteArea;
};

//==============================================================================
/** The OUTPUT MASTER, in the shell strip: the one level, meter and limiter light for everything that leaves
    Live Room. A horizontal meter with its dB scale and a held peak, "Lim" (orange while the limiter is holding
    the output down), a short fader and the level as a number you can type.
*/
class MasterControls final : public Component,
                             public SettableTooltipClient
{
public:
    explicit MasterControls (Engine&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();                    // call regularly: redraws the meter when the level changes

    static constexpr int width = 326;

private:
    Engine& engine;
    Slider volume { Slider::LinearHorizontal, Slider::TextBoxRight };
    Rectangle<int> labelArea, meterArea, scaleArea, lightArea;
    float shownLevel = -1.0f, shownLimit = -1.0f, shownPeak = -1.0f;
    uint32 tooLoudUntil = 0;              // the Lim light is filled until then (3 dB or more, held 3 s, as a player's mix)
    ui::LimState shownLim = ui::LimState::off;
    ui::LimState limState();
    ui::PeakHold peak;
    static constexpr int textBoxWidth = 62;
};

//==============================================================================
/** A read-out in the shell strip that can be clicked: a coloured light, then words. Recording state and the
    audio engine's health are each one of these.
*/
class StatusReadout final : public Component,
                            public SettableTooltipClient
{
public:
    StatusReadout()   { setWantsKeyboardFocus (false); }

    /** `strong` is drawn bright and bold, `text` plain, `number` bright with fixed-width digits; any may be empty. */
    void set (Colour light, const String& strong, const String& text, const String& number = {}, Colour textColour = ui::text2);
    int idealWidth() const;
    String words() const               { return (strongText + "|" + plainText + "|" + numberText); }   // (a test copy)
    void paint (Graphics&) override;
    void mouseEnter (const MouseEvent&) override   { repaint(); }
    void mouseExit (const MouseEvent&) override    { repaint(); }
    void mouseUp (const MouseEvent&) override;

    std::function<void()> onClick;     // (without one it is only a read-out)

private:
    Colour light, colour;
    String strongText, plainText, numberText;
};

//==============================================================================
/** The HOVER-HELP LINE along the bottom of the window: the name of what is under the pointer and a sentence
    about it (a control's tooltip, or what ui::setHelp gave it), and at the right end the latest message and
    whether everything is saved. It can be hidden from the View menu.
*/
class HelpLine final : public Component,
                       private Timer
{
public:
    HelpLine();

    void paint (Graphics&) override;
    void mouseUp (const MouseEvent&) override;

    /** What to show when the pointer is over nothing in particular (what was just done, or what Undo would take back). */
    void setIdleText (const String&);
    /** The right-hand end: a message (with a light of `messageColour`; click it to put it away, if `onDismiss` is set) and the save state. */
    void setMessage (const String& message, Colour messageColour, const String& state);

    std::function<void()> onDismiss;

    /** What needs fixing (Design/03-stage.md S3.1), at the left end on a dark orange ground: "Priya's keys", "will not be
        recorded:", "no plugin chosen.", a link that mends it, and how many more there are. Beside it, in grey, what
        is so and no fault (an instrument on standby). They stay whatever the pointer is over. */
    struct Need { String who, strong, rest, action; int more = 0; String note, noteAction;
                  bool operator== (const Need& o) const { return who == o.who && strong == o.strong && rest == o.rest && action == o.action && more == o.more && note == o.note && noteAction == o.noteAction; } };
    void setNeed (const Need&);
    const Need& shownNeed() const      { return need; }
    bool needIsCut() const             { return needCut; }            // (a test copy)
    std::function<void()> onFix, onNote;
    std::function<void (Rectangle<int> screenArea)> onMore;
    Rectangle<int> moreBounds() const  { return moreArea; }
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;

    Component::SafePointer<Component> pretendUnder;   // developer aid (StudioTest "hover"): what to treat as under the pointer

private:
    void timerCallback() override;

    String name, text, idle, message, state;
    Colour messageLight;
    Rectangle<int> messageArea, fixArea, moreArea, noteArea;
    Need need;
    bool needCut = false;
    int overLink = 0;                  // 1 the fix, 2 "1 more", 3 the note's
    int linkAt (Point<int>) const;
};

//==============================================================================
class MainComponent final : public Component,
                            public MenuBarModel,
                            public ApplicationCommandTarget,
                            private ChangeListener,
                            private Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    /** Of the keys a plugin on a player's screen had no use for: is this one Live Room's (PluginScreen hands it to keyPressed), or is it dropped? */
    static bool takesFromPlugin (const KeyPress&);
    void selectMember (int memberId);
    Engine& getEngine()                { return engine; }
    void showPhones();                 // opens the panel that tells phones how to connect
    void showMidi (Component* from = nullptr);   // opens the MIDI monitor (from the settings button, or from an instrument's row)
    void showHatPedal();               // opens the Hi-hat Pedal window
    Component* hatPedal() const;       // its contents, when open
    void showDrumNotes (int memberId); // opens the Drum Notes window for a Superior Drummer member (DrumNotesPanel.h)
    Component* drumNotes() const;      // that window's panel, if it is open
    void pinPanel (const String& name);   // developer aid: "phones" or "midi", kept open for a screenshot
    void showMixer (bool show, int mixOwnerId = 0);   // switches between the Stage and Mixer tabs
    void showStudio();                 // switches to the Studio tab (Studio/StudioView.h)
    void startNewSongInTopBar();       // opens the field for a new song's name beside Record take (also what its menu's "New song..." does)
    void showAudioSettings();
    void setHelpShown (bool);          // the hover-help line along the bottom (View > Hover help)
    bool helpIsShown() const           { return helpShown; }
    void togglePlay();                 // plays or stops the song (and stops a recording), on any tab: the space bar
    String testMixer (const StringArray& words);   // developer aid (Studio/StudioTest.cpp): shows the Mixer tab and puts it in a given state
    String testStage (const StringArray& words);   // the same for the Stage tab

    // THE MENU BAR (File, Edit, View, Track, Transport, Window, Help), and the commands behind it. Every
    // command is listed there with its key; MainComponent.cpp, "THE MENU BAR", says how they are wired.
    StringArray getMenuBarNames() override;
    PopupMenu getMenuForIndex (int index, const String& name) override;
    void menuItemSelected (int itemId, int index) override;
    ApplicationCommandTarget* getNextCommandTarget() override   { return nullptr; }
    void getAllCommands (Array<CommandID>&) override;
    void getCommandInfo (CommandID, ApplicationCommandInfo&) override;
    bool perform (const InvocationInfo&) override;

private:
    void changeListenerCallback (ChangeBroadcaster*) override;
    void timerCallback() override;
    void showSettingsMenu();           // everything that is set up once and then left alone
    void updateShell();                // the recording state and the engine's health, in the shell strip
    void updateHelpLine();
    void updateNeeds();                // what needs fixing: the help line's orange line and the sign (S3.1), on every tab
    void showNeeds (Rectangle<int> screenArea);   // the list "What needs fixing"
    void mend (const needs::Need&);
    void studioChanged();              // the Studio's message or its recording state changed: both are shown on every tab
    void recordTake();                 // Record take: the whole band (Stage, Mixer) or the Studio's own Record take (Studio); stops a recording
    String recordingWords();           // the shell's "Take 4 · Band" or "Electric solo, take 4" while the Studio records
    bool studioKey (const KeyPress&);  // the Studio's keys that are the menu bar's own (05-studio.md section 13), before the Studio's view has them
    void showAppearance();             // Settings > Appearance: the colours of the Studio's tracks, in a window of its own
    void tabChanged();
    studio::StudioView& studioTab_();  // the Studio's view, made if it has not been yet
    bool testWindow (const StringArray& words, String& result);   // the test words every tab shares (hover, unhover, windowkey)

    Engine engine;
    ApplicationCommandManager commands;
    std::unique_ptr<StagePanel> stage;            // the Stage tab (StagePanel.h): the room
    MasterControls masterControls { engine };
    std::unique_ptr<MixerPanel> mixer;            // the Mixer tab (MixerPanel.h)
    Remote remote { engine };
    bool mixerShown = false, studioShown = false;
    TextButton stageTab { "Stage" }, mixerTab { "Mixes" }, studioTab { "Studio" };
    std::unique_ptr<studio::StudioView> studioView;   // the Studio tab: made when the tab is first opened, so that a band that
                                                      // never opens it pays nothing for it (it reads every recording's picture)
    String studioMessage;              // what the Studio has to tell the user (a recording that stopped, a save that failed): shown on every tab
    int studioState = 0;               // 0 idle, 1 recording, 2 counting in
    Rectangle<int> recordBandArea;   // where the Stage and Mixer toolbars are (Record take at its right end)
    void placeRecordBand();
    std::unique_ptr<RecordBandControl> recordBand;   // in the Stage and Mixer toolbar: one press records the whole band into a song
    Array<needs::Need> needList;       // as last looked at
    double deviceGoneSince = 0.0;      // no audio device: since when (0: there is one)
    bool deviceGone = false;           // ...for long enough to be said at the foot of the window, with what to do
    String missingDevice() const;      // "UMC1820 is not connected"; empty when no device is known
    String pretendGone;                // a test copy: as if the device of this name had gone
    static constexpr double deviceGoneMs = 6000.0;   // (a device that is only opened again, or changed, is back before)
    needs::Note needNote;
    String signShown;                  // how the sign stands now (the toolbars are laid out again when that changes)
    std::unique_ptr<Button> needsSign; // "1 left out": left of Record take; during a band take left of the clock, on every tab
    StatusReadout recordingState, engineStatus;      // in the shell strip
    TextButton stopButton { "Stop" };                // beside the recording state while a recording is going on
    TextButton settingsButton { "Settings" };
    HelpLine helpLine;
    bool helpShown = true;
    String statusText;                 // a passing notice (a plugin scan, where a recording went), for the help line's right end
    String studioIdle, studioSaved;    // what the Studio's status line said, shown in the help line instead
    String stageIdle;                  // what the Stage tab last had to say
    String mixerIdle;                  // what the Mixer tab last had to say (after a copy of a mix, say), shown in the help line
    String menuState;                  // what the menus last showed that can change (so they are rebuilt only then)
    String shellWidths;                // how wide the shell strip's read-outs last were
    std::unique_ptr<TooltipWindow> tooltips;       // floating tips, only while the help line is hidden
    std::unique_ptr<Component> pinnedPanel;        // see pinPanel
    std::unique_ptr<CallOutBox> pinnedBox;
    Component::SafePointer<DialogWindow> drumWindow;   // see showDrumNotes
    Component::SafePointer<DialogWindow> hatWindow;    // see showHatPedal
    Component::SafePointer<DialogWindow> appearanceWindow;   // see showAppearance
    String takeWords;                  // recordingWords, worked out once a take is under way (it does not change while it runs)
    bool takeWordsFixed = false;
    int ticks = 0;
    std::unique_ptr<class PluginEmbedTrial> embedTrial;   // EMBED TRIAL (PluginEmbedTrial.h): null unless a test copy asks for it

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
