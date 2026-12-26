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
