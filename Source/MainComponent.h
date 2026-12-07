#pragma once

#include "Engine.h"
#include "Remote.h"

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
inline Font font (float points, Weight weight = Weight::regular)
{
    static const char* const styles[] { "Regular", "Medium", "Semibold" };
    return Font (FontOptions().withName (".AppleSystemUIFont").withStyle (styles[(int) weight]).withPointHeight (points));
}

/** For read-outs whose digits must not jiggle as they change (levels, times, tempo): fixed-width digits. */
inline Font numbers (float points, Weight weight = Weight::regular)
{
    static const char* const styles[] { "Regular", "Medium", "Bold" };
    return Font (FontOptions().withName ("Helvetica Neue").withStyle (styles[(int) weight]).withPointHeight (points));
}

/*  The type scale (11 to 13 points; sentence case everywhere, no letter-spaced capitals). A title names a
    window or panel, a heading names a thing (a player, a track, a strip), strong text is for buttons and
    values, body for fields, menus and sentences, small for secondary lines, a caption labels a column or a
    group of controls, and scale is only for the numbers beside meters and faders.
*/
inline Font title()     { return font (13.0f, Weight::bold); }
inline Font heading()   { return font (13.0f, Weight::bold); }
inline Font strong()    { return font (11.0f, Weight::medium); }
inline Font body()      { return font (12.0f); }
inline Font small()     { return font (11.0f); }
inline Font caption()   { return font (11.0f); }
inline Font scale()     { return numbers (10.0f); }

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

            if (numbers)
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
class RecordBandControl;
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
    float lastPaintedLevel = 0.0f;
    Rectangle<float> spriteArea, plateArea;            // set by the room when it lays members out
    float floorY = 0.0f;                               // where it stands, for drawing front-most things on top

private:
    RoomComponent& room;
    Point<float> posAtDragStart;
    int stationId = 0;                                 // the member this belongs to (itself, or its owner)
    bool dragged = false;
    bool wasSelected = false;                          // whether its member was already selected when the mouse went down
    int clickSerial = 0;                               // lets a double-click cancel the switch-off its first click queued
};

//==============================================================================
class RoomComponent final : public Component
{
public:
    explicit RoomComponent (Engine&);

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;   // the name plates, which float above everything in the room
    void resized() override           { layoutMembers(); }
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;

    void sync();                      // match the member components to the engine's band
    void layoutMembers();
    void refreshMeters();
    void select (int memberId);
    Rectangle<float> imageArea() const;             // where the room picture is drawn
    Point<float> constrain (Point<float> pos) const;

    Engine& engine;
    int selectedId = 0;
    std::function<void()> onSelectionChanged;
    std::function<void (int memberId, Component* target)> onActivate, onContextMenu;

    static constexpr int labelHeight = 42;

private:
    struct Mat { int ownerId; Rectangle<float> area; bool visible; };
    void paintPlate (Graphics&, MemberComponent&);

    OwnedArray<MemberComponent> components;
    Array<Mat> mats;                  // the patch of floor each member's gear stands on

    struct BackAmp { int memberId, ownerId; Image image; Rectangle<float> area; bool standby; Image head; Rectangle<float> headArea; };
    Array<BackAmp> backAmps;          // the backline: every amp, against the back wall, drawn behind everyone
    int draggedAmp = 0;               // the instrument whose amp is being dragged along the wall, if any
    float ampStartX = 0.0f;
    bool ampMoved = false;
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
/** One line of the bottom strip: a member's main instrument, or something else they carry
    (a microphone, or another instrument they can switch to).
*/
class RigRow final : public Component
{
public:
    RigRow (Engine&, RoomComponent&, int memberId);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();

    const int memberId;
    const bool isMain;                 // the member's own row (as opposed to something attached to them)
    static constexpr int mainHeight = 50, extraHeight = 30;   // the member's own row has column headings above it

private:
    Member* member() const;
    Member* owner() const;
    void showAddMenu();

    Engine& engine;
    RoomComponent& room;

