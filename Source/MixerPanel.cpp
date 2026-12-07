#include "MixerPanel.h"
#include "Studio/Project.h"

/*  THE MIXER TAB. See MixerPanel.h for how it is driven, and docs/stage2-plan.md for what is built in this stage
    and what is left out because the engine cannot back it yet.
*/

//==============================================================================
// THE WORDS. Every sentence the tab shows, for the screen and the help line, is here and only here, so the
// wording can be changed in one place (docs/glossary.md has the terms). A help line is a name and a sentence.
namespace
{
namespace words
{
String mixOf (const String& player)            { return player + "'s mix"; }

// the toolbar
const String mainMixName = "Main mix";
const String mainMixHelp = "What the room hears through the main outputs. Press 0 to come back here.";
String playerMixHelp (const String& player, int key)
{
    return "What " + player + " hears in their headphones. Changes here affect nobody else. If " + player
         + " changes it from their phone, the faders move here too." + (key > 0 && key <= 9 ? " Press " + String (key) + "." : String());
}
const String noMixLeft = "Live Room can carry eight player mixes, and they are all taken.";
const String widthName = "Strip width";
const String widthHelp = "Narrow fits more channels on the screen.";

// the band under the toolbar
const String editing = "Editing";
const String backToMain = "Back to Main mix";
const String backHelp = "Leave this player's mix and show the Main mix again. Press 0.";
String bandHelp (const String& player)         { return "You are editing what " + player + " hears. Press 0 to go back to the Main mix."; }
const String me = "me";
String groupHelp (const String& player)        { return player + "'s channels. Click the arrow to fold them into one strip; double-click the name to show " + mixOf (player) + "."; }
const String roomHelp = "What belongs to nobody: the song's playback. Click the arrow to fold it into a narrow strip.";
String foldedHeadHelp (const String& name)     { return name + ", folded. Click the arrow or double-click the strip to open it again."; }
const String mainMixFacts = "What the room hears";
String playerMixFacts (const String& player)   { return "What " + player + " hears in their headphones. Nobody else's mix changes"; }
String channelCount (int n)                    { return n == 1 ? String ("1 channel") : String (n) + " channels"; }
String mutedCount (int n)                      { return String (n) + " muted"; }
String standbyCount (int n)                    { return String (n) + " on standby"; }
const String mixOff = "Off: no output chosen";
String unavailable (const String& output)      { return output + " (unavailable)"; }
String unavailableHelp (const String& output, const String& device)
{
    return output + (output.startsWith ("Outputs") ? " are" : " is") + " not on the audio device in use" + (device.isNotEmpty() ? " (" + device + ")" : String())
         + ". Connect the interface, or choose another output.";
}
const String noOutputShort = "No output";
String mixesUnheard (int n)                    { return String (n) + " mixes can't be heard. See the orange column names."; }
String sharedWith (const String& output, const StringArray& others)   { return "Shares " + output + " with " + others.joinIntoString (" and "); }
const String bandWarningHelp = "Whoever listens there hears these mixes added together. Choose another output on the mix's strip.";

// a channel strip
String faderMainName (const String& channel)   { return channel; }
String faderMainHelp (const String& channel, const String& player)
{
    return "Level of " + player + "'s " + channel.toLowerCase() + " in the Main mix: the room and every headphone mix that has it.";
}
String faderMixName (const String& channel, const String& player)   { return channel + " in " + mixOf (player); }
// how loud one channel is in one player's headphones (their own channel: "how loud Yash hears their own electric")
String howLoud (const String& channel, const String& player, const String& listener, bool own)
{
    return own ? "How loud " + listener + " hears their own " + channel.toLowerCase() + "."
               : "How loud " + player + "'s " + channel.toLowerCase() + " is in " + listener + "'s headphones.";
}
String faderMixHelp (const String& channel, const String& player, const String& listener, bool own)
{
    return howLoud (channel, player, listener, own) + " To take it out of their headphones only, pull this fader down.";
}
String faderMutedName (const String& channel)  { return channel + " (muted for everyone)"; }
const String faderMutedHelp = "Nobody hears it. Press 0 and unmute it in the Main mix.";
const String meterHelp = "How loud this channel is right now, after its Main mix fader and mute. In a player's mix, this shows the "
                         "channel, not how loud it is in their headphones. The white line holds the last peak.";
const String muteName = "Mute";
const String muteHelp = "Silences this channel in every mix: the room and everyone's headphones. Press M.";
const String selectKeys = " Click to select; then Left and Right choose the next channel, Up and Down nudge its fader, Return types a level.";
String plateHelp (const String& player)        { return player + "'s." + selectKeys; }
String plateHelpMe (const String& player)      { return player + "'s own channel, marked \"me\" in " + mixOf (player) + "." + selectKeys; }
String muteMainOnly (const String& player)
{
    return "M does nothing in " + mixOf (player) + ". To take a channel out of " + player + "'s headphones, pull its fader down. "
           "To mute it for everyone, press 0, then M.";
}

// a folded group: one narrow strip for all its channels
String foldedSub (int n)                       { return String (n) + " ch"; }
String foldedPlateHelp (const String& name, int n)
{
    return name + "'s " + channelCount (n) + ", folded into one strip. Double-click to open them again.";
}
String foldedMeterHelp (const String& name)    { return "The loudest of " + name + "'s channels right now."; }
String foldedMuteHelp (const String& name)     { return "Silences all of " + name + "'s channels in every mix. Click again to bring them all back."; }
const String mutedForEveryone = "muted for everyone";
const String standby = "standby";
String standbyHelp (const String& player)      { return "Not sounding. " + player + " makes it live from their phone or on the Stage."; }

// the sections of a channel strip
const String inputSection = "Input";
const String inputName = "Input";
const String inputHelp = "Which socket on the interface (or which MIDI device) this channel listens to. Click to choose.";
const String noInput = "No input";
const String noMidi = "No MIDI";
const String allMidi = "All MIDI devices";
const String effectsSection = "Effects";
const String effectsHelp = "The plugin that makes this channel's sound.";
const String noSound = "No sound";
const String noSoundHelp = "Click to choose a plugin.";
String effectHelp (bool canOpen)               { return String ("The sound on this channel. Click to change.") + (canOpen ? " Double-click to open." : ""); }
const String loading = "Loading...";
const String sendsSection = "Sends";
const String sendsHelp = "How loud this channel is in each player's headphones.";
String sendName (const String& channel, const String& listener)   { return channel + " to " + mixOf (listener); }
String sendHelp (const String& channel, const String& player, const String& listener, bool own)
{
    return howLoud (channel, player, listener, own) + " Drag sideways, double-click for 0 dB, click the number to type.";
}

// the Song strip, in the Room group
const String roomGroup = "Room";
const String songName = "Song";
const String songMainSub = "Headphones only";
const String songMixSub = "Playback";
const String songSource = "Playback";
const String songMainHelp = "How loud playback is in each player's headphones. Set it here or in a player's mix; not from phones.";
String songMixHelp (const String& player)      { return "How loud playback is in " + player + "'s headphones."; }
String songSendHelp (const String& listener)   { return "How loud playback is in " + listener + "'s headphones. Drag sideways, double-click for 0 dB, click the number to type."; }

// the mix's own strip
const String outputSection = "Output";
const String outputName = "Output";
String outputHelp (const String& player)
{
    return player.isEmpty() ? String ("Which outputs on the interface the Main mix plays from: the room's speakers.")
                            : "Which outputs on the interface this mix plays from. " + player + "'s headphones should be plugged in there.";
}
const String outputOff = "Off";
const String limiterName = "Limiter";
const String limiterHelp = "Lit while the limiter is turning the output down, so nothing leaves the interface too loud.";
const String widthStereo = "Stereo";
const String widthOne = "One output";
const String widthOneLong = "One output: same sound in both ears";
const String widthRowName = "Width";
const String widthRowHelp = "Stereo for a pair of outputs; one output plays the same sound in both ears.";
const String click = "Click";
String clickHelp (const String& player)        { return "Whether " + player + " hears the click. K turns the click on and off for the band."; }
const String mainStripSub = "Output master";
const String mainFaderName = "Main mix";
const String mainFaderHelp = "Level of everything leaving the interface, before the limiter. The same control as Output in the top bar.";
String mixFaderName (const String& player)     { return mixOf (player) + " level"; }
String mixFaderHelp (const String& player)     { return "Overall level of " + mixOf (player) + ", after all its channels."; }
const String mainMeterHelp = "How loud everything leaving the interface is right now, after the limiter.";
String mixMeterHelp (const String& player)     { return "How loud " + mixOf (player) + " is right now."; }

// More me and Copy mix from
const String moreMeName = "More me";
String moreMeHelp (const String& player)
{
    return "Raises " + player + "'s own channels against everyone else, in this mix only. Their faders move with it. "
           "Drag, Shift-drag for fine, click the number to type.";
}
const String moreMeOff = "Choose a player's mix to use More me.";
const String moreMeNone = "This player has no channels of their own yet.";
const String moreMeCapped = "More me moves at most 6 dB at a time, so it went 6 dB of the way. Type or drag again to go further.";
const String moreMeEnds = "Some of the player's faders are at the end of their travel, so More me went as far as it could.";
const String copyName = "Copy mix from";
const String copyHelp = "Replace this mix's levels with another mix's. Undo copy, in this menu, puts the old levels back.";
const String copyOff = "Choose a player's mix to copy another mix into it.";
String undoCopyItem (const String& player)     { return "Undo copy (" + player + "'s levels before)"; }
const String undoCopyNothing = "Undo copy";
String copied (const String& from, const String& to)
{
    return "Copied " + (from == mainMixName ? "the " + from : from) + " into " + to + ". To go back, choose Copy mix from > Undo copy.";
}
String uncopied (const String& to)             { return "Put back " + to + "'s levels from before the copy."; }
const String undoElsewhere = "Undo works in the Studio. To undo a copy, use Copy mix from > Undo copy.";

// the Send overview (G)
const String stripsView = "Strips";
const String overviewView = "Send overview";
const String viewHelp = "Strips show one mix as faders. The Send overview shows every channel in every mix at once. Press G to switch.";
const String widthOffHelp = "Strip width is for the strips. Press G to go back to them.";
const String overviewFacts = "Every channel in every mix. Rows are channels, columns are mixes. Double-click a column name to open that mix as faders.";
const String cornerName = "Channel";
const String cornerSub = "Level of each channel in each mix";
String columnHelp (const String& mix)          { return mix + ". Double-click to open it as faders."; }
const String cellKeys = " Drag sideways, Shift-drag for fine, double-click for 0 dB, click the number or press Return to type. Arrow keys move.";
String cellMainHelp (const String& channel, const String& player)
{
    return "Level of " + player + "'s " + channel.toLowerCase() + " in the Main mix: the room and every headphone mix that has it." + cellKeys;
}
String cellMixHelp (const String& channel, const String& player, const String& listener, bool own)
{
    return howLoud (channel, player, listener, own) + cellKeys;
}
const String songNotMain = "Headphones only";
const String songNotMainHelp = "Playback is not in the Main mix: the room hears the song only through the players' headphones.";
String rowHelp (const String& player)          { return player + "'s. M mutes it for everyone. The meter shows how loud it is right now."; }
const String clipHelp = "Lit after this channel got too loud and distorted. Click to clear (Option-click: all of them).";
const String mixItself = "The mix itself";
const String levelRow = "Mix level";
const String clickRow = "Click in this mix";
const String notForMain = "Not for the Main mix";
const String on = "On";
const String off = "Off";
String overviewWarning (const String& mix, const String& warning)   { return mix + ": " + warning; }

// the Inspector (I)
const String inspectorName = "Inspector";
const String inspectorHelp = "Details of the selected channel or mix, at the right. Press I.";
const String inspectorEmpty = "Click a channel or a mix to see its details.";
const String channelSection = "Channel";
const String playerLabel = "Player";
const String stateLabel = "State";
const String live = "Live";
const String standbyState = "Standby";
String stateHelp (const String& player)        { return "Whether it sounds. " + player + " chooses which of their instruments is live, from their phone or on the Stage."; }
const String fromLabel = "From";
const String pluginLabel = "Plugin";
const String windowLabel = "Window";
const String openWindow = "Open";
const String openHelp = "Opens the plugin's own window.";
const String noWindow = "No plugin loaded";
String inMix (const String& mix)               { return "In " + (mix == mainMixName ? "the " + mix : mix); }
const String levelLabel = "Level";
const String muteLabel = "Mute";
const String muteTick = "Muted for everyone";
const String eachMix = "In each mix";
const String eachMixHelp = "How loud this channel is in each mix. Drag sideways, double-click for 0 dB, click the number to type.";
String mixSub (bool main, int channels)        { return (main ? String ("What the room hears") : String ("Headphone mix")) + String::fromUTF8 (" \xc2\xb7 ") + channelCount (channels); }
const String playsFrom = "Output";
const String outputsLabel = "All outputs";
const String freeOutput = "Free";
String notConnected (const String& mix)        { return mix + " (unavailable)"; }
String onOne (const String& mix, const String& output)   { return mix + " (" + output + ")"; }
const String outputTableHelp = "Every output on the interface and which mix plays there. Two mixes on one output are heard added together.";
const String levelSection = "Level";
const String moreMeRowHelp = "How much louder this player's own channels are than everyone else's. Change it with More me in the toolbar or in the Send overview.";
const String startAgain = "Start over";
const String limiterOn = "Turning the output down";
const String limiterOff = "Nothing too loud";

// with no players
const String emptyTitle = "No players yet";
const String emptyText = "Each player you add on the Stage gets a channel here for every instrument and microphone, and a headphone mix of their own.";
const String goToStageHelp = "The room, where players are added.";
const String addPlayerHelp = "Add a drummer, guitarist, bassist, keyboard player or singer, or bring back a saved player.";
}
}

namespace
{
int textWidth (const Font& font, const String& text)   { return roundToInt (std::ceil (GlyphArrangement::getStringWidth (font, text))); }
String shortOutput (const String& name)                 { return name.upToFirstOccurrenceOf (" (", false, false); }

/** A channel's name cut to fit a narrow strip (about six characters): the usual names have short forms. */
String shortNameOf (const String& name)
{
    static const StringPairArray usual = []
    {
        StringPairArray a;
        a.set ("Vocals", "Vox");      a.set ("Vocal mic", "Vox");   a.set ("Microphone", "Mic");
        a.set ("Electric", "E-gtr");  a.set ("Acoustic", "Ac-gtr"); a.set ("Keyboard", "Keys");
        return a;
    }();

    const auto number = name.fromLastOccurrenceOf (" ", false, false);
    const auto numbered = number.containsOnly ("0123456789") && number.isNotEmpty() && name.contains (" ");
    const auto stem = numbered ? name.upToLastOccurrenceOf (" ", false, false) : name;
    const auto found = usual.getValue (stem, {});
    const auto base = found.isNotEmpty() ? found : stem.length() <= 6 ? stem : stem.substring (0, 5);
    return numbered ? base + number : base;
}

/** "Input 3" as a narrow strip says it: "In 3". */
String shortInput (const String& name)   { return name.replace ("Inputs ", "In ").replace ("Input ", "In "); }
}

//==============================================================================
/** A button of the mix selector: the player's identity stripe at its left edge, lit when it is the mix shown. */
class MixerPanel::MixButton final : public Component
{
public:
    MixButton (int id, const String& text, Colour c)  : mixId (id), name (text), colour (c)
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    int idealWidth() const   { return textWidth (ui::strong(), name) + 22; }

    void paint (Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto over = isMouseOver() && isEnabled();
        g.setColour (! isEnabled() ? ui::bg3 : lit ? (over ? ui::litHover : ui::lit) : over ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        if (mixId != 0)
        {
            g.setColour (isEnabled() ? colour : colour.withMultipliedAlpha (0.4f));
            g.fillRect (area.withWidth (3.0f).reduced (0.0f, 1.0f).translated (1.0f, 0.0f));
        }

        g.setColour (! isEnabled() ? ui::textOff : lit ? ui::textOnLit : ui::text1);
        g.setFont (ui::strong());
        g.drawText (name, getLocalBounds().withTrimmedLeft (mixId != 0 ? 4 : 0), Justification::centred, true);
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }

    const int mixId;
    const String name;
    const Colour colour;
    bool lit = false;
    std::function<void()> onClick;
};

//==============================================================================
/** MORE ME in the toolbar: a short horizontal fader with a mark at its centre (0 dB: the player's channels as
    loud as everyone else's, on average) and the value as a number that can be typed. -12 to +12; it pins at an
    end if the real value is beyond. No double-click reset: a reset would be a jump, and every change is kept small.
*/
class MixerPanel::MoreMe final : public Component
{
public:
    MoreMe()   { setWantsKeyboardFocus (false); }

    static constexpr float range = 12.0f;
    float value = 0.0f;
    std::function<void (float target)> onChange;

