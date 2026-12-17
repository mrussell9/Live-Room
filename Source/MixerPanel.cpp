#include "MixerPanel.h"
#include "StageControls.h"
#include "Studio/Project.h"
#include "Studio/StudioLook.h"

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
const String mainMixHelp = "What the room hears through the main outputs. Its overall level is the Output master, on the Output page. Press 0 to come back here.";
String playerMixHelp (const String& player, int key)
{
    return "What " + player + " hears in their headphones. Changes here affect nobody else. If " + player
         + " changes it from their phone, the faders move here too." + (key > 0 && key <= 9 ? " Press " + String (key) + "." : String());
}
const String noMixLeft = "Live Room can carry eight player mixes, and they are all taken.";
const String mixMenuName = "Mix";
const String mixMenuHelp = "Whose mix the faders below set: the Main mix (what the room hears) or one player's headphones. Keys 0 to 9." ;

// the band under the toolbar
const String editing = "Editing";
String bandHelp (const String& player)         { return "You are changing what " + player + " hears. Press 0 to go back to the Main mix."; }
const String ownTag = "own";
String groupHelp (const String& player)        { return player + "'s channels. Click the arrow to fold them into one strip."; }
const String roomHelp = "The song's playback: how loud it is in these headphones. Click the arrow to fold it into one strip.";
String foldedHeadHelp (const String& name)     { return name + ", folded. Click the arrow or double-click the strip to open it again."; }
const String mainMixFacts = "What the room hears";
const String songNotInMain = "Song playback: players' headphones only";
String playerMixFacts (const String& player)   { return "What " + player + " hears in their headphones. Nobody else's mix changes"; }
String channelCount (int n)                    { return n == 1 ? String ("1 channel") : String (n) + " channels"; }
String mutedCount (int n)                      { return String (n) + " muted"; }
String standbyCount (int n)                    { return String (n) + " on standby"; }
const String mainOff = "Off: the room hears nothing";
String mixOff (const String& player)           { return "No headphones chosen: " + player + " hears nothing"; }
String unavailable (const String& output)      { return output + " (unavailable)"; }
String unavailableHelp (const String& output, const String& device)
{
    return output + (output.startsWith ("Outputs") ? " are" : " is") + " not on the audio device in use" + (device.isNotEmpty() ? " (" + device + ")" : String())
         + ". Connect the interface, or choose another output.";
}
String sharedWith (const String& output, const StringArray& others)   { return "Shares " + output + " with " + others.joinIntoString (" and "); }
const String bandWarningHelp = "Whoever listens there hears these mixes added together. Choose another output in the toolbar.";

// a channel strip
String faderMainName (const String& channel)   { return channel; }
String faderMainHelp (const String& channel, const String& player)
{
    return "Level of " + player + "'s " + channel.toLowerCase() + " in the Main mix: the room's speakers, and its recordings when played back. Headphones are set in each player's mix.";
}
String faderMixName (const String& channel, const String& player)   { return channel + " in " + mixOf (player); }
// how loud one channel is in one player's headphones (their own channel, tagged "own": "Yash hearing themselves: ...")
String howLoud (const String& channel, const String& player, const String& listener, bool own)
{
    return own ? listener + " hearing themselves: how loud their own " + channel.toLowerCase() + " is in their headphones."
               : "How loud " + player + "'s " + channel.toLowerCase() + " is in " + listener + "'s headphones.";
}
String faderMixHelp (const String& channel, const String& player, const String& listener, bool own)
{
    return howLoud (channel, player, listener, own) + " To take it out of their headphones only, pull this fader down.";
}
String faderMutedName (const String& channel)  { return channel + " (muted for everyone)"; }
String faderMutedHelp (const String& player)   { return "Nobody hears it. Unmute it with Mute for everyone on " + player + "'s tab."; }
const String selectKeys = " Click to select; then Left and Right choose the next channel, Up and Down nudge its fader, Return types a level.";
String plateHelp (const String& player)        { return player + "'s." + selectKeys; }
String plateHelpMe (const String& player)      { return player + "'s own channel, tagged \"own\" in " + mixOf (player) + "." + selectKeys; }
const String standby = "standby";
String standbyHelp (const String& player)      { return "Not sounding. " + player + " makes it live on their tab or from their phone. Its level can still be set here."; }
const String standbyFaderHelp = " On standby: the level is kept and heard when it goes live.";

// a folded group: one strip for all its channels
String foldedSub (int n)                       { return String (n) + " ch"; }
String foldedPlateHelp (const String& name, int n)
{
    return name + "'s " + channelCount (n) + ", folded into one strip. Double-click to open them again.";
}
String foldedMeterHelp (const String& name)    { return "The loudest of " + name + "'s channels right now."; }

// the Song strip, in the Room group (player mixes only)
const String roomGroup = "Song";   // (the group holds only the song's playback; it was "Room", which read as the room's speakers)
const String songName = "Song";
const String songMixSub = "Playback";
String songMixHelp (const String& player)      { return "How loud playback is in " + player + "'s headphones."; }

// the mix's own strip (player mixes only)
const String outputOff = "Off";
const String noHeadphones = "No headphones chosen";
String mixFaderName (const String& player)     { return mixOf (player) + " level"; }
const String mixLevelSub = "Level";
String mixFaderHelp (const String& player)     { return "Overall level of " + mixOf (player) + ", after all its channels."; }
String mixMeterHelp (const String& player)     { return "How loud " + mixOf (player) + " is right now."; }

// Output / Hears through and Hears the click, in the toolbar
const String outputCaption = "Output";
const String hearsCaption = "Hears through";
String outputHelp (const String& player)
{
    return player.isEmpty() ? String ("Which outputs on the interface the Main mix plays from: the room's speakers. Click to choose.")
                            : "Which output on the interface " + mixOf (player) + " plays from. " + player + "'s headphones should be plugged in there. Click to choose.";
}
String outputMenuTitle (const String& player)  { return player.isEmpty() ? String ("Where the room hears") : "Where " + player + " hears"; }
String hearsNothing (const String& player)     { return player.isEmpty() ? String ("the room hears nothing") : player + " hears nothing"; }
const String freeOutput = "free";
const String oneOutput = "One output: same sound in both ears";
const String clickTickName = "Hears the click";
String clickTickHelp (const String& player)    { return "Whether " + player + " hears the click when it is on. K turns the click on and off for the band."; }
const String clickBandOff = " The band's click is off; press K to turn it on.";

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
const String copyHelp = "Replace this mix's levels, pans and mutes with another mix's. Undo copy, in this menu, puts the old ones back.";
const String copyOff = "Choose a player's mix to copy another mix into it.";
String undoCopyItem (const String& player)     { return "Undo copy (" + player + "'s levels before)"; }
const String undoCopyNothing = "Undo copy";
String copied (const String& from, const String& to)
{
    return "Copied " + (from == mainMixName ? "the " + from : from) + " into " + to + ". To go back, choose Copy mix from > Undo copy.";
}
String uncopied (const String& to)             { return "Put back " + to + "'s levels from before the copy."; }
const String undoElsewhere = "Undo works in the Studio. To undo a copy, use Copy mix from > Undo copy.";

// the meter (Design/04 1.10, 1.4.5): in a player's mix it is before the fader
const String mainMeterHelp = "How loud this channel is right now in the Main mix. The white line holds the last peak.";
String preMeterName (const String& channel)    { return channel + " is playing"; }
String preMeterHelp (const String& listener, bool faderDown)
{
    return "How loud it arrives at " + mixOf (listener) + ", before this fader. "
         + (faderDown ? "Turned down here, " + listener + " does not hear it." : String ("The white line holds the last peak."));
}

// pan (Design/04 1.4.1); {pan} is the value as read ("Centre", "L30")
const String panActions = String::fromUTF8 (" \xc2\xb7 Drag \xc2\xb7 Shift-drag fine \xc2\xb7 Double-click: centre \xc2\xb7 Click the number to type");
String panMainName (const String& channel)     { return "Pan, " + channel + " in the Main mix"; }
const String panMainHelp = "Where it sits between the room's left and right speakers, and where its takes play back: {pan}. Headphones have their own pan in each player's mix." + panActions;
String panMixName (const String& channel, const String& listener)   { return "Pan, " + channel + " in " + mixOf (listener); }
String panMixHelp (const String& listener)     { return "Where " + listener + " hears it, from the left ear to the right: {pan}. Nobody else's mix changes." + panActions; }
const String panReadHelp = String::fromUTF8 ("{pan} \xc2\xb7 Click: type C, L 30 or R 30");
const String panOffName = "Pan (off)";
String panOffHelp (const String& listener)
{
    return listener.isEmpty() ? String ("The Main mix plays from one output, so it is the same in both ears. Choose a pair in Output to use pan; {pan} is kept until then.")
                              : mixOf (listener) + " plays from one output, so it is the same in both ears. Choose a pair in Hears through to use pan; {pan} is kept until then.";
}
String panOffBand (bool player)                { return String::fromUTF8 ("One output: pan is off \xc2\xb7 choose a pair in ") + (player ? "Hears through" : "Output"); }
// a doubled channel (Design/07 A3b; Engine::isDoubled): its pan is not used, in any mix
const String panDoubledName = "Pan (doubled)";
String panDoubledHelp (const String& channel, const String& player)
{
    return channel + " is doubled: it plays on both sides, the played take left and the copy right, so it can't be panned. Its pan, {pan}, is kept. "
           "To pan it again, turn off the Doubler on " + player + "'s amp page.";
}
// ...and a mix on one output with a doubled channel in it: its listener hears that guitar plain (07 A3b; the phone says
// "Not heard in your headphones: one output" under the player's own Doubler row)
// `pair` is a free pair of outputs by name ("Outputs 1-2"), or empty when none is free (then "a pair": the reviewer, D7)
String doublerPlainBand (const String& listener, const String& pair)
{
    return String::fromUTF8 ("One output: pan is off and ") + (listener.isEmpty() ? String ("the room") : listener)
         + String::fromUTF8 (" can't hear the Doubler \xc2\xb7 choose ") + (pair.isEmpty() ? String ("a pair") : pair)
         + " in " + (listener.isEmpty() ? "Output" : "Hears through");
}
String doublerPlainHelp (const String& listener, const String& pair)
{
    const auto choose = pair.isEmpty() ? String ("then choose that pair in ") : "then choose " + pair + " in ";
    return listener.isEmpty()
        ? " The room can't hear the Doubler. The Main mix plays from one output, so a doubled guitar plays plain, as with the Doubler off. "
          "To hear it, the room's speakers must be plugged into two outputs: " + choose + "Output."
        : " " + listener + " can't hear the Doubler. " + mixOf (listener) + " plays from one output, so a doubled guitar is heard plain, as with the Doubler off. "
          "To hear it, " + listener + "'s headphones must be plugged into two outputs, left and right: " + choose + "Hears through.";
}
String firstMainPan (const String& channel)    { return "Pan in the Main mix also sets where " + channel + (channel.endsWithIgnoreCase ("s") ? "'" : "'s") + " takes play back."; }

// M, mute in this mix, and the two mutes (Design/04 1.4.2)
const String mLetter = "M";
String muteName (const String& listener)       { return "Mute in " + mixOf (listener); }
String muteHelp (const String& channel, const String& listener)
{
    return "Takes " + channel + " out of " + listener + "'s headphones only. Everyone else still hears it; its level here is kept. · Click · M";
}
String mutedHereName (const String& listener)  { return "Muted in " + mixOf (listener); }
String mutedHereHelp (const String& channel, const String& listener, bool everyone)
{
    return listener + " does not hear " + channel + "; everyone else does."
         + (everyone ? String (" It is also muted for everyone, so releasing M here alone will not bring it back.") : String())
         + " · Click: hear it again · M";
}
const String mutedEveryoneName = "Muted for everyone";
String mutedEveryoneMHelp (const String& channel, const String& listener)
{
    return "Nobody hears " + channel + ". · Click: unmute it on its player's tab, or also mute it in " + mixOf (listener);
}
const String unmuteOnStage = "Unmute for everyone (on its player's tab)";
String alsoMuteHere (const String& listener)   { return "Also mute in " + mixOf (listener); }
const String mInMainMix = "In the Main mix, Mute for everyone is on the player's tab.";
String songHasNoM (const String& listener)     { return "The Song has no M: pull its fader down to take it out of " + listener + "'s headphones."; }

// the state note above the pan: two lines; a link reads with "›" and is underlined
const String more = String::fromUTF8 (" \xe2\x80\xba");
const StringArray noteHere { "Muted in", "this mix" };
const StringArray noteEveryone { "Muted for", "everyone" + more };
const StringArray noteBoth { "Muted for all", "+ this mix" };
const StringArray noteBothShort { "Muted: all", "+ this mix" };
String noteHereHelp (const String& channel, const String& listener)   { return "Only " + listener + " does not hear " + channel + ". · M on this strip: hear it again"; }
String noteEveryoneHelp (const String& channel, const String& player)
{
    return "Nobody hears " + channel + ", in the room or in any headphones. · Click: go to " + player + "'s tab, where Mute for everyone unmutes it";
}
String noteBothName (const String& listener)   { return "Muted for everyone, and in " + mixOf (listener); }
String noteBothHelp (const String& listener)   { return "Unmute it on its player's tab and release M here for " + listener + " to hear it. · Click: go to that tab"; }