    ToggleButton activeButton;         // marks the instrument currently being played
    Label name;
    Label instrumentName;              // what the player calls this instrument; type in it to rename
    ComboBox ampBox;
    TextButton addButton { "Add..." }, saveButton { "Save" }, removeButton { "Remove" };
    TextButton midiButton { "MIDI tools" };   // after the input menu, for an instrument played over MIDI
    bool ampColumn = true, midiColumn = false;   // which columns this member's rows have (the same in each, so they line up)
    void showMidiMenu();
    ChannelControls channel { *this, engine, [this] { return member(); } };
    Array<std::pair<String, Rectangle<int>>> captions;
};

//==============================================================================
/** The strip along the bottom: everything the selected member plays, one row each. */
class MemberStrip final : public Component
{
public:
    MemberStrip (Engine&, RoomComponent&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();
    int idealHeight() const;

private:
    Engine& engine;
    RoomComponent& room;
    OwnedArray<RigRow> rows;
};

//==============================================================================
/** The panel that drops down from the Transport button: play/stop, record, tempo, time signature
    and click, with a light for each beat of the bar. It keeps itself up to date while it is open.
*/
class TransportControls final : public Component,
                                private ChangeListener,
                                private Timer
{
public:
    explicit TransportControls (Engine&);
    ~TransportControls() override;

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;

private:
    void refresh();
    void changeListenerCallback (ChangeBroadcaster*) override   { refresh(); }
    void timerCallback() override;

    Engine& engine;
    TextButton playButton { "Play" }, recordButton { "Record" }, tapButton { "Tap" };
    bool menuClick = false;            // set when the Record button is right-clicked, so that doesn't start a take
    Slider tempo { Slider::IncDecButtons, Slider::TextBoxLeft };
    ComboBox signature;
    ToggleButton clickButton { "Click" };
    Rectangle<int> lightsArea;
    int shownBeat = -2;
    static constexpr int captionWidth = 50;   // the "Tempo" and "Time" captions down the left
};

//==============================================================================
/** The setlist: one chip per saved scene, in order. Click a chip to recall that scene;
    right-click it to update, rename, reorder or delete it.
*/
class SetlistBar final : public Component
{
public:
    explicit SetlistBar (Engine&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();
    void saveNew()                    { startRename (engine.addScene()); }   // the band as it is now, as a new scene whose name is then typed

    static constexpr int height = ui::toolbarHeight;

private:
    static constexpr int captionWidth = 44;   // the "Scene" caption at the left
    struct Chip;
    void showChipMenu (int index, Component& target);
    void startRename (int index);

    Engine& engine;
    OwnedArray<Chip> chips;
    TextButton saveButton { "Save scene" }, previousButton { "<" }, nextButton { ">" };
    std::unique_ptr<TextEditor> renameEditor;
    String shownNames;
};

//==============================================================================
/** One channel of the mixer: a name, a vertical fader with a level meter beside it, and (in the main mix) a mute. */
class FaderStrip final : public Component
{
public:
    FaderStrip();

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;   // a click on the clip light puts it out
    void setLevel (float db);          // moves the fader, unless it is being dragged
    void tick();                       // redraws the meter if the level changed