    Rectangle<int> track() const   { return getLocalBounds().withTrimmedRight (fieldWidth + 6); }
    Rectangle<int> field() const   { return getLocalBounds().removeFromRight (fieldWidth); }

    void paint (Graphics& g) override
    {
        const auto on = isEnabled();
        const auto t = track().toFloat();
        const auto well = t.withSizeKeepingCentre (t.getWidth() - 12.0f, 4.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (well, ui::corner);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (well.reduced (0.5f), ui::corner, 1.0f);
        g.setColour (on ? ui::text3 : ui::textOff);
        g.fillRect (Rectangle<float> (well.getCentreX() - 0.5f, t.getCentreY() - 6.0f, 1.0f, 12.0f));   // the centre: as loud as the rest
        const auto x = well.getX() + well.getWidth() * (jlimit (-range, range, value) + range) / (2.0f * range);
        ChannelStrip::drawFaderCap (g, Rectangle<float> (9.0f, 16.0f).withCentre ({ x, t.getCentreY() }), false, dragging, on);

        const auto f = field();
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (f.toFloat(), ui::corner);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (f.toFloat().reduced (0.5f), ui::corner, 1.0f);
        g.setColour (on ? ui::text1 : ui::textOff);
        g.setFont (ui::numbers (11.0f, ui::Weight::medium));
        g.drawText (on ? ChannelStrip::decibels (value) : String::fromUTF8 ("\xe2\x80\x93 dB"), f.reduced (4, 0), Justification::centredRight, false);
    }

    void mouseDown (const MouseEvent& e) override
    {
        dragging = false;
        valueAtDown = value;
        travelled = 0.0f;
        lastX = 0;
        onTrack = track().contains (e.getPosition());
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (! onTrack || ! isEnabled())
            return;

        const auto distance = e.getDistanceFromDragStartX();
        const auto step = distance - lastX;
        lastX = distance;

        if (! dragging && std::abs (distance) < 2)
            return;

        dragging = true;
        travelled += (float) step / (float) jmax (20, track().getWidth() - 12) * 2.0f * range * (e.mods.isShiftDown() ? 0.1f : 1.0f);
        const auto target = std::round ((valueAtDown + travelled) * 10.0f) / 10.0f;

        if (onChange != nullptr && ! approximatelyEqual (target, value))
            onChange (target);
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto was = std::exchange (dragging, false);
        repaint();

        if (was || ! isEnabled() || ! field().contains (e.getPosition()))
            return;

        // the number: type a value; Return accepts, Escape cancels
        editor = std::make_unique<TextEditor>();
        editor->setFont (ui::numbers (11.0f, ui::Weight::medium));
        editor->setJustification (Justification::centredRight);
        editor->setColour (TextEditor::backgroundColourId, ui::bg0);
        editor->setColour (TextEditor::outlineColourId, ui::sel);
        editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        editor->setText (ChannelStrip::decibels (value, false), false);
        editor->setBounds (field());
        addAndMakeVisible (*editor);
        editor->selectAll();
        editor->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<MoreMe> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->editor == nullptr)
                    return;

                const auto text = safe->editor->getText();
                safe->editor.reset();
                float db = 0.0f;

                if (keep && ChannelStrip::parseDecibels (text, db) && safe->onChange != nullptr)
                    safe->onChange (jlimit (-range, range, db));
            });
        };

        editor->onReturnKey = [finish] { finish (true); };
        editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
    }

private:
    static constexpr int fieldWidth = 62;
    std::unique_ptr<TextEditor> editor;
    bool dragging = false, onTrack = false;
    float valueAtDown = 0.0f, travelled = 0.0f;
    int lastX = 0;
};

//==============================================================================
/** What scrolls sideways: the strips. */
class MixerPanel::Content final : public Component
{
public:
    struct Head { Rectangle<int> area; String name; Colour colour; int ownerId = 0; bool folded = false, hasMix = false; };
    std::vector<Head> heads;
    std::function<void (int ownerId)> onOpenMix, onFold;

    static Rectangle<int> arrowOf (const Head& head)   { return head.area.withTrimmedLeft (3).withWidth (16); }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);

        for (const auto& head : heads)
        {
            auto area = head.area;
            g.setColour (ui::bg3);
            g.fillRect (area);
            g.setColour (ui::lineDark);
            g.fillRect (area.removeFromBottom (1));
            g.fillRect (area.removeFromRight (1));
            g.setColour (head.colour);
            g.fillRect (area.removeFromLeft (3));

            // the fold arrow: pointing down while the group is open, right while it is folded
            const auto arrow = arrowOf (head).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
            Path p;

            if (head.folded)   p.addTriangle (arrow.getX() + 1.5f, arrow.getY(), arrow.getRight() - 0.5f, arrow.getCentreY(), arrow.getX() + 1.5f, arrow.getBottom());
            else               p.addTriangle (arrow.getX(), arrow.getY() + 1.5f, arrow.getRight(), arrow.getY() + 1.5f, arrow.getCentreX(), arrow.getBottom() - 0.5f);

            g.setColour (over == head.ownerId ? ui::text1 : ui::text3);
            g.fillPath (p);
            area.removeFromLeft (16);
            g.setColour (ui::text1);
            g.setFont (ui::font (11.0f, ui::Weight::bold));
            g.drawText (head.name, area.withTrimmedRight (4), Justification::centredLeft, true);
        }
    }

    const Head* headAt (Point<int> p) const
    {
        for (const auto& head : heads)
            if (head.area.contains (p))
                return &head;

        return nullptr;
    }

    void mouseMove (const MouseEvent& e) override
    {
        auto* head = headAt (e.getPosition());
        const auto onArrow = head != nullptr && arrowOf (*head).contains (e.getPosition());
        const auto now = onArrow ? head->ownerId : INT_MIN;

        if (now != over)
        {
            over = now;
            repaint();
        }

        getProperties().set (ui::helpNameId, head != nullptr ? head->name : String());
        getProperties().set (ui::helpTextId, head == nullptr ? String()
                                           : head->folded ? words::foldedHeadHelp (head->name)
                                           : head->hasMix ? words::groupHelp (head->name)
                                           : words::roomHelp);
    }

    void mouseExit (const MouseEvent&) override
    {
        over = INT_MIN;
        repaint();
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (auto* head = headAt (e.getPosition()); head != nullptr && arrowOf (*head).contains (e.getPosition()) && onFold != nullptr)
            onFold (head->ownerId);
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (auto* head = headAt (e.getPosition()); head != nullptr && ! arrowOf (*head).contains (e.getPosition()) && onOpenMix != nullptr)
            onOpenMix (head->ownerId);
    }

private:
    int over = INT_MIN;   // the group whose arrow is under the mouse
};

//==============================================================================
/** THE SEND OVERVIEW (spec 1.7): every channel's level in every mix, as one grid. Rows are channels under their
    player's head, columns are mixes (the Main mix, then each player who has one), and under them the rows of the
    mix itself. Every cell is drawn here; it holds no values of its own and reads the engine each time it paints.
*/
class MixerPanel::Overview final : public Component
{
public:
    explicit Overview (MixerPanel& p)  : panel (p)   { setWantsKeyboardFocus (false); }

    enum class Kind { head, channel, footHead, moreMe, level, click, output };
    struct Line { Kind kind; int channel = -1; int groupId = 0; int y = 0, h = 0; };

    static constexpr int headerHeight = 40, rowHeight = 26, headHeight = 20, rowHeadWidth = 280, minColumn = 110;

    std::vector<Line> lines;
    Array<int> columns;          // mix ids: 0 for the Main mix, then the players who have a mix
    int selLine = -1, selCol = 0;

    // --- the shape: one line per group head and channel, then the mix itself
    void rebuild()
    {
        lines.clear();
        auto y = headerHeight;
        const auto add = [&] (Kind k, int channel, int groupId, int h) { lines.push_back ({ k, channel, groupId, y, h }); y += h; };

        for (const auto& group : panel.groups)
        {
            add (Kind::head, -1, group.ownerId, headHeight);

            for (const auto index : group.channels)
                add (Kind::channel, index, group.ownerId, rowHeight);
        }

        add (Kind::footHead, -1, 0, headHeight);
        add (Kind::moreMe, -1, 0, rowHeight);
        add (Kind::level, -1, 0, rowHeight);
        add (Kind::click, -1, 0, rowHeight);
        add (Kind::output, -1, 0, rowHeight);

        columns.clearQuick();
        columns.add (0);
        columns.addArray (panel.sendTargets);
        selCol = jlimit (0, columns.size() - 1, selCol);

        if (! isPositiveAndBelow (selLine, (int) lines.size()) || ! selectable (lines[(size_t) selLine]))
            selLine = -1;
    }

    int heightNeeded() const   { return lines.empty() ? headerHeight : lines.back().y + lines.back().h + 1; }
    int widthNeeded() const    { return rowHeadWidth + columns.size() * minColumn; }
    int columnWidth() const    { return columns.isEmpty() ? minColumn : jmax (minColumn, (getWidth() - rowHeadWidth) / columns.size()); }

    Rectangle<int> cellArea (int line, int col) const
    {
        const auto& l = lines[(size_t) line];
        return { rowHeadWidth + col * columnWidth(), l.y, columnWidth(), l.h };
    }

    static bool selectable (const Line& l)   { return l.kind != Kind::head && l.kind != Kind::footHead; }

    // --- what a cell holds
    const Channel* channelOf (const Line& l) const   { return l.kind == Kind::channel ? &panel.channels[(size_t) l.channel] : nullptr; }

    /** The level in a cell, if it is a level (a channel in a mix, More me, the mix level). */
    bool valueAt (const Line& l, int col, float& db) const
    {
        const auto mixId = columns[col];
        auto* listener = mixId != 0 ? panel.engine.find (mixId) : nullptr;

        if (mixId != 0 && listener == nullptr)
            return false;

        switch (l.kind)
        {
            case Kind::channel:
            {
                const auto& ch = *channelOf (l);

                if (listener != nullptr)   { db = panel.engine.sendDb (*listener, ch.id); return true; }
                if (auto* c = panel.engine.find (ch.id))   { db = c->gainDb; return true; }
                return false;   // (the Song has no level in the Main mix)
            }
            case Kind::moreMe:   if (listener == nullptr) return false; db = panel.moreMe (mixId); return true;
            case Kind::level:    db = listener != nullptr ? listener->mixLevelDb : panel.engine.masterDb; return true;
            case Kind::head: case Kind::footHead: case Kind::click: case Kind::output: default: return false;
        }
    }

    /** Sets a level cell, through the same engine setters as the strips. */
    void setValue (const Line& l, int col, float db)
    {
        const auto mixId = columns[col];
        auto* listener = mixId != 0 ? panel.engine.find (mixId) : nullptr;

        if (l.kind == Kind::channel)
        {
            const auto& ch = *channelOf (l);

            if (listener != nullptr)                        panel.engine.setSendDb (*listener, ch.id, db);
            else if (auto* c = panel.engine.find (ch.id))   panel.engine.setGainDb (*c, db);
        }
        else if (l.kind == Kind::level)
        {
            if (listener != nullptr)   panel.engine.setMixLevelDb (*listener, db);
            else                       panel.engine.setMasterDb (db);
        }
        else if (l.kind == Kind::moreMe && listener != nullptr)
        {
            panel.say (panel.setMoreMe (mixId, db));
        }

        panel.later();
        repaint();
    }

    /** A click on a cell that is not a level: Click toggles, Output opens its menu. */
    void act (int line, int col)
    {
        const auto& l = lines[(size_t) line];
        auto* listener = columns[col] != 0 ? panel.engine.find (columns[col]) : nullptr;

        if (l.kind == Kind::click && listener != nullptr)
        {
            panel.engine.setMixClick (*listener, ! listener->mixClick);
            panel.later();
            repaint();
        }
        else if (l.kind == Kind::output)
        {
            panel.showOutputMenu (columns[col], localAreaToGlobal (cellArea (line, col)));
        }
    }

    bool isLevel (const Line& l, int col) const   { float db; return valueAt (l, col, db); }