// the pinned Mix strip's limiter (Design/04 1.6)
const String limLight = "Lim";
const String limName = "Lim";
String limHelp (const String& listener)
{
    return "Lights when " + mixOf (listener) + " is too loud for its output and Live Room holds it down. Pull the Mix level down (or the loudest channels) until it stays dark.";
}
const StringArray noteTooLoud { "Too loud:", "lower Mix level" };
const String tooLoudName = "Too loud";
String tooLoudHelp (const String& listener)
{
    return mixOf (listener) + " is too loud for its output, so Live Room is holding it down and it may sound squashed. Lower the Mix level until the words go.";
}
String tooLoudDot (const String& listener)     { return " " + mixOf (listener) + " is too loud: lower its Mix level."; }

// with no players
const String emptyTitle = "No players yet";
const String emptyText = "Each player you add gets a channel here for every instrument and microphone, and a headphone mix of their own.";
const String goToStageHelp = "The room, where players are added.";
}
}

namespace
{
int textWidth (const Font& font, const String& text)   { return roundToInt (std::ceil (GlyphArrangement::getStringWidth (font, text))); }
String shortOutput (const String& name)                 { return name.upToFirstOccurrenceOf (" (", false, false); }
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

    int idealWidth() const   { return textWidth (ui::strong(), name) + 22 + 6; }   // (6: room for the Too loud dot at the right end, so no name moves when it comes)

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
        g.drawText (name, getLocalBounds().withTrimmedLeft (mixId != 0 ? 4 : 0).withTrimmedRight (6), Justification::centred, true);

        if (warnDot)   // the mix is too loud (Design/04 1.6): seen from any mix. A ring, not a filled dot: it ranks below
        {              // a filled orange ("hears nothing", an unavailable output) (the advocate's pass of 2026-12-08)
            g.setColour (ui::warn);
            g.drawEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ area.getRight() - 6.0f, area.getCentreY() }), 1.5f);
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }

    const int mixId;
    const String name;
    const Colour colour;
    bool lit = false, warnDot = false;
    String help;                       // (its help line without the Too loud sentence)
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
/** OUTPUT / HEARS THROUGH in the toolbar: where the chosen mix plays, as a menu button (the value, a small arrow).
    Its words turn orange when nobody may hear the mix as meant (no output, shared, or not on the device). */
class MixerPanel::MenuBox final : public Component
{
public:
    MenuBox()   { setWantsKeyboardFocus (false); setRepaintsOnMouseActivity (true); }

    String text;
    String shortText;                    // drawn instead when `text` does not fit whole ("Outputs 5-6" for "Outputs 5-6 (unavailable)": the orange says it, the band's warning says why)
    bool warn = false, open = false;
    bool ringRoom = false, ring = false;   // (the mix menu) room for, and, an orange ring before the arrow: another mix is too loud
    Colour stripe;                       // a player's identity colour at the left edge (the mix menu, on a player's mix)
    std::function<void()> onClick;

    int idealWidth (const String& longest) const   { return 7 + textWidth (ui::body(), longest) + 18 + 4 + (ringRoom ? 10 : 0); }
    int shortestWidth() const                      { return idealWidth (shortText.isNotEmpty() ? shortText : text); }
    String shownText() const                       { return getWidth() >= idealWidth (text) || shortText.isEmpty() ? text : shortText; }
    bool cut() const                               { return getWidth() < idealWidth (shownText()); }

    void paint (Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (open ? ui::sel : ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        if (! stripe.isTransparent())
        {
            g.setColour (stripe);
            g.fillRect (area.withWidth (3.0f).reduced (0.0f, 1.0f).translated (1.0f, 0.0f));
        }

        Path arrow;
        const auto x = (float) getWidth() - 9.0f, y = (float) getHeight() * 0.5f;
        arrow.addTriangle (x - 3.0f, y - 1.5f, x + 3.0f, y - 1.5f, x, y + 2.0f);
        g.setColour (ui::text3);
        g.fillPath (arrow);

        if (ring)
        {
            g.setColour (ui::warn);
            g.drawEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ x - 11.0f, y }), 1.5f);
        }

        g.setColour (warn ? ui::warn : ui::text1);
        g.setFont (ui::body());
        g.drawText (shownText(), getLocalBounds().withTrimmedLeft (7).withTrimmedRight (18 + (ringRoom ? 10 : 0)), Justification::centredLeft, true);
    }

    void mouseDown (const MouseEvent&) override   { if (onClick != nullptr) onClick(); }
};

namespace
{
/** The metronome, as on the Stage toolbar's click button: a tall triangle with its arm. */
void drawMetronome (Graphics& g, Rectangle<float> box, Colour colour)
{
    const auto c = box.getCentre();
    Path body;
    body.addTriangle (c.x - 4.5f, c.y + 6.0f, c.x + 4.5f, c.y + 6.0f, c.x, c.y - 6.5f);
    g.setColour (colour);
    g.strokePath (body, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawLine (c.x, c.y + 3.5f, c.x + 4.5f, c.y - 4.0f, 1.3f);
}
}

//==============================================================================
/** HEARS THE CLICK in the toolbar (a player's mix only): a tick box and its words. While the band's click is off
    it is drawn dimmed (the help line says why) and can still be ticked. */
class MixerPanel::ClickTick final : public Component
{
public:
    ClickTick()   { setWantsKeyboardFocus (false); setRepaintsOnMouseActivity (true); }

    bool on = false, bandOff = false;
    bool compact = false;    // the toolbar's last give-way but one: the tick box and a metronome, its name in the help line
    std::function<void()> onClick;

    int idealWidth() const   { return compact ? compactWidth : 19 + textWidth (ui::body(), words::clickTickName) + 2; }
    static constexpr int compactWidth = 19 + 16;

    void paint (Graphics& g) override
    {
        const auto over = isMouseOver();
        const auto box = Rectangle<float> (0.5f, ((float) getHeight() - 12.0f) * 0.5f, 12.0f, 12.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (on ? (bandOff ? ui::lit.withAlpha (0.5f) : ui::lit) : over ? ui::text3 : ui::tick);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);

        if (on)
        {
            g.setColour (bandOff ? ui::lit.withAlpha (0.5f) : ui::lit);
            g.fillRect (box.reduced (3.0f));
        }

        auto text = getLocalBounds().withTrimmedLeft (19);

        if (compact)
        {
            drawMetronome (g, text.withWidth (16).toFloat(), bandOff ? ui::text3 : ui::text1);
            return;
        }

        g.setColour (bandOff ? ui::text3 : ui::text1);
        g.setFont (ui::body());
        g.drawText (words::clickTickName, text, Justification::centredLeft, false);
    }

    void mouseDown (const MouseEvent&) override   { if (onClick != nullptr) onClick(); }
};

//==============================================================================
namespace
{
// A group head's name (Design/04 1.2, beginner-advocate 2026-12-08): like a strip's name, one line drawn up to 15%
// narrower, else two lines (every head then takes two, so the strips stay in line), else a short form that stays
// distinct ("Guitarist 2" -> "Gtr 2", "John Smith" -> "JS"), the whole name on hover. Never an ellipsis.
constexpr float headSquash = 0.85f;

bool headFits (const String& line, int room)
{
    return GlyphArrangement::getStringWidth (ui::heading(), line) * headSquash <= (float) room;
}

StringArray headLinesFor (const String& name, int room)   // one line, two, or nothing (it does not fit two)
{
    if (headFits (name, room))
        return { name };

    for (int i = name.lastIndexOfChar (' '); i > 0; i = name.substring (0, i).lastIndexOfChar (' '))
    {
        const auto a = name.substring (0, i).trimEnd(), b = name.substring (i + 1).trimStart();

        if (headFits (a, room) && headFits (b, room))
            return { a, b };
    }

    return {};
}

StringArray headShortForms (const String& name)   // the short forms to try, shortest last
{
    static const std::pair<const char*, const char*> known[] = {
        { "guitarist", "Gtr" }, { "guitar", "Gtr" }, { "bassist", "Bass" }, { "drummer", "Drums" }, { "drums", "Drums" },
        { "keyboardist", "Keys" }, { "keyboards", "Keys" }, { "keyboard", "Keys" }, { "vocalist", "Vox" }, { "vocals", "Vox" },
        { "singer", "Vox" }, { "percussion", "Perc" }, { "percussionist", "Perc" } };
    auto words = StringArray::fromTokens (name, " ", "");
    words.removeEmptyStrings();
    StringArray forms;
    String abbreviated, initials;

    for (const auto& word : words)
    {
        const auto number = word.containsOnly ("0123456789");
        String shortWord = word;

        for (const auto& [full, brief] : known)
            if (word.equalsIgnoreCase (full))
                shortWord = brief;

        abbreviated << (abbreviated.isEmpty() ? "" : " ") << shortWord;
        initials << (number ? (initials.isEmpty() ? word : " " + word) : word.substring (0, 1).toUpperCase());
    }

    if (abbreviated != name)  forms.add (abbreviated);

    if (words.size() == 1 && name.length() > 3)   // (one long word: its first three letters, "Christopherson" -> "Chr")
        forms.addIfNotAlreadyThere (name.substring (0, 3));

    forms.addIfNotAlreadyThere (initials);
    return forms;
}
}

//==============================================================================
/** What scrolls sideways: the strips. */
class MixerPanel::Content final : public Component
{
public:
    struct Head { Rectangle<int> area; String name; Colour colour; int ownerId = 0; bool folded = false, hasMix = false;
                  StringArray lines; bool shortened = false, cut = false; };   // (lines: the name as drawn; shortened: a short form, the whole name on hover)

    static constexpr int nameLeft = 19, nameRight = 4, lineHeight = 16;
    static int roomOf (int width)   { return width - nameLeft - nameRight; }
    std::vector<Head> heads;
    std::vector<Rectangle<int>> gaps;   // the line after each group
    std::function<void (int ownerId)> onFold;
    bool ptLook = false;               // (embedded in the player-tab Stage: the heads as a 2 px identity line and the name)

    Rectangle<int> arrowOf (const Head& head) const   { return ptLook ? head.area.withLeft (head.area.getRight() - 20) : head.area.withTrimmedTop (3).withTrimmedLeft (3).withWidth (16); }

