#include "MixerPanel.h"
#include "Possessive.h"
#include "StageControls.h"
#include "Studio/Project.h"
#include "Studio/StudioLook.h"
#include "Studio/StudioSheets.h"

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
String mixOf (const String& player)            { return possessiveOf (player) + " mix"; }

// the mixes
const String mainMixName = "Main mix";
const String mainMixHelp = "What the room hears through the main outputs. How loud the speakers are is Speaker volume, on the Output page. Press 0 to come back here.";

// the band over the strips
String bandHelp (const String& player)         { return "You are changing what " + player + " hears. Press 0 to go back to the Main mix."; }
const String ownTag = "own";
String groupHelp (const String& player)        { return possessiveOf (player) + " channels. Click the arrow to fold them into one strip."; }
const String roomHelp = "The song's playback: how loud it is in these headphones. Click the arrow to fold it into one strip.";
String foldedHeadHelp (const String& name)     { return name + ", folded. Click the arrow or double-click the strip to open it again."; }
const String mainMixFacts = "What the room hears";
const String songNotInMain = "The song plays through the speakers too";   // (it is in the Main mix: StudioMix out 0-1 into the master; corrected 2026-12-21, U13)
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
    return "Level of " + possessiveOf (player) + " " + channel.toLowerCase() + " in the Main mix: the room's speakers, and its recordings when played back. Headphones are set in each player's mix.";
}
String faderMixName (const String& channel, const String& player)   { return channel + " in " + mixOf (player); }
// how loud one channel is in one player's headphones (their own channel, tagged "own": "Yash hearing themselves: ...")
String howLoud (const String& channel, const String& player, const String& listener, bool own)
{
    return own ? listener + " hearing themselves: how loud their own " + channel.toLowerCase() + " is in their headphones."
               : "How loud " + possessiveOf (player) + " " + channel.toLowerCase() + " is in " + possessiveOf (listener) + " headphones.";
}
String faderMixHelp (const String& channel, const String& player, const String& listener, bool own)
{
    return howLoud (channel, player, listener, own) + " To take it out of their headphones only, pull this fader down.";
}
String faderMutedName (const String& channel)  { return channel + " (muted for everyone)"; }
String faderMutedHelp (const String& player)   { return "Nobody hears it. Unmute it with Mute for everyone on " + possessiveOf (player) + " tab."; }
const String selectKeys = " Click to select; then Left and Right choose the next channel, Up and Down nudge its fader, Return types a level.";
String plateHelp (const String& player)        { return possessiveOf (player) + "." + selectKeys; }
String plateHelpMe (const String& player)      { return possessiveOf (player) + " own channel, tagged \"own\" in " + mixOf (player) + "." + selectKeys; }
const String standby = "standby";
String standbyHelp (const String& player)      { return "Not sounding. " + player + " makes it live on their tab or from their phone. Its level can still be set here."; }
const String standbyFaderHelp = " On standby: the level is kept and heard when it goes live.";

// a folded group: one strip for all its channels
String foldedSub (int n)                       { return String (n) + " ch"; }
String foldedPlateHelp (const String& name, int n)
{
    return possessiveOf (name) + " " + channelCount (n) + ", folded into one strip. Double-click to open them again.";
}
String foldedMeterHelp (const String& name)    { return "The loudest of " + possessiveOf (name) + " channels right now."; }