    // --- drawing
    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg2);
        const auto colW = columnWidth();
        const auto right = rowHeadWidth + columns.size() * colW;

        // the column heads: each mix's name under its identity colour, and its output, or what stops it being heard
        {
            auto corner = Rectangle<int> (0, 0, rowHeadWidth, headerHeight);
            g.setColour (ui::bg3);
            g.fillRect (0, 0, right, headerHeight);
            g.setColour (ui::text1);
            g.setFont (ui::font (13.0f, ui::Weight::bold));
            g.drawText (words::cornerName, corner.reduced (8, 0).withTrimmedTop (5).withHeight (17), Justification::centredLeft, false);
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (words::cornerSub, corner.reduced (8, 0).withTrimmedTop (22).withHeight (14), Justification::centredLeft, true);

            for (int col = 0; col < columns.size(); ++col)
            {
                const auto mixId = columns[col];
                auto* owner = mixId != 0 ? panel.engine.find (mixId) : nullptr;
                auto area = Rectangle<int> (rowHeadWidth + col * colW, 0, colW, headerHeight);
                g.setColour (owner != nullptr ? panel.colourOf (*owner) : ui::text3);
                g.fillRect (area.removeFromTop (3));
                area = area.reduced (8, 0);
                g.setColour (mixId == panel.selectedMix ? ui::sel : ui::text1);
                g.setFont (ui::font (13.0f, ui::Weight::bold));
                g.drawText (panel.mixName (mixId), area.removeFromTop (18), Justification::centredLeft, true);
                const auto warning = panel.outputWarning (mixId);
                const auto output = panel.outputOf (mixId);
                g.setFont (ui::small());

                if (warning.isNotEmpty())
                {
                    g.setColour (ui::warn);
                    g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) area.getX() + 3.0f, (float) area.getY() + 7.0f }));
                    const auto fits = textWidth (ui::small(), warning) <= area.getWidth() - 10;
                    g.drawText (fits || warning != words::mixOff ? warning : words::noOutputShort, area.withTrimmedLeft (10).withHeight (14), Justification::centredLeft, true);
                }
                else
                {
                    g.setColour (ui::text3);
                    const auto width = output >= 0 && ! Engine::isStereoOutput (output) ? words::widthOne : words::widthStereo;
                    g.drawText (shortOutput (Engine::outputName (output)) + String::fromUTF8 (" \xc2\xb7 ") + width, area.withHeight (14), Justification::centredLeft, true);
                }
            }

            g.setColour (ui::lineDark);
            g.fillRect (0, headerHeight - 1, right, 1);
        }

        for (int i = 0; i < (int) lines.size(); ++i)
        {
            const auto& l = lines[(size_t) i];
            const auto row = Rectangle<int> (0, l.y, right, l.h);

            if (l.kind == Kind::head || l.kind == Kind::footHead)
            {
                g.setColour (ui::bg3);
                g.fillRect (row);
                g.setColour (ui::lineDark);
                g.fillRect (row.withTop (row.getBottom() - 1));
                auto text = row.withWidth (rowHeadWidth);

                if (l.kind == Kind::head)
                {
                    for (const auto& group : panel.groups)
                        if (group.ownerId == l.groupId)
                        {
                            g.setColour (group.colour);
                            g.fillRect (text.removeFromLeft (3));
                            g.setColour (ui::text1);
                            g.setFont (ui::font (11.0f, ui::Weight::bold));
                            g.drawText (group.name, text.reduced (6, 0), Justification::centredLeft, true);
                        }
                }
                else
                {
                    g.setColour (ui::text2);
                    g.setFont (ui::font (11.0f, ui::Weight::bold));
                    g.drawText (words::mixItself, text.reduced (8, 0), Justification::centredLeft, true);
                }

                continue;
            }

            paintRowHead (g, l);

            for (int col = 0; col < columns.size(); ++col)
                paintCell (g, i, col);

            g.setColour (ui::lineSoft);
            g.fillRect (row.withTop (row.getBottom() - 1));
        }

        // the column lines
        g.setColour (ui::lineSoft);

        for (int col = 0; col <= columns.size(); ++col)
            g.fillRect (rowHeadWidth + col * colW - 1, 0, 1, heightNeeded());
    }

    Rectangle<int> muteArea (const Line& l) const    { return { rowHeadWidth - 92, l.y + 5, 16, 16 }; }
    Rectangle<int> meterArea (const Line& l) const   { return { rowHeadWidth - 66, l.y + 10, 56, 6 }; }
    Rectangle<int> clipArea (const Line& l) const    { return meterArea (l).withWidth (4).translated (-7, 0); }

    void paintRowHead (Graphics& g, const Line& l)
    {
        auto area = Rectangle<int> (0, l.y, rowHeadWidth, l.h - 1);
        g.setFont (ui::small());

        if (l.kind != Kind::channel)
        {
            g.setColour (ui::text2);
            const auto label = l.kind == Kind::moreMe ? words::moreMeName : l.kind == Kind::level ? words::levelRow
                             : l.kind == Kind::click ? words::clickRow : words::outputName;
            g.drawText (label, area.reduced (11, 0), Justification::centredLeft, true);
            return;
        }

        const auto& ch = *channelOf (l);
        auto* c = panel.engine.find (ch.id);
        const auto dim = c != nullptr && (c->muted || c->standby);
        g.setColour (ch.colour);
        g.fillRect (area.removeFromLeft (3));
        area.removeFromLeft (6);
        g.setColour (dim ? ui::text1.withAlpha (0.45f) : ui::text1);
        g.setFont (ui::font (12.0f, ui::Weight::bold));
        g.drawText (ch.name, area.removeFromLeft (74), Justification::centredLeft, true);

        String sub;

        if (c == nullptr)          sub = words::songSource;
        else if (c->standby)       sub = words::standby;
        else if (c->muted)         sub = words::mutedForEveryone;
        else if (c->plugin)        sub = c->plugin->name;
        else                       sub = words::noSound;

        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (sub, area.withRight (muteArea (l).getX() - 6), Justification::centredLeft, true);

        if (c != nullptr)
        {
            ChannelStrip::Letter m;
            m.letter = "M";
            m.lit = ui::mute;
            m.dim = ui::muteDim;
            m.state = c->muted ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
            m.enabled = ! c->standby;
            ChannelStrip::drawLetter (g, muteArea (l), m, false);

            const auto meter = meterArea (l).toFloat();
            const auto level = c->standby ? 0.0f : c->level;
            ui::drawMeter (g, meter, ui::meterPosition (level), false);

            if (dim)
            {
                g.setColour (ui::bg2.withAlpha (0.55f));
                g.fillRect (meter);
            }

            g.setColour (clipped.count (ch.id) > 0 ? ui::rec : ui::bg4);
            g.fillRect (clipArea (l));
        }
    }

    void paintCell (Graphics& g, int line, int col)
    {
        const auto& l = lines[(size_t) line];
        const auto area = cellArea (line, col);
        const auto mixId = columns[col];
        auto* listener = mixId != 0 ? panel.engine.find (mixId) : nullptr;
        auto* ch = channelOf (l);
        auto* c = ch != nullptr ? panel.engine.find (ch->id) : nullptr;
        const auto me = ch != nullptr && listener != nullptr && ch->ownerId == listener->id;
        const auto dim = c != nullptr && (c->muted || c->standby);
        const auto selected = line == selLine && col == selCol;

        if (me)
        {
            g.setColour (panel.colourOf (*listener).withAlpha (0.10f));
            g.fillRect (area);
        }

        auto box = area.reduced (6, 4);

        if (typingAt == std::make_pair (line, col))
            return;

        float db = 0.0f;

        if (valueAt (l, col, db))
        {
            if (l.kind == Kind::moreMe)
            {
                // More me: a track with its centre mark (as loud as the rest), -12 to +12
                g.setColour (ui::bg1);
                g.fillRoundedRectangle (box.toFloat(), ui::corner);
                const auto centre = (float) box.getX() + (float) box.getWidth() * 0.5f;
                const auto at = (float) box.getX() + (float) box.getWidth() * (jlimit (-12.0f, 12.0f, db) + 12.0f) / 24.0f;
                g.setColour (ui::bg5);
                g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (centre, at), (float) box.getY(), jmax (centre, at), (float) box.getBottom()));
                g.setColour (ui::text3);
                g.fillRect (Rectangle<float> (centre - 0.5f, (float) box.getBottom() - 3.0f, 1.0f, 3.0f));
                g.setColour (ui::text1);
                g.setFont (ui::numbers (11.0f));
                g.drawText (ChannelStrip::decibels (db), box.reduced (4, 0), Justification::centredRight, false);
            }
            else
            {
                ChannelStrip::Row row;
                row.kind = ChannelStrip::Row::Kind::send;
                row.value = db;
                row.enabled = ! dim;
                row.tag = me ? words::me : String();
                row.colour = me ? panel.colourOf (*listener) : Colours::transparentBlack;
                row.current = selected;
                ChannelStrip::drawSend (g, box, row, false, over == std::make_pair (line, col));

                if (dim)
                {
                    g.setColour (ui::bg2.withAlpha (0.55f));
                    g.fillRect (box);
                }
            }
        }
        else
        {
            String text;
            auto colour = ui::text3;

            if (l.kind == Kind::channel)                   text = words::songNotMain;
            else if (l.kind == Kind::moreMe)                text = words::notForMain;
            else if (l.kind == Kind::click)
            {
                text = listener == nullptr ? words::notForMain : listener->mixClick ? words::on : words::off;
                colour = listener != nullptr ? ui::text1 : ui::text3;

                if (listener != nullptr)
                {
                    // a tick box, as on the mix's strip
                    auto tick = box.removeFromLeft (14).withSizeKeepingCentre (12, 12).toFloat();
                    g.setColour (listener->mixClick ? ui::lit : ui::bg0);
                    g.fillRoundedRectangle (tick, 2.0f);
                    g.setColour (ui::lineCtl);
                    g.drawRoundedRectangle (tick.reduced (0.5f), 2.0f, 1.0f);
                    box.removeFromLeft (4);
                }
            }
            else if (l.kind == Kind::output)
            {
                const auto output = panel.outputOf (mixId);
                const auto warning = panel.outputWarning (mixId);
                text = output < 0 ? words::outputOff : shortOutput (Engine::outputName (output))
                                                       + String::fromUTF8 (" \xc2\xb7 ") + (Engine::isStereoOutput (output) ? words::widthStereo : words::widthOne);
                colour = warning.isNotEmpty() ? ui::warn : ui::text1;
                g.setColour (over == std::make_pair (line, col) ? ui::bg5 : ui::bg4);
                g.fillRoundedRectangle (box.toFloat(), ui::corner);
                g.setColour (ui::text3);
                const auto arrow = box.removeFromRight (14).toFloat().withSizeKeepingCentre (7.0f, 4.0f);
                Path p;
                p.addTriangle (arrow.getX(), arrow.getY(), arrow.getRight(), arrow.getY(), arrow.getCentreX(), arrow.getBottom());
                g.fillPath (p);
                box.removeFromLeft (6);
            }

            g.setColour (colour);
            g.setFont (ui::small());
            g.drawText (text, box, Justification::centredLeft, true);
        }

        if (selected)
        {
            g.setColour (ui::sel);
            g.drawRect (area.reduced (3, 2), 1);
        }
    }

    // --- the meters move: only their column is redrawn, thirty times a second
    void tick()
    {
        for (const auto& l : lines)
            if (auto* ch = channelOf (l))
                if (auto* c = panel.engine.find (ch->id); c != nullptr && c->level >= 1.0f)
                    clipped.insert (ch->id);

        repaint (rowHeadWidth - 74, headerHeight, 74, getHeight() - headerHeight);
    }

    // --- the mouse
    bool cellAt (Point<int> p, int& line, int& col) const
    {
        if (p.x < rowHeadWidth || columns.isEmpty())
            return false;

        col = (p.x - rowHeadWidth) / columnWidth();

        if (col >= columns.size())
            return false;

        for (int i = 0; i < (int) lines.size(); ++i)
            if (selectable (lines[(size_t) i]) && p.y >= lines[(size_t) i].y && p.y < lines[(size_t) i].y + lines[(size_t) i].h)
            {
                line = i;
                return true;
            }

        return false;
    }

    int columnHeadAt (Point<int> p) const
    {
        if (p.y >= headerHeight || p.x < rowHeadWidth)
            return -1;

        const auto col = (p.x - rowHeadWidth) / columnWidth();
        return col < columns.size() ? col : -1;
    }

    const Line* rowHeadAt (Point<int> p) const
    {
        if (p.x >= rowHeadWidth)
            return nullptr;

        for (const auto& l : lines)
            if (l.kind == Kind::channel && p.y >= l.y && p.y < l.y + l.h)
                return &l;

        return nullptr;
    }

    void mouseMove (const MouseEvent& e) override
    {
        int line = -1, col = -1;
        const auto now = cellAt (e.getPosition(), line, col) ? std::make_pair (line, col) : std::make_pair (-1, -1);

        if (now != over)
        {
            over = now;
            repaint();
        }

        String name, text;

        if (now.first >= 0)
        {
            describe (now.first, now.second, name, text);
        }
        else if (const auto head = columnHeadAt (e.getPosition()); head >= 0)
        {
            name = panel.mixName (columns[head]);
            text = words::columnHelp (name) + panel.warningHelp (columns[head]);
        }
        else if (auto* l = rowHeadAt (e.getPosition()))
        {
            const auto& ch = *channelOf (*l);
            name = ch.name;

            if (ch.id == Engine::studioChannelId)                       text = words::songMainHelp;
            else if (clipArea (*l).expanded (4, 6).contains (e.getPosition()))   { name = words::muteName; text = words::clipHelp; }
            else if (muteArea (*l).expanded (2).contains (e.getPosition()))      { name = words::muteName; text = words::muteHelp; }
            else                                                         text = words::rowHelp (ch.player);
        }

        getProperties().set (ui::helpNameId, name);
        getProperties().set (ui::helpTextId, text);
    }

    void mouseExit (const MouseEvent&) override
    {
        over = { -1, -1 };
        repaint();
    }

    void describe (int line, int col, String& name, String& text) const
    {
        const auto& l = lines[(size_t) line];
        const auto mixId = columns[col];
        auto* listener = mixId != 0 ? panel.engine.find (mixId) : nullptr;
        const auto mix = panel.mixName (mixId);

        if (auto* ch = channelOf (l))
        {
            name = ch->name + " in " + mix;

            if (ch->id == Engine::studioChannelId)
                text = listener != nullptr ? words::songMixHelp (listener->name) + words::cellKeys : words::songNotMainHelp;
            else
                text = listener != nullptr ? words::cellMixHelp (ch->name, ch->player, listener->name, ch->ownerId == listener->id) : words::cellMainHelp (ch->name, ch->player);
        }
        else if (l.kind == Kind::moreMe)
        {
            name = words::moreMeName + (listener != nullptr ? " in " + mix : String());
            text = listener != nullptr ? words::moreMeHelp (listener->name) : words::moreMeOff;
        }
        else if (l.kind == Kind::level)
        {
            name = listener != nullptr ? words::mixFaderName (listener->name) : words::mainFaderName;
            text = (listener != nullptr ? words::mixFaderHelp (listener->name) : words::mainFaderHelp) + words::cellKeys;
        }
        else if (l.kind == Kind::click)
        {
            name = words::click;
            text = listener != nullptr ? words::clickHelp (listener->name) : words::notForMain + ".";
        }
        else if (l.kind == Kind::output)
        {
            name = words::outputName;
            const auto warning = panel.outputWarning (mixId);
            text = words::outputHelp (listener != nullptr ? listener->name : String()) + panel.warningHelp (mixId);
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        endTyping (false);
        pressed = { -1, -1 };
        dragging = false;

        if (auto* l = rowHeadAt (e.getPosition()))
        {
            if (auto* c = panel.engine.find (channelOf (*l)->id))
            {
                if (clipArea (*l).expanded (4, 6).contains (e.getPosition()))
                {
                    if (e.mods.isAltDown())   clipped.clear();
                    else                      clipped.erase (c->id);
                }
                else if (muteArea (*l).expanded (2).contains (e.getPosition()) && ! c->standby)
                {
                    panel.engine.setMuted (*c, ! c->muted);
                    panel.later();
                }
            }

            repaint();
            return;
        }

        int line = -1, col = -1;

        if (! cellAt (e.getPosition(), line, col))
            return;

        select (line, col);
        pressed = { line, col };
        float db = 0.0f;
        hasValue = valueAt (lines[(size_t) line], col, db);
        valueAtDown = db;
        travelled = 0.0f;
        lastX = 0;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (pressed.first < 0 || ! hasValue)
            return;

        const auto distance = e.getDistanceFromDragStartX();
        const auto stepX = distance - lastX;
        lastX = distance;

        if (! dragging && std::abs (distance) < 2)
            return;

        dragging = true;
        const auto& l = lines[(size_t) pressed.first];
        const auto width = (float) jmax (20, cellArea (pressed.first, pressed.second).getWidth() - 12);
        travelled += (float) stepX / width * (e.mods.isShiftDown() ? 0.1f : 1.0f);
        const auto value = l.kind == Kind::moreMe ? std::round ((valueAtDown + travelled * 24.0f) * 10.0f) / 10.0f
                                                  : std::round (ChannelStrip::dbAt (ChannelStrip::positionOf (valueAtDown) + travelled) * 10.0f) / 10.0f;
        float now = 0.0f;

        if (valueAt (l, pressed.second, now) && ! approximatelyEqual (value, now))
            setValue (l, pressed.second, value);
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto was = std::exchange (pressed, std::make_pair (-1, -1));
        const auto moved = std::exchange (dragging, false);

        if (was.first < 0 || moved || e.getNumberOfClicks() > 1)
            return;

        int line = -1, col = -1;

        if (! cellAt (e.getPosition(), line, col) || std::make_pair (line, col) != was)
            return;

        if (hasValue)
        {
            if (e.x >= cellArea (line, col).getRight() - 40)   // the number: type a value
                typeValue();
        }
        else
        {
            act (line, col);
        }
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (const auto head = columnHeadAt (e.getPosition()); head >= 0)
        {
            if (onOpenMix != nullptr)
                onOpenMix (columns[head]);

            return;
        }

        int line = -1, col = -1;

        if (cellAt (e.getPosition(), line, col) && lines[(size_t) line].kind != Kind::moreMe && isLevel (lines[(size_t) line], col))   // (More me has no reset: every change is kept small)
        {
            endTyping (false);
            setValue (lines[(size_t) line], col, 0.0f);
        }
    }

    // --- the keys: arrows move the selected cell, Return types (or acts on a cell that is not a level)
    void select (int line, int col)
    {
        selLine = line;
        selCol = col;
        repaint();

        if (onSelectCell != nullptr)
            onSelectCell (cellArea (line, col));
    }

    void move (int dLine, int dCol)
    {
        if (lines.empty() || columns.isEmpty())
            return;

        if (selLine < 0)
        {
            for (int i = 0; i < (int) lines.size(); ++i)
                if (selectable (lines[(size_t) i]))
                    return select (i, 0);

            return;
        }

        auto line = selLine;

        if (dLine != 0)
            for (auto i = selLine + dLine; isPositiveAndBelow (i, (int) lines.size()); i += dLine)
                if (selectable (lines[(size_t) i]))
                {
                    line = i;
                    break;
                }

        select (line, jlimit (0, columns.size() - 1, selCol + dCol));
    }

    void returnKey()
    {
        if (selLine < 0)
            return;

        if (isLevel (lines[(size_t) selLine], selCol))   typeValue();
        else                                             act (selLine, selCol);
    }

    void typeValue()
    {
        if (selLine < 0)
            return;

        float db = 0.0f;

        if (! valueAt (lines[(size_t) selLine], selCol, db))
            return;

        endTyping (false);
        typingAt = { selLine, selCol };
        editor = std::make_unique<TextEditor>();
        editor->setFont (ui::numbers (11.0f, ui::Weight::medium));
        editor->setJustification (Justification::centredRight);
        editor->setIndents (4, 3);
        editor->setColour (TextEditor::backgroundColourId, ui::bg0);
        editor->setColour (TextEditor::outlineColourId, ui::sel);
        editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        editor->setText (ChannelStrip::decibels (db, false), false);
        editor->setBounds (cellArea (selLine, selCol).reduced (6, 4));
        addAndMakeVisible (*editor);
        editor->selectAll();
        editor->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<Overview> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep] { if (safe != nullptr) safe->endTyping (keep); });
        };

        editor->onReturnKey = [finish] { finish (true); };
        editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
        repaint();
    }

    void endTyping (bool keep)
    {
        if (editor == nullptr)
            return;

        const auto text = editor->getText();
        const auto at = std::exchange (typingAt, std::make_pair (-1, -1));
        editor.reset();
        float db = 0.0f;

        if (keep && isPositiveAndBelow (at.first, (int) lines.size()) && at.second < columns.size() && ChannelStrip::parseDecibels (text, db))
            setValue (lines[(size_t) at.first], at.second, db);

        if (auto* parent = findParentComponentOfClass<MixerPanel>())
            parent->grabKeyboardFocus();   // (so the arrow keys go on moving the cell)

        repaint();
    }

    int lineOfChannel (int id) const
    {
        for (int i = 0; i < (int) lines.size(); ++i)
            if (auto* ch = channelOf (lines[(size_t) i]); ch != nullptr && ch->id == id)
                return i;

        return -1;
    }

    int lineOfKind (Kind k) const
    {
        for (int i = 0; i < (int) lines.size(); ++i)
            if (lines[(size_t) i].kind == k)
                return i;

        return -1;
    }

    std::function<void (int mixId)> onOpenMix;
    std::function<void (Rectangle<int>)> onSelectCell;   // (so the cell can be scrolled into sight)

