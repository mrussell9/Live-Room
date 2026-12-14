#pragma once

#include <JuceHeader.h>

/** The presets that Neural DSP plugins keep as files on disk (factory, artist and the user's own).

    Their plugins don't tell a host which preset is loaded or let it pick one, but the files are easy
    to read: each holds the same settings tree the plugin saves as its state, and the state names the
    preset in use by a number worked out from the file's path. So Live Room can list them, show which
    one is loaded, and load another by writing its settings into the plugin's state.
*/
namespace presets
{
struct Preset
{
    String name, group;   // "Roomy", "Neural DSP" / "Artists - Aaron Marshall" / "User"
    File file;
};

/** Every preset on disk for a plugin, by the plugin's name (empty if it has none we can read). */
Array<Preset> listFor (const String& pluginName);

/** Which of those the plugin has loaded now (-1 if none, or its state can't be read), and whether any
    setting has been changed since: that is, whether the plugin no longer matches what the preset's file says.
*/
struct Status { int index = -1; bool edited = false; int page = -1; };   // (page: as pageOf, read on the way)
Status statusOf (AudioProcessor&, const Array<Preset>&);

/** Loads one into the plugin. Returns false, changing nothing, if the file or the plugin's state isn't as expected. */
bool load (AudioProcessor&, const Preset&);

/** The pages of a Neural DSP plugin's own window (the row of small pictures along its top: pedals, amp, cabinet,
    equaliser, effects after the amp). No parameter chooses the page, but the plugin's state says which one is showing
    (`selectedSection` at the top of its settings; preset files don't have it), so a host can ask for a page the way
    it loads a preset: read the state, change that one field, hand the state back. Nothing of the plugin's files is
    touched and nothing is pressed in its view.
*/
enum class Page { pedals, amp };

/** That page's number in this plugin (by the plugin's name), or -1 if Live Room doesn't know its pages. */
int pageNumber (const String& pluginName, Page);

/** Whether the plugin's window, once made, follows a page handed to it in its state all the way. Tone King's and
    Darkglass's do. Nolly's shows the page asked for but leaves the mark under its row of pictures where it was, so
    its window has to be made after the page is set (looked at: Tests/plugin_page.py --observe, --nolly). */
bool openWindowFollowsPage (const String& pluginName);

/** Whether this plugin is marked as one whose page is never turned because being handed settings, the page among
    them, interrupts its sound. Engine::showPluginPage leaves such a plugin alone (it opens on whatever page it
    shows). A property in the table of known pages in Presets.cpp, the one place to mark a plugin. No plugin is
    marked today: Darkglass Ultimate does go silent for 62 to 83 ms at each page turn (up to 433 ms with its window
    in view; Tests/plugin_page.py --sound), which the owner accepted on 2026-12-11, to revisit if it bothers the
    band. */
bool pageTurnInterruptsSound (const String& pluginName);

/** The number of the page the plugin's state says is showing, or -1 if the state can't be read. */
int pageOf (AudioProcessor&);

/** Hands the plugin its state again with that page in it. False, changing nothing, if the state isn't as expected. */
bool showPage (AudioProcessor&, int number);

/** Hands a plugin a whole saved state (a band opened, a scene recalled, an edited set put back): setStateInformation,
    and for the plugins above their own mark that the preset was changed ends as the state has it. They set that
    mark themselves when the settings handed differ from the ones they have, so a preset saved unedited came back
    with a star before its name in the plugin's preset box; if so they are handed their own state once more with
    the mark put right. Any other plugin's state is handed over once, as setStateInformation alone would. */
void handState (AudioProcessor&, const MemoryBlock& state);

/** An edited set put back (Engine::putEditedBack): `handState`, except for Neural Amp Modeler, built in, whose Input
    and Output level are the player's and not part of the sound a preset replaced: they stay as they are now
    (`amp::putBack`), and every other setting comes back as it was kept. */
void putBack (AudioProcessor&, const MemoryBlock& state);

/** A test aid (the test driver's `do engine mark`): hands the plugin its own state back with its mark that the preset
    was changed set so, and nothing else different. For finding out what each plugin does with the mark it is
    handed (Tests/plugin_page.py --star). */
bool handChangedMark (AudioProcessor&, bool changed);

/** Whether two states of a plugin are the same but for the page showing and the plugin's own mark that its preset
    was changed, which Archetype Nolly sets by itself whenever it is handed settings (or the same altogether).
    False if they differ in anything else, or can't be read as these plugins' states. orWhichPreset: which preset
    the settings say they came from is left out as well (a plugin newly made names its Default by itself a moment
    after it arrives: Engine::keepEdited's question, "is it still as it arrived"). */
bool sameButPage (const MemoryBlock&, const MemoryBlock&, bool orWhichPreset = false);
}