// the Song strip, in the Room group (player mixes only)
const String roomGroup = "Song";   // (the group holds only the song's playback; it was "Room", which read as the room's speakers)
const String songName = "Song";
const String songMixSub = "Playback";
// while the song has parts (Design/04 R1, 05 U13 1): the Song strip is our takes and tracks; the parts follow it
const String ourTakes = "Our takes";
const String ourTakesSub = "and tracks";
String ourTakesHelp (const String& player)     { return "Our takes and tracks: everything in the song but its parts, in " + possessiveOf (player) + " headphones."; }
String partName (int part)                     { return StringArray { "Drums", "Bass", "Guitar", "Keys", "Vocals", "Other" }[part]; }
const String partAuto = "auto";
const String partSetByYou = "set by you";
const String partResetWord = "Reset";
const Colour partsGround = pt::bg3.interpolatedWith (pt::bg4, 0.6f);   // the song group's strips and head: one block (R1)
String partHelp (int part, const String& song, const String& player, bool off, bool automatic)
{
    // (Design/04 R1's tips: "Drums of Everlong. Off in Mason's mix: Mason plays drums (automatic). Click M to hear Everlong's drums.")
    const auto name = partName (part), lower = name.toLowerCase();
    const auto head = name + " of " + song + ". ";

    if (automatic && off)   return head + "Off in " + possessiveOf (player) + " mix: " + player + " plays " + lower + " (automatic). Click M to hear " + possessiveOf (song) + " " + lower + ". Lasts for this song.";
    if (automatic)          return head + "In " + possessiveOf (player) + " mix (automatic). Click M to leave it out, for this song.";
    return head + (off ? "Off" : "Set") + " in " + possessiveOf (player) + " mix for this song. Reset: back to automatic.";
}
String partResetHelp (int part, const String& player)
{
    // (R1: "Changed for this song. Reset: back to automatic (off while Mason plays drums)."; Vocals and Other are never off by the rule)
    const auto why = part < 4 ? "off while " + player + " plays " + partName (part).toLowerCase() : "heard in " + possessiveOf (player) + " mix";
    return "Changed for this song. Reset: back to automatic (" + why + ").";
}
// the state note of a part that is off by the rule (R1: "Off: Mason / plays drums", in mute blue); short: without the name
StringArray partOffNote (int part, const String& player)        { return { "Off: " + player, "plays " + partName (part).toLowerCase() }; }
StringArray partOffNoteShort (int part)                          { return { "Off", "plays " + partName (part).toLowerCase() }; }
String songMixHelp (const String& player)      { return "How loud playback is in " + possessiveOf (player) + " headphones."; }

// the mix's own strip (player mixes only)
String mixFaderName (const String& player)     { return mixOf (player) + " level"; }
const String mixLevelSub = "Level";
String mixFaderHelp (const String& player)     { return "Overall level of " + mixOf (player) + ", after all its channels."; }
String mixMeterHelp (const String& player)     { return "How loud " + mixOf (player) + " is right now."; }

// Output / Hears through and Hears the click, in the toolbar
const String outputCaption = "Output";
const String hearsCaption = "Hears through";
String hearsNothing (const String& player)     { return player.isEmpty() ? String ("the room hears nothing") : player + " hears nothing"; }
const String clickTickName = "Hears the click";

// More me and Copy mix from
const String moreMeName = "More me";
const String moreMeOff = "Choose a player's mix to use More me.";
const String moreMeNone = "This player has no channels of their own yet.";
const String moreMeCapped = "More me moves at most 6 dB at a time, so it went 6 dB of the way. Type or drag again to go further.";
const String moreMeEnds = "Some of the player's faders are at the end of their travel, so More me went as far as it could.";
String undoCopyItem (const String& player)     { return "Undo copy (" + possessiveOf (player) + " levels before)"; }
const String undoCopyNothing = "Undo copy";
String copied (const String& from, const String& to)
{
    return "Copied " + (from == mainMixName ? "the " + from : from) + " into " + to + ". To go back, choose Copy mix from > Undo copy.";
}
String uncopied (const String& to)             { return "Put back " + possessiveOf (to) + " levels from before the copy."; }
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
           "To pan it again, turn off the Doubler on " + possessiveOf (player) + " amp page.";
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
          "To hear it, " + possessiveOf (listener) + " headphones must be plugged into two outputs, left and right: " + choose + "Hears through.";
}
String firstMainPan (const String& channel)    { return "Pan in the Main mix also sets where " + possessiveOf (channel) + " takes play back."; }

// M, mute in this mix, and the two mutes (Design/04 1.4.2)
const String mLetter = "M";
String muteName (const String& listener)       { return "Mute in " + mixOf (listener); }
String muteHelp (const String& channel, const String& listener)
{
    return "Takes " + channel + " out of " + possessiveOf (listener) + " headphones only. Everyone else still hears it; its level here is kept. · Click · M";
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
String songHasNoM (const String& listener)     { return "The Song has no M: pull its fader down to take it out of " + possessiveOf (listener) + " headphones."; }

// the state note above the pan: two lines; a link reads with "›" and is underlined
const String more = String::fromUTF8 (" \xe2\x80\xba");
const StringArray noteHere { "Muted in", "this mix" };
const StringArray noteEveryone { "Muted for", "everyone" + more };
const StringArray noteBoth { "Muted for all", "+ this mix" };
const StringArray noteBothShort { "Muted: all", "+ this mix" };
String noteHereHelp (const String& channel, const String& listener)   { return "Only " + listener + " does not hear " + channel + ". · M on this strip: hear it again"; }
String noteEveryoneHelp (const String& channel, const String& player)
{
    return "Nobody hears " + channel + ", in the room or in any headphones. · Click: go to " + possessiveOf (player) + " tab, where Mute for everyone unmutes it";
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

// with no players
}
}