private:
    MixerPanel& panel;
    std::pair<int, int> over { -1, -1 }, pressed { -1, -1 }, typingAt { -1, -1 };
    bool dragging = false, hasValue = false;
    float valueAtDown = 0.0f, travelled = 0.0f;
    int lastX = 0;
    std::set<int> clipped;       // channels whose clip light is on
    std::unique_ptr<TextEditor> editor;
};

//==============================================================================
MixerPanel::MixerPanel (Engine& e)  : engine (e)
{
    setWantsKeyboardFocus (true);
    content = std::make_unique<Content>();
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (false, true, false, true);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    addAndMakeVisible (masterStrip);
    masterStrip.size = ChannelStrip::Size::master;

    for (auto* b : { &wideButton, &narrowButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
        ui::setHelp (*b, words::widthName, words::widthHelp);
    }

    wideButton.setConnectedEdges (Button::ConnectedOnRight);
    narrowButton.setConnectedEdges (Button::ConnectedOnLeft);
    wideButton.onClick = [this] { narrow = false; later(); update(); };
    narrowButton.onClick = [this] { narrow = true; later(); update(); };

    inputPicker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (inputTarget); });

    content->onOpenMix = [this] (int ownerId)
    {
        if (const auto i = mixIds.indexOf (ownerId); i >= 0 && mixButtons[i]->isEnabled())
            selectMix (ownerId);
    };

    content->onFold = [this] (int groupId) { setFolded (groupId, folded.count (groupId) == 0); };

    // the Send overview: a grid in its own viewport, in the strips' place
    overview = std::make_unique<Overview> (*this);
    overviewPort.setViewedComponent (overview.get(), false);
    overviewPort.setScrollBarsShown (true, true, false, false);
    overviewPort.setScrollBarThickness (8);
    addChildComponent (overviewPort);
    overview->onOpenMix = [this] (int mixId)
    {
        if (const auto i = mixIds.indexOf (mixId); i >= 0 && mixButtons[i]->isEnabled())
        {
            showOverview (false);
            selectMix (mixId);
        }
    };
    overview->onSelectCell = [this] (Rectangle<int> cell)
    {
        const auto view = overviewPort.getViewArea();
        auto x = view.getX(), y = view.getY();

        if (cell.getRight() > view.getRight())    x = cell.getRight() - view.getWidth();
        if (cell.getX() < view.getX())            x = jmax (0, cell.getX() - Overview::rowHeadWidth);
        if (cell.getBottom() > view.getBottom())  y = cell.getBottom() - view.getHeight();
        if (cell.getY() < view.getY())            y = jmax (0, cell.getY() - Overview::headerHeight);

        overviewPort.setViewPosition (x, y);
    };

    for (auto* b : { &stripsButton, &overviewButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
        ui::setHelp (*b, words::overviewView, words::viewHelp);
    }

    stripsButton.setConnectedEdges (Button::ConnectedOnRight);
    overviewButton.setConnectedEdges (Button::ConnectedOnLeft);
    stripsButton.onClick = [this] { showOverview (false); };
    overviewButton.onClick = [this] { showOverview (true); };

    moreMeControl = std::make_unique<MoreMe>();
    addAndMakeVisible (*moreMeControl);
    moreMeControl->onChange = [this] (float target)
    {
        say (setMoreMe (selectedMix, target));
        update();
    };

    addAndMakeVisible (copyButton);
    copyButton.setWantsKeyboardFocus (false);
    copyButton.onClick = [this] { showCopyMenu(); };

    addChildComponent (backButton);
    backButton.setWantsKeyboardFocus (false);
    ui::setHelp (backButton, words::backToMain, words::backHelp);
    backButton.onClick = [this] { selectMix (0); };

    addChildComponent (stageButton);
    addChildComponent (addButton);
    ui::setStyle (stageButton, "primary");
    ui::setHelp (stageButton, "Go to Stage", words::goToStageHelp);
    ui::setHelp (addButton, "Add player", words::addPlayerHelp);
    stageButton.onClick = [this] { if (onGoToStage != nullptr) onGoToStage(); };
    addButton.onClick = [this] { if (onAddPlayer != nullptr) onAddPlayer(); };

    // the mix's own strip: in the Main mix the Output master, in a player's mix that mix's level
    masterStrip.readLevel = [this]
    {
        auto* owner = mixOwner();
        return owner != nullptr ? owner->mixMeter : engine.masterLevel;
    };

    masterStrip.onFader = [this] (float db)
    {
        if (auto* owner = mixOwner())   engine.setMixLevelDb (*owner, db);
        else                            engine.setMasterDb (db);

        later();
    };

    masterStrip.onRow = [this] (int section, int row, bool)
    {
        if (section != 0)
            return;

        const auto& r = masterStrip.sections[0].rows.getReference (row);

        if (r.kind == ChannelStrip::Row::Kind::slot)
        {
            showOutputMenu (selectedMix, masterStrip.rowArea (0, row) + masterStrip.getScreenPosition());
        }
        else if (r.kind == ChannelStrip::Row::Kind::tick)
        {
            if (auto* owner = mixOwner())
                engine.setMixClick (*owner, ! owner->mixClick);

            later();
        }
    };

    masterStrip.onSelect = [this] (bool) { select (-1); };   // (the mix itself: the Inspector shows it)

    // the Inspector: one strip laid out as a panel; what each row does is kept beside it by fillInspector
    inspector.size = ChannelStrip::Size::panel;
    inspector.hasFader = inspector.hasMeter = false;
    inspectorPort.setViewedComponent (&inspector, false);
    inspectorPort.setScrollBarsShown (true, false, false, false);
    inspectorPort.setScrollBarThickness (8);
    addChildComponent (inspectorPort);
    addAndMakeVisible (inspectorButton);
    inspectorButton.setWantsKeyboardFocus (false);
    ui::setHelp (inspectorButton, words::inspectorName, words::inspectorHelp);
    inspectorButton.onClick = [this] { showInspector (! inspectorShown); };

    inspector.onRow = [this] (int section, int row, bool doubleClick)
    {
        if (isPositiveAndBelow (section, (int) inspectorClicks.size()) && isPositiveAndBelow (row, (int) inspectorClicks[(size_t) section].size()))
            if (auto f = inspectorClicks[(size_t) section][(size_t) row])
                f (doubleClick, inspector.rowArea (section, row) + inspector.getScreenPosition());
    };

    inspector.onRowValue = [this] (int section, int row, float value)
    {
        if (isPositiveAndBelow (section, (int) inspectorValues.size()) && isPositiveAndBelow (row, (int) inspectorValues[(size_t) section].size()))
            if (auto f = inspectorValues[(size_t) section][(size_t) row])
                f (value);
    };
}

MixerPanel::~MixerPanel()
{
    viewport.setViewedComponent (nullptr, false);
}

//==============================================================================
Member* MixerPanel::mixOwner() const   { return selectedMix != 0 ? engine.find (selectedMix) : nullptr; }

String MixerPanel::mixName (int mixId) const
{
    auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;
    return owner != nullptr ? words::mixOf (owner->name) : words::mainMixName;
}

Colour MixerPanel::colourOf (const Member& m) const
{
    const auto& schemes = studio::colourSchemes();
    const auto& scheme = schemes[(size_t) jlimit (0, (int) schemes.size() - 1, engine.studioColourScheme)];
    return Colour (scheme.colours[jlimit (0, 7, (int) m.type)]);
}

int MixerPanel::outputOf (int mixId) const
{
    if (mixId == 0)
        return engine.mainOutput;

    auto* owner = engine.find (mixId);
    return owner != nullptr ? owner->mixOutput : -1;
}

String MixerPanel::warningHelp (int mixId) const
{
    // the help line's sentence for a warning: what it means, and what to do
    const auto output = outputOf (mixId);
    const auto warning = outputWarning (mixId);

    if (warning.isEmpty())
        return {};

    if (output >= 0 && ! engine.outputChoices().contains (output))
    {
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        return " " + words::unavailableHelp (shortOutput (Engine::outputName (output)), device != nullptr ? device->getName() : String());
    }

    return " " + warning + ". " + (output < 0 ? String() : words::bandWarningHelp);
}

String MixerPanel::outputWarning (int mixId) const
{
    const auto output = outputOf (mixId);

    if (output < 0)
        return words::mixOff;

    if (! engine.outputChoices().contains (output))
        return words::unavailable (shortOutput (Engine::outputName (output)));

    StringArray others;

    for (const auto& name : engine.sharersOf (mixId))
        others.add (name == "the main mix" ? words::mainMixName : words::mixOf (name));

    return others.isEmpty() ? String() : words::sharedWith (shortOutput (Engine::outputName (output)), others);
}

void MixerPanel::showOutputMenu (int mixId, Rectangle<int> screenArea)
{
    const auto current = outputOf (mixId);
    const auto choices = engine.outputChoices();
    PopupMenu menu;
    menu.addItem (1, words::outputOff, true, current < 0);
    auto addedPairs = false;

    if (! choices.isEmpty())
        menu.addSeparator();

    for (const auto code : choices)
    {
        if (Engine::isStereoOutput (code) && ! std::exchange (addedPairs, true))
            menu.addSeparator();

        menu.addItem (code + 2, Engine::outputName (code), true, code == current);
    }

    if (current >= 0 && ! choices.contains (current))
    {
        menu.addSeparator();
        menu.addItem (current + 2, words::unavailable (Engine::outputName (current)), false, true);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                        [safe = SafePointer<MixerPanel> (this), mixId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0)
            return;

        if (mixId == 0)
            safe->engine.setMainOutput (chosen - 2);
        else if (auto* owner = safe->engine.find (mixId))
            safe->engine.setMixOutput (*owner, chosen - 2);

        safe->later();
    });
}

//==============================================================================
float MixerPanel::moreMe (int mixId) const
{
    auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;

    if (owner == nullptr)
        return 0.0f;

    float own = 0.0f, rest = 0.0f;
    int owns = 0, rests = 0;

    for (const auto& c : channels)
    {
        if (c.id == Engine::studioChannelId)
            continue;   // (playback is nobody's: it counts neither way)

        const auto db = engine.sendDb (*owner, c.id);

        if (c.ownerId == mixId)   { own += db; ++owns; }
        else                      { rest += db; ++rests; }
    }

    return owns == 0 ? 0.0f : own / (float) owns - (rests > 0 ? rest / (float) rests : 0.0f);
}

String MixerPanel::setMoreMe (int mixId, float target)
{
    auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;

    if (owner == nullptr)
        return words::moreMeOff;

    Array<int> own;
    float lowest = ChannelStrip::highestDb, highest = ChannelStrip::lowestDb;

    for (const auto& c : channels)
        if (c.ownerId == mixId && c.id != Engine::studioChannelId)
        {
            own.add (c.id);
            lowest = jmin (lowest, engine.sendDb (*owner, c.id));
            highest = jmax (highest, engine.sendDb (*owner, c.id));
        }

    if (own.isEmpty())
        return words::moreMeNone;

    // one change moves at most 6 dB, and never takes a fader past either end (so every own channel moves alike)
    const auto wanted = target - moreMe (mixId);
    auto delta = jlimit (-6.0f, 6.0f, wanted);
    String message = std::abs (wanted) > 6.0f + 0.001f ? words::moreMeCapped : String();
    const auto limited = jlimit (ChannelStrip::lowestDb - lowest, ChannelStrip::highestDb - highest, delta);

    if (! approximatelyEqual (limited, delta))
        message = words::moreMeEnds;

    delta = limited;

    if (std::abs (delta) < 0.0001f)
        return message;

    for (const auto id : own)
        engine.setSendDb (*owner, id, engine.sendDb (*owner, id) + delta);

    engine.sendChangeMessage();
    later();
    return message;
}

void MixerPanel::copyMix (int toMixId, int fromMixId)
{
    auto* to = toMixId != 0 ? engine.find (toMixId) : nullptr;
    auto* from = fromMixId != 0 ? engine.find (fromMixId) : nullptr;

    if (to == nullptr || toMixId == fromMixId || (fromMixId != 0 && from == nullptr))
        return;

    undoMix = toMixId;
    undoSends.clear();

    for (const auto& c : channels)
    {
        undoSends[c.id] = engine.sendDb (*to, c.id);
        float db = 0.0f;

        if (from != nullptr)                           db = engine.sendDb (*from, c.id);
        else if (auto* m = engine.find (c.id))         db = m->gainDb;   // (the Main mix: each channel's own level; sends are before that fader)
        else                                           db = engine.sendDb (*to, c.id);   // (the song has no Main mix level: it stays)

        engine.setSendDb (*to, c.id, db);
    }

    engine.sendChangeMessage();
    say (words::copied (mixName (fromMixId), mixName (toMixId)));
    later();
}

void MixerPanel::undoCopy()
{
    auto* to = undoMix != 0 ? engine.find (undoMix) : nullptr;

    if (to != nullptr)
    {
        for (const auto& [id, db] : undoSends)
            if (id == Engine::studioChannelId || engine.find (id) != nullptr)
                engine.setSendDb (*to, id, db);

        engine.sendChangeMessage();
        say (words::uncopied (to->name));
    }

    undoMix = 0;
    undoSends.clear();
    later();
}

void MixerPanel::showCopyMenu()
{
    auto* owner = mixOwner();

    if (owner == nullptr)
        return;

    PopupMenu menu;
    menu.addItem (1, words::mainMixName);

    for (const auto id : mixIds)
        if (auto* other = id != 0 ? engine.find (id) : nullptr; other != nullptr && id != selectedMix)
            menu.addItem (id + 10, words::mixOf (other->name), other->mixIndex >= 0);

    menu.addSeparator();
    menu.addItem (2, canUndoCopy() ? words::undoCopyItem (owner->name) : words::undoCopyNothing, canUndoCopy());

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (copyButton),
                        [safe = SafePointer<MixerPanel> (this), mix = selectedMix] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->selectedMix != mix)
            return;

        if (chosen == 1)        safe->copyMix (mix, 0);
        else if (chosen == 2)   safe->undoCopy();
        else                    safe->copyMix (mix, chosen - 10);

        safe->update();
    });
}

//==============================================================================
void MixerPanel::showInspector (bool show)
{
    inspectorShown = show;
    later();
    update();
    resized();
}

void MixerPanel::showOverview (bool show)
{
    if (! show)
        overview->endTyping (false);

    overviewShown = show;
    later();
    update();
    resized();
}

void MixerPanel::say (const String& text)
{
    said = text;
    saidAt = Time::getMillisecondCounterHiRes();
    mouseWhenSaid = Desktop::getMousePosition();

    if (onMessage != nullptr)
        onMessage (text);
}

void MixerPanel::selectMix (int ownerId)
{
    if (said.isNotEmpty() && ownerId != selectedMix)
        say ({});   // (what was said was about the mix being left)

    selectedMix = ownerId;
    later();
    update();
}

void MixerPanel::tick()
{
    // a message goes when the pointer has moved on to something else (the help line then speaks of that) or after
    // eight seconds; a small move, as after a click on the menu that caused it, leaves it to be read
    if (said.isNotEmpty() && (Time::getMillisecondCounterHiRes() - saidAt > 8000.0 || Desktop::getMousePosition().getDistanceFrom (mouseWhenSaid) > 60))
        say ({});

    if (stale)
        update();

    if (overviewShown)
    {
        overview->tick();
    }
    else
    {
        for (auto* strip : strips)      strip->tick();
        for (auto* strip : summaries)   strip->tick();
    }

    masterStrip.tick();
}

void MixerPanel::collect()
{
    channels.clear();
    groups.clear();

    for (auto* m : engine.members)
    {
        if (m->ownerId != 0)
            continue;

        Group group;
        group.ownerId = m->id;
        group.name = m->name;
        group.colour = colourOf (*m);

        Array<Member*> theirs { m };
        theirs.addArray (engine.attachmentsOf (m->id));

        for (auto* c : theirs)
        {
            group.channels.add ((int) channels.size());
            channels.push_back ({ c->id, m->id, engine.instrumentName (*c), m->name, colourOf (*c) });
        }

        groups.push_back (group);
    }

    // The Room group: the song's playback, which belongs to nobody (only once there is a band to hear it)
    if (! groups.empty())
    {
        Group room;
        room.ownerId = roomGroupId;
        room.name = words::roomGroup;
        room.colour = Colour (studio::colourSchemes()[(size_t) jlimit (0, (int) studio::colourSchemes().size() - 1, engine.studioColourScheme)].colours[studio::neutralColour]);
        room.channels.add ((int) channels.size());
        channels.push_back ({ Engine::studioChannelId, 0, words::songName, {}, room.colour });
        groups.push_back (room);
    }
}

String MixerPanel::structure() const
{
    String s;
    s << (int) narrow << "|" << engine.studioColourScheme << "|";   // (not the chosen mix: choosing one only fills values in, so the button pressed is never deleted under the mouse)

    for (auto* m : engine.members)
        s << m->id << ":" << m->ownerId << ":" << m->name << ":" << engine.instrumentName (*m) << ":" << (int) (m->mixIndex >= 0) << ",";

    s << "|folded";

    for (const auto id : folded)
        s << ":" << id;

    return s;
}

