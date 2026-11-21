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
struct Status { int index = -1; bool edited = false; };
Status statusOf (AudioProcessor&, const Array<Preset>&);

/** Loads one into the plugin. Returns false, changing nothing, if the file or the plugin's state isn't as expected. */
bool load (AudioProcessor&, const Preset&);
}