namespace
{
constexpr float moreMeRange = 12.0f;   // More me's knob: -12 to +12 dB, pinned at an end if the real value is beyond

String shortOutput (const String& name)                 { return name.upToFirstOccurrenceOf (" (", false, false); }
}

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
    bool arrows = true;                // (the headphones panel: heads without fold arrows)
    int songFrom = -1, songTo = -1, partsFrom = -1;   // while the song has parts: the song group's block, and where its parts start (R1)

    Rectangle<int> arrowOf (const Head& head) const   { return ptLook ? head.area.withLeft (head.area.getRight() - 20) : head.area.withTrimmedTop (3).withTrimmedLeft (3).withWidth (16); }

    void paint (Graphics& g) override
    {
        // Each player's strips read as one unit (owner's review, 2026-12-08): a head the width of the group, filled
        // with the player's colour and a solid line of it along the top, and a 4 px gutter, as dark as a well, between
        // one group and the next. The Room group's head is neutral grey (it is nobody's).
        if (ptLook)   // Design/10 4.5: a 2 px identity line down the head's left, the name in label type; a thin line between groups
        {
            g.fillAll (pt::bg3);

            // a song with parts (Design/04 R1): Our takes and the parts as one block on a lighter ground, after a clear
            // divider; a thin line between Our takes and the parts, from under the heads
            if (songFrom >= 0)
            {
                g.setColour (words::partsGround);
                g.fillRect (songFrom, 0, songTo - songFrom, getHeight());
            }

            for (const auto& gap : gaps)
            {
                const auto before = songFrom >= 0 && gap.getRight() == songFrom;
                const auto inside = songFrom >= 0 && gap.getRight() == partsFrom;
                g.setColour (before ? pt::text3.withAlpha (0.55f) : inside ? pt::line2 : pt::line);

                if (inside)   g.fillRect (gap.withSizeKeepingCentre (1, gap.getHeight()).withTrimmedTop (heads.empty() ? 0 : heads.front().area.getBottom()));
                else          g.fillRect (gap.withSizeKeepingCentre (1, gap.getHeight()));
            }

            for (const auto& head : heads)
            {
                auto area = head.area.reduced (2, 4);

                if (head.ownerId == partsGroupId)   // "⚗ Everlong": the flask and the song's name as it is written, no identity line
                {
                    area.removeFromLeft (4);
                    studio::drawFlask (g, area.removeFromLeft (13).toFloat().withSizeKeepingCentre (12.0f, 12.0f), pt::text2);
                    area.removeFromLeft (6);
                    g.setColour (pt::text1);
                    g.setFont (pt::font (12.0f, ui::Weight::bold));
                    g.drawText (head.name, area, Justification::centredLeft, true);
                    continue;
                }

                g.setColour (isSongGroup (head.ownerId) ? pt::text3 : head.colour);
                g.fillRect (area.removeFromLeft (2));
                area.removeFromLeft (6);
                const auto arrow = arrowOf (head).toFloat().withSizeKeepingCentre (8.0f, 8.0f).withX ((float) head.area.getRight() - 14.0f);
                Path p;

                if (head.folded)   p.addTriangle (arrow.getX() + 1.5f, arrow.getY(), arrow.getRight() - 0.5f, arrow.getCentreY(), arrow.getX() + 1.5f, arrow.getBottom());
                else               p.addTriangle (arrow.getX(), arrow.getY() + 1.5f, arrow.getRight(), arrow.getY() + 1.5f, arrow.getCentreX(), arrow.getBottom() - 0.5f);

                g.setColour (over == head.ownerId ? pt::text1 : pt::text3);

                if (arrows)
                    g.fillPath (p);

                const auto lines = head.lines.isEmpty() ? StringArray (head.name) : head.lines;
                pt::drawLabel (g, lines.joinIntoString (" "), area.withTrimmedRight (arrows ? 16 : 0), pt::text1);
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
            const auto room = isSongGroup (head.ownerId);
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

            if (head.ownerId == partsGroupId)   // the song's parts: the flask before its name (05 U1)
            {
                studio::drawFlask (g, area.removeFromLeft (13).toFloat().withSizeKeepingCentre (12.0f, 12.0f), ui::text3);
                area.removeFromLeft (5);
            }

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
        const auto onArrow = arrows && head != nullptr && arrowOf (*head).contains (e.getPosition());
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
        if (auto* head = headAt (e.getPosition()); arrows && head != nullptr && arrowOf (*head).contains (e.getPosition()) && onFold != nullptr)
            onFold (head->ownerId);
    }

private:
    int over = INT_MIN;   // the group whose arrow is under the mouse
};

//==============================================================================
/** (a player's mix: Design/10 4.5) the panel at the right: More me, Hears the click, Copy mix from. */
class MixerPanel::Side final : public Component
{
public:
    Side()
    {
        moreMe.labelText = "More me";
        moreMe.lowest = -moreMeRange;
        moreMe.highest = moreMeRange;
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
    bool compact = false;                       // the headphones panel: More me's panel over the click's button
    Rectangle<int> morePanel, clickBox;
    std::function<void()> onClickBox;

    void mouseUp (const MouseEvent& e) override
    {
        if (compact && clickBox.contains (e.getPosition()) && onClickBox != nullptr)
            onClickBox();
    }

    void mouseMove (const MouseEvent& e) override
    {
        if (compact)
            getProperties().set (ui::helpTextId, clickBox.contains (e.getPosition()) ? String ("Hears the click: whether this player hears the click when the band's click is on (K).") : String());

        repaint (clickBox);
    }

    void mouseExit (const MouseEvent&) override   { repaint (clickBox); }

    void paint (Graphics& g) override
    {
        if (compact)
        {
            pt::drawPanel (g, morePanel, pt::bg4.darker (0.15f));
            auto top = morePanel.reduced (8, 10);
            pt::drawIcon (g, pt::Icon::moreMe, top.removeFromTop (26).toFloat().withSizeKeepingCentre (24.0f, 24.0f), pt::text1, 1.6f);
            pt::drawLabel (g, "More me", top.removeFromTop (18), pt::text2, Justification::centred, pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.12f));
            pt::drawPanel (g, clickBox.expanded (0, 0), pt::bg4.darker (0.15f));
            const auto over = isMouseOver() && clickBox.contains (getMouseXYRelative());
            auto button = clickBox.reduced (12, 10).toFloat();
            g.setColour (over ? pt::bg5 : pt::bg4);
            g.fillRoundedRectangle (button, pt::cornerControl);
            g.setColour (click.on ? pt::text2 : pt::line2);
            g.drawRoundedRectangle (button.reduced (0.75f), pt::cornerControl, 1.5f);
            auto inner = button.withSizeKeepingCentre (48.0f, button.getHeight());
            pt::drawIcon (g, pt::Icon::metronome, inner.removeFromLeft (26.0f).withSizeKeepingCentre (22.0f, 22.0f), pt::text1, 1.6f);
            g.setColour (click.on ? pt::ok : pt::textOff);
            g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (inner.withTrimmedLeft (10.0f).getCentre()));
            return;
        }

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
        click.setVisible (! compact);
        copy.setVisible (! compact);
        moreMe.labelText = compact ? String() : String ("More me");   // (the compact panel draws its own MORE ME over the knob)

        if (compact)
        {
            undo.setVisible (false);
            auto r = getLocalBounds();
            const auto buttonHeight = jlimit (56, 96, r.getHeight() / 4);
            clickBox = r.removeFromBottom (buttonHeight);
            r.removeFromBottom (10);
            morePanel = r;
            auto k = morePanel.reduced (10, 8).withTrimmedTop (50);
            moreMe.setBounds (k.withSizeKeepingCentre (jmin (k.getWidth(), 110), jmin (k.getHeight(), 130)));
            return;
        }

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
    setWantsKeyboardFocus (false);   // (the Stage hands it the keys it takes)
    content = std::make_unique<Content>();
    content->ptLook = true;
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (false, true, false, true);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    addChildComponent (masterStrip);   // (a player's mix only: the Main mix's level is Output in the top bar)
    masterStrip.size = ChannelStrip::Size::master;
    masterStrip.controlRows = true;   // (its note says Too loud, its button row holds Lim; the pan row is blank)
    masterStrip.light = words::limLight;

    content->onFold = [this] (int groupId) { setFolded (groupId, folded.count (groupId) == 0); };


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

    side = std::make_unique<Side>();
    addChildComponent (*side);
    side->moreMe.onChange = [this] (float target) { say (setMoreMe (selectedMix, target)); update(); };
    side->click.onClick = [this]
    {
        if (auto* owner = mixOwner())
            engine.setMixClick (*owner, ! owner->mixClick);

        later();
    };
    side->onClickBox = side->click.onClick;
    side->copy.onClick = [this] { showCopyMenu(); };
    side->undo.onClick = [this] { undoCopy(); update(); };
    ui::setHelp (side->moreMe, words::moreMeName, "Turns this player's own channels up or down against the rest of their mix, at most 6 dB a move. Nobody else's mix changes.");
    ui::setHelp (side->click, words::clickTickName, "Whether this player hears the click when the band's click is on. K turns the click on and off for the band.");
    ui::setHelp (side->copy, "Copy mix from", "Copies each channel's level, pan and mute in another mix into this one. Undo copy puts them back.");

    addChildComponent (stageButton);
    ui::setStyle (stageButton, "primary");
    stageButton.onClick = [this] { if (onAddPlayer != nullptr) onAddPlayer(); };

    rebuild();
    resized();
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
        if (Engine::isSongChannel (c.id))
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
        if (c.ownerId == mixId && ! Engine::isSongChannel (c.id))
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
            if (Engine::isSongChannel (id) || engine.find (id) != nullptr)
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

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&side->copy),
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

    if (ownerId == 0 && (selectedChannel == -1 || Engine::isSongChannel (selectedChannel)))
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

    if (side->isVisible())
        if (auto* owner = mixOwner())
        {
            side->moreMe.setValue (std::round (moreMe (selectedMix) * 10.0f) / 10.0f);

            if (std::exchange (side->click.on, owner->mixClick) != owner->mixClick)
                side->click.repaint();

            const auto clickLine = engine.transport.clickOn.load() ? String ("Click is on for everyone (K)") : String ("Click is off for everyone (K)");
            const auto moreLine = possessiveOf (owner->name) + " own channels, louder than the rest";

            if (side->clickLine != clickLine || side->moreMeLine != moreLine)
            {
                side->clickLine = clickLine;
                side->moreMeLine = moreLine;
                side->repaint();
            }

            side->undo.setVisible (canUndoCopy() && ! compact);

            if (compact)
                side->repaint (side->clickBox);
        }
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

        // the song's parts (Drums, Bass, Guitar, Keys, Vocals, Other), each one the song has, after a divider (a group of their own)
        Group parts;
        parts.ownerId = partsGroupId;
        parts.name = partsSongName();
        parts.colour = room.colour;

        for (int p = 0; p < Engine::parts; ++p)
            if (engine.songHasPart (p))
            {
                parts.channels.add ((int) channels.size());
                channels.push_back ({ Engine::partChannelId (p), 0, words::partName (p), {}, room.colour });
            }

        if (! parts.channels.isEmpty())
        {
            channels[(size_t) groups.back().channels[0]].name = words::ourTakes;
            groups.push_back (parts);
        }
    }
}