void MixerPanel::update()
{
    stale = false;

    if (selectedMix != 0 && (engine.find (selectedMix) == nullptr || engine.find (selectedMix)->ownerId != 0))
        selectedMix = 0;   // (the player whose mix it was has gone: back to the Main mix)

    collect();
    const auto now = structure();

    if (now != shownStructure)
    {
        shownStructure = now;
        rebuild();
    }

    fill();
}

void MixerPanel::rebuild()
{
    // --- the mix selector: the Main mix, then one button per player in the Stage's order
    mixButtons.clear();
    mixIds.clearQuick();
    mixIds.add (0);
    auto* main = mixButtons.add (new MixButton (0, words::mainMixName, ui::text3));
    ui::setHelp (*main, words::mainMixName, words::mainMixHelp);

    for (const auto& group : groups)
    {
        if (group.ownerId == roomGroupId)
            continue;

        auto* owner = engine.find (group.ownerId);
        auto* b = mixButtons.add (new MixButton (group.ownerId, group.name, group.colour));
        const auto key = mixIds.size();
        mixIds.add (group.ownerId);

        if (owner != nullptr && owner->mixIndex < 0)
        {
            b->setEnabled (false);
            ui::setHelp (*b, words::mixOf (group.name), words::noMixLeft);
        }
        else
        {
            ui::setHelp (*b, words::mixOf (group.name), words::playerMixHelp (group.name, key));
        }
    }

    for (auto* b : mixButtons)
    {
        b->onClick = [this, id = b->mixId] { selectMix (id); };
        addAndMakeVisible (b);
    }

    // --- one strip per channel
    strips.clear();
    stripIds.clearQuick();

    for (const auto& channel : channels)
    {
        if (folded.count (groupOf (channel)) > 0)
            continue;

        auto* strip = strips.add (new ChannelStrip());
        const auto id = channel.id;
        stripIds.add (id);
        strip->size = narrow ? ChannelStrip::Size::narrow : ChannelStrip::Size::wide;
        strip->readLevel = [this, id] { auto* c = engine.find (id); return c != nullptr ? c->level : 0.0f; };

        strip->onFader = [this, id] (float db)
        {
            auto* c = engine.find (id);
            auto* owner = mixOwner();

            if (owner != nullptr && (c != nullptr || id == Engine::studioChannelId))   engine.setSendDb (*owner, id, db);
            else if (owner == nullptr && c != nullptr)                                engine.setGainDb (*c, db);

            later();
        };

        strip->onLetter = [this, id] (int, const ModifierKeys&)
        {
            if (auto* c = engine.find (id); c != nullptr && mixOwner() == nullptr)
                engine.setMuted (*c, ! c->muted);

            later();
        };

        strip->onSelect = [this, id] (bool) { select (id); };

        // the sections: a click on a title opens or closes that section on every strip, so faders stay in line
        strip->onSection = [this, strip] (int section, bool)
        {
            const auto title = strip->sections[(size_t) section].title;
            const auto kind = title == words::inputSection ? inputSection : title == words::effectsSection ? effectsSection : sendsSection;
            sectionOpen[kind] = ! sectionOpen[kind];
            later();
            update();
        };

        strip->onRow = [this, strip, id] (int section, int, bool doubleClick)
        {
            const auto title = strip->sections[(size_t) section].title;
            const auto area = strip->rowArea (section, 0) + strip->getScreenPosition();

            if (title == words::inputSection && ! doubleClick && id != Engine::studioChannelId)
            {
                showInputMenu (id, area);
            }
            else if (title == words::effectsSection && id != Engine::studioChannelId)
            {
                // a double-click opens the plugin's window, so the menu a first click asks for waits to see if a second comes
                const auto serial = ++clickSerial;

                if (doubleClick)
                {
                    if (auto* c = engine.find (id); c != nullptr && c->processor() != nullptr)
                        engine.openEditor (*c);
                    else
                        showPluginMenu (id, area);
                }
                else
                {
                    Timer::callAfterDelay (MouseEvent::getDoubleClickTimeout() + 20, [safe = SafePointer<MixerPanel> (this), serial, id, area]
                    {
                        if (safe != nullptr && safe->clickSerial == serial)
                            safe->showPluginMenu (id, area);
                    });
                }
            }
        };

        strip->onRowValue = [this, strip, id] (int section, int row, float db)
        {
            // a Sends bar: this channel's level in one player's mix
            if (strip->sections[(size_t) section].title != words::sendsSection || ! isPositiveAndBelow (row, sendTargets.size()))
                return;

            if (auto* listener = engine.find (sendTargets[row]))
                engine.setSendDb (*listener, id, db);

            later();
        };

        strip->onClearAllClips = [this]
        {
            for (auto* s : strips)      s->clearClip();
            for (auto* s : summaries)   s->clearClip();

            masterStrip.clearClip();
        };

        content->addAndMakeVisible (strip);
    }

    // --- one narrow strip for each folded group
    summaries.clear();
    summaryIds.clearQuick();

    for (const auto& group : groups)
    {
        if (folded.count (group.ownerId) == 0)
            continue;

        auto* strip = summaries.add (new ChannelStrip());
        const auto groupId = group.ownerId;
        summaryIds.add (groupId);
        strip->size = ChannelStrip::Size::narrow;

        // its meter shows the loudest of the group's channels
        Array<int> ids;

        for (const auto index : group.channels)
            ids.add (channels[(size_t) index].id);

        strip->readLevel = [this, ids]
        {
            auto loudest = 0.0f;

            for (const auto id : ids)
                if (auto* c = engine.find (id))
                    loudest = jmax (loudest, c->level);

            return loudest;
        };

        // M mutes every channel in the group for everyone (the Main mix only), or brings them all back if all are muted
        strip->onLetter = [this, ids] (int, const ModifierKeys&)
        {
            if (mixOwner() != nullptr)
                return;

            Array<Member*> live;

            for (const auto id : ids)
                if (auto* c = engine.find (id); c != nullptr && ! c->standby)
                    live.add (c);

            const auto allMuted = std::all_of (live.begin(), live.end(), [] (Member* c) { return c->muted; });

            for (auto* c : live)
                engine.setMuted (*c, ! allMuted);

            later();
        };

        strip->onSelect = [this, groupId] (bool doubleClick)
        {
            if (doubleClick)
                setFolded (groupId, false);
        };

        strip->onClearAllClips = strips.isEmpty() ? std::function<void()>() : strips[0]->onClearAllClips;
        content->addAndMakeVisible (strip);
    }

    if (summaries.size() > 0 && strips.isEmpty())   // (every group folded: the clip lights still clear together)
        for (auto* s : summaries)
            s->onClearAllClips = [this] { for (auto* x : summaries) x->clearClip(); masterStrip.clearClip(); };

    resized();
}

void MixerPanel::fill()
{
    auto* owner = mixOwner();

    for (auto* b : mixButtons)
    {
        b->lit = b->mixId == selectedMix;
        b->repaint();
    }

    // who the Sends bars go to: every player who has a mix, in the Stage's order
    sendTargets.clearQuick();

    for (const auto& group : groups)
        if (auto* listener = engine.find (group.ownerId); listener != nullptr && listener->mixIndex >= 0)
            sendTargets.add (listener->id);

    // More me and Copy mix from act on a player's mix only
    moreMeControl->setEnabled (owner != nullptr);
    moreMeControl->value = owner != nullptr ? moreMe (selectedMix) : 0.0f;
    ui::setHelp (*moreMeControl, words::moreMeName, owner != nullptr ? words::moreMeHelp (owner->name) : words::moreMeOff);
    moreMeControl->repaint();
    copyButton.setEnabled (owner != nullptr);
    ui::setHelp (copyButton, words::copyName, owner != nullptr ? words::copyHelp : words::copyOff);

    wideButton.setToggleState (! narrow, dontSendNotification);
    narrowButton.setToggleState (narrow, dontSendNotification);
    stripsButton.setToggleState (! overviewShown, dontSendNotification);
    overviewButton.setToggleState (overviewShown, dontSendNotification);

    for (auto* b : { &wideButton, &narrowButton })
    {
        b->setEnabled (! overviewShown);
        ui::setHelp (*b, words::widthName, overviewShown ? words::widthOffHelp : words::widthHelp);
    }

    if (overviewShown)
    {
        overview->rebuild();
        const auto w = jmax (overviewPort.getMaximumVisibleWidth(), overview->widthNeeded());
        overview->setSize (w, overview->heightNeeded());
        overview->repaint();
    }

    for (int i = 0; i < strips.size(); ++i)
        for (const auto& channel : channels)
            if (channel.id == stripIds[i])
                fillChannel (*strips[i], channel);

    for (int i = 0; i < summaries.size(); ++i)
        for (const auto& group : groups)
            if (group.ownerId == summaryIds[i])
                fillSummary (*summaries[i], group);

    fillMaster();
    fillInspector();
    backButton.setVisible (owner != nullptr && ! overviewShown);
    repaint (bandArea);
}

void MixerPanel::fillChannel (ChannelStrip& strip, const Channel& channel)
{
    auto* owner = mixOwner();
    const auto song = channel.id == Engine::studioChannelId;
    auto* c = song ? nullptr : engine.find (channel.id);

    if (c == nullptr && ! song)
        return;

    const auto mine = owner != nullptr && channel.ownerId == owner->id;   // (the rule /state uses for "mine")
    std::vector<ChannelStrip::Section> sections;

    // --- Input: which socket or MIDI device feeds it (the Song: playback, which is no control)
    {
        ChannelStrip::Section input;
        input.title = words::inputSection;
        input.helpName = words::inputSection;
        input.help = words::inputHelp;
        input.open = sectionOpen[inputSection];
        ChannelStrip::Row row;

        if (song)
        {
            row.kind = ChannelStrip::Row::Kind::text;
            row.text = words::songSource;
            row.shortText = "Play";
            row.helpName = words::songName;
            row.help = owner != nullptr ? words::songMixHelp (owner->name) : words::songMainHelp;
        }
        else
        {
            row.kind = ChannelStrip::Row::Kind::slot;
            row.menu = true;

            if (c->isInstrumentPlugin())
                row.text = c->midiInput.isEmpty() ? words::noMidi : c->midiInput == Member::everyMidiDevice ? words::allMidi : c->midiInput;
            else
                row.text = c->inputChannel < 0 ? words::noInput
                         : engine.inputName (c->inputChannel) + (c->takesPair() && c->inputRight >= 0 ? " + " + String (c->inputRight % Engine::secondInputBase + 1) : String());

            row.shortText = c->isInstrumentPlugin() ? String ("MIDI") : c->inputChannel < 0 ? String ("None") : shortInput (row.text);
            row.helpName = words::inputName;
            row.help = words::inputHelp + " Now: " + row.text + ".";
            row.text = c->isInstrumentPlugin() || c->inputChannel < 0 ? row.text : shortInput (row.text);
        }

        input.rows.add (row);
        sections.push_back (input);
    }

    // --- Effects: one slot, the instrument's plugin (a channel hosts one; bypass and a second effect are not in the engine)
    if (! song)
    {
        ChannelStrip::Section effects;
        effects.title = words::effectsSection;
        effects.helpName = words::effectsSection;
        effects.help = words::effectsHelp;
        effects.open = sectionOpen[effectsSection];
        ChannelStrip::Row row;
        row.kind = ChannelStrip::Row::Kind::slot;

        if (! c->plugin)
        {
            row.empty = true;
            row.text = words::noSound;
            row.shortText = "None";
            row.helpName = words::noSound;
            row.help = words::noSoundHelp;
        }
        else
        {
            row.text = c->plugin->name;
            row.shortText = shortNameOf (c->plugin->name.upToFirstOccurrenceOf (" ", false, false));
            row.colour = c->loadError.isNotEmpty() ? ui::bad : c->loading ? ui::tick : c->processor() != nullptr ? ui::mon : ui::tick;

            if (c->loading)
                row.text = words::loading;

            row.helpName = c->plugin->name;
            row.help = c->loadError.isNotEmpty() ? c->loadError : words::effectHelp (c->processor() != nullptr);
        }

        effects.rows.add (row);
        sections.push_back (effects);
    }

    // --- Sends (Main mix only): one bar per player, how loud this is in their headphones
    if (owner == nullptr)
    {
        ChannelStrip::Section sends;
        sends.title = words::sendsSection;
        sends.helpName = words::sendsSection;
        sends.help = words::sendsHelp;
        sends.open = sectionOpen[sendsSection];

        for (const auto listenerId : sendTargets)
            if (auto* listener = engine.find (listenerId))
            {
                ChannelStrip::Row row;
                row.kind = ChannelStrip::Row::Kind::send;
                row.text = listener->name;
                row.colour = colourOf (*listener);
                row.value = engine.sendDb (*listener, channel.id);
                row.tag = channel.ownerId == listener->id ? words::me : String();
                row.helpName = words::sendName (channel.name, listener->name);
                row.help = song ? words::songSendHelp (listener->name) : words::sendHelp (channel.name, channel.player, listener->name, channel.ownerId == listener->id);
                sends.rows.add (row);
            }

        sections.push_back (sends);
    }

    // only when the rows themselves change is the strip laid out again (a value changing is a repaint)
    String shape;
    shape << (owner != nullptr ? 1 : 0) << "|";

    for (const auto& section : sections)
        shape << section.title << (int) section.open << section.rows.size() << ",";

    strip.name = channel.name;
    strip.shortName = shortNameOf (channel.name);
    strip.identity = channel.colour;
    strip.selected = channel.id == selectedChannel;
    strip.tag = mine ? words::me : String();
    strip.tagColour = owner != nullptr ? colourOf (*owner) : Colour();
    strip.wash = owner != nullptr ? colourOf (*owner).withAlpha (mine ? 0.20f : 0.07f) : Colour();
    strip.meterHelp = words::meterHelp;

    if (song)
    {
        // The engine has a level for playback in each player's mix, and nothing else: no fader in the Main mix, no meter, no M.
        strip.standby = strip.quiet = false;
        strip.subName = owner != nullptr ? words::songMixSub : words::songMainSub;
        strip.hasMeter = false;
        strip.hasFader = owner != nullptr;
        strip.letters.clear();
        strip.plateHelp = owner != nullptr ? words::songMixHelp (owner->name) : words::songMainHelp;
        strip.faderHelpName = words::songName;
        strip.faderHelp = strip.plateHelp;

        if (owner != nullptr)
            strip.setFader (engine.sendDb (*owner, Engine::studioChannelId));
    }
    else
    {
        strip.standby = c->standby;
        strip.quiet = c->muted;
        strip.subName = c->standby ? channel.player + " · " + words::standby
                      : c->muted && owner != nullptr ? words::mutedForEveryone
                      : channel.player;
        strip.plateHelp = c->standby ? words::standbyHelp (channel.player) : mine ? words::plateHelpMe (channel.player) : words::plateHelp (channel.player);
        strip.hasMeter = strip.hasFader = true;

        if (owner == nullptr)
        {
            strip.setFader (c->gainDb);
            strip.faderHelpName = words::faderMainName (channel.name);
            strip.faderHelp = words::faderMainHelp (channel.name, channel.player);

            ChannelStrip::Letter m;
            m.letter = "M";
            m.lit = ui::mute;
            m.dim = ui::muteDim;
            m.state = c->muted ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
            m.enabled = ! c->standby;
            m.helpName = words::muteName;
            m.help = words::muteHelp;
            strip.letters = { m };
        }
        else
        {
            strip.setFader (engine.sendDb (*owner, channel.id));
            strip.faderHelpName = c->muted ? words::faderMutedName (channel.name) : words::faderMixName (channel.name, owner->name);
            strip.faderHelp = c->muted ? words::faderMutedHelp : words::faderMixHelp (channel.name, channel.player, owner->name, mine);
            strip.letters.clear();
        }
    }

    shape << strip.letters.size() << (int) strip.hasFader << (int) strip.hasMeter;

    if (shape != strip.getProperties()["shape"].toString())
    {
        // (rows are replaced only here, never under a drag: a send being dragged keeps its row, which this
        // would only refill with the value just set)
        strip.sections = std::move (sections);
        strip.getProperties().set ("shape", shape);
        strip.contentChanged();
    }
    else
    {
        for (size_t i = 0; i < sections.size(); ++i)
            strip.sections[i].rows.swapWith (sections[i].rows);

        strip.repaint();
    }
}

void MixerPanel::showInputMenu (int channelId, Rectangle<int> screenArea)
{
    // The Stage's own input menu (ChannelControls builds it), borrowed: its hidden box is never shown.
    inputTarget = channelId;
    inputPicker->refresh();
    inputPicker->inputBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                        [safe = SafePointer<MixerPanel> (this), channelId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (channelId) == nullptr)
            return;

        safe->inputTarget = channelId;
        safe->inputPicker->refresh();
        safe->inputPicker->inputBox.setSelectedId (chosen, sendNotificationSync);
        safe->later();
    });
}

