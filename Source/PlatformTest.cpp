#include "Platform.h"

/*  `--test-platform <file> <report.json>` (Main.cpp; Tests/platform_seam.py): what each function of Platform.h's
    part (2) answers on this computer, written down for the test to judge against answers it has by another road
    (Python's own SHA-256, the system's own name for the model, where the build put the pictures). The same on every
    system Live Room is built for: it is the first thing a new one has to pass. No window, no band, no audio device.
*/
namespace platform
{
juce::String runTests (const juce::File& bytes, const juce::File& report)
{
    juce::MemoryBlock block;

    if (! bytes.loadFileAsData (block))
        return "the file could not be read";

    auto* root = new juce::DynamicObject();
    const juce::var keep (root);

    // SHA-256: the file's bytes, the standard's own three examples, and a million of the letter a
    const juce::String abc ("abc"), longer ("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    const std::vector<char> million (1000000, 'a');

    root->setProperty ("sha256File", sha256Hex (block.getData(), block.getSize()));
    root->setProperty ("sha256Empty", sha256Hex (nullptr, 0));
    root->setProperty ("sha256Abc", sha256Hex (abc.toRawUTF8(), abc.getNumBytesAsUTF8()));
    root->setProperty ("sha256Longer", sha256Hex (longer.toRawUTF8(), longer.getNumBytesAsUTF8()));
    root->setProperty ("sha256Million", sha256Hex (million.data(), million.size()));

    root->setProperty ("model", computerModel());

    // the memory figure: before and after holding 64 MB that has been written to, which it has to show
    const auto before = memoryFootprint();
    {
        juce::MemoryBlock held ((size_t) 64 << 20, false);
        auto* at = static_cast<char*> (held.getData());

        for (size_t i = 0; i < held.getSize(); i += 1024)
            at[i] = (char) (i >> 10);

        root->setProperty ("footprintHolding", memoryFootprint());
        root->setProperty ("held", at[held.getSize() - 1024] != 0 ? (juce::int64) held.getSize() : (juce::int64) 0);
    }
    root->setProperty ("footprint", before);

    const auto resources = resourcesFolder();
    root->setProperty ("resources", resources.getFullPathName());
    root->setProperty ("program", juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName());

    juce::StringArray sets;

    for (const auto& folder : resources.findChildFiles (juce::File::findDirectories, false))
        sets.add (folder.getFileName());

    sets.sort (false);
    root->setProperty ("sets", sets.joinIntoString (" "));

    // the measuring priority: made and ended, one inside another, and then a second time (that it ends cleanly;
    // whether the system then runs the thread on its fast cores is not something a program can ask)
   #if JUCE_WINDOWS
    // (Windows will say how it runs a thread, so there the same making and ending is also read back at each step:
    //  before, in one, in one inside it, with the inner one gone, after both, in a second, after it)
    {
        juce::StringArray standing;
        standing.add (threadStanding());
        {
            const MeasuringPriority outer;
            standing.add (threadStanding());
            {
                const MeasuringPriority inner;
                standing.add (threadStanding());
            }
            standing.add (threadStanding());
        }
        standing.add (threadStanding());
        {
            const MeasuringPriority again;
            standing.add (threadStanding());
        }
        standing.add (threadStanding());
        root->setProperty ("priorityStanding", standing.joinIntoString ("|"));
    }
   #else
    {
        const MeasuringPriority outer;
        const MeasuringPriority inner;
    }
    {
        const MeasuringPriority again;
    }
   #endif
    root->setProperty ("priority", "made and ended");

   #if JUCE_WINDOWS
    // the address the phone panel shows, and every address it was chosen from (Tests/remote_quiet_phone.py)
    root->setProperty ("phoneAddresses", phoneAddresses().joinIntoString (" "));
    root->setProperty ("everyAddress", describeAddresses());

    // the Mac's words, written the Windows way (step W7; Tests/platform_seam.py holds the answers)
    juce::StringArray words;

    for (auto* said : { "Cmd Z: undo", "Show song files in Finder", "The pedal \"X\" is not on this Mac.", "Undo it at the Mac.",
                        "Option-click: every strip's", "Opt-click clear all", "Return accepts, Escape cancels", "Shift Cmd N",
                        "S \xc2\xb7 \xe2\x8c\x98 Click only this", "\xe2\x87\xa7 Drag fine \xc2\xb7 \xe2\x8c\xa5 Click remove",
                        "MacBook Air Speakers", "Commands returns Options", "The Mac's own speakers" })
        words.add (windowsWords (juce::String::fromUTF8 (said)));

    root->setProperty ("windowsWords", words.joinIntoString ("|"));
   #endif

    return report.replaceWithText (juce::JSON::toString (keep)) ? juce::String() : juce::String ("the report could not be written");
}
} // namespace platform