String MixerPanel::structure() const
{
    String s;
    s << engine.studioColourScheme << "|";   // (not the chosen mix: choosing one only fills values in, so the button pressed is never deleted under the mouse)

    for (auto* m : engine.members)
        s << m->id << ":" << m->ownerId << ":" << m->name << ":" << engine.instrumentName (*m) << ":" << (int) (m->mixIndex >= 0) << ",";

    s << "|parts";

    for (int p = 0; p < Engine::parts; ++p)
        s << (int) engine.songHasPart (p);

    s << partsSongName() << "|folded";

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
    // --- the mixes: the Main mix, then one per player in the Stage's order
    mixIds.clearQuick();
    mixIds.add (0);

    for (const auto& group : groups)
        if (! isSongGroup (group.ownerId))
            mixIds.add (group.ownerId);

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
        strip->ptLook = true;
        strip->controlRows = true;
        // the meter: after the Main mix level in the Main mix; in a player's mix, before this mix's fader (Design/04 1.4)
        strip->readLevel = [this, id]
        {
            if (Engine::isPartChannel (id))   // (a part: its tracks before any player's level or mute)
                return engine.partLevels[-10 - id];

            auto* c = engine.find (id);
            return c == nullptr ? 0.0f : mixOwner() != nullptr ? c->sendLevel : c->level;
        };
        strip->onPan = [this, id] (float pan) { panMoved (id, pan); };
        strip->onLetter = [this, id] (int, const ModifierKeys&) { muteClicked (id); };
        strip->onSubLink = [this, id]
        {
            if (auto* owner = mixOwner(); owner != nullptr && Engine::isPartChannel (id))   // a part's Reset: automatic again
            {
                engine.resetPartSend (*owner, -10 - id);
                engine.sendChangeMessage();
                later();
            }
        };
        strip->onNote = [this, id]
        {
            if (Engine::isPartChannel (id))   // a part's Reset: automatic again
            {
                if (auto* owner = mixOwner())
                {
                    engine.resetPartSend (*owner, -10 - id);
                    engine.sendChangeMessage();
                    later();
                }

                return;
            }

            if (onShowOnStage != nullptr) onShowOnStage (id);   // ("Muted for everyone ›": the mute's one home is the Stage)
        };
        strip->onMessage = [this] (const String& text) { say (text); };

        strip->onFader = [this, id] (float db)
        {
            auto* c = engine.find (id);
            auto* owner = mixOwner();

            if (owner != nullptr && (c != nullptr || Engine::isSongChannel (id)))   engine.setSendDb (*owner, id, db);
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
        strip->ptLook = true;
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

String MixerPanel::partsSongName() const
{
    // the imported song whose parts these are ("Everlong"), else the open song's name
    auto& daw = engine.studio();

    for (const auto& import : daw.project().imports())
        if (! daw.project().partTracksOf (import).isEmpty())
            return import.getProperty (studio::ids::name).toString();

    return daw.currentSong();
}

void MixerPanel::fillPart (ChannelStrip& strip, const Channel& channel)
{
    // a part of the song (Design/04 R1): a level and M (off for this player), no pan; auto, or set by you with Reset
    auto* owner = mixOwner();
    const auto part = -10 - channel.id;
    strip.name = channel.name;
    strip.identity = channel.colour;
    strip.selected = channel.id == selectedChannel;
    strip.tag = {};
    strip.wash = Colour();
    strip.subLink = false;
    strip.note = {};
    strip.letters.clearQuick();
    strip.hasPan = false;
    strip.standby = strip.quiet = false;
    strip.subLead = {};
    strip.hasMeter = strip.hasFader = true;
    strip.meterDim = false;
    strip.meterFaderLine = owner != nullptr;
    strip.getProperties().set ("meterSource", "part");

    if (owner != nullptr)
    {
        const auto automatic = engine.partIsAutomatic (*owner, part);
        const auto off = engine.sendMuted (*owner, channel.id);
        const auto song = partsSongName();
        strip.subName = automatic ? words::partAuto : words::partSetByYou;
        strip.plateHelp = words::partHelp (part, song, owner->name, off, automatic);
        strip.faderHelpName = channel.name + " in " + words::mixOf (owner->name);
        strip.faderHelp = strip.plateHelp;
        strip.setFader (engine.sendDb (*owner, channel.id));
        strip.meterDim = off;

        ChannelStrip::Letter m;
        m.letter = words::mLetter;
        m.lit = ui::mute;
        m.dim = ui::muteDim;
        m.state = off ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
        m.helpName = off ? "Off for " + owner->name : "Turn off for " + owner->name;
        m.help = strip.plateHelp;
        strip.letters.add (m);

        if (automatic && off)   // off by the rule: the note says why, in place of "Muted in this mix" (R1)
        {
            strip.note.lines = words::partOffNote (part, owner->name);
            strip.note.shortLines = words::partOffNoteShort (part);
            strip.note.colour = ui::mute;
            strip.note.helpName = "Off for " + owner->name;
            strip.note.help = strip.plateHelp;
        }

        if (! automatic)   // the plate's second line is the Reset link, on the strip it belongs to (R1)
        {
            strip.subName = words::partResetWord;
            strip.subLink = true;
            strip.subLinkHelpName = "Reset";
            strip.subLinkHelp = words::partResetHelp (part, owner->name);
        }

        strip.groupGround = words::partsGround;
    }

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

void MixerPanel::fillChannel (ChannelStrip& strip, const Channel& channel)
{
    if (Engine::isPartChannel (channel.id))
        return fillPart (strip, channel);

    auto* owner = mixOwner();
    const auto song = channel.id == Engine::studioChannelId;
    auto* c = song ? nullptr : engine.find (channel.id);

    if (c == nullptr && ! song)
        return;

    const auto mine = owner != nullptr && channel.ownerId == owner->id;   // (the rule /state uses for "mine")

    strip.name = channel.name;
    strip.identity = channel.colour;
    strip.selected = channel.id == selectedChannel;
    strip.tag = mine && ! compact ? words::ownTag : String();
    strip.tagColour = owner != nullptr ? colourOf (*owner) : Colour();
    strip.wash = Colour();   // (no wash: the tab says whose mix)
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
        const auto withParts = channel.name == words::ourTakes;
        strip.groupGround = withParts ? words::partsGround : Colour();
        strip.subName = withParts ? words::ourTakesSub : words::songMixSub;
        strip.hasMeter = false;
        strip.hasFader = true;
        strip.plateHelp = owner != nullptr ? (withParts ? words::ourTakesHelp (owner->name) : words::songMixHelp (owner->name)) : String();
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
        strip.subLead = mine || compact ? String() : channel.player;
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
        // (the headphones panel has none: pan is Advanced's, Design/10 E3)
        strip.hasPan = ! compact;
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
    strip.wash = Colour();   // (no wash: the tab says whose mix)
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

    s.name = compact ? String ("Headphones") : words::mixOf (owner->name);
    s.subName = compact ? String() : words::mixLevelSub;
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

    if (c == nullptr || Engine::isSongChannel (channelId) || panIsOff())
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

    if (owner != nullptr && Engine::isPartChannel (channelId))   // a part: off or on for this player, kept with the song
    {
        engine.setSendMuted (*owner, channelId, ! engine.sendMuted (*owner, channelId));
        engine.sendChangeMessage();
        later();
        return;
    }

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

    if (loud != tooLoudMixes || lim != limShown)
    {
        tooLoudMixes = loud;
        limShown = lim;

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
        const auto count = (int) std::count_if (channels.begin(), channels.end(), [] (const Channel& ch) { return ! Engine::isSongChannel (ch.id); });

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
    // Design/10 4.5 and 5: the strips on a panel, the mix named over them; a player's side panel paints itself
    if (compact)   // (the headphones panel: the Stage's panel is the ground; the strips and the pinned strip on darker cards)
    {
        pt::drawPanel (g, card, pt::bg4.darker (0.15f));
        pt::drawPanel (g, pinArea.expanded (0, 0), pt::bg4.darker (0.15f));
        return;
    }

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
}

void MixerPanel::setHeadphonesPanel (bool yes)
{
    if (std::exchange (compact, yes) == yes)
        return;

    side->compact = yes;
    masterStrip.ptLook = yes;
    masterStrip.contentChanged();
    shownStructure.clear();   // (strips lose or regain their pan and player line: made again)
    later();
    update();
    resized();
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    const auto player = mixOwner() != nullptr;

    if (compact && player)
    {
        // the strips, then the headphone level's strip, then More me over the click (Design/mockups/simple.html)
        const auto columnWidth = jlimit (110, 150, area.getWidth() / 9);
        side->compact = true;
        sideArea = area.removeFromRight (columnWidth);
        area.removeFromRight (10);
        pinArea = area.removeFromRight (columnWidth);
        area.removeFromRight (16);
        card = area;
        side->setVisible (true);
        side->setBounds (sideArea);
        side->resized();
        bandArea = {};
        masterStrip.setVisible (true);
        masterStrip.setBounds (pinArea.reduced (4, 6));
        pinnedHead = {};
        viewport.setBounds (card.reduced (4, 6));
        layoutStrips();
        viewport.setVisible (! channels.empty());
        stageButton.setVisible (false);
        emptyArea = {};
        repaint();
        return;
    }

    side->compact = false;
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

    masterStrip.setVisible (false);   // (no pinned strip: a player's mix level is on their Output page)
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
        if (hideRoom && isSongGroup (group.ownerId))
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
        if (! (hideRoom && Engine::isSongChannel (c.id)))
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
        if (hideRoom && isSongGroup (group.ownerId))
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

    // the headphones panel draws no heads, except while the song has parts: then every group is named, as the design's
    // Mix page shows, so "⚗ Everlong" stands over the parts and Mason's own Drums cannot be taken for the song's (R1)
    const auto partsShown = ! hideRoom && std::any_of (groups.begin(), groups.end(), [] (const auto& group) { return group.ownerId == partsGroupId; });
    const auto headsShown = ! compact || partsShown;
    headHeight = ! headsShown ? 0 : headLines > 1 ? groupHeight2 : groupHeight;
    content->arrows = ! compact;
    content->songFrom = content->songTo = content->partsFrom = -1;

    const auto height = jmax (100, viewport.getHeight() - (stripsScroll ? viewport.getScrollBarThickness() : 0));
    auto x = 0;
    content->heads.clear();
    content->gaps.clear();

    for (const auto& group : groups)
    {
        const auto left = x;

        if (hideRoom && isSongGroup (group.ownerId))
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

        if (partsShown && isSongGroup (group.ownerId))   // (the song's block: from its first strip to its last)
        {
            if (content->songFrom < 0)          content->songFrom = left;
            if (group.ownerId == partsGroupId)  content->partsFrom = left;
            content->songTo = x;
        }

        if (x > left && ! headsShown)
        {
            content->gaps.push_back ({ x, 0, groupGap, height });
            x += groupGap;
        }
        else if (x > left)
        {
            auto& head = named[group.ownerId];
            head.area = { left, 0, x - left, headHeight };
            head.name = group.name;
            head.colour = group.colour;
            head.ownerId = group.ownerId;
            head.folded = summaryIds.contains (group.ownerId);
            head.hasMix = ! isSongGroup (group.ownerId);
            content->heads.push_back (head);
            content->gaps.push_back ({ x, 0, groupGap, height });
            x += groupGap;
        }
    }

    // the pan row is named once: a "Pan" caption on the first channel strip of the area (it scrolls with the strips)
    ChannelStrip* first = nullptr;

    for (int i = 0; i < strips.size(); ++i)
        if (strips[i]->isVisible() && ! Engine::isSongChannel (stripIds[i]) && (first == nullptr || strips[i]->getX() < first->getX()))
            first = strips[i];

    for (auto* strip : strips)
        if (std::exchange (strip->panCaption, strip == first) != (strip == first))
            strip->contentChanged();

    content->setSize (jmax (x, viewport.getWidth()), height);
    content->repaint();

    if (compact)   // (the Headphones strip starts under the heads too, so its fader lines up with the others)
    {
        if (! pinArea.isEmpty())
            masterStrip.setBounds (pinArea.reduced (4, 6).withTrimmedTop (headHeight));

        return;
    }

    // the pinned strip's head is as tall as the groups' heads, so its fader lines up with theirs
    auto pin = pinArea;
    pinnedHead = pin.removeFromTop (pinArea.isEmpty() ? 0 : headHeight);
    masterStrip.setBounds (pin);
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
        else if (Engine::isPartChannel (selectedChannel))      muteClicked (selectedChannel);
        else if (selected() > 0)                               muteClicked (selected());

        return true;
    }

    if (c >= '0' && c <= '9')
    {
        const auto index = c - '0';

        if (index < mixIds.size())
            if (auto* o = engine.find (mixIds[index]); mixIds[index] == 0 || (o != nullptr && o->mixIndex >= 0))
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
        root->setProperty ("moreMe", mixOwner() != nullptr ? var (moreMe (selectedMix)) : var());
        root->setProperty ("canUndoCopy", canUndoCopy());
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("said", said);
        root->setProperty ("outputCaption", mixOwner() != nullptr ? words::hearsCaption : words::outputCaption);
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

        if (side->isVisible())   // (the player tabs: More me, Hears the click and Copy mix from in the side panel, Design/10 4.5)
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
            o->setProperty ("tinted", ! isSongGroup (head.ownerId));   // (filled with the player's colour; the Song group's is grey)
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
        if (mixOwner() != nullptr)
            side->moreMe.onChange (w[1].getFloatValue());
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
        // output <code | off>: as if chosen on the Output page
        chooseOutput (selectedMix, w[1] == "off" ? -1 : w[1].getIntValue());
    }
    else if (verb == "closemenu")
    {
        PopupMenu::dismissAllActiveMenus();
    }
    else if (verb == "clicktick")
    {
        if (mixOwner() == nullptr || ! side->isVisible())
            return "Hears the click is not in the Main mix\n";

        side->click.onClick();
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
    else if (verb == "sublink")
    {
        // sublink <channel id>: a click on that strip's second line when it is a link (a part's Reset)
        auto* s = stripOf (w[1].getIntValue());

        if (s == nullptr || ! s->subLink || s->onSubLink == nullptr)
            return "no link on that strip's second line\n";

        s->onSubLink();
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