void MixerPanel::showPluginMenu (int channelId, Rectangle<int> screenArea)
{
    inputTarget = channelId;
    inputPicker->refresh();
    inputPicker->pluginBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                         [safe = SafePointer<MixerPanel> (this), channelId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (channelId) == nullptr)
            return;

        safe->inputTarget = channelId;
        safe->inputPicker->refresh();
        safe->inputPicker->pluginBox.setSelectedId (chosen, sendNotificationSync);
        safe->later();
    });
}

void MixerPanel::fillSummary (ChannelStrip& strip, const Group& group)
{
    // A folded group: the group's name and how many channels it holds, its loudest meter, and in the Main mix
    // an M for all of them. It has no fader: a group has no level of its own in the engine.
    auto* owner = mixOwner();
    auto count = 0, muted = 0, standby = 0, metered = 0;

    for (const auto index : group.channels)
    {
        ++count;

        if (auto* c = engine.find (channels[(size_t) index].id))
        {
            ++metered;
            muted += c->muted ? 1 : 0;
            standby += c->standby ? 1 : 0;
        }
    }

    const auto live = metered - standby;
    strip.name = group.name;
    strip.shortName = shortNameOf (group.name);
    strip.subName = words::foldedSub (count);
    strip.identity = group.colour;
    strip.selected = false;
    strip.tag.clear();
    strip.wash = owner != nullptr ? colourOf (*owner).withAlpha (group.ownerId == owner->id ? 0.20f : 0.07f) : Colour();
    strip.standby = metered > 0 && standby == metered;
    strip.quiet = live > 0 && std::count_if (group.channels.begin(), group.channels.end(), [this] (int index)
                  {
                      auto* c = engine.find (channels[(size_t) index].id);
                      return c != nullptr && ! c->standby && c->muted;
                  }) == live;
    strip.hasFader = false;
    strip.hasMeter = metered > 0;
    strip.plateHelp = words::foldedPlateHelp (group.name, count);
    strip.meterHelp = words::foldedMeterHelp (group.name);
    strip.letters.clear();

    if (owner == nullptr && metered > 0)
    {
        ChannelStrip::Letter m;
        m.letter = "M";
        m.lit = ui::mute;
        m.dim = ui::muteDim;
        m.state = strip.quiet ? ChannelStrip::Letter::on : muted > 0 ? ChannelStrip::Letter::implied : ChannelStrip::Letter::off;
        m.enabled = live > 0;
        m.helpName = words::muteName;
        m.help = words::foldedMuteHelp (group.name);
        strip.letters.add (m);
    }

    String shape;
    shape << strip.letters.size() << (int) strip.hasMeter;

    if (shape != strip.getProperties()["shape"].toString())
    {
        strip.getProperties().set ("shape", shape);
        strip.contentChanged();
    }
    else
    {
        strip.repaint();
    }
}

void MixerPanel::setFolded (int groupId, bool fold)
{
    if (fold)
    {
        folded.insert (groupId);

        // a channel that has gone into the fold can no longer be the selected one
        for (const auto& channel : channels)
            if (channel.id == selectedChannel && groupOf (channel) == groupId)
                selectedChannel = 0;
    }
    else
    {
        folded.erase (groupId);
    }

    later();
    update();
}

ChannelStrip* MixerPanel::selectedStrip() const
{
    if (selectedChannel == -1)
        return const_cast<ChannelStrip*> (&masterStrip);

    const auto i = stripIds.indexOf (selectedChannel);
    return i >= 0 ? strips[i] : nullptr;
}

void MixerPanel::step (int direction)
{
    if (stripIds.isEmpty())
        return;

    // from the mix's own strip (at the right end), Left comes back to the last channel
    const auto at = selectedChannel == -1 ? stripIds.size() : stripIds.indexOf (selectedChannel);
    const auto next = at < 0 ? (direction > 0 ? 0 : stripIds.size() - 1)
                             : jlimit (0, stripIds.size() - 1, at + direction);
    select (stripIds[next]);

    // keep it in sight
    if (auto* strip = strips[next])
    {
        const auto x = viewport.getViewPositionX(), width = viewport.getViewWidth();

        if (strip->getX() < x)                        viewport.setViewPosition (strip->getX(), 0);
        else if (strip->getRight() > x + width)       viewport.setViewPosition (strip->getRight() - width, 0);
    }
}

void MixerPanel::fillMaster()
{
    auto* owner = mixOwner();
    auto& s = masterStrip;
    const auto output = outputOf (selectedMix);
    const auto warning = outputWarning (selectedMix);
    const auto shapeBefore = s.sections.size() == 0 ? -1 : s.sections[0].rows.size();

    ChannelStrip::Section out;
    out.title = words::outputSection;
    out.canClose = false;

    ChannelStrip::Row slot;
    slot.kind = ChannelStrip::Row::Kind::slot;
    slot.menu = true;
    slot.text = output < 0 ? words::outputOff : shortOutput (Engine::outputName (output));
    slot.colour = warning.isNotEmpty() ? ui::warn : Colours::transparentBlack;
    slot.helpName = words::outputName;
    slot.help = words::outputHelp (owner != nullptr ? owner->name : String()) + warningHelp (selectedMix);
    out.rows.add (slot);

    if (owner != nullptr)
    {
        ChannelStrip::Row width;
        width.kind = ChannelStrip::Row::Kind::text;
        width.text = output >= 0 && ! Engine::isStereoOutput (output) ? words::widthOne : words::widthStereo;
        width.helpName = words::widthRowName;
        width.help = output >= 0 && ! Engine::isStereoOutput (output) ? words::widthOneLong + "." : words::widthRowHelp;
        out.rows.add (width);

        ChannelStrip::Row click;
        click.kind = ChannelStrip::Row::Kind::tick;
        click.text = words::click;
        click.on = owner->mixClick;
        click.helpName = words::click;
        click.help = words::clickHelp (owner->name);
        out.rows.add (click);
    }
    else
    {
        ChannelStrip::Row limiter;
        limiter.kind = ChannelStrip::Row::Kind::text;
        limiter.text = words::limiterName;
        limiter.colour = engine.limiterDb > 0.1f ? ui::warn : ui::text3;
        limiter.helpName = words::limiterName;
        limiter.help = words::limiterHelp;
        out.rows.add (limiter);
    }

    s.sections.clear();
    s.sections.push_back (out);
    s.name = owner != nullptr ? words::mixOf (owner->name) : words::mainMixName;
    s.subName = owner != nullptr ? slot.text : words::mainStripSub;
    s.identity = owner != nullptr ? colourOf (*owner) : ui::text3;
    s.wash = owner != nullptr ? colourOf (*owner) : Colour();
    s.selected = selectedChannel == -1;
    s.setFader (owner != nullptr ? owner->mixLevelDb : engine.masterDb);
    s.faderHelpName = owner != nullptr ? words::mixFaderName (owner->name) : words::mainFaderName;
    s.faderHelp = owner != nullptr ? words::mixFaderHelp (owner->name) : words::mainFaderHelp;
    s.meterHelp = owner != nullptr ? words::mixMeterHelp (owner->name) : words::mainMeterHelp;
    s.plateHelp = s.faderHelp;

    if (shapeBefore != s.sections[0].rows.size())
        s.contentChanged();
    else
        s.repaint();
}

void MixerPanel::fillInspector()
{
    if (! inspectorShown)
        return;

    auto* owner = mixOwner();
    std::vector<ChannelStrip::Section> sections;
    inspectorClicks.clear();
    inspectorValues.clear();
    using Row = ChannelStrip::Row;

    // (each row goes in with what a click on it does and what a new value from it does)
    const auto addRow = [this, &sections] (Row row, std::function<void (bool, Rectangle<int>)> click = {}, std::function<void (float)> value = {})
    {
        sections.back().rows.add (row);
        inspectorClicks.back().push_back (std::move (click));
        inspectorValues.back().push_back (std::move (value));
    };
    const auto addSection = [this, &sections] (const String& title, const String& help = {})
    {
        ChannelStrip::Section s;
        s.title = title;
        s.helpName = title;
        s.help = help;
        s.canClose = false;
        sections.push_back (s);
        inspectorClicks.emplace_back();
        inspectorValues.emplace_back();
    };
    const auto text = [] (const String& label, const String& t, const String& helpName, const String& help, Colour colour = {})
    {
        Row r;
        r.kind = Row::Kind::text;
        r.label = label;
        r.text = t;
        r.colour = colour;
        r.helpName = helpName;
        r.help = help;
        return r;
    };
    const auto level = [] (const String& label, float db, const String& helpName, const String& help)
    {
        Row r;
        r.kind = Row::Kind::send;
        r.label = label;
        r.value = db;
        r.helpName = helpName;
        r.help = help;
        return r;
    };

    const Channel* channel = nullptr;

    for (const auto& ch : channels)
        if (ch.id == selectedChannel)
            channel = &ch;

    if (channel != nullptr)
    {
        // --- a channel: what it is, where it comes from, its sound, its level here and in every mix
        const auto id = channel->id;
        const auto song = id == Engine::studioChannelId;
        auto* c = song ? nullptr : engine.find (id);

        if (c == nullptr && ! song)
            return;

        inspector.name = channel->name;
        inspector.identity = channel->colour;
        inspector.subName = song ? words::songMainSub
                                 : channel->player + String::fromUTF8 (" \xc2\xb7 ") + channel->name.toLowerCase()
                                   + String::fromUTF8 (" \xc2\xb7 ") + (c->standby ? words::standbyState : words::live).toLowerCase();

        if (! song)
        {
            addSection (words::channelSection);
            addRow (text (words::playerLabel, channel->player, words::playerLabel, words::plateHelp (channel->player)));
            addRow (text (words::stateLabel, c->standby ? words::standbyState : words::live, words::stateLabel, words::stateHelp (channel->player),
                          c->standby ? ui::text3 : Colour()));

            addSection (words::inputSection, words::inputHelp);
            Row from;
            from.kind = Row::Kind::slot;
            from.menu = true;
            from.label = words::fromLabel;

            if (c->isInstrumentPlugin())
                from.text = c->midiInput.isEmpty() ? words::noMidi : c->midiInput == Member::everyMidiDevice ? words::allMidi : c->midiInput;
            else
                from.text = c->inputChannel < 0 ? words::noInput
                          : engine.inputName (c->inputChannel) + (c->takesPair() && c->inputRight >= 0 ? " + " + String (c->inputRight % Engine::secondInputBase + 1) : String());

            from.helpName = words::inputName;
            from.help = words::inputHelp;
            addRow (from, [this, id] (bool doubleClick, Rectangle<int> area) { if (! doubleClick) showInputMenu (id, area); });

            addSection (words::effectsSection, words::effectsHelp);
            Row plugin;
            plugin.kind = Row::Kind::slot;
            plugin.menu = true;
            plugin.label = words::pluginLabel;
            plugin.empty = ! c->plugin;
            plugin.text = ! c->plugin ? words::noSound : c->loading ? words::loading : c->plugin->name;
            plugin.colour = ! c->plugin ? Colour() : c->loadError.isNotEmpty() ? ui::bad : c->processor() != nullptr ? ui::mon : ui::tick;
            plugin.helpName = c->plugin ? c->plugin->name : words::noSound;
            plugin.help = ! c->plugin ? words::noSoundHelp : c->loadError.isNotEmpty() ? c->loadError : words::effectHelp (false);
            addRow (plugin, [this, id] (bool doubleClick, Rectangle<int> area) { if (! doubleClick) showPluginMenu (id, area); });

            Row open;
            open.kind = Row::Kind::slot;
            open.label = words::windowLabel;
            open.text = c->processor() != nullptr ? words::openWindow : words::noWindow;
            open.enabled = c->processor() != nullptr;
            open.helpName = words::openWindow;
            open.help = open.enabled ? words::openHelp : words::noWindow + ".";
            addRow (open, [this, id] (bool, Rectangle<int>) { if (auto* m = engine.find (id); m != nullptr && m->processor() != nullptr) engine.openEditor (*m); });
        }

        // in the mix shown: the level, and in the Main mix the mute for everyone
        if (owner != nullptr || ! song)
        {
            addSection (words::inMix (mixName (selectedMix)));

            if (owner != nullptr)
            {
                addRow (level (words::levelLabel, engine.sendDb (*owner, id), words::faderMixName (channel->name, owner->name), song ? words::songMixHelp (owner->name) : words::faderMixHelp (channel->name, channel->player, owner->name, channel->ownerId == owner->id)),
                        {}, [this, id] (float db) { if (auto* o = mixOwner()) engine.setSendDb (*o, id, db); later(); });

                if (c != nullptr && c->muted)
                    addRow (text (words::muteLabel, words::mutedForEveryone, words::faderMutedName (channel->name), words::faderMutedHelp, ui::mute));
            }
            else
            {
                addRow (level (words::levelLabel, c->gainDb, words::faderMainName (channel->name), words::faderMainHelp (channel->name, channel->player)),
                        {}, [this, id] (float db) { if (auto* m = engine.find (id)) engine.setGainDb (*m, db); later(); });

                Row mute;
                mute.kind = Row::Kind::tick;
                mute.label = words::muteLabel;
                mute.text = words::muteTick;
                mute.on = c->muted;
                mute.enabled = ! c->standby;
                mute.helpName = words::muteName;
                mute.help = words::muteHelp;
                addRow (mute, [this, id] (bool, Rectangle<int>) { if (auto* m = engine.find (id); m != nullptr && ! m->standby) engine.setMuted (*m, ! m->muted); later(); });
            }
        }

        // in each mix: this channel's row of the Send overview
        addSection (words::eachMix, words::eachMixHelp);

        for (const auto mixId : mixIds)
        {
            auto* listener = mixId != 0 ? engine.find (mixId) : nullptr;

            if ((mixId != 0 && (listener == nullptr || listener->mixIndex < 0)) || (mixId == 0 && song))
                continue;

            auto r = level (mixName (mixId), listener != nullptr ? engine.sendDb (*listener, id) : c->gainDb,
                            channel->name + " in " + mixName (mixId),
                            listener != nullptr ? (song ? words::songSendHelp (listener->name) : words::sendHelp (channel->name, channel->player, listener->name, channel->ownerId == listener->id))
                                                : words::faderMainHelp (channel->name, channel->player));
            r.colour = listener != nullptr ? colourOf (*listener) : ui::text3;
            r.current = mixId == selectedMix;
            r.tag = listener != nullptr && channel->ownerId == listener->id ? words::me : String();
            addRow (r, {}, [this, id, mixId] (float db)
            {
                if (mixId == 0)                        { if (auto* m = engine.find (id)) engine.setGainDb (*m, db); }
                else if (auto* l = engine.find (mixId))  engine.setSendDb (*l, id, db);

                later();
            });
        }
    }
    else if (selectedChannel == -1)
    {
        // --- the mix itself: where it plays, every output and who uses it, its level, More me and click, copying
        const auto mixId = selectedMix;
        const auto count = (int) std::count_if (channels.begin(), channels.end(), [] (const Channel& ch) { return ch.id != Engine::studioChannelId; });
        inspector.name = mixName (mixId);
        inspector.identity = owner != nullptr ? colourOf (*owner) : ui::text3;
        inspector.subName = words::mixSub (owner == nullptr, count);

        const auto output = outputOf (mixId);
        const auto warning = outputWarning (mixId);
        addSection (words::outputSection);
        Row plays;
        plays.kind = Row::Kind::slot;
        plays.menu = true;
        plays.label = words::playsFrom;
        plays.text = output < 0 ? words::outputOff : shortOutput (Engine::outputName (output));
        plays.colour = warning.isNotEmpty() ? ui::warn : Colours::transparentBlack;
        plays.helpName = words::outputName;
        plays.help = words::outputHelp (owner != nullptr ? owner->name : String()) + warningHelp (mixId);
        addRow (plays, [this, mixId] (bool, Rectangle<int> area) { showOutputMenu (mixId, area); });

        if (output >= 0)
            addRow (text (words::widthRowName, Engine::isStereoOutput (output) ? words::widthStereo : words::widthOneLong, words::widthRowName, words::widthRowHelp));

        if (warning.isNotEmpty())
            addRow (text ({}, warning, words::outputName, warningHelp (mixId).trim(), ui::warn));

        // the table: each pair of outputs, and which mixes play there (a mix on one output of the pair is named with it)
        Array<int> users;   // the mixes that play somewhere

        for (const auto id : mixIds)
            if (id == 0 || (engine.find (id) != nullptr && engine.find (id)->mixIndex >= 0))
                users.add (id);

        addSection (words::outputsLabel, words::outputTableHelp);
        const auto choices = engine.outputChoices();

        for (const auto code : choices)
        {
            if (! Engine::isStereoOutput (code))
                continue;

            const auto first = Engine::firstChannelOf (code);
            StringArray who;
            auto mine = false;

            for (const auto id : users)
            {
                const auto o = outputOf (id);

                if (o < 0)
                    continue;

                if (o == code)
                    who.add (mixName (id));
                else if (! Engine::isStereoOutput (o) && (o == first || o == first + 1))
                    who.add (words::onOne (mixName (id), shortOutput (Engine::outputName (o))));
                else
                    continue;

                mine = mine || id == mixId;
            }

            auto r = text (shortOutput (Engine::outputName (code)), who.isEmpty() ? words::freeOutput : who.joinIntoString (", "), words::outputsLabel, words::outputTableHelp,
                           who.size() > 1 ? ui::warn : who.isEmpty() ? ui::text3 : Colour());
            r.current = mine;
            addRow (r);
        }

        for (const auto id : users)   // (a mix on an output the interface does not have now)
            if (const auto o = outputOf (id); o >= 0 && ! choices.contains (o))
            {
                auto r = text (shortOutput (Engine::outputName (o)), words::notConnected (mixName (id)), words::outputsLabel, warningHelp (id).trim(), ui::warn);
                r.current = id == mixId;
                addRow (r);
            }

        addSection (words::levelSection);

        if (owner != nullptr)
        {
            addRow (level (words::levelRow, owner->mixLevelDb, words::mixFaderName (owner->name), words::mixFaderHelp (owner->name)),
                    {}, [this, mixId] (float db) { if (auto* o = engine.find (mixId)) engine.setMixLevelDb (*o, db); later(); });
            addRow (text (words::moreMeName, ChannelStrip::decibels (moreMe (mixId)), words::moreMeName, words::moreMeRowHelp));

            Row click;
            click.kind = Row::Kind::tick;
            click.label = words::click;
            click.text = words::clickRow;
            click.on = owner->mixClick;
            click.helpName = words::click;
            click.help = words::clickHelp (owner->name);
            addRow (click, [this, mixId] (bool, Rectangle<int>) { if (auto* o = engine.find (mixId)) engine.setMixClick (*o, ! o->mixClick); later(); });

            addSection (words::startAgain);
            Row copy;
            copy.kind = Row::Kind::slot;
            copy.menu = true;
            copy.text = words::copyName;
            copy.helpName = words::copyName;
            copy.help = words::copyHelp;
            addRow (copy, [this] (bool, Rectangle<int>) { showCopyMenu(); });
        }
        else
        {
            addRow (level (words::levelLabel, engine.masterDb, words::mainFaderName, words::mainFaderHelp),
                    {}, [this] (float db) { engine.setMasterDb (db); later(); });
            addRow (text (words::limiterName, engine.limiterDb > 0.1f ? words::limiterOn : words::limiterOff, words::limiterName, words::limiterHelp,
                          engine.limiterDb > 0.1f ? ui::warn : ui::text3));
        }
    }
    else
    {
        inspector.name.clear();
        inspector.subName.clear();
    }

    // laid out again only when the rows themselves change (a value changing is a repaint, so a drag is never cut short)
    String shape;
    shape << selectedChannel << "|" << selectedMix << "|";

    for (const auto& section : sections)
    {
        shape << section.title << section.rows.size() << ":";

        for (const auto& row : section.rows)
            shape << (int) row.kind << row.label << ",";
    }

    if (shape != inspector.getProperties()["shape"].toString())
    {
        inspector.sections = std::move (sections);
        inspector.getProperties().set ("shape", shape);
        inspector.contentChanged();
        resized();
    }
    else
    {
        for (size_t i = 0; i < sections.size(); ++i)
            inspector.sections[i].rows.swapWith (sections[i].rows);

        inspector.repaint();
    }
}