    void paint (Graphics& g) override
    {
        // Each player's strips read as one unit (owner's review, 2026-12-08): a head the width of the group, filled
        // with the player's colour and a solid line of it along the top, and a 4 px gutter, as dark as a well, between
        // one group and the next. The Room group's head is neutral grey (it is nobody's).
        if (ptLook)   // Design/10 4.5: a 2 px identity line down the head's left, the name in label type; a thin line between groups
        {
            g.fillAll (pt::bg3);
            g.setColour (pt::line);

            for (const auto& gap : gaps)
                g.fillRect (gap.withSizeKeepingCentre (1, gap.getHeight()));

            for (const auto& head : heads)
            {
                auto area = head.area.reduced (2, 4);
                g.setColour (head.ownerId == roomGroupId ? pt::text3 : head.colour);
                g.fillRect (area.removeFromLeft (2));
                area.removeFromLeft (6);
                const auto arrow = arrowOf (head).toFloat().withSizeKeepingCentre (8.0f, 8.0f).withX ((float) head.area.getRight() - 14.0f);
                Path p;

                if (head.folded)   p.addTriangle (arrow.getX() + 1.5f, arrow.getY(), arrow.getRight() - 0.5f, arrow.getCentreY(), arrow.getX() + 1.5f, arrow.getBottom());
                else               p.addTriangle (arrow.getX(), arrow.getY() + 1.5f, arrow.getRight(), arrow.getY() + 1.5f, arrow.getCentreX(), arrow.getBottom() - 0.5f);

                g.setColour (over == head.ownerId ? pt::text1 : pt::text3);
                g.fillPath (p);
                const auto lines = head.lines.isEmpty() ? StringArray (head.name) : head.lines;
                pt::drawLabel (g, lines.joinIntoString (" "), area.withTrimmedRight (16), pt::text1);
            }

            return;
        }

        g.fillAll (ui::bg1);
        g.setColour (ui::lineDark);

        for (const auto& gap : gaps)
            g.fillRect (gap);

        for (const auto& head : heads)
        {
            auto area = head.area;
            const auto room = head.ownerId == roomGroupId;
            g.setColour (ui::bg3);
            g.fillRect (area);

            if (! room)
            {
                g.setColour (head.colour.withAlpha (0.30f));
                g.fillRect (area);
            }

            g.setColour (room ? ui::tick : head.colour);
            g.fillRect (area.removeFromTop (3));
            g.setColour (ui::lineDark);
            g.fillRect (area.removeFromBottom (1));

            // the fold arrow: pointing down while the group is open, right while it is folded
            const auto arrow = arrowOf (head).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
            Path p;

            if (head.folded)   p.addTriangle (arrow.getX() + 1.5f, arrow.getY(), arrow.getRight() - 0.5f, arrow.getCentreY(), arrow.getX() + 1.5f, arrow.getBottom());
            else               p.addTriangle (arrow.getX(), arrow.getY() + 1.5f, arrow.getRight(), arrow.getY() + 1.5f, arrow.getCentreX(), arrow.getBottom() - 0.5f);

            g.setColour (over == head.ownerId ? ui::text1 : ui::text2);
            g.fillPath (p);
            area.removeFromLeft (nameLeft);
            area.removeFromRight (nameRight);
            g.setColour (ui::text1);
            g.setFont (ui::heading());
            const auto lines = head.lines.isEmpty() ? StringArray (head.name) : head.lines;
            auto text = area.withSizeKeepingCentre (area.getWidth(), lineHeight * lines.size());

            for (const auto& line : lines)   // (never an ellipsis: a line too long was given a short form instead)
                g.drawFittedText (line, text.removeFromTop (lineHeight), Justification::centredLeft, 1, headSquash);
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

        getProperties().set (ui::helpNameId, head != nullptr ? head->name : String());   // (the whole name, also when the head shows a short form)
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

private:
    int over = INT_MIN;   // the group whose arrow is under the mouse
};

//==============================================================================
/** (embedded, a player's mix: Design/10 4.5) the panel at the right: More me, Hears the click, Copy mix from. */
class MixerPanel::Side final : public Component
{
public:
    Side()
    {
        moreMe.labelText = "More me";
        moreMe.lowest = -MoreMe::range;
        moreMe.highest = MoreMe::range;
        moreMe.zeroDb = moreMe.restDb = 0.0f;
        moreMe.maxStep = 6.0f;
        click.text = words::clickTickName;
        copy.text = "Copy mix from...";
        undo.outlined = false;
        undo.upper = false;
        undo.colour = pt::text3;
        undo.text = "Undo copy";

        for (auto* c : std::initializer_list<Component*> { &moreMe, &click, &copy, &undo })
            addAndMakeVisible (c);
    }

    pt::Knob moreMe;
    pt::Switch click;
    pt::MenuField copy;
    pt::Button undo;
    String moreMeLine, clickLine;
    Rectangle<int> moreMeText, clickText, copyLabel, line1, line2;

    void paint (Graphics& g) override
    {
        pt::drawPanel (g, getLocalBounds());
        g.setColour (pt::line);
        g.fillRect (line1);
        g.fillRect (line2);
        g.setFont (pt::body());
        g.setColour (pt::text3);
        g.drawFittedText (moreMeLine, moreMeText, Justification::centredTop, 2);
        g.drawFittedText (clickLine, clickText, Justification::centredTop, 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 14);
        moreMe.setBounds (r.removeFromTop (130).withSizeKeepingCentre (110, 130));
        moreMeText = r.removeFromTop (40);
        r.removeFromTop (8);
        line1 = r.removeFromTop (1).expanded (16, 0);
        r.removeFromTop (16);
        const auto w = jmin (r.getWidth(), 36 + 8 + pt::width (pt::body().boldened(), click.text) + 4);
        click.setBounds (r.removeFromTop (24).withSizeKeepingCentre (w, 24));
        r.removeFromTop (4);
        clickText = r.removeFromTop (34);
        r.removeFromTop (8);
        line2 = r.removeFromTop (1).expanded (16, 0);
        r.removeFromTop (14);
        copy.setBounds (r.removeFromTop (pt::controlHeight));
        r.removeFromTop (6);
        undo.setBounds (r.removeFromTop (24).withSizeKeepingCentre (110, 24));
    }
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
    addChildComponent (masterStrip);   // (a player's mix only: the Main mix's level is Output in the top bar)
    masterStrip.size = ChannelStrip::Size::master;
    masterStrip.controlRows = true;   // (its note says Too loud, its button row holds Lim; the pan row is blank)
    masterStrip.light = words::limLight;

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

    mixMenu = std::make_unique<MenuBox>();
    mixMenu->ringRoom = true;
    addChildComponent (*mixMenu);
    mixMenu->onClick = [this] { showMixMenu(); };

    outputBox = std::make_unique<MenuBox>();
    addAndMakeVisible (*outputBox);
    outputBox->onClick = [this] { openOutputMenu(); };

    clickTick = std::make_unique<ClickTick>();
    addChildComponent (*clickTick);
    clickTick->onClick = [this]
    {
        if (auto* owner = mixOwner())
            engine.setMixClick (*owner, ! owner->mixClick);

        later();
    };

    addChildComponent (stageButton);
    ui::setStyle (stageButton, "primary");
    ui::setHelp (stageButton, "Go to Stage", words::goToStageHelp);
    stageButton.onClick = [this] { if (onGoToStage != nullptr) onGoToStage(); };

    // the pinned strip: the player's mix level, and nothing else (where it plays and the click are in the toolbar)
    masterStrip.readLevel = [this]
    {
        auto* owner = mixOwner();
        return owner != nullptr ? owner->mixMeter : 0.0f;
    };

    masterStrip.onFader = [this] (float db)
    {
        if (auto* owner = mixOwner())
            engine.setMixLevelDb (*owner, db);

        later();
    };

    masterStrip.onSelect = [this] (bool) { select (-1); };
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
    {
        auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;
        return owner != nullptr ? words::mixOff (owner->name) : words::mainOff;
    }

    if (! engine.outputChoices().contains (output))
        return words::unavailable (shortOutput (Engine::outputName (output)));

    StringArray others;

    for (const auto& name : engine.sharersOf (mixId))
        others.add (name == "the main mix" ? words::mainMixName : words::mixOf (name));

    return others.isEmpty() ? String() : words::sharedWith (shortOutput (Engine::outputName (output)), others);
}

StringArray MixerPanel::playingAt (int code, int exceptMixId) const
{
    // the mixes that play from an output (any overlap: a pair holds two single outputs)
    const auto overlaps = [code] (int other)
    {
        if (code < 0 || other < 0)
            return false;

        const auto a = Engine::firstChannelOf (code), b = Engine::firstChannelOf (other);
        const auto aEnd = a + (Engine::isStereoOutput (code) ? 1 : 0), bEnd = b + (Engine::isStereoOutput (other) ? 1 : 0);
        return a <= bEnd && b <= aEnd;
    };

    StringArray names;

    if (exceptMixId != 0 && overlaps (engine.mainOutput))
        names.add (words::mainMixName);

    for (auto* m : engine.members)
        if (m->ownerId == 0 && m->mixIndex >= 0 && m->id != exceptMixId && overlaps (m->mixOutput))
            names.add (words::mixOf (m->name));

    return names;
}

void MixerPanel::openOutputMenu()
{
    // Off first, then the stereo pairs, then the single outputs (same sound in both ears); each says who plays there
    const auto mixId = selectedMix;
    auto* owner = mixOwner();
    const auto player = owner != nullptr ? owner->name : String();
    const auto current = outputOf (mixId);
    const auto choices = engine.outputChoices();
    PopupMenu menu;
    outputMenu.clearQuick();

    const auto add = [&] (int id, const String& text, const String& who, bool enabled, bool ticked)
    {
        PopupMenu::Item item (text);
        item.itemID = id;
        item.isEnabled = enabled;
        item.isTicked = ticked;
        item.shortcutKeyDescription = who;
        menu.addItem (item);
        outputMenu.add (text + (who.isNotEmpty() ? " | " + who : String()) + (ticked ? " *" : ""));
    };

    const auto whoAt = [this, mixId] (int code)
    {
        const auto names = playingAt (code, mixId);
        return names.isEmpty() ? words::freeOutput : names.joinIntoString (", ");
    };

    menu.addSectionHeader (words::outputMenuTitle (player));
    outputMenu.add ("# " + words::outputMenuTitle (player));
    add (1, owner != nullptr ? words::noHeadphones : words::outputOff, words::hearsNothing (player), true, current < 0);

    auto first = true;

    for (const auto code : choices)
        if (Engine::isStereoOutput (code))
        {
            if (std::exchange (first, false))
                menu.addSeparator();

            add (code + 2, shortOutput (Engine::outputName (code)), whoAt (code), true, code == current);
        }

    first = true;

    for (const auto code : choices)
        if (! Engine::isStereoOutput (code))
        {
            if (std::exchange (first, false))
            {
                menu.addSeparator();
                menu.addSectionHeader (words::oneOutput);
                outputMenu.add ("# " + words::oneOutput);
            }

            add (code + 2, Engine::outputName (code), whoAt (code), true, code == current);
        }

    if (current >= 0 && ! choices.contains (current))
    {
        menu.addSeparator();
        add (current + 2, words::unavailable (shortOutput (Engine::outputName (current))), {}, false, true);
    }

    outputMenuOpen = true;
    ++outputMenuOpens;
    outputBox->open = true;
    outputBox->repaint();

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (outputBox.get()),
                        [safe = SafePointer<MixerPanel> (this), mixId] (int chosen)
    {
        if (safe == nullptr)
            return;

        safe->outputMenuOpen = false;
        safe->outputBox->open = false;
        safe->outputBox->repaint();

        if (chosen > 0 && safe->selectedMix == mixId)
            safe->chooseOutput (mixId, chosen - 2);
    });
}

void MixerPanel::chooseOutput (int mixId, int code)
{
    if (mixId == 0)
        engine.setMainOutput (code);
    else if (auto* owner = engine.find (mixId))
        engine.setMixOutput (*owner, code);

    later();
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
        // level, pan and "mute in this mix" travel together (docs/mixes-headroom-plan.md 1.5)
        const auto before = engine.sendOf (*to, c.id);
        undoSends[c.id] = before;
        Member::Send send { before.db, 0.0f, false };   // (the song has no Main mix level: copying from the Main mix leaves its level, and like every channel then it is not muted in this mix)

        if (from != nullptr)                           send = engine.sendOf (*from, c.id);
        else if (auto* m = engine.find (c.id))         send = { m->gainDb, engine.pan (*m), false };   // (the Main mix: each channel's own level and pan; it has no mute of this kind. Sends are before that fader)

        engine.setSend (*to, c.id, send);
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
        for (const auto& [id, send] : undoSends)
            if (id == Engine::studioChannelId || engine.find (id) != nullptr)
                engine.setSend (*to, id, send);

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

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (embedded && side != nullptr ? static_cast<Component*> (&side->copy) : static_cast<Component*> (&copyButton)),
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

void MixerPanel::showMixMenu()
{
    // the mix selector as one menu: the Main mix and every player's mix, with their keys; the one shown is ticked
    PopupMenu menu;
    mixMenuItems.clear();

    for (int i = 0; i < mixButtons.size(); ++i)
    {
        auto* b = mixButtons[i];
        // a mix that is too loud says so in words ("John's mix · too loud"), not with a bare dot
        PopupMenu::Item item (mixName (b->mixId) + (tooLoud (b->mixId) ? String::fromUTF8 (" \xc2\xb7 too loud") : String()));
        item.itemID = i + 1;
        item.isTicked = b->mixId == selectedMix;
        item.isEnabled = b->isEnabled();
        item.shortcutKeyDescription = i <= 9 ? String (i) : String();

        mixMenuItems.add (item.text + (item.isTicked ? " (shown)" : "") + (item.isEnabled ? "" : " (disabled)"));
        menu.addItem (item);
    }

    mixMenu->open = true;
    mixMenu->repaint();
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (mixMenu.get()), [safe = SafePointer<MixerPanel> (this)] (int chosen)
    {
        if (safe == nullptr)
            return;

        safe->mixMenu->open = false;
        safe->mixMenu->repaint();

        if (isPositiveAndBelow (chosen - 1, safe->mixButtons.size()) && safe->mixButtons[chosen - 1]->isEnabled())
            safe->selectMix (safe->mixButtons[chosen - 1]->mixId);
    });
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

    if (hint.isNotEmpty() && ownerId != selectedMix)
        hint.clear();   // (the first-pan line stays 8 s, or until the mix changes)

    selectedMix = ownerId;

    if (ownerId == 0 && (selectedChannel == -1 || selectedChannel == Engine::studioChannelId))
        selectedChannel = 0;   // (neither the pinned strip nor the Song strip is in the Main mix)

    later();
    update();
    resized();   // (the pinned strip and the Song strip are shown in a player's mix only)
}

void MixerPanel::tick()
{
    // a message goes when the pointer has moved on to something else (the help line then speaks of that) or after
    // eight seconds; a small move, as after a click on the menu that caused it, leaves it to be read
    if (said.isNotEmpty() && (Time::getMillisecondCounterHiRes() - saidAt > 8000.0 || Desktop::getMousePosition().getDistanceFrom (mouseWhenSaid) > 60))
        say ({});

    if (mixOwner() != nullptr && clickTick->bandOff == engine.transport.clickOn.load())
        later();   // (K turned the band's click on or off: Hears the click shows it)

    if (hint.isNotEmpty() && Time::getMillisecondCounterHiRes() - hintAt > 8000.0)
    {
        hint.clear();
        repaint (bandArea);
    }

    if (stale)
        update();

    followLimiters();

    for (auto* strip : strips)      strip->tick();
    for (auto* strip : summaries)   strip->tick();

    masterStrip.tick();

    if (embedded && side != nullptr && side->isVisible())
        if (auto* owner = mixOwner())
        {
            side->moreMe.setValue (std::round (moreMe (selectedMix) * 10.0f) / 10.0f);

            if (std::exchange (side->click.on, owner->mixClick) != owner->mixClick)
                side->click.repaint();

            const auto clickLine = String ("When the band's click is on (K)") + (engine.transport.clickOn.load() ? String() : String (": it is off now"));
            const auto moreLine = owner->name + "'s own channels, louder than the rest";

            if (side->clickLine != clickLine || side->moreMeLine != moreLine)
            {
                side->clickLine = clickLine;
                side->moreMeLine = moreLine;
                side->repaint();
            }

            side->undo.setVisible (canUndoCopy());
        }
}

void MixerPanel::setEmbedded (bool yes)
{
    embedded = yes;
    content->ptLook = yes;
    setWantsKeyboardFocus (! yes);

    if (yes && side == nullptr)
    {
        side = std::make_unique<Side>();
        addChildComponent (*side);
        side->moreMe.onChange = [this] (float target) { say (setMoreMe (selectedMix, target)); update(); };
        side->click.onClick = [this]
        {
            if (auto* owner = mixOwner())
                engine.setMixClick (*owner, ! owner->mixClick);

            later();
        };
        side->copy.onClick = [this] { showCopyMenu(); };
        side->undo.onClick = [this] { undoCopy(); update(); };
        ui::setHelp (side->moreMe, words::moreMeName, "Turns this player's own channels up or down against the rest of their mix, at most 6 dB a move. Nobody else's mix changes.");
        ui::setHelp (side->click, words::clickTickName, "Whether this player hears the click when the band's click is on. K turns the click on and off for the band.");
        ui::setHelp (side->copy, "Copy mix from", "Copies each channel's level, pan and mute in another mix into this one. Undo copy puts them back.");
        stageButton.setButtonText ("Add player");
        stageButton.onClick = [this] { if (onAddPlayer != nullptr) onAddPlayer(); };
    }

    rebuild();
    resized();
}

std::vector<MixerPanel::OutputRow> MixerPanel::outputRows (int mixId) const
{
    // Off first, then the stereo pairs, then the single outputs (same sound in both ears); each says who else plays there:
    // the rows of the output menu (openOutputMenu), as a list
    std::vector<OutputRow> rows;
    const auto current = outputOf (mixId);
    const auto choices = engine.outputChoices();
    auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;
    const auto player = owner != nullptr ? owner->name : String();

    OutputRow off;
    off.code = -1;
    off.text = "Off";
    off.who = words::hearsNothing (player).substring (0, 1).toUpperCase() + words::hearsNothing (player).substring (1);
    off.chosen = current < 0;
    rows.push_back (off);

    for (const auto stereo : { true, false })
        for (const auto code : choices)
            if (Engine::isStereoOutput (code) == stereo)
            {
                OutputRow r;
                r.code = code;
                r.stereo = stereo;
                r.text = stereo ? shortOutput (Engine::outputName (code)) : Engine::outputName (code);
                const auto names = playingAt (code, mixId);
                r.who = names.isEmpty() ? String() : "also " + names.joinIntoString (", ");
                r.chosen = code == current;
                rows.push_back (r);
            }

    if (current >= 0 && ! choices.contains (current))
    {
        OutputRow r;
        r.code = current;
        r.text = words::unavailable (shortOutput (Engine::outputName (current)));
        r.available = false;
        r.chosen = true;
        rows.push_back (r);
    }

    return rows;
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

    // The Room group: the song's playback, which belongs to nobody (only once there is a band to hear it). Its strip
    // is made always and shown only in a player's mix (the Main mix carries no playback), so choosing a mix never
    // rebuilds anything: the button pressed is never deleted under the mouse.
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
    s << engine.studioColourScheme << "|";   // (not the chosen mix: choosing one only fills values in, so the button pressed is never deleted under the mouse)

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
            b->help = words::noMixLeft;
        }
        else
        {
            b->help = words::playerMixHelp (group.name, key);
        }

