#pragma once

#include "Media.h"

/*  Reading Logic Pro's ProjectData: which recordings are heard where (docs/logic-import.md says how the file is laid
    out and how that was found out; tools/logic/logic_decode.py is the reference). Bytes in, a list out: no file is
    opened here and nothing is guessed. Every read is checked against the end of the block it is in.
*/
namespace media
{
struct LogicSong
{
    static constexpr double ticksPerBeat = 960.0;
    static constexpr double bar1 = 0x9600;           // (0x8700, the time positions in a take folder count from, is a 4/4 bar before it)
    static constexpr double folderOrigin = 0x8700;

    /** A stretch of a recording that is heard. */
    struct Region
    {
        int track = 0;                    // into `tracks`
        String name, file;                // file: a name, as the project has it
        double tick = 0.0;                // where the whole region starts
        double from = 0.0, to = 0.0;      // heard only between these (a take folder's two ends); to = 0: to its own end
        int64 start = 0, length = 0;      // in the recording, in its own samples
    };

    /** Something that is in the project and could not be read: `what` is "region", "folder"
        (a take folder), "nested" (a region in a take folder that is no recording) or "tempo" (a tempo change). */
    struct Unread { String what, name, track; };

    StringArray tracks;                   // the arrangement's, in order
    std::vector<Region> regions;          // in order of time on each track
    StringArray notesTracks;              // tracks that hold notes regions (each once)
    std::vector<Unread> unread;
    StringArray unheardFiles;             // recordings only takes that are not heard use
    std::vector<std::pair<double, double>> tempos;   // tick, bpm: in order of time; may be empty

    /** Seconds from tick 0 to `tick`, through the tempo changes. */
    double secondsAt (double tick) const;
};

/** Throws Fail "projectUnreadable" when it is not a ProjectData this can follow to its end. */
LogicSong readLogicProject (const void* data, size_t size);
}