void MixerPanel::select (int channelId)
{
    const auto was = selectedChannel;
    selectedChannel = channelId;
    fill();

    if ((was == 0) != (channelId == 0) && inspectorShown)
        resized();

    if (isShowing() && ! hasKeyboardFocus (true))
        grabKeyboardFocus();   // (so the arrow keys act on it)
}

//==============================================================================
void MixerPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    auto* owner = mixOwner();

    // the toolbar
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), barHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, barHeight - 1, getWidth(), 1);
    g.setColour (ui::text3);
    g.setFont (ui::small());
    g.drawText ("Mix", mixLabel, Justification::centredLeft, false);
    g.setColour (mixOwner() != nullptr ? ui::text3 : ui::textOff);
    g.drawText (words::moreMeName, moreMeLabel, Justification::centredLeft, false);
    g.setColour (ui::lineDark);
    g.fillRect (moreMeLabel.getX() - 7, 0, 1, barHeight - 1);

    // the band: which mix, a line of facts, and at the right anything that stops it being heard as meant
    // In a player's mix it takes their colour, with a line of it along the top and an "Editing" tag, so it
    // cannot be mistaken for the Main mix (spec 1.6). This is identity colour, never a state colour.
    auto band = bandArea;
    g.setColour (ui::bg2);
    g.fillRect (band);

    if (overviewShown)
    {
        // the overview is every mix at once: the band names it, and the first mix that cannot be heard as meant
        g.setColour (ui::lineDark);
        g.fillRect (band.removeFromBottom (1));
        band.reduce (8, 0);
        g.setColour (ui::text1);
        g.setFont (ui::heading());
        g.drawText (words::overviewView, band.removeFromLeft (textWidth (ui::heading(), words::overviewView)), Justification::centredLeft, false);
        band.removeFromLeft (10);

        StringArray warnings;

        for (const auto id : mixIds)
            if (const auto warning = outputWarning (id); warning.isNotEmpty() && (id == 0 || (engine.find (id) != nullptr && engine.find (id)->mixIndex >= 0)))
                warnings.add (words::overviewWarning (mixName (id), warning));

        if (! warnings.isEmpty())
        {
            const auto text = warnings.size() == 1 ? warnings[0] : words::mixesUnheard (warnings.size());
            auto right = band.removeFromRight (jmin (band.getWidth() / 2, textWidth (ui::small(), text) + 16));
            g.setColour (ui::warn);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) right.getX() + 4.0f, (float) right.getCentreY() }));
            g.setFont (ui::small());
            g.drawText (text, right.withTrimmedLeft (12), Justification::centredLeft, true);
            band.removeFromRight (12);
        }

        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (words::overviewFacts, band, Justification::centredLeft, true);
    }
    else
    {
        if (owner != nullptr)
        {
            const auto colour = colourOf (*owner);
            g.setColour (colour.withAlpha (0.24f));
            g.fillRect (band);
            g.setColour (colour);
            g.fillRect (band.withHeight (3));
        }

        g.setColour (ui::lineDark);
        g.fillRect (band.removeFromBottom (1));
        band.reduce (8, 0);

        if (owner != nullptr)
        {
            band.removeFromRight (backButton.getWidth() + 10);
            const auto tagFont = ui::font (11.0f, ui::Weight::bold);
            const auto tag = band.removeFromLeft (textWidth (tagFont, words::editing) + 12).withSizeKeepingCentre (textWidth (tagFont, words::editing) + 12, 16).translated (0, 1);
            g.setColour (colourOf (*owner));
            g.fillRoundedRectangle (tag.toFloat(), ui::corner);
            g.setColour (ui::textOnLit);
            g.setFont (tagFont);
            g.drawText (words::editing, tag, Justification::centred, false);
            band.removeFromLeft (8);
        }

        const auto name = mixName (selectedMix);
        g.setColour (ui::text1);
        g.setFont (ui::heading());
        const auto nameWidth = textWidth (ui::heading(), name);
        g.drawText (name, band.removeFromLeft (nameWidth), Justification::centredLeft, false);
        band.removeFromLeft (10);

        StringArray facts;

        if (owner != nullptr)
        {
            facts.add (words::playerMixFacts (owner->name));
        }
        else
        {
            auto muted = 0, standby = 0;

            for (const auto& channel : channels)
                if (auto* c = engine.find (channel.id))
                {
                    muted += c->muted ? 1 : 0;
                    standby += c->standby ? 1 : 0;
                }

            facts.add (words::mainMixFacts);
            const auto count = (int) std::count_if (channels.begin(), channels.end(), [] (const Channel& ch) { return ch.id != Engine::studioChannelId; });

            if (count > 0)
                facts.add (words::channelCount (count));

            if (muted > 0)     facts.add (words::mutedCount (muted));
            if (standby > 0)   facts.add (words::standbyCount (standby));
        }

        const auto output = outputOf (selectedMix);
        facts.add (output < 0 ? words::outputOff : shortOutput (Engine::outputName (output)));

        const auto warning = outputWarning (selectedMix);

        if (warning.isNotEmpty())
        {
            const auto width = jmin (band.getWidth() / 2, textWidth (ui::small(), warning) + 16);
            auto right = band.removeFromRight (width);
            g.setColour (ui::warn);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) right.getX() + 4.0f, (float) right.getCentreY() }));
            g.setFont (ui::small());
            g.drawText (warning, right.withTrimmedLeft (12), Justification::centredLeft, true);
            band.removeFromRight (12);
        }

        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (facts.joinIntoString (" · "), band, Justification::centredLeft, true);
    }

    // the Inspector with nothing selected
    if (! inspectorArea.isEmpty())
    {
        g.setColour (ui::lineDark);
        g.fillRect (inspectorArea.getX() - 1, inspectorArea.getY(), 1, inspectorArea.getHeight());

        if (selectedChannel == 0)
        {
            g.setColour (ui::bg2);
            g.fillRect (inspectorArea);
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawFittedText (words::inspectorEmpty, inspectorArea.reduced (24, 0).withHeight (60).withY (inspectorArea.getY() + 40), Justification::centred, 3, 1.0f);
        }
    }

    // the head over the pinned strip
    g.setColour (ui::bg3);
    g.fillRect (pinnedHead);
    g.setColour (ui::lineDark);
    g.fillRect (pinnedHead.withHeight (1).withY (pinnedHead.getBottom() - 1));
    g.fillRect (pinnedHead.withWidth (1));
    g.setColour (ui::text2);
    g.setFont (ui::font (11.0f, ui::Weight::bold));
    g.drawText ("Mix", pinnedHead.reduced (6, 0), Justification::centredLeft, false);

    // with no players: the empty state, centred where the strips would be
    if (channels.empty() && ! emptyArea.isEmpty())
    {
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (words::emptyTitle, emptyArea.withHeight (20), Justification::centred, false);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawFittedText (words::emptyText, emptyArea.withTrimmedTop (26).withHeight (32), Justification::centred, 2, 1.0f);
    }
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();

    // --- the toolbar: the mix selector at the left; the strip width, and room for Record take, at the right
    auto bar = area.removeFromTop (barHeight).withTrimmedBottom (1).reduced (8, 0);
    bar.removeFromRight (toolbarRightReserve);
    const auto inBar = [&bar] (int width, bool fromRight = false)
    {
        auto r = fromRight ? bar.removeFromRight (width) : bar.removeFromLeft (width);
        return r.withSizeKeepingCentre (width, ui::controlHeight);
    };

    inspectorButton.setBounds (inBar (76, true));
    bar.removeFromRight (12);
    narrowButton.setBounds (inBar (58, true));
    wideButton.setBounds (inBar (50, true));
    bar.removeFromRight (12);
    overviewButton.setBounds (inBar (108, true));
    stripsButton.setBounds (inBar (60, true));
    bar.removeFromRight (12);
    mixLabel = inBar (24);

    // after the mix buttons: More me, then Copy mix from. With many players More me's track gives up some of its
    // length first, then the buttons share what is left evenly (never overlapping what follows them).
    auto wanted = 0;

    for (auto* b : mixButtons)
        wanted += b->idealWidth() + 2;

    constexpr int fullTrack = 180, shortTrack = 110;
    const auto tailFor = [] (int track) { return 14 + 52 + track + 10 + 118; };
    const auto track = wanted > bar.getWidth() - tailFor (fullTrack) ? shortTrack : fullTrack;
    const auto tailWidth = tailFor (track);
    const auto room = jmax (0, bar.getWidth() - tailWidth);
    const auto squeeze = wanted > room ? (float) room / (float) wanted : 1.0f;
    const auto fair = mixButtons.isEmpty() ? 0 : room / mixButtons.size() - 2;

    Array<int> widths;
    auto total = 0;

    for (auto* b : mixButtons)
    {
        widths.add (wanted > room ? jmax (jmin (30, fair), (int) ((float) b->idealWidth() * squeeze)) : b->idealWidth());
        total += widths.getLast() + 2;
    }

    for (int i = 0; i < mixButtons.size(); ++i)
    {
        mixButtons[i]->setBounds (inBar (total > room ? fair : widths[i]));
        bar.removeFromLeft (2);
    }

    auto tail = bar.removeFromLeft (tailWidth);
    tail.removeFromLeft (14);
    moreMeLabel = tail.removeFromLeft (52).withSizeKeepingCentre (52, ui::controlHeight);
    moreMeControl->setBounds (tail.removeFromLeft (track).withSizeKeepingCentre (track, ui::controlHeight));
    tail.removeFromLeft (10);
    copyButton.setBounds (tail.removeFromLeft (118).withSizeKeepingCentre (118, ui::controlHeight));

    // --- the band
    bandArea = area.removeFromTop (bandHeight);
    backButton.setBounds (bandArea.withTrimmedRight (8).removeFromRight (118).withSizeKeepingCentre (118, ui::smallHeight + 2).translated (0, 1));

    // --- the Inspector at the far right, then the mix's own strip pinned beside it
    inspectorArea = inspectorShown ? area.removeFromRight (ChannelStrip::panelWidth + 1).withTrimmedLeft (1) : Rectangle<int>();
    inspectorPort.setBounds (inspectorArea);
    inspectorPort.setVisible (inspectorShown && selectedChannel != 0);
    inspector.setSize (inspectorArea.getWidth() - (inspector.sectionsHeight() > inspectorArea.getHeight() ? inspectorPort.getScrollBarThickness() : 0),
                       jmax (inspectorArea.getHeight(), inspector.sectionsHeight()));

    auto pinned = area.removeFromRight (ChannelStrip::masterWidth);
    pinnedHead = pinned.removeFromTop (groupHeight);
    masterStrip.setBounds (pinned);

    viewport.setBounds (area);
    overviewPort.setBounds (area);
    layoutStrips();

    // --- with no players, the empty state where the strips would be
    const auto empty = channels.empty();
    viewport.setVisible (! empty && ! overviewShown);   // (it would cover the empty state's words)
    overviewPort.setVisible (! empty && overviewShown);

    if (overviewShown)
        overview->setSize (jmax (overviewPort.getMaximumVisibleWidth(), overview->widthNeeded()), overview->heightNeeded());
    stageButton.setVisible (empty);
    addButton.setVisible (empty);
    emptyArea = empty ? area.withSizeKeepingCentre (jmin (420, area.getWidth() - 40), 100) : Rectangle<int>();

    if (empty)
    {
        auto buttons = emptyArea.withTrimmedTop (66).withHeight (ui::controlHeight);
        const auto total = 96 + 8 + 104;
        buttons = buttons.withSizeKeepingCentre (total, ui::controlHeight);
        stageButton.setBounds (buttons.removeFromLeft (96));
        buttons.removeFromLeft (8);
        addButton.setBounds (buttons);
    }

    repaint();
}

void MixerPanel::layoutStrips()
{
    // Channels stand under their player: a head as wide as the group's strips, then the strips. The strips never
    // grow longer than the window needs (the strip caps its fader at 500 px and leaves the rest blank above).
    const auto width = ChannelStrip::widthOf (narrow ? ChannelStrip::Size::narrow : ChannelStrip::Size::wide);
    const auto scrolls = strips.size() * width + summaries.size() * ChannelStrip::narrowWidth > viewport.getWidth();   // (the scroll bar takes its room only when it is there, so faders stay in line with the pinned strip)
    const auto height = jmax (100, viewport.getHeight() - (scrolls ? viewport.getScrollBarThickness() : 0));
    auto x = 0;
    content->heads.clear();

    for (const auto& group : groups)
    {
        const auto left = x;

        if (const auto s = summaryIds.indexOf (group.ownerId); s >= 0)
        {
            summaries[s]->setBounds (x, groupHeight, ChannelStrip::narrowWidth, height - groupHeight);
            x += ChannelStrip::narrowWidth;
        }
        else
        {
            for (const auto index : group.channels)
                if (const auto i = stripIds.indexOf (channels[(size_t) index].id); i >= 0)
                {
                    strips[i]->setBounds (x, groupHeight, width, height - groupHeight);
                    x += width;
                }
        }

        if (x > left)
            content->heads.push_back ({ { left, 0, x - left, groupHeight }, group.name, group.colour, group.ownerId,
                                        summaryIds.contains (group.ownerId), group.ownerId != roomGroupId });
    }

    content->setSize (jmax (x, viewport.getWidth()), height);
    content->repaint();
}