        ui::setHelp (*b, words::mixOf (group.name), b->help);
    }

    for (auto* b : mixButtons)
    {
        b->onClick = [this, id = b->mixId] { selectMix (id); };
        addChildComponent (b);
        b->setVisible (! embedded);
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
        strip->size = ChannelStrip::Size::strip;
        strip->ptLook = embedded;
        strip->controlRows = true;
        // the meter: after the Main mix level in the Main mix; in a player's mix, before this mix's fader (Design/04 1.4)
        strip->readLevel = [this, id] { auto* c = engine.find (id); return c == nullptr ? 0.0f : mixOwner() != nullptr ? c->sendLevel : c->level; };
        strip->onPan = [this, id] (float pan) { panMoved (id, pan); };
        strip->onLetter = [this, id] (int, const ModifierKeys&) { muteClicked (id); };
        strip->onNote = [this, id] { if (onShowOnStage != nullptr) onShowOnStage (id); };   // ("Muted for everyone ›": the mute's one home is the Stage)
        strip->onMessage = [this] (const String& text) { say (text); };

        strip->onFader = [this, id] (float db)
        {
            auto* c = engine.find (id);
            auto* owner = mixOwner();

            if (owner != nullptr && (c != nullptr || id == Engine::studioChannelId))   engine.setSendDb (*owner, id, db);
            else if (owner == nullptr && c != nullptr)                                engine.setGainDb (*c, db);

            later();
        };

        strip->onSelect = [this, id] (bool) { select (id); };

        strip->onClearAllClips = [this]
        {
            for (auto* s : strips)      s->clearClip();
            for (auto* s : summaries)   s->clearClip();

            masterStrip.clearClip();
        };

        content->addAndMakeVisible (strip);
    }

    // --- one strip for each folded group
    summaries.clear();
    summaryIds.clearQuick();

