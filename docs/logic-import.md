# Import Logic project

The owner, 2026-12-26: "I have a .zip folder that was created with logic. I want to be able to import it to Live Room."

## The format (undocumented by Apple; read from one Logic Pro 11.0.1 project and its ten older saves)

`tools/logic/logic_decode.py` is the reference reader. A `.logicx` is a folder (often zipped); zips made elsewhere may hold `__MACOSX/` entries.

- `Resources/ProjectInformation.plist`: `VariantNames`. `Alternatives/<NNN>/MetaData.plist`: `SampleRate`, `BeatsPerMinute`, `SongSignatureNumerator`, `NumberOfTracks`, `AudioFiles` (those the song uses). `Media/Audio Files/`: the recordings. `Project File Backups/` and `Undo Data.nosync/` are never read. Plists can be XML or binary.
- `Alternatives/<NNN>/ProjectData`: magic `23 47 c0 ab`, 24 bytes of header, then chunks: tag (4 bytes, reversed), 24 bytes of header (class u16 at 2, object id u32 at 6, sub id u32 at 10), payload size u64, payload. Little-endian.
- `AuFl`: a file; its name at 8 (u16 length, UTF-16). `AuRg` (object id = its file, sub id = the region): start in the file u64 at 6, length u32 at 22, both in samples; name at 66.
- `Envi`: a mixer channel; name at 158 (u16 length, bytes).
- `MSeq`, followed by its `Trak`s and `EvSq`. The arrangement is class 0x17, object 4. Name at 16; its length in ticks after the (evenly padded) name, see the reader. `Trak` (57 bytes): kind at 0, flags at 3 (0x08: a take that is not heard), channel id u32 at 8.
- `EvSq`: 16-byte rows. A region is 5 rows: byte 0 is 0x24 (audio) or 0x20 (a sequence: a take folder, or notes); tick u32 at 4 with its fraction u16/65536 at 2; track number (from 1) u16 at 20; sequence id u32 at 32 (0xffffffff for audio); region sub id u32 at 40; file id u32 at 44. 0xf1 ends the list.
- 960 ticks a beat. 0x8700 is the time of the project's start, one 4/4 bar before bar 1 (0x9600). In a take folder, positions count from 0x8700 too and are added to the folder's own; what is past the folder's length is not heard.
- Tempo: class 3's `EvSq`, rows starting 0x60: tick u32 at 4, then the next row's u32 at 0 is bpm x 10000.

**Checked against:** each recording carries the time it was recorded at (`bext`); regions never moved since match it exactly (0, 54.5 and 130.125 s). The files the regions use are exactly `AudioFiles`, in all 11 saves. Some recordings have an odd `data` size with no pad byte after it.

**Not known, so said to the person rather than guessed:** fades, clip gain, muted regions, loops, automation, notes, volume and pan, plugins.

## As built (2026-12-26, branch `logic-import`)

**Asked for.** File > Import..., Type: Logic project (one window for every type since 2026-12-26), or a `.zip` or `.logicx` dropped on the Studio. The chooser takes folders too: a `.logicx` is one file to a Mac that has Logic and an ordinary folder to one that has not. An ordinary folder with one `.logicx` in it is taken for that project. Nothing is asked first: it is always a new song, named after the project ("Demo 2" when there is a "Demo"), and the open song is not changed.

**Who does what.**
- *The helper reads everything* (`liveroom-media`, `"what": "logic"`): the zip, the plists, ProjectData and the recordings. So the app never opens a stranger's file at all, a file that crashes a reader ends only the helper, and progress, Cancel and the hold during a take are Import audio's own. `Source/Media/Archive` (the zip or the folder), `LogicProject` (ProjectData, bytes in and a list out), `LogicImport` (which recordings, where each clip goes).
- *The app makes the song* (`MediaJobs::startLogic`, `Studio::Impl::layLogic`): in the job's folder, `<data>/Importing/<n>/`, as a `Project` of its own; when it is whole and saved, its folder is moved into `Projects/` by one rename and opened. Whatever fails or is cancelled leaves nothing, and a folder left by a quit or a crash goes at the next start. While a take or an export runs the finished song waits.
- *No undo step.* A whole new song is not an edit of one: to be rid of it, delete the song.

**The recordings.** Each one the arrangement plays is unpacked on its own to a file named by us, read by the same readers as Import audio, written to `media/` as a 32-bit float WAV at the new song's rate (the audio device's, as for any new song), and the unpacked file removed. The same rate in and out is a copy, sample for sample. Another rate goes through the converter Import audio uses. One road for all of them, instead of copying some files as they are: the app then only ever opens files the helper wrote, and an odd `data` size without its pad byte needs no care of its own. The cost is a third more disk than 24-bit files take. More than two channels: the first two, and it says so. No length limit but the disk.

**Where clips go.** Tick to seconds through the tempo changes, then to samples; a region keeps its own length to the sample. The song starts at bar 1, or as many whole bars earlier as something is heard (in 4/4, one bar is Logic's own project start, 0x8700). A take folder is cut at both its ends, not only its end. Clips are laid in order of time, so where two overlap the later one is heard.

**What it says.** The footer in a line, and a sheet with what came in, what did not (volume, pan, plugins, fades, automation, the notes tracks by name), and each region or recording that is missing, damaged or could not be read, by name; more than six are all in `Logic import.txt` in the song's folder. The project's own list of recordings (`AudioFiles`) is held against what was found: one that no region plays is named, so a region this reader does not see is not passed over in silence. Several alternatives: the one saved last, and it says which. A project it cannot follow to its end is refused whole, with the advice to export the tracks from Logic.

**The file is a stranger's.** Every read of ProjectData and of the zip's directory is checked against the end of what it is in; the directory is at most 64 MB and 200,000 files, ProjectData 512 MB, regions 20,000, tracks 2,000; an entry never unpacks to more than it says, and its length and CRC are checked. Names in the archive are only compared, never used to write; links are not followed; `__MACOSX`, `Project File Backups` and `Undo Data` are not read. The zip is read by code of ours because `juce::ZipFile` can take the whole zip into memory when the directory's place is wrong, knows no zip over 4 GB and checks no CRC.

**Tests.** `Tests/import_logic.py` (made-up projects, `Tests/logic_project.py`).