void MixerPanel::mouseDown (const MouseEvent& e)
{
    if (bandArea.contains (e.getPosition()) && ! overviewShown)
        select (-1);   // (the mix itself, for the Inspector)
}

void MixerPanel::mouseMove (const MouseEvent& e)
{
    // the band says whose mix this is; anywhere else on the panel itself says nothing
    auto* owner = mixOwner();
    const auto overBand = bandArea.contains (e.getPosition());
    getProperties().set (ui::helpNameId, overBand ? mixName (selectedMix) : String());
    getProperties().set (ui::helpTextId, ! overBand ? String() : (owner != nullptr ? words::bandHelp (owner->name) : words::mainMixHelp) + warningHelp (selectedMix));
}

//==============================================================================
bool MixerPanel::keyPressed (const KeyPress& key)
{
    if (key.getKeyCode() == 'Z' && key.getModifiers().isCommandDown())
    {
        say (words::undoElsewhere);   // (no mix setting can be undone yet; the one exception has its own menu item)
        return true;
    }

    // the arrows: Left and Right choose a channel, Up and Down nudge its fader (Shift: finer). On this tab they never step the setlist.
    const auto mods = key.getModifiers();
    const auto plain = ! (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown());

    if (! mods.isAnyModifierKeyDown() && (key.getKeyCode() == 'I' || key.getTextCharacter() == 'i'))
    {
        showInspector (! inspectorShown);
        return true;
    }

    if (! mods.isAnyModifierKeyDown() && (key.getKeyCode() == 'G' || key.getTextCharacter() == 'g'))
    {
        if (! channels.empty())
            showOverview (! overviewShown);

        return true;
    }

    // in the Send overview the arrows move the selected cell, and Return types its value (or opens it)
    if (overviewShown)
    {
        if (plain && ! mods.isShiftDown())
        {
            if (key.isKeyCode (KeyPress::leftKey))    { overview->move (0, -1); return true; }
            if (key.isKeyCode (KeyPress::rightKey))   { overview->move (0, 1);  return true; }
            if (key.isKeyCode (KeyPress::upKey))      { overview->move (-1, 0); return true; }
            if (key.isKeyCode (KeyPress::downKey))    { overview->move (1, 0);  return true; }
            if (key.isKeyCode (KeyPress::returnKey))  { overview->returnKey();  return true; }
        }

        if (key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey) || key.isKeyCode (KeyPress::upKey) || key.isKeyCode (KeyPress::downKey))
            return true;
    }

    if (plain && (key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey)))
    {
        step (key.isKeyCode (KeyPress::leftKey) ? -1 : 1);
        return true;
    }

    if (plain && (key.isKeyCode (KeyPress::upKey) || key.isKeyCode (KeyPress::downKey)))
    {
        if (auto* strip = selectedStrip())
            strip->nudge ((key.isKeyCode (KeyPress::upKey) ? 1.0f : -1.0f) * (mods.isShiftDown() ? 0.1f : 0.5f));

        return true;
    }

    if (key.getModifiers().isAnyModifierKeyDown())
        return false;

    if (key.isKeyCode (KeyPress::returnKey))
    {
        if (auto* strip = selectedStrip())
        {
            strip->typeValue();
            return true;
        }

        return false;
    }

    const auto c = key.getTextCharacter();

    if (c == 'm' || c == 'M' || key.getKeyCode() == 'M')
    {
        if (mixOwner() != nullptr)
        {
            say (words::muteMainOnly (mixOwner()->name));
        }
        else if (auto* m = engine.find (selectedChannel); m != nullptr && ! m->standby)
        {
            engine.setMuted (*m, ! m->muted);
            later();
            update();
        }

        return true;
    }

    if (c >= '0' && c <= '9')
    {
        const auto index = c - '0';

        if (index < mixIds.size() && isPositiveAndBelow (index, mixButtons.size()) && mixButtons[index]->isEnabled())
            selectMix (mixIds[index]);

        return true;
    }

    return false;
}

//==============================================================================
namespace
{
var rectIn (const Component& c, Rectangle<int> r, const Component& window)
{
    const auto at = window.getLocalArea (&c, r);
    auto* o = new DynamicObject();
    o->setProperty ("x", at.getX());
    o->setProperty ("y", at.getY());
    o->setProperty ("w", at.getWidth());
    o->setProperty ("h", at.getHeight());
    return var (o);
}

var describeStrip (const ChannelStrip& s, int id, const Component& window)
{
    auto* o = new DynamicObject();
    o->setProperty ("id", id);
    o->setProperty ("name", s.name);
    o->setProperty ("sub", s.subName);
    o->setProperty ("short", s.shortName);
    o->setProperty ("tag", s.tag);
    o->setProperty ("fader", s.hasFader ? var (s.fader()) : var());
    o->setProperty ("meter", s.hasMeter);
    o->setProperty ("standby", s.standby);
    o->setProperty ("quiet", s.quiet);
    o->setProperty ("selected", s.selected);
    o->setProperty ("wash", s.wash.isTransparent() ? String() : s.wash.toDisplayString (true));
    o->setProperty ("narrow", s.size == ChannelStrip::Size::narrow);
    o->setProperty ("faderHelp", s.faderHelpName + ": " + s.faderHelp);
    StringArray letters;

    for (const auto& l : s.letters)
        letters.add (l.letter + (l.state == ChannelStrip::Letter::on ? ":on" : l.state == ChannelStrip::Letter::implied ? ":implied" : ":off") + (l.enabled ? "" : ":disabled"));

    o->setProperty ("letters", letters.joinIntoString (" "));
    Array<var> sections;

    for (int i = 0; i < (int) s.sections.size(); ++i)
    {
        const auto& section = s.sections[(size_t) i];
        auto* so = new DynamicObject();
        so->setProperty ("title", section.title);
        so->setProperty ("open", section.open);
        Array<var> rows;

        for (int j = 0; j < section.rows.size(); ++j)
        {
            const auto& row = section.rows.getReference (j);
            auto* r = new DynamicObject();
            const char* kinds[] { "slot", "send", "text", "tick", "pan", "meter" };
            r->setProperty ("kind", kinds[(int) row.kind]);
            r->setProperty ("text", row.text);
            r->setProperty ("value", row.value);
            r->setProperty ("on", row.on);
            r->setProperty ("empty", row.empty);
            r->setProperty ("tag", row.tag);
            r->setProperty ("light", row.colour.isTransparent() ? String() : row.colour.toDisplayString (false));
            r->setProperty ("help", row.helpName + ": " + row.help);

            if (section.open)
                r->setProperty ("rect", rectIn (s, s.rowArea (i, j), window));

            rows.add (var (r));
        }

        so->setProperty ("rows", rows);
        sections.add (var (so));
    }

    o->setProperty ("sections", sections);

    if (s.hasFader)
        o->setProperty ("faderRect", rectIn (s, s.faderBounds(), window));

    o->setProperty ("rect", rectIn (s, s.getLocalBounds(), window));
    o->setProperty ("visible", s.isShowing());
    return var (o);
}
}

String MixerPanel::test (const StringArray& w)
{
    update();
    const auto verb = w[0];
    const auto stripOf = [this] (int id) -> ChannelStrip* { const auto i = stripIds.indexOf (id); return i >= 0 ? strips[i] : nullptr; };

    if (verb == "mix")
    {
        const auto id = w[1].getIntValue();

        if (id != 0 && (engine.find (id) == nullptr || ! mixIds.contains (id)))
            return "no such mix: " + w[1] + "\n";

        selectMix (id);
    }
    else if (verb == "width")
    {
        auto& b = w[1] == "narrow" ? narrowButton : wideButton;

        if (b.onClick != nullptr)
            b.onClick();
    }
    else if (verb == "select")
    {
        select (w[1] == "none" ? 0 : w[1] == "mix" ? -1 : w[1].getIntValue());
    }
    else if (verb == "fader")
    {
        auto* s = w[1] == "mix" ? &masterStrip : stripOf (w[1].getIntValue());

        if (s == nullptr)
            return "no strip: " + w[1] + "\n";

        s->nudge (w[2].getFloatValue() - s->fader());   // (as the arrow keys and a drag do: through the strip's own callback)
    }
    else if (verb == "send")
    {
        // send <channel id> <listener id> <dB>: the Sends bar on a Main-mix strip, through the strip's own callback
        auto* s = stripOf (w[1].getIntValue());
        const auto row = sendTargets.indexOf (w[2].getIntValue());

        if (s == nullptr || row < 0 || selectedMix != 0)
            return "no such send (Main mix only): " + w.joinIntoString (" ") + "\n";

        for (int i = 0; i < (int) s->sections.size(); ++i)
            if (s->sections[(size_t) i].title == words::sendsSection && s->onRowValue != nullptr)
            {
                s->sections[(size_t) i].rows.getReference (row).value = w[3].getFloatValue();
                s->onRowValue (i, row, w[3].getFloatValue());
            }
    }
    else if (verb == "section")
    {
        const auto kind = w[1] == "input" ? inputSection : w[1] == "effects" ? effectsSection : w[1] == "sends" ? sendsSection : -1;

        if (kind < 0)
            return "no such section: " + w[1] + "\n";

        sectionOpen[kind] = w[2] != "closed";
        later();
    }
    else if (verb == "scroll")
    {
        viewport.setViewPosition (w[1].getIntValue(), 0);
    }
    else if (verb == "key")
    {
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 1));

        if (! key.isValid() || ! keyPressed (key))
            return "key not taken: " + w.joinIntoString (" ") + "\n";
    }
    else if (verb == "dump")
    {
        auto* window = getTopLevelComponent();
        auto* root = new DynamicObject();
        root->setProperty ("mix", selectedMix);
        root->setProperty ("mixName", mixName (selectedMix));
        root->setProperty ("narrow", narrow);
        root->setProperty ("selected", selectedChannel);
        root->setProperty ("warning", outputWarning (selectedMix));
        root->setProperty ("empty", channels.empty());
        root->setProperty ("scrollX", viewport.getViewPositionX());
        root->setProperty ("contentWidth", content->getWidth());
        root->setProperty ("viewWidth", viewport.getViewWidth());
        root->setProperty ("back", backButton.isVisible());
        root->setProperty ("moreMe", moreMeControl->isEnabled() ? var (moreMe (selectedMix)) : var());
        root->setProperty ("moreMeShown", moreMeControl->value);
        root->setProperty ("canUndoCopy", canUndoCopy());
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("view", overviewShown ? "overview" : "strips");
        root->setProperty ("inspectorShown", inspectorShown);
        root->setProperty ("said", said);

        if (inspectorShown)
            root->setProperty ("inspector", selectedChannel == 0 ? var ("empty") : describeStrip (inspector, selectedChannel, *window));

        if (overviewShown)
        {
            // every cell as the overview reads it, to compare with /state
            Array<var> cells, cols;

            for (const auto id : overview->columns)
                cols.add (id);

            for (int i = 0; i < (int) overview->lines.size(); ++i)
            {
                const auto& l = overview->lines[(size_t) i];
                const char* kinds[] { "head", "channel", "footHead", "moreMe", "level", "click", "output" };

                for (int col = 0; col < overview->columns.size(); ++col)
                {
                    float db = 0.0f;

                    if (! overview->isLevel (l, col))
                        continue;

                    overview->valueAt (l, col, db);
                    auto* o = new DynamicObject();
                    o->setProperty ("kind", kinds[(int) l.kind]);
                    o->setProperty ("channel", l.kind == Overview::Kind::channel ? var (channels[(size_t) l.channel].id) : var());
                    o->setProperty ("mix", overview->columns[col]);
                    o->setProperty ("db", db);
                    o->setProperty ("selected", i == overview->selLine && col == overview->selCol);
                    o->setProperty ("rect", rectIn (*overview, overview->cellArea (i, col), *window));
                    cells.add (var (o));
                }
            }

            root->setProperty ("columns", cols);
            root->setProperty ("cells", cells);
        }
        Array<var> buttons;

        for (auto* b : mixButtons)
        {
            auto* o = new DynamicObject();
            o->setProperty ("id", b->mixId);
            o->setProperty ("name", b->name);
            o->setProperty ("lit", b->lit);
            o->setProperty ("enabled", b->isEnabled());
            o->setProperty ("rect", rectIn (*b, b->getLocalBounds(), *window));
            buttons.add (var (o));
        }

        root->setProperty ("mixButtons", buttons);
        Array<var> list;

        for (int i = 0; i < strips.size(); ++i)
            list.add (describeStrip (*strips[i], stripIds[i], *window));

        root->setProperty ("strips", list);
        Array<var> folds;

        for (int i = 0; i < summaries.size(); ++i)
        {
            auto v = describeStrip (*summaries[i], summaryIds[i], *window);
            v.getDynamicObject()->setProperty ("group", summaryIds[i]);
            folds.add (v);
        }

        root->setProperty ("summaries", folds);
        Array<var> headList;

        for (const auto& head : content->heads)
        {
            auto* o = new DynamicObject();
            o->setProperty ("group", head.ownerId);
            o->setProperty ("name", head.name);
            o->setProperty ("folded", head.folded);
            o->setProperty ("rect", rectIn (*content, head.area, *window));
            headList.add (var (o));
        }

        root->setProperty ("heads", headList);
        root->setProperty ("master", describeStrip (masterStrip, -1, *window));
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else if (verb == "moreme")
    {
        // moreme <dB>: as if typed into More me (one change: capped at 6 dB)
        if (moreMeControl->onChange != nullptr && moreMeControl->isEnabled())
            moreMeControl->onChange (w[1].getFloatValue());
        else
            return "More me is off in the Main mix\n";
    }
    else if (verb == "copy")
    {
        if (mixOwner() == nullptr)
            return "Copy mix from is off in the Main mix\n";

        copyMix (selectedMix, w[1].getIntValue());
    }
    else if (verb == "undocopy")
    {
        if (! canUndoCopy())
            return "nothing to undo\n";

        undoCopy();
    }
    else if (verb == "fold")
    {
        // fold <owner id, or -3 for the Room> on|off: as a click on the group's arrow
        const auto id = w[1].getIntValue();

        if (std::none_of (groups.begin(), groups.end(), [id] (const Group& g) { return g.ownerId == id; }))
            return "no such group: " + w[1] + "\n";

        setFolded (id, w[2] != "off");
    }
    else if (verb == "foldm")
    {
        // foldm <owner id>: a click on a folded group's M
        const auto i = summaryIds.indexOf (w[1].getIntValue());

        if (i < 0 || summaries[i]->letters.isEmpty() || summaries[i]->onLetter == nullptr)
            return "no M on that group's strip\n";

        summaries[i]->onLetter (0, {});
    }
    else if (verb == "view")
    {
        showOverview (w[1] == "overview");
    }
    else if (verb == "cell")
    {
        // cell <channel id | moreme | level | click | output> <mix id> [dB]: selects that cell of the overview and sets
        // it as a drag or typing would (click: toggles; output: only selects)
        if (! overviewShown)
            return "the Send overview is not shown\n";

        const auto what = w[1];
        const auto line = what == "moreme" ? overview->lineOfKind (Overview::Kind::moreMe)
                        : what == "level"  ? overview->lineOfKind (Overview::Kind::level)
                        : what == "click"  ? overview->lineOfKind (Overview::Kind::click)
                        : what == "output" ? overview->lineOfKind (Overview::Kind::output)
                        : overview->lineOfChannel (what.getIntValue());
        const auto col = overview->columns.indexOf (w[2].getIntValue());

        if (line < 0 || col < 0)
            return "no such cell: " + w.joinIntoString (" ") + "\n";

        overview->select (line, col);
        const auto& l = overview->lines[(size_t) line];

        if (w[3].isNotEmpty())
        {
            if (! overview->isLevel (l, col))
                return "not a level: " + w.joinIntoString (" ") + "\n";

            overview->setValue (l, col, w[3].getFloatValue());
        }
        else if (l.kind == Overview::Kind::click)
        {
            overview->act (line, col);
        }
    }
    else if (verb == "inspector")
    {
        showInspector (w[1] != "off");
    }
    else if (verb == "inspectorrow")
    {
        // inspectorrow <section title, _ for spaces> <row> [value]: a click on that row of the Inspector, or a value set as a drag would
        const auto title = w[1].replace ("_", " ");

        for (int i = 0; i < (int) inspector.sections.size(); ++i)
            if (inspector.sections[(size_t) i].title == title && isPositiveAndBelow (w[2].getIntValue(), inspector.sections[(size_t) i].rows.size()))
            {
                const auto row = w[2].getIntValue();

                if (w[3].isNotEmpty())
                {
                    inspector.sections[(size_t) i].rows.getReference (row).value = w[3].getFloatValue();
                    inspector.onRowValue (i, row, w[3].getFloatValue());
                }
                else
                {
                    inspector.onRow (i, row, false);
                }

                update();
                return {};
            }

        return "no such row: " + w.joinIntoString (" ") + "\n";
    }
    else
    {
        return "unknown: mixertab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