    String title, subtitle;
    String status;                     // "Muted" or "Standby" when the strip is dimmed, to say why
    bool dimmed = false, isMaster = false;
    Slider fader { Slider::LinearVertical, Slider::TextBoxBelow };
    ToggleButton mute { "Mute" };
    std::function<float()> readLevel;  // linear level for the meter

private:
    Rectangle<int> meterArea, clipArea, plateArea;
    float shownLevel = -1.0f;
    ui::PeakHold peak;
    bool clipped = false;              // the level reached full scale: the light stays on until it is clicked
};

//==============================================================================
/** The Mixer tab. Pick a mix on the left - the main one, or any band member's personal monitor mix -
    and balance every instrument and microphone in it.
*/
class MixerPanel final : public Component
{
public:
    explicit MixerPanel (Engine&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();
    void tick();
    void selectMix (int ownerId);      // 0 = the main mix

private:
    Member* mixOwner() const;
    static constexpr int listWidth = 180, headerHeight = 32;

    Engine& engine;
    int selectedMix = 0;
    OwnedArray<TextButton> mixButtons;
    Array<int> mixIds;
    OwnedArray<FaderStrip> strips;
    FaderStrip masterStrip;
    ComboBox outputBox;
    ToggleButton clickBox { "Click" };
    String shownMixes, shownChannels;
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

    static constexpr int width = 318;

private:
    Engine& engine;
    Slider volume { Slider::LinearHorizontal, Slider::TextBoxRight };
    Rectangle<int> labelArea, meterArea, scaleArea, lightArea;
    float shownLevel = -1.0f, shownLimit = -1.0f, shownPeak = -1.0f;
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

private:
    void timerCallback() override;

    String name, text, idle, message, state;
    Colour messageLight;
    Rectangle<int> messageArea;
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
    void selectMember (int memberId)   { room.select (memberId); }
    Engine& getEngine()                { return engine; }
    void showTransport();              // drops the click and tempo panel down from the tempo in the toolbar
    void showPhones();                 // opens the panel that tells phones how to connect
    void showMidi (Component* from = nullptr);   // opens the MIDI monitor (from the settings button, or from an instrument's row)
    void showHatPedal();               // opens the Hi-hat Pedal window
    Component* hatPedal() const;       // its contents, when open
    void showDrumNotes (int memberId); // opens the Drum Notes window for a Superior Drummer member (DrumNotesPanel.h)
    Component* drumNotes() const;      // that window's panel, if it is open
    void pinPanel (const String& name);   // developer aid: "transport", "phones" or "midi", kept open for a screenshot
    void showMixer (bool show, int mixOwnerId = 0);   // switches between the Stage and Mixer tabs
    void showStudio();                 // switches to the Studio tab (Studio/StudioView.h)
    void startNewSongInTopBar();       // opens the field for a new song's name beside Record take (also what its menu's "New song..." does)
    void showAudioSettings();
    void setHelpShown (bool);          // the hover-help line along the bottom (View > Hover help)
    bool helpIsShown() const           { return helpShown; }
    void togglePlay();                 // plays or stops the song (and stops a recording), on any tab: the space bar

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
    void showAddMenu();
    void showSettingsMenu();           // everything that is set up once and then left alone
    void updateTransportButton();
    void updateShell();                // the recording state and the engine's health, in the shell strip
    void updateHelpLine();
    void studioChanged();              // the Studio's message or its recording state changed: both are shown on every tab
    void showPluginMenu (int memberId, Component* target, bool includeMemberActions);
    void recordTake();                 // Record take: the whole band (Stage, Mixer) or the armed tracks (Studio); stops a recording
    void tabChanged();
    studio::StudioView& studioTab_();  // the Studio's view, made if it has not been yet

    Engine engine;
    ApplicationCommandManager commands;
    RoomComponent room { engine };
    MemberStrip strip { engine, room };
    MasterControls masterControls { engine };
    SetlistBar setlist { engine };
    TextButton transportButton { "Tempo" };       // the band's tempo; opens the click and tempo panel
    ToggleButton clickButton { "Click" };
    MixerPanel mixer { engine };
    Remote remote { engine };
    bool mixerShown = false, studioShown = false;
    TextButton stageTab { "Stage" }, mixerTab { "Mixer" }, studioTab { "Studio" };
    std::unique_ptr<studio::StudioView> studioView;   // the Studio tab: made when the tab is first opened, so that a band that
                                                      // never opens it pays nothing for it (it reads every recording's picture)
    String studioMessage;              // what the Studio has to tell the user (a recording that stopped, a save that failed): shown on every tab
    int studioState = 0;               // 0 idle, 1 recording, 2 counting in
    std::unique_ptr<RecordBandControl> recordBand;   // in the Stage and Mixer toolbar: one press records the whole band into a song
    StatusReadout recordingState, engineStatus;      // in the shell strip
    TextButton stopButton { "Stop" };                // beside the recording state while a recording is going on
    TextButton addButton { "Add player" }, settingsButton { "Settings" };
    HelpLine helpLine;
    bool helpShown = true;
    String statusText;                 // a passing notice (a plugin scan, where a recording went), for the help line's right end
    String studioIdle, studioSaved;    // what the Studio's status line said, shown in the help line instead
    String menuState;                  // what the menus last showed that can change (so they are rebuilt only then)
    String shellWidths;                // how wide the shell strip's read-outs last were
    Rectangle<int> toolbarArea, tempoLabel, intoArea;
    std::unique_ptr<TooltipWindow> tooltips;       // floating tips, only while the help line is hidden
    std::unique_ptr<Component> pinnedPanel;        // see pinPanel
    std::unique_ptr<CallOutBox> pinnedBox;
    Component::SafePointer<DialogWindow> drumWindow;   // see showDrumNotes
    Component::SafePointer<DialogWindow> hatWindow;    // see showHatPedal
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
