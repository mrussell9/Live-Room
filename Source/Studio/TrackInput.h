#pragma once

#include "Arrange.h"

/** AN AUDIO TRACK'S OWN INPUT, ON SCREEN (docs/track-inputs-plan.md step 5; Design/05-studio.md Revision T).

    An audio track is a track with no player (`member` empty) that is not a bus, folder or the Song master
    (Project::takesInput). It records an interface input of its own; the engine is Studio.h's "a track's own input".
    Here are the words and menus every view shares (the + Track menu, the header, the INPUT block, the inspector), so
    they never say different things, and the INPUT block's panel (T4).

    Message thread only. Nothing here reads the audio thread: the levels are Studio::inputLevel and trackInputLevel,
    which one timer reads for everyone (docs/realtime-rules.md 3.12). */
namespace studio
{
namespace trackinput
{
/** Who plays an input besides the track asking: the players (a player on standby too, marked) and the other audio
    tracks on it. */
struct Who
{
    String words;            // "Yash's electric", "Yash's acoustic, standby", "Vox double"
    String name;             // "Yash", "Vox double": the socket's plate
    Colour colour;
    bool player = false, standby = false;
};

bool isAudioTrack (Arrange&, const ValueTree& track);                    // Project::takesInput
std::vector<Who> whoOn (Arrange&, int input, int exceptTrack);
/** The live players whose sound comes in on the track's input (the engine's rule: not on standby, not played over
    MIDI). Such an input is heard through them, not the track, while Hear it is left to itself. */
Array<Member*> livePlayersOn (Arrange&, const ValueTree& track);

String inputWords (Engine&, int left, int right);                        // "Input 1", "Inputs 5-6", "no input"
String chainWords (Engine&, int left, int right);                        // the header's chain: "Input 1", "Input 5-6", "Files"
String whoWords (Arrange&, int left, int right, int exceptTrack);        // "free", "Yash's electric", "John's bass on 2"

/** The inputs as a menu (T2's Audio track on ›; the INPUT panel's chooser): every input of the interface followed by
    who plays it, Stereo pair ›, the second device's ›, then No input · for files. Ticks the track's own. The ids are
    firstId and on; `choices` gets (left, right) for each, in id order from firstId. */
PopupMenu inputMenu (Arrange&, int trackId, int firstId, std::vector<std::pair<int, int>>& choices);

/** The header's Hear it button pressed (T3): heard now: Never; not heard: Always; on an input a live player also
    plays: When armed and Never only. Says what it did in the help line. */
void hearItClicked (Arrange&, int trackId);
String hearItTip (Arrange&, int trackId);                                // T3's tips
enum class Hear { notHeard, heard, never };
Hear hearState (Arrange&, int trackId);

/** The help line after an audio track is armed: what Record take now records, and the first time in a session that
    an input is heard, the howl caution (T7). */
/** After R turned on: what Record take now records, and the first time in a session a heard input is armed, the howl
    caution. `lead` (New track's own words) takes the place of the first sentence. */
void sayArmed (Arrange&, int trackId, const String& lead = {});
/** After R turned off: "Audio 1's record button is off: Record take leaves it out, and Input 1 is not heard now." */
void sayDisarmed (Arrange&, int trackId);
}

//==============================================================================
/** THE INPUT BLOCK'S PANEL (Design/05-studio.md T4): four cards left to right, three when narrow (Take goes):
      COMES IN ON   the input menu, MONO | STEREO PAIR, the interface's sockets each with who plays it and a meter of
                    its own (T12 answer 3); "Sound is coming in on Input 3." with a way to record that instead
      LEVEL         LOUDEST, the bar against AIM (-18 to -6 dB), the CLIP light (a click puts it out)
      HEAR IT       WHEN ARMED | ALWAYS | NEVER, what is true now, where it is played, the howl caution while heard,
                    and how late it is heard when the track's effects delay it
      TAKE          the take heard and Take lanes, or "No takes yet."
    During a take the input menu, MONO / STEREO PAIR and the sockets lock; Hear it stays live. */
class InputPanel final : public Component,
                         public SettableTooltipClient
{
public:
    explicit InputPanel (Arrange&);

    void setTrack (int trackId);
    int track() const                    { return trackId; }
    void refresh();
    void tick();                         // the meters
    var describe() const;
    String test (const StringArray& words);   // a test copy: "do effects input <words>"
    bool wide() const                    { return getWidth() >= 1300; }

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;

    bool pretendTake = false;            // (a test copy: as while a take is recorded)

private:
    struct Socket { int input = 0; Rectangle<int> area; String label; Colour colour; bool mine = false, free = true, dim = false; float level = 0.0f; };
    enum class Spot { none, chooser, mono, pair, socket, clip, whenArmed, always, never, takeLanes, instead };

    ValueTree trackTree() const;
    bool locked() const;
    Spot spotAt (Point<int>, int* socket = nullptr) const;
    void click (Spot, int socket);
    void choose (int left, int right);
    String tipAt (Point<int>, String& name) const;
    void layOut();

    Arrange& a;
    int trackId = 0;
    std::vector<Socket> sockets;
    int socketsLeftOut = 0;
    Rectangle<int> frame, inCard, levelCard, hearCard, takeCard;
    Rectangle<int> chooser, monoBox, pairBox, socketRow, insteadArea, meterBar, clipLight, loudestArea, whenBox, alwaysBox, neverBox, takeLanesBox;
    String chooserText, problem, hearLine, outputLine, howlLine, lateLine, takeLine, takeLine2, insteadText;
    bool missing = false, noInput = false, stereo = false, heard = false, shared = false;
    int instead = -1;                    // an input with sound on it while this track's has none
    int quietTicks = 0;
    Monitor monitor = Monitor::automatic;
    float level = 0.0f, held = 0.0f, loudest = -100.0f;
    uint32 loudestAt = 0;
    bool clipped = false;
    int takes = 0;
    ui::PeakHold hold;
    Spot over = Spot::none;
    int overSocket = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputPanel)
};
}