    for (const auto& group : groups)
    {
        if (folded.count (group.ownerId) == 0)
            continue;

        auto* strip = summaries.add (new ChannelStrip());
        const auto groupId = group.ownerId;
        summaryIds.add (groupId);
        strip->size = ChannelStrip::Size::strip;
        strip->ptLook = embedded;
        strip->controlRows = true;   // (blank: a folded group is a view, not a control; kept so the faders stay in line)

        // its meter shows the loudest of the group's channels (in a player's mix, of their meters before the fader)
        Array<int> ids;

        for (const auto index : group.channels)
            ids.add (channels[(size_t) index].id);

        strip->readLevel = [this, ids]
        {
            auto loudest = 0.0f;
            const auto before = mixOwner() != nullptr;

            for (const auto id : ids)
                if (auto* c = engine.find (id))
                    loudest = jmax (loudest, before ? c->sendLevel : c->level);

            return loudest;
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

    mixMenu->text = mixName (selectedMix);
    mixMenu->stripe = owner != nullptr ? colourOf (*owner) : Colour();
    ui::setHelp (*mixMenu, words::mixMenuName, words::mixMenuHelp);
    mixMenu->repaint();

    // More me and Copy mix from act on a player's mix only
    moreMeControl->setEnabled (owner != nullptr);
    moreMeControl->value = owner != nullptr ? moreMe (selectedMix) : 0.0f;
    ui::setHelp (*moreMeControl, words::moreMeName, owner != nullptr ? words::moreMeHelp (owner->name) : words::moreMeOff);
    moreMeControl->repaint();
    copyButton.setEnabled (owner != nullptr);
    ui::setHelp (copyButton, words::copyName, owner != nullptr ? words::copyHelp : words::copyOff);

    // where this mix plays, and (a player's mix) whether they hear the click: one home each
    const auto output = outputOf (selectedMix);
    const auto outputTextBefore = outputBox->text;
    const auto missing = output >= 0 && ! engine.outputChoices().contains (output);
    outputBox->text = output < 0 ? (owner != nullptr ? words::noHeadphones : words::outputOff)
                    : ! missing ? shortOutput (Engine::outputName (output))
                    : words::unavailable (shortOutput (Engine::outputName (output)));
    outputBox->shortText = missing ? shortOutput (Engine::outputName (output)) : String();   // (never "(unavaila...": the output alone, in orange)
    outputBox->warn = outputWarning (selectedMix).isNotEmpty();
    ui::setHelp (*outputBox, owner != nullptr ? words::hearsCaption : words::outputCaption,
                 words::outputHelp (owner != nullptr ? owner->name : String()) + warningHelp (selectedMix));
    outputBox->repaint();

    if (outputTextBefore != outputBox->text)
        resized();   // (the output menu is as wide as its text, where the toolbar has room)

    if (owner != nullptr)
    {
        const auto bandOff = ! engine.transport.clickOn.load();
        const auto widthBefore = clickTick->idealWidth();
        clickTick->on = owner->mixClick;
        clickTick->bandOff = bandOff;
        ui::setHelp (*clickTick, words::clickTickName, words::clickTickHelp (owner->name) + (bandOff ? words::clickBandOff : String()));
        clickTick->repaint();

        if (widthBefore != clickTick->idealWidth())
            resized();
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

    strip.name = channel.name;
    strip.identity = channel.colour;
    strip.selected = channel.id == selectedChannel;
    strip.tag = mine ? words::ownTag : String();
    strip.tagColour = owner != nullptr ? colourOf (*owner) : Colour();
    strip.wash = owner != nullptr && ! embedded ? colourOf (*owner).withAlpha (mine ? 0.20f : 0.07f) : Colour();   // (the tabs: no wash, the tab says whose mix)
    strip.meterHelp = owner != nullptr ? String() : words::mainMeterHelp;
    strip.meterHelpName = {};
    strip.getProperties().set ("meterSource", song ? "" : owner != nullptr ? "sendLevel" : "level");   // (for the test hooks: what readLevel reads)

    strip.subLink = false;
    strip.note = {};
    strip.letters.clearQuick();
    strip.hasPan = false;
    strip.meterDim = false;
    strip.meterFaderLine = false;

    if (song)
    {
        // The engine has a level for playback in each player's mix, and nothing else: no meter. (In the Main mix the
        // strip is not shown: the room hears playback only through the players' headphones.)
        strip.standby = strip.quiet = false;
        strip.subLead = {};
        strip.subName = words::songMixSub;
        strip.hasMeter = false;
        strip.hasFader = true;
        strip.plateHelp = owner != nullptr ? words::songMixHelp (owner->name) : String();
        strip.faderHelpName = words::songName;
        strip.faderHelp = strip.plateHelp;

        if (owner != nullptr)
            strip.setFader (engine.sendDb (*owner, Engine::studioChannelId));
    }
    else
    {
        strip.standby = c->standby;
        strip.quiet = c->muted;
        // the player line: their name (dropped first when short: the group head names them; on their own channels the
        // "own" tag stands for it), then "standby", never cut (ChannelStrip::plateLine). Muted for everyone is said once,
        // by the state note above the pan, which is the link to the Stage (Design/04 1.4.4; the plate no longer repeats it)
        strip.subLead = mine ? String() : channel.player;
        strip.subName = c->standby ? words::standby : String();
        strip.subLink = false;
        strip.plateHelp = c->standby ? words::standbyHelp (channel.player) : mine ? words::plateHelpMe (channel.player) : words::plateHelp (channel.player);
        strip.hasMeter = strip.hasFader = true;
        strip.standbyKeepsFader = true;   // (the level's one home: set here while on standby too, heard when it goes live)

        if (owner == nullptr)
        {
            strip.setFader (c->gainDb);
            strip.faderHelpName = c->muted ? words::faderMutedName (channel.name) : words::faderMainName (channel.name);
            strip.faderHelp = c->muted ? words::faderMutedHelp (channel.player) : words::faderMainHelp (channel.name, channel.player);
        }
        else
        {
            strip.setFader (engine.sendDb (*owner, channel.id));
            strip.faderHelpName = c->muted ? words::faderMutedName (channel.name) : words::faderMixName (channel.name, owner->name);
            strip.faderHelp = c->muted ? words::faderMutedHelp (channel.player) : words::faderMixHelp (channel.name, channel.player, owner->name, mine);
        }

        if (c->standby)
            strip.faderHelp << words::standbyFaderHelp;

        // --- pan: the Main mix's own, or this mix's; off (shown, kept) while the mix plays from one output
        strip.hasPan = true;
        strip.setPan (owner != nullptr ? engine.sendPan (*owner, channel.id) : engine.pan (*c));
        strip.panOff = panIsOff();
        strip.panHelpName = owner != nullptr ? words::panMixName (channel.name, owner->name) : words::panMainName (channel.name);
        strip.panHelp = owner != nullptr ? words::panMixHelp (owner->name) : words::panMainHelp;
        strip.panReadHelp = words::panReadHelp;
        strip.panOffHelpName = words::panOffName;
        strip.panOffHelp = words::panOffHelp (owner != nullptr ? owner->name : String());
        strip.panDoubled = engine.isDoubled (*c);   // (one output wins: the strip says "off")
        strip.panDoubledHelpName = words::panDoubledName;
        strip.panDoubledHelp = words::panDoubledHelp (channel.name, channel.player);

        // --- the two mutes: this mix's own (M, a player's mix only) and the Stage's, for everyone
        const auto here = owner != nullptr && engine.sendMuted (*owner, channel.id);
        const auto everyone = c->muted;

        if (owner != nullptr)
        {
            // M shows only its own setting: muted for everyone never lights it (a click on it then opens a menu)
            ChannelStrip::Letter m;
            m.letter = words::mLetter;
            m.lit = ui::mute;
            m.dim = ui::muteDim;
            m.state = here ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
            m.helpName = here ? words::mutedHereName (owner->name) : everyone ? words::mutedEveryoneName : words::muteName (owner->name);
            m.help = here ? words::mutedHereHelp (channel.name, owner->name, everyone)
                   : everyone ? words::mutedEveryoneMHelp (channel.name, owner->name)
                   : words::muteHelp (channel.name, owner->name);
            strip.letters.add (m);

            // the meter is before this fader: a line at the fader's level, 45% with the fader at the bottom or muted here
            strip.meterFaderLine = true;
            strip.meterDim = here;
            strip.meterHelpName = words::preMeterName (channel.name);
            strip.meterHelp = words::preMeterHelp (owner->name, strip.fader() <= ChannelStrip::lowestDb + 0.01f);
        }

        // the state note: the one state that matters most (both, for everyone, in this mix)
        if (here && everyone)
        {
            strip.note.lines = words::noteBoth;
            strip.note.shortLines = words::noteBothShort;
            strip.note.link = true;
            strip.note.helpName = words::noteBothName (owner->name);
            strip.note.help = words::noteBothHelp (owner->name);
        }
        else if (everyone)
        {
            strip.note.lines = words::noteEveryone;
            strip.note.link = true;
            strip.note.helpName = words::mutedEveryoneName;
            strip.note.help = words::noteEveryoneHelp (channel.name, channel.player);
        }
        else if (here)
        {
            strip.note.lines = words::noteHere;
            strip.note.helpName = words::mutedHereName (owner->name);
            strip.note.help = words::noteHereHelp (channel.name, owner->name);
        }

        strip.note.colour = ui::mute;
    }

    // laid out again only when what it has changes (a value changing is a repaint)
    String shape;
    shape << (int) strip.hasFader << (int) strip.hasMeter << (int) strip.subLink << (int) strip.hasPan << (int) strip.panCaption
          << strip.letters.size() << (int) strip.note.lines.isEmpty() << (int) strip.note.link;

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

void MixerPanel::fillSummary (ChannelStrip& strip, const Group& group)
{
    // A folded group: the group's name and how many channels it holds, and its loudest meter. No fader (a group
    // has no level of its own in the engine) and no M (a folded group is a view, not a control).
    auto* owner = mixOwner();
    auto count = 0, standby = 0, metered = 0;

    for (const auto index : group.channels)
    {
        ++count;

        if (auto* c = engine.find (channels[(size_t) index].id))
        {
            ++metered;
            standby += c->standby ? 1 : 0;
        }
    }

    const auto live = metered - standby;
    strip.name = group.name;
    strip.subLead = {};
    strip.subName = words::foldedSub (count);
    strip.identity = group.colour;
    strip.selected = false;
    strip.tag.clear();
    strip.wash = owner != nullptr && ! embedded ? colourOf (*owner).withAlpha (group.ownerId == owner->id ? 0.20f : 0.07f) : Colour();
    strip.standby = metered > 0 && standby == metered;
    strip.quiet = live > 0 && std::count_if (group.channels.begin(), group.channels.end(), [this] (int index)
                  {
                      auto* c = engine.find (channels[(size_t) index].id);
                      return c != nullptr && ! c->standby && c->muted;
                  }) == live;
    strip.hasFader = false;
    strip.hasMeter = metered > 0;
    strip.hasPan = false;   // (no fader, pan or M: a folded group is a view, not a control)
    strip.getProperties().set ("meterSource", owner != nullptr ? "sendLevel" : "level");
    strip.letters.clearQuick();
    strip.note = {};
    strip.plateHelp = words::foldedPlateHelp (group.name, count);
    strip.meterHelp = words::foldedMeterHelp (group.name);

    String shape;
    shape << (int) strip.hasMeter;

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
    // the strips shown, left to right (the Song strip is not shown in the Main mix)
    Array<int> shown;

    for (int i = 0; i < strips.size(); ++i)
        if (strips[i]->isVisible())
            shown.add (stripIds[i]);

    if (shown.isEmpty())
        return;

    // from the mix's own strip (at the right end), Left comes back to the last channel
    const auto at = selectedChannel == -1 ? shown.size() : shown.indexOf (selectedChannel);
    const auto next = at < 0 ? (direction > 0 ? 0 : shown.size() - 1)
                             : jlimit (0, shown.size() - 1, at + direction);
    select (shown[next]);

    // keep it in sight
    if (auto* strip = strips[stripIds.indexOf (shown[next])])
    {
        const auto x = viewport.getViewPositionX(), width = viewport.getViewWidth();

        if (strip->getX() < x)                        viewport.setViewPosition (strip->getX(), 0);
        else if (strip->getRight() > x + width)       viewport.setViewPosition (strip->getRight() - width, 0);
    }
}

void MixerPanel::fillMaster()
{
    // a player's mix only: its level, its meter and its plate (where it plays is the toolbar's Hears through, only)
    auto* owner = mixOwner();
    auto& s = masterStrip;

    if (owner == nullptr)
        return;

    s.name = words::mixOf (owner->name);
    s.subName = words::mixLevelSub;
    s.identity = colourOf (*owner);
    s.wash = colourOf (*owner);
    s.selected = selectedChannel == -1;
    s.setFader (owner->mixLevelDb);
    s.faderHelpName = words::mixFaderName (owner->name);
    s.faderHelp = words::mixFaderHelp (owner->name);
    s.meterHelp = words::mixMeterHelp (owner->name);
    s.plateHelp = s.faderHelp;

    // the limiter: Lim in the button row (as the shell's), and the words while it holds the mix down hard
    const auto loud = tooLoud (owner->id);
    s.lightLit = limShown || loud;
    s.lightFilled = loud;   // (filled only while the Too loud words show; lit without them: an outline)
    s.lightHelpName = words::limName;
    s.lightHelp = words::limHelp (owner->name);
    s.note = {};

    if (loud)
    {
        s.note.lines = words::noteTooLoud;
        s.note.colour = ui::warn;
        s.note.helpName = words::tooLoudName;
        s.note.help = words::tooLoudHelp (owner->name);
    }

    String shape;
    shape << (int) loud << s.nameLines;

    if (shape != s.getProperties()["shape"].toString())
    {
        s.getProperties().set ("shape", shape);
        s.contentChanged();
        return;
    }

    if (! s.sections.empty())
    {
        s.sections.clear();
        s.contentChanged();
    }
    else
    {
        s.repaint();
    }
}

//==============================================================================
bool MixerPanel::panIsOff() const
{
    auto* owner = mixOwner();
    return owner != nullptr ? engine.mixIsMono (*owner) : engine.mainIsMono();
}

bool MixerPanel::hearsDoublerPlain() const
{
    if (! panIsOff())
        return false;

    for (const auto& channel : channels)
        if (auto* c = channel.id != Engine::studioChannelId ? engine.find (channel.id) : nullptr; c != nullptr && engine.isDoubled (*c))
            return true;

    return false;
}

String MixerPanel::panOffLine() const
{
    if (! panIsOff() || channels.empty())
        return {};

    auto* owner = mixOwner();
    return hearsDoublerPlain() ? words::doublerPlainBand (owner != nullptr ? owner->name : String(), freePair()) : words::panOffBand (owner != nullptr);
}

String MixerPanel::freePair() const
{
    // the first pair of outputs the device offers that no other mix plays from (its name, "Outputs 1-2"), or none
    for (const auto code : engine.outputChoices())
        if (Engine::isStereoOutput (code) && playingAt (code, selectedMix).isEmpty())
            return shortOutput (Engine::outputName (code));

    return {};
}

void MixerPanel::panMoved (int channelId, float pan)
{
    auto* owner = mixOwner();
    auto* c = engine.find (channelId);

    if (c == nullptr || channelId == Engine::studioChannelId || panIsOff())
        return;

    if (owner != nullptr)
    {
        engine.setSendPan (*owner, channelId, pan);
    }
    else
    {
        engine.setPan (*c, pan);

        // the first Main mix pan on this Mac: once, a line in the band says it also places the takes (not orange: nothing is wrong)
        if (! hintSeen ("mainMixPan"))
        {
            markHintSeen ("mainMixPan");
            hint = words::firstMainPan (engine.instrumentName (*c));
            hintAt = Time::getMillisecondCounterHiRes();
            repaint (bandArea);
        }
    }

    engine.sendChangeMessage();
    later();
}

void MixerPanel::muteClicked (int channelId)
{
    auto* owner = mixOwner();
    auto* c = engine.find (channelId);

    if (owner == nullptr || c == nullptr)
        return;

    const auto here = engine.sendMuted (*owner, channelId);

    if (! here && c->muted)   // (the unlit M on a channel muted for everyone: the sound back is what is almost always wanted)
        return showMuteMenu (channelId);

    engine.setSendMuted (*owner, channelId, ! here);
    engine.sendChangeMessage();
    later();
}

void MixerPanel::showMuteMenu (int channelId)
{
    auto* owner = mixOwner();
    const auto i = stripIds.indexOf (channelId);

    if (owner == nullptr || i < 0)
        return;

    PopupMenu menu;
    muteMenuFor = channelId;
    ++muteMenuOpens;
    muteMenuItems = { words::unmuteOnStage, words::alsoMuteHere (owner->name) };
    menu.addItem (1, muteMenuItems[0]);
    menu.addItem (2, muteMenuItems[1]);

    auto* strip = strips[i];
    const auto under = strip->localAreaToGlobal (strip->letterBounds (0).isEmpty() ? strip->getLocalBounds() : strip->letterBounds (0));
    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (under),
                        [safe = SafePointer<MixerPanel> (this), channelId, mix = selectedMix] (int chosen)
    {
        if (safe != nullptr)
            safe->muteMenuChosen (channelId, mix, chosen);
    });
}

void MixerPanel::muteMenuChosen (int channelId, int mixId, int item)
{
    // Escape or a click elsewhere (0) changes nothing; nor does a choice made for a mix no longer shown. (The last
    // menu's channel is kept for the test hooks: in a test copy behind other windows JUCE closes a menu at once.)
    if (item <= 0 || mixId != selectedMix)
        return;

    muteMenuFor = 0;

    if (item == 1)   // to the Stage, that instrument selected, where its M is (it changes nothing itself)
    {
        if (onShowOnStage != nullptr)
            onShowOnStage (channelId);
    }
    else if (auto* owner = mixOwner(); owner != nullptr && engine.find (channelId) != nullptr)
    {
        engine.setSendMuted (*owner, channelId, true);
        engine.sendChangeMessage();
        later();
        update();
    }
}

void MixerPanel::followLimiters()
{
    // Lim on the pinned strip lights as the shell's does (more than 0.3 dB); the words, and the dot on the mix's button,
    // follow the engine's one Too loud rule (Member::mixTooLoud: held 3 dB or more, and 3 s after), which the phones'
    // /state mix.limiting reads too, so the Mac and the phones always agree (Design/04 1.6: two thresholds on purpose)
    std::set<int> loud;

    for (auto* m : engine.members)
        if (m->ownerId == 0 && m->mixIndex >= 0 && m->mixTooLoud)
            loud.insert (m->id);

    auto* owner = mixOwner();
    const auto lim = owner != nullptr && owner->mixLimiterDb > 0.3f;

    // the closed mix menu (the selector at narrow widths): one ring when any mix but the one shown is too loud
    auto other = false;

    for (auto id : loud)
        other = other || id != selectedMix;

    if (std::exchange (mixMenu->ring, other) != other)
        mixMenu->repaint();

    if (loud != tooLoudMixes || lim != limShown)
    {
        tooLoudMixes = loud;
        limShown = lim;

        for (auto* b : mixButtons)
        {
            const auto dot = tooLoud (b->mixId);

            if (std::exchange (b->warnDot, dot) != dot)
            {
                auto* who = b->mixId != 0 ? engine.find (b->mixId) : nullptr;
                ui::setHelp (*b, mixName (b->mixId), b->help + (dot && who != nullptr ? words::tooLoudDot (who->name) : String()));
                b->repaint();
            }
        }

        if (owner != nullptr)
            fillMaster();
    }
}

bool MixerPanel::hintSeen (const String& name) const
{
    const auto xml = parseXML (hintsFile());
    return xml != nullptr && xml->getBoolAttribute (name);
}

void MixerPanel::markHintSeen (const String& name)
{
    auto xml = parseXML (hintsFile());

    if (xml == nullptr)
        xml = std::make_unique<XmlElement> ("Hints");

    xml->setAttribute (name, true);
    xml->writeTo (hintsFile());
}

void MixerPanel::select (int channelId)
{
    selectedChannel = channelId;
    fill();

    if (isShowing() && ! hasKeyboardFocus (true))
        grabKeyboardFocus();   // (so the arrow keys act on it)
}

StringArray MixerPanel::bandFacts() const
{
    // the header band's line of facts. Not where the mix plays: that is the toolbar's Output / Hears through, only
    auto* owner = mixOwner();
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
        if (count > 0)     facts.add (words::songNotInMain);
    }

    return facts;
}

//==============================================================================
void MixerPanel::paint (Graphics& g)
{
    if (embedded)   // Design/10 4.5 and 5: the strips on a panel, the mix named over them; a player's side panel paints itself
    {
        g.fillAll (pt::bg2);
        pt::drawPanel (g, card);
        auto* owner = mixOwner();
        auto band = bandArea.reduced (16, 0);
        const auto name = owner != nullptr ? words::mixOf (owner->name) : words::mainMixName;
        pt::drawLabel (g, name, band, pt::text1);
        band.removeFromLeft (pt::width (pt::label(), name.toUpperCase()) + 12);

        if (const auto warning = outputWarning (selectedMix); warning.isNotEmpty())
        {
            const auto w = jmin (band.getWidth(), pt::width (pt::body(), warning) + 16);
            auto right = band.removeFromRight (w);
            g.setColour (pt::warn);
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) right.getX() + 3.0f, (float) right.getCentreY() }));
            g.setFont (pt::body());
            g.drawText (warning, right.withTrimmedLeft (12), Justification::centredLeft, true);
            band.removeFromRight (12);
        }

        g.setFont (pt::body());

        if (owner != nullptr)
        {
            const auto first = "What " + owner->name + " hears in their headphones. ";
            g.setColour (pt::text3);
            g.drawText (first, band, Justification::centredLeft, true);
            band.removeFromLeft (pt::width (pt::body(), first));
            g.setColour (pt::text1);
            g.setFont (pt::body().boldened());
            g.drawText ("Nobody else's mix changes.", band, Justification::centredLeft, true);
        }
        else
        {
            auto facts = bandFacts();
            facts.remove (0);
            facts.insert (0, "What the room hears");
            g.setColour (pt::text3);
            const auto off = panOffLine();
            g.drawText (facts.joinIntoString (String::fromUTF8 (" \xc2\xb7 ")) + (off.isNotEmpty() ? String::fromUTF8 (" \xc2\xb7 ") + off : String()), band, Justification::centredLeft, true);
        }

        if (channels.empty() && ! emptyArea.isEmpty())
        {
            pt::drawLabel (g, "No players yet", emptyArea.withHeight (24), pt::text1, Justification::centred, pt::font (16.0f, ui::Weight::bold));
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawFittedText ("Add the first player: say what they play, then plug them in.", emptyArea.withTrimmedTop (30).withHeight (22), Justification::centred, 2, 1.0f);
        }

        return;
    }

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
    g.setColour (ui::text3);
    g.drawText (mixOwner() != nullptr ? words::hearsCaption : words::outputCaption, outputLabel, Justification::centredLeft, false);
    g.setColour (ui::lineDark);
    g.fillRect (moreMeLabel.getX() - 7, 0, 1, barHeight - 1);
    g.fillRect (outputLabel.getX() - 7, 0, 1, barHeight - 1);

    // the band: which mix, a line of facts, and at the right anything that stops it being heard as meant
    // In a player's mix it takes their colour, with a line of it along the top and an "Editing" tag, so it
    // cannot be mistaken for the Main mix (spec 1.6). This is identity colour, never a state colour.
    auto band = bandArea;
    g.setColour (ui::bg2);
    g.fillRect (band);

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

        const auto facts = bandFacts();

        // (where the mix plays is in the toolbar, Output / Hears through, and only there; a problem with it is the warning at the right)
        const auto warning = outputWarning (selectedMix);

        if (warning.isNotEmpty())
        {
            const auto width = jmin (band.getWidth(), textWidth (ui::small(), warning) + 16);   // (whole: the facts give way to it)
            auto right = band.removeFromRight (width);
            g.setColour (ui::warn);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) right.getX() + 4.0f, (float) right.getCentreY() }));
            g.setFont (ui::small());
            g.drawText (warning, right.withTrimmedLeft (12), Justification::centredLeft, true);
            band.removeFromRight (12);
        }

        // the first Main mix pan, once: at the right end, in text-1 (not orange: nothing is wrong)
        if (hint.isNotEmpty())
        {
            const auto width = jmin (band.getWidth(), textWidth (ui::small(), hint) + 4);
            g.setColour (ui::text1);
            g.setFont (ui::small());
            g.drawText (hint, band.removeFromRight (width), Justification::centredRight, true);
            band.removeFromRight (12);
        }

        // the facts; then, when the mix plays from one output, why every pan reads "off" (once, here, not on every strip)
        const auto factsText = facts.joinIntoString (" · ");
        const auto off = panOffLine();
        g.setFont (ui::small());

        if (off.isNotEmpty())
        {
            const auto offWidth = textWidth (ui::small(), off) + 2;
            const auto factsRoom = jmax (0, jmin (textWidth (ui::small(), factsText + " · ") + 2, band.getWidth() - offWidth));
            g.setColour (ui::text3);
            g.drawText (factsText + " · ", band.removeFromLeft (factsRoom), Justification::centredLeft, true);
            g.setColour (ui::text2);
            g.drawText (off, band, Justification::centredLeft, true);
        }
        else
        {
            g.setColour (ui::text3);
            g.drawText (factsText, band, Justification::centredLeft, true);
        }
    }

    // the head over the pinned strip (a player's mix only)
    if (! pinnedHead.isEmpty())
    {
        // a gutter the full height at its left, as between groups: the mix's own level is apart from its channels
        g.setColour (ui::lineDark);
        g.fillRect (pinnedHead.getX() - groupGap, pinnedHead.getY(), groupGap, getHeight() - pinnedHead.getY());
        g.setColour (ui::bg4);
        g.fillRect (pinnedHead);

        if (owner != nullptr)
        {
            g.setColour (colourOf (*owner).withAlpha (0.30f));
            g.fillRect (pinnedHead);
            g.setColour (colourOf (*owner));
            g.fillRect (pinnedHead.withHeight (3));
        }

        g.setColour (ui::lineDark);
        g.fillRect (pinnedHead.withHeight (1).withY (pinnedHead.getBottom() - 1));
        g.setColour (ui::text1);
        g.setFont (ui::heading());
        g.drawText ("Mix", pinnedHead.withTrimmedTop (3).reduced (6, 0), Justification::centredLeft, false);
    }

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

    if (embedded)
    {
        const auto player = mixOwner() != nullptr;
        area.reduce (16, 0);
        area.removeFromBottom (14);
        sideArea = player ? area.removeFromRight (sideWidth) : Rectangle<int>();

        if (player)
            area.removeFromRight (12);

        card = area;
        side->setVisible (player);
        side->setBounds (sideArea);
        area.reduce (0, 4);
        bandArea = area.removeFromTop (36);
        area.reduce (16, 0);
        area.removeFromBottom (8);

        for (auto* c : std::initializer_list<Component*> { moreMeControl.get(), &copyButton, outputBox.get(), clickTick.get(), mixMenu.get(), &masterStrip })
            c->setVisible (false);

        for (auto* b : mixButtons)
            b->setVisible (false);

        pinArea = {};
        viewport.setBounds (area);
        layoutStrips();

        const auto empty = channels.empty();
        viewport.setVisible (! empty);
        stageButton.setVisible (empty && onAddPlayer != nullptr);
        emptyArea = empty ? area.withSizeKeepingCentre (jmin (460, area.getWidth() - 40), 100) : Rectangle<int>();

        if (empty)
            stageButton.setBounds (emptyArea.withTrimmedTop (62).withHeight (pt::controlHeight).withSizeKeepingCentre (120, pt::controlHeight));

        repaint();
        return;
    }

    // --- the toolbar: the mix selector at the left, then More me and Copy mix from; room for Record take at the right
    auto bar = area.removeFromTop (barHeight).withTrimmedBottom (1).reduced (8, 0);
    const auto inBar = [&bar] (int width, bool fromRight = false)
    {
        auto r = fromRight ? bar.removeFromRight (width) : bar.removeFromLeft (width);
        return r.withSizeKeepingCentre (width, ui::controlHeight);
    };

    mixLabel = inBar (24);

    // after the mix buttons: More me, Copy mix from, Output / Hears through and (a player's mix) Hears the click.
    // With many players More me's track gives up some of its length first, then Copy mix from and the output menu
    // their spare width; if the buttons still do not fit with every name whole, they become one menu (Design/04 1.3).
    auto wanted = 0;

    for (auto* b : mixButtons)
        wanted += b->idealWidth() + 2;

    const auto player = mixOwner() != nullptr;
    const auto caption = player ? words::hearsCaption : words::outputCaption;
    const auto captionWidth = textWidth (ui::small(), caption) + 2;
    clickTick->compact = false;
    const auto tickWide = player ? clickTick->idealWidth() : 0;
    const auto tickCompact = player ? ClickTick::compactWidth : 0;
    struct Fit { int track, copy, output; bool tickCompact, narrow; };
    // The order things give way (Design/04 1.3, beginner-advocate 2026-12-08: "Song" is the last caption to go):
    // More me's track shortens, Copy mix from and the output menu go to their shortest; then the mix buttons become
    // one menu (never a cut name); then Hears the click becomes its tick box and a metronome; last, Record take's
    // "Song" caption goes and its song menu narrows.
    const auto canNarrow = toolbarRightReserveNarrow > 0;
    const Fit fits[] { { 180, 118, 136, false, false }, { 124, 118, 136, false, false }, { 124, 98, 132, false, false },
                       { 124, 98, 132, true, false }, { 124, 98, 132, true, canNarrow } };   // (More me is its track and the 62 px value: a 110 then a 56 px track)
    const auto tickFor = [&] (const Fit& f) { return f.tickCompact ? tickCompact : tickWide; };
    const auto outputMin = outputBox->shortestWidth();   // (the output menu never cuts its words: at least its short form whole)
    const auto tailFor = [&] (const Fit& f) { return 14 + 52 + f.track + 10 + f.copy + 14 + captionWidth + 6 + jmax (f.output, outputMin) + (player ? 12 + tickFor (f) : 0); };
    const auto reserveFor = [&] (const Fit& f) { return f.narrow ? toolbarRightReserveNarrow : toolbarRightReserve; };
    auto fit = fits[4];
    const auto fitFor = [&] (int need, int steps)   // (the first of the first `steps` steps at which `need` px of mix selector fits; false: none does)
    {
        for (int step = 0; step < steps; ++step)
            if (need <= bar.getWidth() - reserveFor (fits[step]) - tailFor (fits[step]))
            {
                fit = fits[step];
                return true;
            }

        fit = fits[4];
        return false;
    };

    // the buttons, giving way in the spec's order; if no step before the menu lets every name show whole, one menu
    // instead (and the rest gets back what it gave up, as far as the menu leaves room)
    String longest = words::mainMixName;

    for (auto* b : mixButtons)
        if (textWidth (ui::body(), mixName (b->mixId)) > textWidth (ui::body(), longest))
            longest = mixName (b->mixId);

    mixAsMenu = ! fitFor (wanted, 3);

    if (mixAsMenu)
        fitFor (mixMenu->idealWidth (longest), 5);

    const auto narrow = fit.narrow;
    clickTick->compact = fit.tickCompact;
    const auto tickWidth = tickFor (fit);
    bar.removeFromRight (reserveFor (fit));

    if (std::exchange (rightNarrow, narrow) != narrow && onRightNarrow != nullptr)
        MessageManager::callAsync ([safe = SafePointer<MixerPanel> (this)] { if (safe != nullptr && safe->onRightNarrow != nullptr) safe->onRightNarrow(); });

    // what is left over (above all once the buttons are one menu) goes to the output menu, up to its whole text
    {
        const auto selector = mixAsMenu ? mixMenu->idealWidth (longest) + 2 : wanted;
        const auto spare = bar.getWidth() - tailFor (fit) - selector;
        const auto whole = outputBox->idealWidth (outputBox->text);

        fit.output = jmax (fit.output, outputMin);

        if (spare > 0 && whole > fit.output)
            fit.output += jmin (spare, whole - fit.output);
    }

    const auto track = fit.track;
    const auto tailWidth = tailFor (fit);
    const auto room = jmax (0, bar.getWidth() - tailWidth);

    // When every name does not fit even after all the rest has given way, the buttons become one menu,
    // "Mix: Yash's mix", listing the Main mix and every player's mix: a name is never cut short.
    mixMenu->setVisible (mixAsMenu);

    if (mixAsMenu)
    {
        mixMenu->setBounds (inBar (jmin (room, mixMenu->idealWidth (longest))));
        bar.removeFromLeft (2);
    }

    for (auto* b : mixButtons)
    {
        b->setVisible (! mixAsMenu);

        if (! mixAsMenu)
        {
            b->setBounds (inBar (b->idealWidth()));
            bar.removeFromLeft (2);
        }
    }

    auto tail = bar.removeFromLeft (tailWidth);
    tail.removeFromLeft (14);
    moreMeLabel = tail.removeFromLeft (52).withSizeKeepingCentre (52, ui::controlHeight);
    moreMeControl->setBounds (tail.removeFromLeft (track).withSizeKeepingCentre (track, ui::controlHeight));
    tail.removeFromLeft (10);
    copyButton.setBounds (tail.removeFromLeft (fit.copy).withSizeKeepingCentre (fit.copy, ui::controlHeight));
    tail.removeFromLeft (14);
    outputLabel = tail.removeFromLeft (captionWidth).withSizeKeepingCentre (captionWidth, ui::controlHeight);
    tail.removeFromLeft (6);
    outputBox->setBounds (tail.removeFromLeft (fit.output).withSizeKeepingCentre (fit.output, ui::controlHeight));
    tail.removeFromLeft (12);
    clickTick->setBounds (tail.removeFromLeft (tickWidth).withSizeKeepingCentre (tickWidth, ui::controlHeight));
    clickTick->setVisible (player);

    // --- the band
    bandArea = area.removeFromTop (bandHeight);

    // --- a player's mix: their mix's own strip pinned at the right (the Main mix has none)
    const auto pinned = mixOwner() != nullptr;
    auto pin = pinned ? area.removeFromRight (ChannelStrip::masterWidth) : Rectangle<int>();

    if (pinned)
        area.removeFromRight (groupGap);   // (the gutter between the channels and the mix's own strip)

    pinArea = pin;   // (its head and strip are placed by layoutStrips, which knows how tall the heads are)
    masterStrip.setVisible (pinned);

    viewport.setBounds (area);
    layoutStrips();

    // --- with no players, the empty state where the strips would be
    const auto empty = channels.empty();
    viewport.setVisible (! empty);   // (it would cover the empty state's words)
    stageButton.setVisible (empty);
    emptyArea = empty ? area.withSizeKeepingCentre (jmin (420, area.getWidth() - 40), 100) : Rectangle<int>();

    if (empty)
        stageButton.setBounds (emptyArea.withTrimmedTop (66).withHeight (ui::controlHeight).withSizeKeepingCentre (96, ui::controlHeight));

    repaint();
}

