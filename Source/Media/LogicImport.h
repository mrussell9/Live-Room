#pragma once

#include "Media.h"

/*  IMPORT LOGIC PROJECT... (docs/logic-import.md): a .zip of a Logic Pro project, or the .logicx itself, read into a list
    of tracks and clips, with every recording the song uses written as a WAV at the song's rate.

    The recordings are read one at a time, one unpacked to a file of its own under a name made here and removed again
    before the next; only what the arrangement plays is unpacked. Nothing from the archive names a file or a folder.

    What goes wrong as a whole is a Fail, beside Media.h's own: "badZip" (no zip, or cut short), "locked" (a password),
    "notLogic" (no Logic project in it), "manyProjects" (`names`), "projectUnreadable" (its file cannot be followed),
    "nothingToImport" (no recordings in the arrangement; `notes`), "noRecordings" (none of them is there; `file`).
    What goes wrong with one region is in the list that comes back.
*/
namespace media
{
struct LogicJob
{
    File source, media;        // media: an empty folder the recordings are written to
    String name;               // the song's, if the project has none
    double rate = 48000.0;     // the song's
    int64 headroomBytes = 0;
};

/*  { "name", "bpm", "beatsPerBar", "tempoChanges": bool, "meterOdd": "7/8" or "",
      "tracks": [ { "name", "clips": [ { "name", "file", "start", "length", "offset" } ] } ],     samples at the song's rate
      "notes": [ track names ],
      "alternatives": n, "alternative": its name,             how many versions the project has, and which this is
      "problems": [ { "what", "name", "track", "file" } ] }

    problems' "what": "missing" (the recording is not there), "damaged" (it cannot be read), "outside" (the region lies
    beyond the end of its recording, or absurdly late), "region", "folder", "nested", "tempo" (LogicProject.h), "unused" (a
    recording the project says it uses, in no region that was found), "surround" (more than two channels: the first two came).
*/
var importLogic (const LogicJob&, const std::function<void (double)>& progress);
}
