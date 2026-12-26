#pragma once

#include "Media.h"

/*  What a Logic project comes in: a .zip, or the .logicx folder itself. Both are a list of files that can be read as
    streams. Everything in either is a stranger's: names are only ever compared, never used to write anywhere.

    The .zip is read here and not by juce::ZipFile, which takes everything from the central directory's stated place to
    the end of the file into memory (a wrong number there is the whole zip), knows no zip over 4 GB, and does not check
    what it unpacked. Here the directory's size is bounded, zip64 is read, and each file's length and CRC are checked.
*/
namespace media
{
struct Archive
{
    struct Entry
    {
        String path;               // with "/" between the parts, as the archive has it
        int64 bytes = 0;           // unpacked
        juce::Time modified;
        File onDisk;               // the .logicx folder's own files: read where they are
        // a zip's:
        int64 packedBytes = 0, header = 0;
        juce::uint32 crc = 0;
        int method = 0;
        bool locked = false;
    };

    virtual ~Archive() = default;

    /** Gives the file's bytes in pieces, all of them, or throws Fail "damaged" (shorter, longer or other than its own
        record of it says) or "locked" (a password). `piece` may throw. */
    virtual void read (const Entry&, const std::function<void (const void*, int)>& piece) const = 0;

    std::vector<Entry> entries;    // files only: no folders, no links
};

/** Fail "badZip" when it is no zip, or is cut short. */
std::unique_ptr<Archive> openZip (const File&);
/** Every file under `folder`, links left out. Paths start with the folder's own name. `beside`: a second folder, next to it. */
std::unique_ptr<Archive> openFolder (const File& folder, const File& beside = {});

/** A whole small file (a plist, ProjectData). Fail "damaged" also when it says it is larger than `most`. */
juce::MemoryBlock readWhole (const Archive&, const Archive::Entry&, int64 most);
}
