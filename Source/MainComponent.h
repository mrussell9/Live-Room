#pragma once

#include "Engine.h"
#include "Remote.h"

namespace ui
{
// The palette, shared with the phone remote (Assets/remote.html).
const Colour background { 0xff15171c };
const Colour panel      { 0xff1b1e24 };   // the bars, and the strip along the bottom
const Colour card       { 0xff20232b };   // raised surfaces: mixer strips, drop-down panels, menus
const Colour control    { 0xff2a2e38 };   // the resting fill of buttons and menus
const Colour well       { 0xff0e1014 };   // sunk surfaces: slider tracks, meters, text fields
const Colour line       { 0xff30343f };   // hairlines and outlines
const Colour accent     { 0xffe8a33d };
const Colour text       { 0xffe9e6df };
const Colour dimText    { 0xff8d919c };
const Colour red        { 0xffd9534a };
const Colour green      { 0xff5fbf77 };
const Colour onAccent   { 0xff1a1206 };   // text on an amber fill

enum class Weight { regular, medium, bold };

/** The one typeface used everywhere, in point sizes. */
inline Font font (float points, Weight weight = Weight::regular)
{
    static const char* const styles[] { "Regular", "Medium", "Bold" };
    return Font (FontOptions().withName ("Helvetica Neue").withStyle (styles[(int) weight]).withPointHeight (points));
}

/*  The type scale. Everything on screen uses one of these, so sizes and weights mean something:
    a title names a page or panel, a heading names a thing (a member, a mixer strip), strong text is for
    buttons and values, body for menus and sentences, small for secondary lines, and a caption (always
    in capitals) labels a column or a group of controls.
*/
inline Font title()     { return font (15.0f, Weight::bold); }
inline Font heading()   { return font (12.5f, Weight::bold); }
inline Font strong()    { return font (12.0f, Weight::medium); }
inline Font body()      { return font (12.0f); }
inline Font small()     { return font (10.5f); }
inline Font caption()   { return font (9.0f, Weight::bold).withExtraKerningFactor (0.09f); }

constexpr float corner = 5.0f;        // corner radius of every control
constexpr int controlHeight = 28;     // height of every button, menu and field
constexpr int gap = 8;                // the spacing unit between neighbouring controls

/*  A control can ask the look-and-feel (BandLook, in Main.cpp) to draw it differently from the default:
    buttons: "primary", "ghost", "danger", "tab", "nav", "previous", "next", "transport", "play", "record";
    tick boxes: "pill", "mute", "live".
*/
inline const Identifier styleId { "style" };
inline void setStyle (Component& c, const char* style)   { c.getProperties().set (styleId, style); }
inline String styleOf (const Component& c)               { return c.getProperties()[styleId].toString(); }
}

class RoomComponent;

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
    TextButton openButton { "Open Plugin" };
    ToggleButton muteButton { "Mute" };
    Slider volume { Slider::LinearHorizontal, Slider::TextBoxRight };

private:
    Engine& engine;
    std::function<Member*()> target;
    Array<PluginDescription> choices;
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
    static constexpr int mainHeight = 58, extraHeight = 38;   // the member's own row has column headings above it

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

    static constexpr int height = 40;

private:
    static constexpr int captionWidth = 62;   // the "Setlist" caption at the left
    struct Chip;
    void showChipMenu (int index, Component& target);
    void startRename (int index);

    Engine& engine;
    OwnedArray<Chip> chips;
    TextButton saveButton { "Save Scene" }, previousButton { "<" }, nextButton { ">" };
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
    void setLevel (float db);          // moves the fader, unless it is being dragged
    void tick();                       // redraws the meter if the level changed

    String title, subtitle;
    String status;                     // "Muted" or "Standby" when the strip is dimmed, to say why
    bool dimmed = false, isMaster = false;
    Slider fader { Slider::LinearVertical, Slider::TextBoxBelow };
    ToggleButton mute { "Mute" };
    std::function<float()> readLevel;  // linear level for the meter

private:
    Rectangle<int> meterArea;
    float shownLevel = -1.0f;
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
    static constexpr int listWidth = 180;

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
/** Master volume, output meter and limiter light, in the top bar. */
class MasterControls final : public Component
{
public:
    explicit MasterControls (Engine&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();                    // call regularly: redraws the meter when the level changes

private:
    Engine& engine;
    Slider volume { Slider::LinearHorizontal, Slider::TextBoxRight };
    Rectangle<int> meterArea, lightArea;
    float shownLevel = -1.0f, shownLimit = -1.0f;
    static constexpr int captionWidth = 52, textBoxWidth = 60;
};

//==============================================================================
/*  "Dial in a song" (see SongTone.h). The engine's dialer reports what it is doing as a var; everything here
    reads that once into plain values, so the screens never trust its shape.
*/
namespace songui
{
/** What a guitarist or bassist is told about tuning for a song. */
struct TuningNote
{
    String text;            // a sentence or two, or just "Standard tuning"
    bool action = false;    // true when the player has something to do or know before playing
};

/** Builds the tuning sentence from a rig's tuning fields (SongTone.h, TUNING). The one place the wording lives:
      tuneTo "Drop D", transpose -2, record "Drop C"   "Tune to drop D. The plugin is shifting you down 2 semitones, so you'll sound in drop C."
      tuneTo "Standard", transpose -1, record "E flat standard"   "Stay in standard tuning. The plugin is shifting you down 1 semitone (E flat standard)."
      capo 2                                            "Put a capo on fret 2."
      other "Open G: D G D G B D"                       "This song is in Open G: D G D G B D. Retune to play it as recorded; nothing is being shifted for you."
      nothing to do                                     "Standard tuning"  (action is false)
*/
TuningNote tuningNote (const String& record, const String& tuneTo, int transpose, int capo, const String& other, bool retune);

/** The dialer's status, checked and tidied. */
struct Status
{
    enum class State { idle, working, done, failed };