void MixerPanel::layoutStrips()
{
    // Channels stand under their player: a head as wide as the group's strips, then the strips, and a 2 px line
    // after each group. Every strip has the same width, filling the area: w = A / n, rounded down, no narrower than
    // 64 (below that the area scrolls sideways) and no wider than 160 (plain background to the right). The strips
    // never grow longer than the window needs (the strip caps its fader at 500 px and leaves the rest blank above).
    const auto hideRoom = selectedMix == 0;   // (the Main mix carries no playback: no Song strip)
    auto shownGroups = 0, shownStrips = 0;

    for (const auto& group : groups)
    {
        if (hideRoom && group.ownerId == roomGroupId)
            continue;

        ++shownGroups;
        shownStrips += summaryIds.contains (group.ownerId) ? 1 : group.channels.size();
    }

    const auto room = viewport.getWidth() - groupGap * shownGroups;
    stripWidth = shownStrips == 0 ? ChannelStrip::maxStripWidth
                                  : jlimit (ChannelStrip::minStripWidth, ChannelStrip::maxStripWidth, room / shownStrips);
    stripsScroll = shownStrips * stripWidth > room;   // (the scroll bar takes its room only when it is there, so faders stay in line with the pinned strip)

    // the plates keep two lines for the name when any shown name needs them at this width, so the faders stay in line
    nameLines = 1;

    for (const auto& c : channels)
        if (! (hideRoom && c.id == Engine::studioChannelId))
            nameLines = jmax (nameLines, ChannelStrip::linesNeeded (c.name, stripWidth));

    for (auto* strip : strips)
        if (std::exchange (strip->nameLines, nameLines) != nameLines)
            strip->contentChanged();

    for (auto* strip : summaries)
        if (std::exchange (strip->nameLines, nameLines) != nameLines)
            strip->contentChanged();

    if (std::exchange (masterStrip.nameLines, nameLines) != nameLines)
        masterStrip.contentChanged();

    // the heads' names: one line, else two (every head then takes two), else a short form, distinct from the others
    std::map<int, Content::Head> named;
    const auto groupName = [this] (int ownerId)
    {
        for (const auto& group : groups)
            if (group.ownerId == ownerId)
                return group.name;

        return String();
    };

    for (const auto& group : groups)
    {
        if (hideRoom && group.ownerId == roomGroupId)
            continue;

        const auto n = summaryIds.contains (group.ownerId) ? 1 : group.channels.size();
        const auto room = Content::roomOf (n * stripWidth);
        auto& head = named[group.ownerId];
        head.lines = headLinesFor (group.name, room);

        if (head.lines.isEmpty())
        {
            const auto forms = headShortForms (group.name);
            head.shortened = true;
            head.lines = { forms.isEmpty() ? group.name : forms[forms.size() - 1] };

            for (const auto& form : forms)
                if (headFits (form, room)) { head.lines = { form }; break; }

            head.cut = ! headFits (head.lines[0], room);
        }
    }

    // (two players whose short forms read the same, with different whole names, get a number after it, so no two heads read alike)
    const auto before = named;

    for (auto& [id, head] : named)
        if (head.shortened)
        {
            auto index = 0, same = 0;

            for (const auto& [otherId, other] : before)
                if (otherId != id && other.lines == before.at (id).lines && groupName (otherId) != groupName (id))
                {
                    ++same;
                    index += otherId < id ? 1 : 0;
                }

            if (same > 0)
                head.lines = { head.lines[0] + " " + String (index + 1) };
        }

    headLines = 1;

    for (const auto& [id, head] : named)
        headLines = jmax (headLines, head.lines.size());

    headHeight = headLines > 1 ? groupHeight2 : groupHeight;

    const auto height = jmax (100, viewport.getHeight() - (stripsScroll ? viewport.getScrollBarThickness() : 0));
    auto x = 0;
    content->heads.clear();
    content->gaps.clear();

    for (const auto& group : groups)
    {
        const auto left = x;

        if (hideRoom && group.ownerId == roomGroupId)
        {
            if (const auto s = summaryIds.indexOf (group.ownerId); s >= 0)
                summaries[s]->setVisible (false);

            for (const auto index : group.channels)
                if (const auto i = stripIds.indexOf (channels[(size_t) index].id); i >= 0)
                    strips[i]->setVisible (false);

            continue;
        }

        if (const auto s = summaryIds.indexOf (group.ownerId); s >= 0)
        {
            summaries[s]->setBounds (x, headHeight, stripWidth, height - headHeight);
            summaries[s]->setVisible (true);
            x += stripWidth;
        }
        else
        {
            for (const auto index : group.channels)
                if (const auto i = stripIds.indexOf (channels[(size_t) index].id); i >= 0)
                {
                    strips[i]->setBounds (x, headHeight, stripWidth, height - headHeight);
                    strips[i]->setVisible (true);
                    x += stripWidth;
                }
        }

        if (x > left)
        {
            auto& head = named[group.ownerId];
            head.area = { left, 0, x - left, headHeight };
            head.name = group.name;
            head.colour = group.colour;
            head.ownerId = group.ownerId;
            head.folded = summaryIds.contains (group.ownerId);
            head.hasMix = group.ownerId != roomGroupId;
            content->heads.push_back (head);
            content->gaps.push_back ({ x, 0, groupGap, height });
            x += groupGap;
        }
    }

    // the pan row is named once: a "Pan" caption on the first channel strip of the area (it scrolls with the strips)
    ChannelStrip* first = nullptr;

    for (int i = 0; i < strips.size(); ++i)
        if (strips[i]->isVisible() && stripIds[i] != Engine::studioChannelId && (first == nullptr || strips[i]->getX() < first->getX()))
            first = strips[i];

    for (auto* strip : strips)
        if (std::exchange (strip->panCaption, strip == first) != (strip == first))
            strip->contentChanged();

    content->setSize (jmax (x, viewport.getWidth()), height);
    content->repaint();

    // the pinned strip's head is as tall as the groups' heads, so its fader lines up with theirs
    auto pin = pinArea;
    pinnedHead = pin.removeFromTop (pinArea.isEmpty() ? 0 : headHeight);
    masterStrip.setBounds (pin);
}

