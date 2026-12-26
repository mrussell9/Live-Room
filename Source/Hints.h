#pragma once

#include <JuceHeader.h>

/*  ONE-TIME LINES AND THE SETUP GUIDE'S FLAG (docs/first-run-plan.md section 1, B3): hints.xml in the data folder, what has
    been shown on this computer, not the band's session (emptying or replacing a band never brings the guide back).
    Attributes of its one element: a one-time line's name = true once shown ("mainMixPan"), and firstRun, the setup
    guide's (Design/11-first-run.md): absent (never decided), "started" (opened on a first launch and not yet finished or
    skipped: it opens again at the next launch), "finished", "skipped", "notNeeded" (the band had players when this build
    first ran). Message thread only. */
namespace ui::hints
{
inline File fileIn (const File& dataFolder)   { return dataFolder.getChildFile ("hints.xml"); }

String get (const File& dataFolder, const String& name);
void set (const File& dataFolder, const String& name, const String& value);   // (an empty value takes the attribute away)
bool seen (const File& dataFolder, const String& name);
void markSeen (const File& dataFolder, const String& name);

/** The setup guide at launch, once the band is loaded (plan section 1): whether it opens now. Writes "notNeeded" for a band
    that has players and no flag; writes nothing for a band that could not be read. */
bool guideAtLaunch (const File& dataFolder, bool bandIsEmpty, bool bandUnreadable);
}
