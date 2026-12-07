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
String sharedWith (const String& output, const StringArray& others)   { return "Shares " + output + " with " + others.joinIntoString (" and "); }
const String bandWarningHelp = "Whoever listens there hears these mixes added together. Choose another output on the mix's strip.";

// a channel strip
String faderMainName (const String& channel)   { return channel; }
String faderMainHelp (const String& channel, const String& player)
{
    return "Level of " + player + "'s " + channel.toLowerCase() + " in the Main mix: the room and every headphone mix that has it.";
}
String faderMixName (const String& channel, const String& player)   { return channel + " in " + mixOf (player); }
String faderMixHelp (const String& player)
{
    return "How loud this is in " + player + "'s headphones. To take it out of their headphones only, pull this fader down.";
}
String faderMutedName (const String& channel)  { return channel + " (muted for everyone)"; }
const String faderMutedHelp = "Nobody hears it. Press 0 and unmute it in the Main mix.";
const String meterHelp = "How loud this channel is right now, after its Main mix fader and mute. In a player's mix it does not "
                         "follow that mix's fader. The white line holds the last peak.";
const String muteName = "Mute";
const String muteHelp = "Silences this channel in every mix: the room and everyone's headphones. Press M.";
const String selectKeys = " Click to select; then Left and Right choose the next channel, Up and Down nudge its fader, Return types a level.";
String plateHelp (const String& player)        { return player + "'s." + selectKeys; }
String plateHelpMe (const String& player)      { return player + "'s own channel, marked \"me\" in " + mixOf (player) + "." + selectKeys; }
const String muteMainOnly = "There is no mute in a player's mix: pull the fader down to take a channel out of their headphones. "
                            "Press 0 for the Main mix, where M mutes for everyone.";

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
String sendHelp (const String& channel, const String& player, const String& listener)
{
    return "How loud " + player + "'s " + channel.toLowerCase() + " is in " + listener + "'s headphones. Drag sideways, double-click for 0 dB, click the number to type.";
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

    masterStrip.onSelect = [this] (bool) { select (0); };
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
void MixerPanel::selectMix (int ownerId)
{
    selectedMix = ownerId;
    later();
    update();
}

void MixerPanel::tick()
{
    if (stale)
        update();

    for (auto* strip : strips)
        strip->tick();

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

    for (int i = 0; i < strips.size(); ++i)
        for (const auto& channel : channels)
            if (channel.id == stripIds[i])
                fillChannel (*strips[i], channel);

    for (int i = 0; i < summaries.size(); ++i)
        for (const auto& group : groups)
            if (group.ownerId == summaryIds[i])
                fillSummary (*summaries[i], group);

    fillMaster();
    backButton.setVisible (owner != nullptr);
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
                row.help = song ? words::songSendHelp (listener->name) : words::sendHelp (channel.name, channel.player, listener->name);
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
            strip.faderHelp = c->muted ? words::faderMutedHelp : words::faderMixHelp (owner->name);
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
    slot.help = words::outputHelp (owner != nullptr ? owner->name : String()) + (warning.isNotEmpty() ? " " + warning + "." : String());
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

void MixerPanel::select (int channelId)
{
    selectedChannel = channelId;
    fill();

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

    narrowButton.setBounds (inBar (58, true));
    wideButton.setBounds (inBar (50, true));
    bar.removeFromRight (12);
    mixLabel = inBar (24);

    constexpr int tailWidth = 14 + 52 + 180 + 10 + 118;   // after the mix buttons: More me, then Copy mix from
    auto room = bar.getWidth() - tailWidth;
    auto wanted = 0;

    for (auto* b : mixButtons)
        wanted += b->idealWidth() + 2;

    const auto squeeze = wanted > room ? (float) room / (float) wanted : 1.0f;

    for (auto* b : mixButtons)
    {
        b->setBounds (inBar (jmax (30, (int) ((float) b->idealWidth() * squeeze))));
        bar.removeFromLeft (2);
    }

    auto tail = bar.removeFromLeft (tailWidth);
    tail.removeFromLeft (14);
    moreMeLabel = tail.removeFromLeft (52).withSizeKeepingCentre (52, ui::controlHeight);
    moreMeControl->setBounds (tail.removeFromLeft (180).withSizeKeepingCentre (180, ui::controlHeight));
    tail.removeFromLeft (10);
    copyButton.setBounds (tail.removeFromLeft (118).withSizeKeepingCentre (118, ui::controlHeight));

    // --- the band
    bandArea = area.removeFromTop (bandHeight);
    backButton.setBounds (bandArea.withTrimmedRight (8).removeFromRight (118).withSizeKeepingCentre (118, ui::smallHeight + 2).translated (0, 1));

    // --- the mix's own strip, pinned at the right
    auto pinned = area.removeFromRight (ChannelStrip::masterWidth);
    pinnedHead = pinned.removeFromTop (groupHeight);
    masterStrip.setBounds (pinned);

    viewport.setBounds (area);
    layoutStrips();

    // --- with no players, the empty state where the strips would be
    const auto empty = channels.empty();
    viewport.setVisible (! empty);   // (it would cover the empty state's words)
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

void MixerPanel::mouseMove (const MouseEvent& e)
{
    // the band says whose mix this is; anywhere else on the panel itself says nothing
    auto* owner = mixOwner();
    const auto overBand = bandArea.contains (e.getPosition());
    getProperties().set (ui::helpNameId, overBand ? mixName (selectedMix) : String());
    getProperties().set (ui::helpTextId, ! overBand ? String() : owner != nullptr ? words::bandHelp (owner->name) : words::mainMixHelp);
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
            say (words::muteMainOnly);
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
    else if (verb == "view" || verb == "inspector")
    {
        return "not built in this stage: " + w.joinIntoString (" ") + "\n";
    }
    else
    {
        return "unknown: mixertab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