void MixerPanel::mouseDown (const MouseEvent& e)
{
    if (! embedded && bandArea.contains (e.getPosition()) && mixOwner() != nullptr)
        select (-1);   // (the mix itself: its pinned strip)
}

void MixerPanel::mouseMove (const MouseEvent& e)
{
    // the band says whose mix this is; anywhere else on the panel itself says nothing
    auto* owner = mixOwner();
    const auto overBand = bandArea.contains (e.getPosition());
    getProperties().set (ui::helpNameId, overBand ? mixName (selectedMix) : String());
    getProperties().set (ui::helpTextId, ! overBand ? String() : (owner != nullptr ? words::bandHelp (owner->name) : words::mainMixHelp) + warningHelp (selectedMix)
                                                                 + (hearsDoublerPlain() ? words::doublerPlainHelp (owner != nullptr ? owner->name : String(), freePair()) : String()));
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
    const auto option = mods.isAltDown() && ! (mods.isCommandDown() || mods.isCtrlDown());

    // Option-Left / Right pan the selected channel 5 (Shift: 1); Option-Return types a pan (Design/04 1.9)
    if (option && (key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey)))
    {
        if (auto* strip = selectedStrip(); strip != nullptr && strip->hasPan)
            strip->nudgePan ((key.isKeyCode (KeyPress::leftKey) ? -1.0f : 1.0f) * (mods.isShiftDown() ? 0.01f : 0.05f));

        return true;
    }

    if (option && key.isKeyCode (KeyPress::returnKey))
    {
        if (auto* strip = selectedStrip(); strip != nullptr && strip->hasPan)
            strip->typePan();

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

    // M: mute the selected channel in this mix (a player's mix); in the Main mix it says where the mute for everyone is
    if (c == 'm' || c == 'M' || key.getKeyCode() == 'M' || key.getKeyCode() == 'm')
    {
        auto* owner = mixOwner();

        if (owner == nullptr)                                  say (words::mInMainMix);
        else if (selectedChannel == Engine::studioChannelId)   say (words::songHasNoM (owner->name));
        else if (selected() > 0)                               muteClicked (selected());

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
    o->setProperty ("sub", s.subLead.isNotEmpty() && s.subName.isNotEmpty() ? s.subLead + " · " + s.subName : s.subName.isNotEmpty() ? s.subName : s.subLead);
    o->setProperty ("plateLine", s.plateLineText());   // (the player line as drawn)
    o->setProperty ("plateLineCut", s.plateLine().cut);
    o->setProperty ("tag", s.tag);
    o->setProperty ("fader", s.hasFader ? var (s.fader()) : var());
    o->setProperty ("meter", s.hasMeter);
    o->setProperty ("standby", s.standby);
    o->setProperty ("quiet", s.quiet);
    o->setProperty ("selected", s.selected);
    o->setProperty ("wash", s.wash.isTransparent() ? String() : s.wash.toDisplayString (true));
    o->setProperty ("washRect", s.washArea().isEmpty() ? var() : rectIn (s, s.washArea(), window));
    o->setProperty ("subLink", s.subLink);
    o->setProperty ("compact", s.compact());
    o->setProperty ("nameLines", s.nameLines);
    o->setProperty ("nameCut", s.nameIsCut());   // (the name cannot show whole on its plate)
    o->setProperty ("nameAs", ChannelStrip::nameLinesFor (s.name, ChannelStrip::nameRoomFor (s.getWidth(), s.size == ChannelStrip::Size::master)).joinIntoString ("|"));
    o->setProperty ("rect", rectIn (s, s.getLocalBounds(), window));
    o->setProperty ("plateRect", rectIn (s, s.plateBounds(), window));
    o->setProperty ("faderHelp", s.faderHelpName + ": " + s.faderHelp);
    StringArray letters;

    for (const auto& l : s.letters)
        letters.add (l.letter + (l.state == ChannelStrip::Letter::on ? ":on" : l.state == ChannelStrip::Letter::implied ? ":implied" : ":off") + (l.enabled ? "" : ":disabled"));

    o->setProperty ("letters", letters.joinIntoString (" "));

    // the rows above the fader (Design/04 1.4): the state note, the pan, the button row; and the meter
    o->setProperty ("note", s.noteShown().joinIntoString ("|"));                    // (as drawn: the long form, or the short)
    o->setProperty ("noteLong", s.note.lines.joinIntoString ("|"));
    o->setProperty ("noteCut", s.noteIsCut());
    o->setProperty ("noteLink", s.note.link);
    o->setProperty ("noteColour", s.note.lines.isEmpty() ? String() : s.note.colour == ui::mute ? String ("mute") : s.note.colour == ui::warn ? String ("warn") : s.note.colour.toDisplayString (false));
    o->setProperty ("noteRect", rectIn (s, s.noteBounds(), window));
    o->setProperty ("hasPan", s.hasPan);
    o->setProperty ("pan", s.hasPan ? var (s.pan) : var());
    o->setProperty ("panShown", s.panShown());
    o->setProperty ("panOff", s.panOff);
    o->setProperty ("panDoubled", s.panDoubled);
    o->setProperty ("panDoubledHelp", s.panDoubled ? s.panDoubledHelpName + ": " + s.panDoubledHelp : String());
    o->setProperty ("panCut", s.panIsCut());
    o->setProperty ("panCaption", s.panCaption);
    o->setProperty ("panRect", s.hasPan ? rectIn (s, s.panBarBounds(), window) : var());
    o->setProperty ("panReadRect", s.hasPan ? rectIn (s, s.panReadBounds(), window) : var());
    o->setProperty ("typing", s.isTyping() ? var (s.typingText()) : var());
    o->setProperty ("letterRect", s.letters.isEmpty() ? var() : rectIn (s, s.letterBounds (0), window));
    o->setProperty ("light", s.light.isEmpty() ? var() : var (s.light + (! s.lightLit ? ":off" : s.lightFilled ? ":lit" : ":outline")));
    o->setProperty ("lightRect", s.light.isEmpty() ? var() : rectIn (s, s.lightBounds(), window));
    o->setProperty ("meterLevel", s.hasMeter ? var (s.meterNow()) : var());
    o->setProperty ("meterDim", s.hasMeter && s.meterDimmed());
    o->setProperty ("meterFaderLine", s.meterFaderLine);
    o->setProperty ("meterSource", s.getProperties()["meterSource"].toString());
    auto* helps = new DynamicObject();

    for (const auto* part : { "note", "pan", "panread", "caption", "letter0", "light", "meter", "fader", "plate" })
        if (const auto [name, text] = s.helpOf (part); name.isNotEmpty() || text.isNotEmpty())
            helps->setProperty (part, name + ": " + text);

    o->setProperty ("help", var (helps));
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
        root->setProperty ("selected", selectedChannel);
        root->setProperty ("warning", outputWarning (selectedMix));
        root->setProperty ("facts", bandFacts().joinIntoString (" · "));
        root->setProperty ("empty", channels.empty());
        root->setProperty ("scrollX", viewport.getViewPositionX());
        root->setProperty ("contentWidth", content->getWidth());
        root->setProperty ("viewWidth", viewport.getViewWidth());
        root->setProperty ("stripWidth", stripWidth);
        root->setProperty ("nameLines", nameLines);
        root->setProperty ("groupGap", groupGap);
        root->setProperty ("scrolls", stripsScroll);
        root->setProperty ("pinned", masterStrip.isVisible() ? "mix" : "none");
        root->setProperty ("moreMe", moreMeControl->isEnabled() ? var (moreMe (selectedMix)) : var());
        root->setProperty ("moreMeShown", moreMeControl->value);
        root->setProperty ("canUndoCopy", canUndoCopy());
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("said", said);
        root->setProperty ("outputCaption", mixOwner() != nullptr ? words::hearsCaption : words::outputCaption);
        root->setProperty ("outputText", outputBox->text);
        root->setProperty ("outputWarn", outputBox->warn);
        root->setProperty ("outputWhole", outputBox->getWidth() >= outputBox->idealWidth (outputBox->text));   // (its text not cut short)
        root->setProperty ("outputShown", outputBox->shownText());   // (as drawn: the short form when the whole text does not fit)
        root->setProperty ("outputCut", outputBox->cut());           // (whatever it shows is cut short)
        root->setProperty ("outputRect", rectIn (*outputBox, outputBox->getLocalBounds(), *window));
        root->setProperty ("outputMenuOpen", outputMenuOpen);
        root->setProperty ("outputMenuOpens", outputMenuOpens);
        root->setProperty ("recordNarrow", rightNarrow);   // (Record take's "Into" gone and its song menu narrowed, for the mix buttons)
        root->setProperty ("outputMenu", outputMenu);
        root->setProperty ("outputHelp", outputBox->getProperties()[ui::helpTextId].toString());
        root->setProperty ("panOffLine", panOffLine());
        root->setProperty ("doublerPlain", hearsDoublerPlain());
        root->setProperty ("bandHelp", (mixOwner() != nullptr ? words::bandHelp (mixOwner()->name) : words::mainMixHelp) + warningHelp (selectedMix)
                                       + (hearsDoublerPlain() ? words::doublerPlainHelp (mixOwner() != nullptr ? mixOwner()->name : String(), freePair()) : String()));
        root->setProperty ("freePair", freePair());
        root->setProperty ("hint", hint);
        root->setProperty ("hintSeen", hintSeen ("mainMixPan"));
        root->setProperty ("muteMenuFor", muteMenuFor);
        root->setProperty ("muteMenuItems", muteMenuItems);
        root->setProperty ("muteMenuOpens", muteMenuOpens);
        Array<var> loud;

        for (const auto id : tooLoudMixes)
            loud.add (id);

        root->setProperty ("tooLoud", loud);

        if (clickTick->isVisible())
        {
            auto* t = new DynamicObject();
            t->setProperty ("on", clickTick->on);
            t->setProperty ("dimmed", clickTick->bandOff);
            t->setProperty ("text", words::clickTickName);
            t->setProperty ("compact", clickTick->compact);   // (the tick box and a metronome; its name in the help line)
            t->setProperty ("help", clickTick->getProperties()[ui::helpTextId].toString());
            t->setProperty ("rect", rectIn (*clickTick, clickTick->getLocalBounds(), *window));
            root->setProperty ("clickTick", var (t));
        }

        if (embedded && side != nullptr && side->isVisible())   // (the player tabs: More me, Hears the click and Copy mix from in the side panel, Design/10 4.5)
        {
            auto* t = new DynamicObject();
            t->setProperty ("moreMe", side->moreMe.value);
            t->setProperty ("moreMeLine", side->moreMeLine);
            t->setProperty ("click", side->click.on);
            t->setProperty ("clickLine", side->clickLine);
            t->setProperty ("clickHelp", side->click.getProperties()[ui::helpTextId].toString());
            t->setProperty ("copy", side->copy.text);
            t->setProperty ("undoCopy", side->undo.isVisible());
            root->setProperty ("side", var (t));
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
            o->setProperty ("visible", b->isVisible());
            o->setProperty ("cut", b->isVisible() && b->getWidth() < b->idealWidth());   // (its name would be cut short)
            o->setProperty ("dot", b->warnDot);
            o->setProperty ("help", b->getProperties()[ui::helpTextId].toString());
            buttons.add (var (o));
        }

        root->setProperty ("mixButtons", buttons);
        root->setProperty ("mixAsMenu", mixAsMenu);
        root->setProperty ("mixMenuText", mixMenu->text);
        root->setProperty ("mixMenuRing", mixMenu->ring);
        root->setProperty ("mixMenuRect", rectIn (*mixMenu, mixMenu->getLocalBounds(), *window));
        root->setProperty ("mixMenuItems", mixMenuItems);
        root->setProperty ("mixMenuHelp", mixMenu->getProperties()[ui::helpTextId].toString());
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
            o->setProperty ("tinted", head.ownerId != roomGroupId);   // (filled with the player's colour; the Song group's is grey)
            o->setProperty ("lines", head.lines.joinIntoString ("|"));   // (the name as drawn)
            o->setProperty ("shortened", head.shortened);
            o->setProperty ("cut", head.cut);
            o->setProperty ("help", head.name);                         // (the hover title: the whole name)
            headList.add (var (o));
        }

        root->setProperty ("heads", headList);
        if (masterStrip.isVisible())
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
    else if (verb == "output")
    {
        // output <code | off>: as if chosen in the toolbar's Output / Hears through menu
        chooseOutput (selectedMix, w[1] == "off" ? -1 : w[1].getIntValue());
    }
    else if (verb == "openmixmenu")
    {
        // openmixmenu [any]: the Mix menu (with "any", even while the mixes are buttons: to read its items)
        if (! mixAsMenu && w[1] != "any")
            return "the mixes are buttons, not a menu\n";

        showMixMenu();
    }
    else if (verb == "openoutput")
    {
        openOutputMenu();
    }
    else if (verb == "closemenu")
    {
        PopupMenu::dismissAllActiveMenus();
    }
    else if (verb == "clicktick")
    {
        if (embedded && side != nullptr && side->isVisible() && mixOwner() != nullptr)
            side->click.onClick();
        else if (mixOwner() == nullptr || ! clickTick->isVisible())
            return "Hears the click is not in the Main mix\n";
        else
            clickTick->onClick();
    }
    else if (verb == "pandrag" || verb == "pandouble" || verb == "panalt" || verb == "panwheel" || verb == "panread" || verb == "panclick")
    {
        // pandrag <id> <dx> [shift]: a drag on the pan bar, from its middle, sideways by dx px (in a few moves);
        // pandouble <id> | panalt <id>: a double-click, an Option-click on it; panwheel <id> <notches> (+ right);
        // panread <id>: a click on the read-out (the field opens: then "type ..." and "editkey return"); panclick <id>: a plain click on the bar
        auto* s = stripOf (w[1].getIntValue());

        if (s == nullptr || ! s->hasPan)
            return "no pan on that strip: " + w[1] + "\n";

        const auto bar = s->panBarBounds(), read = s->panReadBounds();
        const auto at = verb == "panread" ? read.getCentre() : bar.getCentre();
        const auto source = Desktop::getInstance().getMainMouseSource();
        const auto mouse = [&] (Point<int> p, Point<int> down, ModifierKeys mods, int clicks, bool dragged)
        {
            return MouseEvent (source, p.toFloat(), mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, s, s, Time::getCurrentTime(), down.toFloat(), Time::getCurrentTime(), clicks, dragged);
        };
        const ModifierKeys button (ModifierKeys::leftButtonModifier);

        if (verb == "pandrag")
        {
            const auto dx = w[2].getIntValue();
            const ModifierKeys mods (ModifierKeys::leftButtonModifier | (w[3] == "shift" ? ModifierKeys::shiftModifier : 0));
            s->mouseDown (mouse (at, at, button, 1, false));

            for (int i = 1; i <= 8; ++i)
                s->mouseDrag (mouse (at.translated (dx * i / 8, 0), at, mods, 1, true));

            s->mouseUp (mouse (at.translated (dx, 0), at, ModifierKeys(), 1, true));
        }
        else if (verb == "pandouble")
        {
            s->mouseDown (mouse (at, at, button, 1, false));
            s->mouseUp (mouse (at, at, ModifierKeys(), 1, false));
            s->mouseDown (mouse (at, at, button, 2, false));
            s->mouseUp (mouse (at, at, ModifierKeys(), 2, false));
            s->mouseDoubleClick (mouse (at, at, ModifierKeys(), 2, false));
        }
        else if (verb == "panalt")
        {
            s->mouseDown (mouse (at, at, ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::altModifier), 1, false));
            s->mouseUp (mouse (at, at, ModifierKeys (ModifierKeys::altModifier), 1, false));
        }
        else if (verb == "panwheel")
        {
            MouseWheelDetails wheel;
            wheel.deltaX = 0.0f;
            wheel.deltaY = 0.081f * (float) w[2].getIntValue();
            wheel.isReversed = wheel.isSmooth = wheel.isInertial = false;
            s->mouseWheelMove (mouse (at, at, ModifierKeys(), 0, false), wheel);
        }
        else   // panread, panclick
        {
            s->mouseDown (mouse (at, at, button, 1, false));
            s->mouseUp (mouse (at, at, ModifierKeys(), 1, false));
        }
    }
    else if (verb == "mute" || verb == "note")
    {
        // mute <id>: a click on that strip's M (muted for everyone and M unlit: its menu opens); note <id>: a click on its state note
        auto* s = stripOf (w[1].getIntValue());

        if (s == nullptr)
            return "no strip: " + w[1] + "\n";

        const auto area = verb == "mute" ? s->letterBounds (0) : s->noteBounds().withTrimmedBottom (2);

        if (area.isEmpty() || (verb == "note" && s->noteShown().isEmpty()))
            return "no " + verb + " on that strip: " + w[1] + "\n";

        const auto at = area.getCentre().toFloat();
        const auto source = Desktop::getInstance().getMainMouseSource();
        s->mouseDown (MouseEvent (source, at, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, s, s, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false));
        s->mouseUp (MouseEvent (source, at, ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, s, s, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false));
    }
    else if (verb == "mutemenu")
    {
        // mutemenu <id> <0|1|2>: the M menu's choice, as the menu would make it (0: Escape or a click elsewhere)
        if (muteMenuFor != w[1].getIntValue())
            return "the M menu of " + w[1] + " is not open\n";

        PopupMenu::dismissAllActiveMenus();
        muteMenuChosen (w[1].getIntValue(), selectedMix, w[2].getIntValue());
    }
    else if (verb == "forgethint")
    {
        hintsFile().deleteFile();   // (the one-time lines: as on a Mac that has shown none)
    }
    else if (verb == "mutedlink")
    {
        // mutedlink <channel id>: a click on that strip's "Muted for everyone ›" note (the plate no longer says it)
        auto* s = stripOf (w[1].getIntValue());

        if (s == nullptr || ! s->note.link || s->onNote == nullptr)
            return "no muted link on that strip\n";

        s->onNote();
    }
    else
    {
        return "unknown: mixertab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
