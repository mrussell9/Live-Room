#pragma once

#include <JuceHeader.h>

/** A name's possessive in the app's words: "Everlong's", "Mason's", and an apostrophe alone after a final s ("James'",
    "The Doors'"). One rule for the Mac and the phone (Assets/remote.html, `possessive`). */
inline juce::String possessiveOf (const juce::String& name)
{
    return name + (name.endsWithIgnoreCase ("s") ? "'" : "'s");
}