    struct Rig
    {
        String who, what;          // "Anna", "Guitar"
        String plugin, preset, why;
        StringArray changes;
        bool hasTuning = false;    // guitars and basses
        TuningNote tuning;
    };

    State state = State::idle;
    String song;                   // what was typed
    String stage, error;
    bool canUndo = false;
    String title, artist;          // the record it matched (the title falls back to what was typed)
    String confidence, summary;
    Array<Rig> rigs;
    String signature;              // differs from one result to the next

    String sceneName() const;      // "Everlong - Foo Fighters", with a proper dash
};

Status readStatus (const var& dialerStatus);
}

//==============================================================================
/** Where a song is typed, at the right-hand end of the setlist bar. While the song is being worked out it turns
    into a read-out of what is going on, with a Cancel; afterwards a Result button brings the panel back.
*/
class SongBox final : public Component,
                      private Timer
{
public:
    SongBox();

    void paint (Graphics&) override;
    void resized() override;
    void setStatus (const songui::Status&);
    void focusField();                 // puts the cursor in the box, ready to type

    std::function<void (const String& song)> onStart;
    std::function<void()> onCancel, onToggleResult;

    static constexpr int width = 293;  // a hairline and a margin, the 264-wide box, and the window's edge margin

private:
    void timerCallback() override      { repaint (readout); }
    void leaveField();

    TextEditor field;
    TextButton cancelButton { "Cancel" }, resultButton { "Result" };
    songui::Status::State state = songui::Status::State::idle;
    String stage, song;
    Rectangle<int> readout;
};

//==============================================================================
/** What came of dialling in a song: the record it matched, what each player must do about tuning, and what
    was set on each instrument. It sits over the right of the room without blocking it, and can be closed and
    brought back. While a song is being worked out, or if that failed, it says so instead.
*/
class SongPanel final : public Component
{
public:
    SongPanel();
    ~SongPanel() override;

    void paint (Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;
    void setStatus (const songui::Status&);
    void setSceneSaved (bool saved);   // once saved as a scene, that isn't offered again for the same result
    void showAllChanges();             // developer aid: unfolds every list of changed settings, for a screenshot
    int idealHeight (int availableHeight);   // as tall as its contents, up to what there is room for

    std::function<void()> onClose, onSaveScene, onUndo, onRetry, onCancel;

    static constexpr int width = 392, margin = 16;   // the margin is room for its shadow

private:
    struct Content;
    struct CloseButton;
    Rectangle<int> cardArea() const   { return getLocalBounds().reduced (margin); }
    int headerHeight() const;
    void updateButtons();

    songui::Status status;
    bool sceneSaved = false;
    Viewport viewport;
    std::unique_ptr<Content> content;
    std::unique_ptr<Button> closeButton;
    TextButton saveButton { "Save as Scene" }, undoButton { "Put It Back" }, retryButton { "Try Again" }, cancelButton { "Cancel" };
};

//==============================================================================
class MainComponent final : public Component,
                            private ChangeListener,
                            private Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    void selectMember (int memberId)   { room.select (memberId); }
    Engine& getEngine()                { return engine; }
    void showTransport();              // drops the transport panel down from its button
    void showPhones();                 // opens the panel that tells phones how to connect
    void showMidi();                   // opens the MIDI monitor
    void pinPanel (const String& name);   // developer aid: "transport", "phones" or "midi", kept open for a screenshot
    void showMixer (bool show, int mixOwnerId = 0);   // switches between the Stage and Mixer tabs

private:
    void changeListenerCallback (ChangeBroadcaster*) override;
    void timerCallback() override;
    void showAddMenu();
    void showAudioSettings();
    void showSettingsMenu();           // everything that is set up once and then left alone
    void updateTransportButton();
    void songStatusChanged();          // the dialer (see SongTone.h) started, finished or failed, here or from a phone
    void showSongPanel (bool show);
    void layoutSongPanel();
    void setStatus (const String&);
    static constexpr int topBarHeight = 54;
    void showPluginMenu (int memberId, Component* target, bool includeMemberActions);

    Engine engine;
    RoomComponent room { engine };
    MemberStrip strip { engine, room };
    MasterControls masterControls { engine };
    SetlistBar setlist { engine };
    SongBox songBox;                   // "Dial in a song": where it is typed...
    SongPanel songPanel;               // ...and what came of it
    songui::Status songStatus;
    String savedSongSignature;         // the result that has already been saved as a scene, if any
    TextButton transportButton { "Transport" };   // opens the transport panel, and shows at a glance what it is doing
    MixerPanel mixer { engine };
    Remote remote { engine };
    bool mixerShown = false;
    TextButton stageTab { "Stage" }, mixerTab { "Mixer" };
    TextButton addButton { "Add Member" }, settingsButton { "Settings" };
    String statusText;                 // the audio device's read-out in the top bar, or a passing notice
    Rectangle<int> statusArea;
    TooltipWindow tooltips { this, 700 };
    std::unique_ptr<Component> pinnedPanel;        // see pinPanel
    std::unique_ptr<CallOutBox> pinnedBox;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
