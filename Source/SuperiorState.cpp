#include "SuperiorState.h"
#if JUCE_WINDOWS
 #include <winsqlite/winsqlite3.h>   // (Windows' own SQLite, in Windows 10 and later and in its SDK: CMakeLists.txt links winsqlite3)
#else
#include <sqlite3.h>
#endif

namespace superior
{
namespace
{
constexpr uint32 xmlMagic = 0x21324356;   // "VC2!"

std::unique_ptr<XmlElement> xmlFromBlock (const void* data, size_t size)
{
    if (size <= 8 || ByteOrder::littleEndianInt (data) != xmlMagic)
        return {};

    const auto length = (size_t) ByteOrder::littleEndianInt (addBytesToPointer (data, 4));
    return length > 0 && length <= size - 8 ? parseXML (String::fromUTF8 (static_cast<const char*> (data) + 8, (int) length)) : nullptr;
}

MemoryBlock blockFromXml (const XmlElement& xml)
{
    const auto text = xml.toString (XmlElement::TextFormat().singleLine());
    const auto bytes = text.getNumBytesAsUTF8();
    MemoryBlock block;
    block.setSize (9 + bytes, true);
    auto* out = static_cast<char*> (block.getData());
    const auto magic = ByteOrder::swapIfBigEndian (xmlMagic), length = ByteOrder::swapIfBigEndian ((uint32) bytes);
    std::memcpy (out, &magic, 4);
    std::memcpy (out + 4, &length, 4);
    text.copyToUTF8 (out + 8, bytes + 1);
    return block;
}

/*  The plugin's own state sits inside the host's XML wrapper as a VST2-style bank: a short header, a
    "CcnK" block whose size is written near the start, then the chunk's own length and the chunk (the
    settings text), then a little data the plugin's framework appends.
*/
struct Opened
{
    std::unique_ptr<XmlElement> wrapper;
    XmlElement* component = nullptr;
    MemoryBlock inner;
    size_t textStart = 0, textLength = 0;

    explicit Opened (AudioProcessor& processor)
    {
        MemoryBlock state;
        processor.getStateInformation (state);
        open (state);
    }

    explicit Opened (const MemoryBlock& state)   { open (state); }

    void open (const MemoryBlock& state)
    {
        wrapper = xmlFromBlock (state.getData(), state.getSize());
        component = wrapper != nullptr ? wrapper->getChildByName ("IComponent") : nullptr;

        if (component == nullptr || ! inner.fromBase64Encoding (component->getAllSubText().trim()))
            return;

        const auto* bytes = static_cast<const char*> (inner.getData());
        const auto size = inner.getSize();
        static const char marker[] = "PlugVersion";

        if (size < 64 || std::memcmp (bytes, "VstW", 4) != 0 || std::memcmp (bytes + 16, "CcnK", 4) != 0)
            return;

        for (size_t i = 24; i + sizeof (marker) < jmin (size, (size_t) 4096); ++i)
            if (std::memcmp (bytes + i, marker, sizeof (marker) - 1) == 0)
            {
                const auto length = (size_t) ByteOrder::bigEndianInt (bytes + i - 4);

                if (length > 0 && i + length <= size)
                {
                    textStart = i;
                    textLength = length;
                }

                break;
            }
    }

    bool valid() const   { return textLength > 0; }
};

std::atomic<int> stateReads { 0 }, stateWrites { 0 };

String textOf (const Opened& state)
{
    return state.valid() ? String::fromUTF8 (static_cast<const char*> (state.inner.getData()) + state.textStart, (int) state.textLength)
                         : String();
}

/*  The whole state again, with other settings text in it. */
MemoryBlock blockWithText (Opened& state, const String& text)
{
    const auto* old = static_cast<const char*> (state.inner.getData());
    const auto newLength = text.getNumBytesAsUTF8();
    const auto oldBlock = (size_t) ByteOrder::bigEndianInt (old + 20);

    MemoryBlock next;
    next.append (old, state.textStart);
    next.append (text.toRawUTF8(), newLength);
    next.append (old + state.textStart + state.textLength, state.inner.getSize() - state.textStart - state.textLength);

    // the two sizes written ahead of the text both grow or shrink with it
    auto* out = static_cast<char*> (next.getData());
    const auto blockSize = ByteOrder::swapIfLittleEndian ((uint32) (oldBlock + newLength - state.textLength));
    const auto chunkSize = ByteOrder::swapIfLittleEndian ((uint32) newLength);
    std::memcpy (out + 20, &blockSize, 4);
    std::memcpy (out + state.textStart - 4, &chunkSize, 4);

    state.component->deleteAllTextElements();
    state.component->addTextElement (next.toBase64Encoding());
    return blockFromXml (*state.wrapper);
}
}

String read (AudioProcessor& processor)
{
    ++stateReads;
    return textOf (Opened (processor));
}

bool write (AudioProcessor& processor, const String& text)
{
    Opened state (processor);

    if (! state.valid() || text.isEmpty())
        return false;

    ++stateWrites;
    const auto block = blockWithText (state, text);
    processor.setStateInformation (block.getData(), (int) block.getSize());
    return true;
}

String textIn (const MemoryBlock& savedState)
{
    return textOf (Opened (savedState));
}

MemoryBlock withText (const MemoryBlock& savedState, const String& text)
{
    Opened state (savedState);
    return state.valid() && text.isNotEmpty() ? blockWithText (state, text) : MemoryBlock();
}

int timesRead()      { return stateReads.load(); }
int timesWritten()   { return stateWrites.load(); }

//==============================================================================
namespace
{
/*  The settings text is lines of words, with blocks in braces. These find one instrument box in it. */
struct Box { int first = -1, last = -1, number = -1; };

Array<Box> boxesIn (const StringArray& lines)
{
    Array<Box> boxes;

    for (int i = 0; i < lines.size(); ++i)
    {
        if (! lines[i].startsWith ("instbox "))
            continue;

        Box box;
        box.first = i;
        box.number = lines[i].fromFirstOccurrenceOf ("instbox ", false, false).getIntValue();
        auto depth = 0;

        for (int j = i; j < lines.size(); ++j)
        {
            for (const auto c : lines[j])
                depth += c == '{' ? 1 : c == '}' ? -1 : 0;

            if (depth <= 0)
            {
                box.last = j;
                break;
            }
        }

        if (box.last < 0)
            break;

        boxes.add (box);
        i = box.last;
    }

    return boxes;
}

String quoted (const String& line, int which)
{
    auto rest = line;

    for (int i = 0; i <= which; ++i)
    {
        const auto open = rest.indexOfChar ('"');

        if (open < 0)
            return {};

        const auto close = rest.indexOfChar (open + 1, '"');

        if (close < 0)
            return {};

        if (i == which)
            return rest.substring (open + 1, close);

        rest = rest.substring (close + 1);
    }

    return {};
}

String valueOf (const StringArray& lines, const String& key)
{
    for (const auto& line : lines)
        if (line.startsWith (key + " "))
            return line.substring (key.length() + 1).trim();

    return {};
}

void setValue (StringArray& lines, const String& key, const String& value)
{
    for (auto& line : lines)
        if (line.startsWith (key + " "))
        {
            line = key + " " + value;
            return;
        }
}

String labelFor (const String& position, const String& kind)
{
    if (kind == "Ride")                       return "Ride";
    if (position.startsWithIgnoreCase ("Kick"))  return "Kick";
    if (position == "Snare")                  return "Snare";
    if (position == "Hats")                   return "Hi-hat";

    const auto number = position.getTrailingIntValue();
    const auto stem = position.dropLastCharacters (number > 0 ? String (number).length() : 0);

    if (stem == "Tom")        return number <= 3 ? "Rack tom " + String (number) : "Floor tom " + String (number - 3);
    if (stem == "Racktom")    return "Rack tom" + (number > 0 ? " " + String (number) : String());
    if (stem == "Floortom")   return "Floor tom" + (number > 0 ? " " + String (number) : String());

    return number > 0 ? stem + " " + String (number) : position;
}

//==============================================================================
/*  The plugin's catalogue of every drum in every installed library (a SQLite file it keeps). */
struct Catalogue
{
    Catalogue()
    {
        const auto file = File::getSpecialLocation (File::userHomeDirectory)
                              .getChildFile ("Library/Application Support/Toontrack/Superior3/SoundDB");

        // The plugin keeps its own copy locked while it runs, so this reads a copy made for the purpose.
        const auto copy = File::getSpecialLocation (File::tempDirectory).getChildFile ("LiveRoom-SoundDB");

        if (file.existsAsFile() && file.copyFileTo (copy))
            // "immutable" tells SQLite the copy will not change, so it needs none of the side files the original has
            if (sqlite3_open_v2 (("file:" + URL::addEscapeChars (copy.getFullPathName(), false) + "?immutable=1").toRawUTF8(),
                                 &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr) != SQLITE_OK)
            {
                sqlite3_close (db);
                db = nullptr;
            }
            // The catalogue's search index is set up in a way this system's SQLite refuses by default; these let it
        // read the ordinary tables regardless (nothing is ever written).
        if (db != nullptr)
        {
            sqlite3_db_config (db, SQLITE_DBCONFIG_DEFENSIVE, 0, nullptr);
            sqlite3_db_config (db, SQLITE_DBCONFIG_WRITABLE_SCHEMA, 1, nullptr);
        }
    }

    ~Catalogue()   { if (db != nullptr) sqlite3_close (db); }

    using Row = StringArray;

    Array<Row> ask (const char* sql, const StringArray& values) const
    {
        Array<Row> rows;
        sqlite3_stmt* statement = nullptr;

        if (db == nullptr || sqlite3_prepare_v2 (db, sql, -1, &statement, nullptr) != SQLITE_OK)
        {
            std::cerr << "Superior Drummer catalogue: " << (db != nullptr ? sqlite3_errmsg (db) : "could not be opened") << std::endl;
            return rows;
        }

        for (int i = 0; i < values.size(); ++i)
            sqlite3_bind_text (statement, i + 1, values[i].toRawUTF8(), -1, SQLITE_TRANSIENT);

        while (sqlite3_step (statement) == SQLITE_ROW)
        {
            Row row;

            for (int c = 0; c < sqlite3_column_count (statement); ++c)
                row.add (String::fromUTF8 (reinterpret_cast<const char*> (sqlite3_column_text (statement, c))));

            rows.add (row);
        }

        sqlite3_finalize (statement);
        return rows;
    }

    sqlite3* db = nullptr;
};

Catalogue& catalogue()
{
    static Catalogue c;
    return c;
}

/*  What the settings call a stick or beater, against what the catalogue calls it. */
String catalogueTool (const String& tool)
{
    if (tool == "Drumsticks")   return "Sticks";
    if (tool == "Felt")         return "Pedal (Felt)";
    if (tool == "Wood")         return "Pedal (Wood)";
    if (tool == "Plastic")      return "Pedal (Plastic)";
    return tool;   // Rods, Brushes, Felt Mallets, Hands are the same in both
}

String libraryName (const String& id)
{
    static std::map<String, String> known;

    if (const auto found = known.find (id); found != known.end())
        return found->second;

    const auto rows = catalogue().ask ("select FormattedName from LIBRARY where LibID = ?1", { id });
    auto name = rows.isEmpty() ? id : rows.getReference (0)[0];
    name = name.replace ("Superior Drummer 3 - ", "").replace (" - ", " ");
    return known[id] = name;
}
}

//==============================================================================
Kit describe (const String& text)
{
    Kit kit;
    const auto lines = StringArray::fromLines (text);
    const auto boxes = boxesIn (lines);

    if (boxes.isEmpty())
        return kit;

    kit.valid = true;
    kit.preset = quoted (valueOf (lines, "DrumsMixerPresetName"), 0);
    kit.altered = valueOf (lines, "PresetAltered").getIntValue() != 0;
    kit.library = quoted (valueOf (lines, "soundlib"), 0);

    static std::map<String, std::pair<String, String>> names;   // library|position|drum|tool -> name, maker
    auto cymbals = 0;

    for (const auto& box : boxes)
    {
        Piece piece;
        piece.box = box.number;
        auto level = 1.0f;
        auto levelFound = false;

        for (int i = box.first; i <= box.last; ++i)
        {
            const auto& line = lines[i];

            if (line.startsWith ("xpad "))                  piece.library = line.fromFirstOccurrenceOf ("xpad ", false, false).fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
            else if (line.startsWith ("pos "))              piece.position = quoted (line, 0);
            else if (line.startsWith ("InstrumentType "))   piece.kind = line.substring (15).trim();
            else if (line.startsWith ("drum "))
            {
                const auto rest = line.substring (5).trim();
                piece.empty = rest.startsWith ("-");
                piece.drum = piece.empty ? String() : quoted (rest, 0);
                piece.tool = quoted (rest, piece.empty ? 0 : 1);
            }
            else if (! levelFound && line.startsWith ("pvolume "))
            {
                level = line.substring (8).getFloatValue();
                levelFound = true;
            }
        }

        piece.levelDb = Decibels::gainToDecibels (level, -60.0f);
        piece.label = labelFor (piece.position, piece.kind);

        if (piece.kind == "Cymbal")   // two cymbals can share a place name, so they are simply counted
            piece.label = "Cymbal " + String (++cymbals);

        if (! piece.empty)
        {
            const auto key = piece.library + "|" + piece.position + "|" + piece.drum + "|" + piece.tool;

            if (names.find (key) == names.end())
            {
                const auto rows = catalogue().ask (
                    "select e.Name, coalesce (m.Name, ''), coalesce (t.Name, '') from SOUNDENTITY e"
                    " join LIBRARY l on l.ID = e.LibraryID join SDXPOSITIONS p on p.ID = e.SDXPositionID"
                    " join SDXDRUMS d on d.ID = e.SDXDrumID left join MANUFACTURER m on m.ID = e.ManufacturerID"
                    " left join TOOLS t on t.ID = e.ToolID"
                    " where l.LibID = ?1 and p.Name = ?2 and d.Name = ?3", { piece.library, piece.position, piece.drum });

                std::pair<String, String> found;

                for (const auto& row : rows)
                    if (found.first.isEmpty() || row[2] == catalogueTool (piece.tool))
                        found = { row[0], row[1] };

                names[key] = found;
            }

            piece.name = names[key].first;
            piece.maker = names[key].second;

            if (piece.name.isEmpty())
                piece.name = piece.drum;
        }

        kit.pieces.add (piece);
    }

    return kit;
}

String withDrum (const String& text, int boxNumber, const String& drumCode)
{
    auto lines = StringArray::fromLines (text);

    if (drumCode.isEmpty() || drumCode.containsAnyOf ("\"\n\r{}"))
        return text;

    for (const auto& box : boxesIn (lines))
        if (box.number == boxNumber)
            for (int i = box.first; i <= box.last; ++i)
                if (lines[i].startsWith ("drum "))
                {
                    const auto rest = lines[i].substring (5).trim();
                    const auto wasEmpty = rest.startsWith ("-");
                    const auto tool = quoted (rest, wasEmpty ? 0 : 1);
                    const auto tail = rest.fromLastOccurrenceOf ("\"", false, false).trim();
                    lines.set (i, "drum \"" + drumCode + "\"  \"" + tool + "\" " + (tail.isEmpty() ? String ("1") : tail));
                    setValue (lines, "PresetAltered", "1");
                    return lines.joinIntoString ("\n");
                }

    return text;
}

Array<Choice> choicesFor (const Piece& piece)
{
    Array<Choice> choices;
    const auto rows = catalogue().ask (
        "select d.Name, e.Name, coalesce (m.Name, ''), coalesce (t.Name, '') from SOUNDENTITY e"
        " join LIBRARY l on l.ID = e.LibraryID join SDXPOSITIONS p on p.ID = e.SDXPositionID"
        " join SDXDRUMS d on d.ID = e.SDXDrumID left join MANUFACTURER m on m.ID = e.ManufacturerID"
        " left join TOOLS t on t.ID = e.ToolID"
        " where l.LibID = ?1 and p.Name = ?2 order by e.Name", { piece.library, piece.position });

    // the same drum is listed once per stick or beater, and snares once more with the snares off
    const auto wanted = catalogueTool (piece.tool);
    auto anyWithTool = false;

    for (const auto& row : rows)
        anyWithTool = anyWithTool || row[3] == wanted;

    StringArray seen;

    for (const auto& row : rows)
        if ((! anyWithTool || row[3] == wanted) && ! seen.contains (row[0]))
        {
            seen.add (row[0]);
            choices.add ({ row[0], row[1], row[2] });
        }

    return choices;
}

//==============================================================================
static void indexPresets (const File& file, Array<KitPreset>& into, bool compound = false)
{
    // The older preset files don't name their library inside; the folder's "Name" file does.
    String folderLibrary;

    if (compound)
    {
        folderLibrary = StringArray::fromLines (file.getSiblingFile ("Name").loadFileAsString())[0]
                            .fromLastOccurrenceOf ("\"", false, false).trim();

        if (folderLibrary.isEmpty())   // the EZX packs: the folder is named after the library
            folderLibrary = file.getParentDirectory().getFileName();
    }

    MemoryBlock data;

    if (! file.loadFileAsData (data))
        return;

    const auto* text = static_cast<const char*> (data.getData());
    const auto size = data.getSize();
    auto depth = 0;
    String category, heading;
    KitPreset open;
    auto isOpen = false;

    for (size_t lineStart = 0; lineStart < size;)
    {
        auto lineEnd = lineStart;
        auto opens = 0, closes = 0;

        while (lineEnd < size && text[lineEnd] != '\n')
        {
            opens += text[lineEnd] == '{';
            closes += text[lineEnd] == '}';
            ++lineEnd;
        }

        if (depth == 0 && lineEnd > lineStart)
        {
            const auto line = String::fromUTF8 (text + lineStart, (int) jmin (lineEnd - lineStart, (size_t) 300)).trim();

            if (line.startsWith ("submenu "))
            {
                category = quoted (line, 0);
                heading.clear();

                if (category == "MAINMENU")   // presets listed at the top level of the plugin's own menu
                    category.clear();
            }
            else if (line.startsWith ("\"") && line.endsWith (" HEADER {"))
            {
                heading = quoted (line, 0);   // a heading inside the menu, not a preset: the ones after it belong under it
            }
            else if (line.startsWith ("\"") && line.endsWith ("{"))
            {
                open = {};
                open.name = quoted (line, 0);

                if (const auto fuller = quoted (line, 1); fuller.isNotEmpty())   // "Basic" "Studio Basic": a short and a full name
                    open.name = fuller;

                open.file = file;
                open.start = (int64) lineStart;
                const auto head = String::fromUTF8 (text + lineStart, (int) jmin (size - lineStart, (size_t) 400));
                open.library = compound ? folderLibrary : quoted (head.fromFirstOccurrenceOf ("\nEZX ", false, false), 0);
                open.compound = compound;
                open.group = category + "\t" + heading;   // the library's name is put in front later, on the main thread
                isOpen = open.library.isNotEmpty();
            }
        }

        depth += opens - closes;

        if (depth == 0 && isOpen && closes > 0)
        {
            open.end = (int64) lineEnd;
            into.add (open);
            isOpen = false;
        }

        lineStart = lineEnd + 1;
    }
}

/*  Reading every library's preset file takes a few seconds, so it is done once, off the main thread,
    starting when the app does. Until it has finished the list is simply empty.
*/
namespace
{
Array<KitPreset> indexed;
std::atomic<bool> indexStarted { false }, indexReady { false };
}

void startIndexingPresets()
{
    if (indexStarted.exchange (true))
        return;

    Thread::launch ([]
    {
        Array<KitPreset> found;

        // Each installed sound library keeps its kit presets in one text file. Superior Drummer's own libraries
        // and the newer EZdrummer 3 packs write them the way the plugin saves its state; the older packs
        // (Indiependent, the EZdrummer 2 era EZXs) use the older, shorter form.
        for (const auto* root : { "/Library/Application Support/Superior Drummer", "/Library/Application Support/EZDrummer" })
        {
            const File folder (root);

            for (const auto* name : { "s3presetconf", "ezd3presetconf" })
                for (const auto& file : folder.findChildFiles (File::findFiles, true, name))
                    indexPresets (file, found);

            for (const auto& file : folder.findChildFiles (File::findFiles, true, "compoundpresetconf"))
                indexPresets (file, found, true);
        }

        indexed.swapWith (found);
        indexReady = true;
    });
}

void waitForKitPresets()
{
    startIndexingPresets();

    for (int i = 0; i < 3000 && ! indexReady; ++i)   // half a minute at the very most
        Thread::sleep (10);
}

const Array<KitPreset>& kitPresets()
{
    static const Array<KitPreset> none;
    static bool named = false;
    startIndexingPresets();

    if (! indexReady)
        return none;

    if (! named)   // once, on the main thread: put each library's proper name in front, and order them
    {
        named = true;

        for (auto& preset : indexed)
        {
            // product, library, then the menu the preset is filed under, then any heading within that menu
            // first which product the library belongs to, as the plugin's own library menu does
            auto group = String (preset.library.startsWith ("SL-") ? "Superior Drummer" : "EZdrummer") + " - " + libraryName (preset.library);

            for (const auto& part : StringArray::fromTokens (preset.group, "\t", ""))
                if (part.isNotEmpty())
                    group << " - " << part.replace (" - ", ": ");

            preset.group = group;
        }

        std::stable_sort (indexed.begin(), indexed.end(), [] (const KitPreset& a, const KitPreset& b)
        {
            // Superior Drummer's core library, then its other libraries, then the EZX packs
            const auto rank = [] (const KitPreset& p) { return p.library == "SL-SUPERIOR_DRUMMER_3" ? 0 : p.library.startsWith ("SL-") ? 1 : 2; };
            return rank (a) != rank (b) ? rank (a) < rank (b) : a.library.compare (b.library) < 0;
        });
    }

    return indexed;
}

int currentPreset (const Kit& kit)
{
    const auto& list = kitPresets();
    auto byName = -1;

    for (int i = 0; i < list.size(); ++i)
        if (list.getReference (i).name == kit.preset)
        {
            if (list.getReference (i).library == kit.library)
                return i;

            if (byName < 0)
                byName = i;
        }

    return byName;
}

String withPreset (const String& text, const KitPreset& preset)
{
    FileInputStream in (preset.file);

    if (! in.openedOk() || preset.end <= preset.start || ! in.setPosition (preset.start))
        return {};

    MemoryBlock data;
    in.readIntoMemoryBlock (data, (ssize_t) (preset.end - preset.start));
    const auto block = String::fromUTF8 (static_cast<const char*> (data.getData()), (int) data.getSize());

    // A preset is the drums and the mixer in the same words the plugin saves them in, wrapped in a few
    // lines of its own. So the drums and mixer of the current settings are swapped for the preset's,
    // leaving everything else (the song, the e-drum set-up, the window layout) as it was.
    const auto firstBox = block.indexOf ("\ninstbox ");
    const auto lastBrace = block.lastIndexOfChar ('}');
    const auto oldStart = text.indexOf ("\ninstbox ");
    const auto oldEnd = text.indexOf ("\nClearTracksFirst");

    if (firstBox < 0 || lastBrace < firstBox || oldStart < 0 || oldEnd < oldStart)
        return {};

    auto learnt = String ("midilearn {\n}");   // any MIDI-learn the player has set up stays

    if (const auto at = text.indexOf ("\nmidilearn {"); at >= 0 && at < oldEnd)
        learnt = text.substring (at + 1, oldEnd).upToLastOccurrenceOf ("}", false, false).trimEnd();

    auto head = text.substring (0, oldStart + 1);

    if (const auto at = head.indexOf ("soundlib \""); at >= 0)
        head = head.substring (0, at) + "soundlib \"" + preset.library + "\"" + head.substring (head.indexOfChar (at + 10, '"') + 1);

    auto lines = StringArray::fromLines (head + block.substring (firstBox + 1, lastBrace).trimEnd() + "\n" + learnt + "\n}" + text.substring (oldEnd));
    setValue (lines, "DrumsMixerPresetName", "\"" + preset.name + "\"");
    setValue (lines, "PresetAltered", "0");
    return lines.joinIntoString ("\n");
}

//==============================================================================
/*  The older kind of preset (the Indiependent library's) lists which drum goes where, which microphones
    each one is heard through, a few per-drum details and the mixer, and leaves the rest to the library's
    defaults. The plugin fills those defaults in itself when handed just the drums, so loading one is two
    steps: hand it the drums and the mixer, then read back what it built and lay the preset's details over it.
*/
namespace
{
String readBlock (const KitPreset& preset)
{
    FileInputStream in (preset.file);

    if (! in.openedOk() || preset.end <= preset.start || ! in.setPosition (preset.start))
        return {};

    MemoryBlock data;
    in.readIntoMemoryBlock (data, (ssize_t) (preset.end - preset.start));
    return String::fromUTF8 (static_cast<const char*> (data.getData()), (int) data.getSize());
}

/*  The lines inside one named section of a preset ("usage { ... }"), not counting its own braces. */
StringArray sectionOf (const StringArray& lines, const String& name)
{
    StringArray inside;
    auto depth = 0;
    auto found = false;

    for (const auto& raw : lines)
    {
        const auto line = raw.trim();

        if (! found)
        {
            if (depth == 1 && line == name + " {")
                found = true;
        }
        else if (depth == 2 && line == "}")
        {
            break;
        }
        else
        {
            inside.add (line);
        }

        for (const auto c : line)
            depth += c == '{' ? 1 : c == '}' ? -1 : 0;
    }

    return inside;
}

StringArray allQuoted (const String& line)
{
    StringArray words;

    for (int i = 0;; ++i)
    {
        const auto word = quoted (line, i);

        if (word.isEmpty())
            break;

        words.add (word);
    }

    return words;
}

String firstWord (const String& line)   { return line.upToFirstOccurrenceOf (" ", false, false); }

/*  Which notes play which drum: the library's own default map, kept beside its preset file. The plugin does
    not fill this in by itself (without it every drum shows a warning and nothing sounds from an e-kit).
*/
std::map<String, String> defaultNotes (const File& presetFile)
{
    std::map<String, String> notesFor;

    for (const auto* name : { "GM-padconf", "padconf" })
        if (const auto file = presetFile.getSiblingFile (name); notesFor.empty() && file.existsAsFile())
            for (const auto& raw : StringArray::fromLines (file.loadFileAsString()))
            {
                auto words = StringArray::fromTokens (raw.trim(), " \t", "");
                words.removeEmptyStrings();

                if (words.size() > 2 && words[0] == "alias")
                {
                    String notes;

                    for (int w = 2; w < words.size(); ++w)   // 128 and up are controllers, written "CC4"
                        notes << " " << (words[w].getIntValue() >= 128 ? "CC" + String (words[w].getIntValue() - 128) : words[w]);

                    notesFor[words[1]] = notes;
                }
            }

    return notesFor;
}

/*  Gives the default notes to every drum in the text that has none at all (leaving alone any that has some). */
String withDefaultNotes (const String& text, const std::map<String, String>& notesFor)
{
    auto lines = StringArray::fromLines (text);
    auto changed = false;
    const auto boxes = boxesIn (lines);

    for (int b = boxes.size(); --b >= 0;)   // from the last, so earlier line numbers stay right
    {
        const auto& box = boxes.getReference (b);
        StringArray pads;
        auto mapped = false;
        auto closing = -1, depth = 0;
        auto inPads = false;

        for (int i = box.first; i <= box.last; ++i)
        {
            const auto& line = lines[i];

            if (line == "pads {")
            {
                inPads = true;
                depth = 0;
                continue;
            }

            if (! inPads)
                continue;

            if (depth == 0 && line.startsWith ("pad ") && line.endsWith ("{"))   pads.add (line.substring (4).upToFirstOccurrenceOf (" ", false, false));
            else if (depth == 0 && line.startsWith ("alias "))                   mapped = true;
            else if (depth == 0 && line == "}")                                  { closing = i; break; }

            for (const auto c : line)
                depth += c == '{' ? 1 : c == '}' ? -1 : 0;
        }

        if (mapped || closing < 0)
            continue;

        for (int k = pads.size(); --k >= 0;)
            if (const auto notes = notesFor.find (pads[k]); notes != notesFor.end())
            {
                lines.insert (closing, "alias " + pads[k] + notes->second);
                changed = true;
            }
    }

    return changed ? lines.joinIntoString ("\n") : text;
}
}

bool loadPreset (AudioProcessor& processor, const KitPreset& preset)
{
    const auto text = read (processor);

    if (text.isEmpty())
        return false;

    if (! preset.compound)
    {
        const auto changed = withPreset (text, preset);

        if (changed.isEmpty() || ! write (processor, changed))
            return false;

        // The EZdrummer 3 packs' presets say nothing about notes: give those kits their library's default map.
        if (! changed.contains ("\nalias "))
        {
            const auto loaded = read (processor);
            const auto mapped = withDefaultNotes (loaded, defaultNotes (preset.file));

            if (mapped != loaded)
                write (processor, mapped);
        }

        return true;
    }

    const auto block = readBlock (preset);
    const auto lines = StringArray::fromLines (block);
    const auto drums = sectionOf (lines, "drums");
    const auto oldStart = text.indexOf ("\ninstbox ");
    const auto oldEnd = text.indexOf ("\nClearTracksFirst");
    const auto mixerAt = block.indexOf ("\nmixer {");

    if (drums.isEmpty() || oldStart < 0 || oldEnd < oldStart || mixerAt < 0)
        return false;

    // --- step one: the drums, and the mixer as the preset has it
    String sticks ("Drumsticks"), kickTool ("Felt"), boxes;
    auto number = 0;

    for (const auto& line : drums)
    {
        if (line.startsWith ("sticks"))         sticks = quoted (line, 0);
        else if (line.startsWith ("kicktool"))  kickTool = quoted (line, 0);
        else if (line.startsWith ("\""))
        {
            const auto place = quoted (line, 0), drum = quoted (line, 1);

            // a place the preset leaves empty is still listed, or the plugin fills it with a copy of another drum
            if (place.isNotEmpty())
                boxes << "instbox " << number++ << " {\nxpad 0 " << preset.library << " {\npos \"" << place << "\"\ndrum "
                      << (drum.isNotEmpty() ? "\"" + drum + "\"" : String ("-"))
                      << "  \"" << (place.startsWithIgnoreCase ("Kick") ? kickTool : sticks) << "\" " << (drum.isNotEmpty() ? 1 : 0) << "\n}\n}\n";
        }
    }

    auto learnt = String ("midilearn {\n}");

    if (const auto at = text.indexOf ("\nmidilearn {"); at >= 0 && at < oldEnd)
        learnt = text.substring (at + 1, oldEnd).upToLastOccurrenceOf ("}", false, false).trimEnd();

    auto head = text.substring (0, oldStart + 1);

    if (const auto at = head.indexOf ("soundlib \""); at >= 0)
        head = head.substring (0, at) + "soundlib \"" + preset.library + "\"" + head.substring (head.indexOfChar (at + 10, '"') + 1);

    const auto mixer = block.substring (mixerAt + 1, block.lastIndexOfChar ('}')).trimEnd();
    auto first = StringArray::fromLines (head + boxes + mixer + "\nmacros {\n}\n" + learnt + "\n}" + text.substring (oldEnd));
    setValue (first, "DrumsMixerPresetName", "\"" + preset.name + "\"");
    setValue (first, "PresetAltered", "0");

    if (number == 0 || ! write (processor, first.joinIntoString ("\n")))
        return false;

    // --- step two: over what the plugin built, the preset's microphone choices and per-drum details
    std::map<String, String> micsFor, bleedFor;
    std::map<String, StringArray> detailFor;

    for (const auto& line : sectionOf (lines, "usage"))
    {
        auto words = allQuoted (line);

        if (words.size() > 1)
        {
            const auto place = words[0];
            words.remove (0);
            micsFor[place] = "usemic \"" + words.joinIntoString ("\" \"") + "\"";
        }
    }

    {
        String place;

        for (const auto& line : sectionOf (lines, "bleed"))
        {
            if (line.startsWith ("\"") && line.endsWith ("{"))   place = quoted (line, 0);
            else if (line.startsWith ("leakvolume "))            bleedFor[place] = line;
        }

        String pad;

        for (const auto& line : sectionOf (lines, "padsound"))
        {
            if (line.startsWith ("pad ") && line.endsWith ("{"))   pad = line.substring (4).upToFirstOccurrenceOf (" ", false, false);
            else if (line == "}")                                  pad.clear();
            else if (pad.isNotEmpty() && line.isNotEmpty())        detailFor[pad].add (line);
        }
    }

    const auto notesFor = defaultNotes (preset.file);

    const auto built = StringArray::fromLines (read (processor));
    const auto builtBoxes = boxesIn (built);

    if (builtBoxes.isEmpty())
        return true;   // the drums are in; the details just could not be laid over them

    StringArray out, padsHere;
    String place, pad;
    auto padStart = 0, padDepth = 0;
    auto inPads = false;
    int boxIndex = 0;

    for (int i = 0; i < built.size(); ++i)
    {
        const auto& line = built[i];

        while (boxIndex < builtBoxes.size() && i > builtBoxes.getReference (boxIndex).last)
        {
            ++boxIndex;
            place.clear();
        }

        const auto inBox = boxIndex < builtBoxes.size() && i >= builtBoxes.getReference (boxIndex).first;

        if (! inBox)
        {
            out.add (line);
            continue;
        }

        if (line.startsWith ("pos "))
        {
            place = quoted (line, 0);
            out.add (line);
        }
        else if (line == "pads {")
        {
            inPads = true;
            padsHere.clear();
            out.add (line);
        }
        else if (inPads && pad.isEmpty() && line.startsWith ("alias "))
        {
            padsHere.removeString (firstWord (line.substring (6).trim()));   // already mapped: leave it be
            out.add (line);
        }
        else if (inPads && pad.isEmpty() && line == "}")
        {
            for (const auto& name : padsHere)
                if (const auto notes = notesFor.find (name); notes != notesFor.end())
                    out.add ("alias " + name + notes->second);

            inPads = false;
            out.add (line);
        }
        else if (pad.isEmpty() && line.startsWith ("pad ") && line.endsWith ("{"))
        {
            pad = line.substring (4).upToFirstOccurrenceOf (" ", false, false);
            padsHere.add (pad);
            padStart = out.size();
            padDepth = 1;
            out.add (line);
        }
        else if (pad.isNotEmpty() && (padDepth > 1 || (line != "}" && line.containsAnyOf ("{}"))))
        {
            // a block of the pad's own (the hi-hat pedal's curve): pass it through, counting braces
            for (const auto c : line)
                padDepth += c == '{' ? 1 : c == '}' ? -1 : 0;

            out.add (line);
        }
        else if (pad.isNotEmpty() && line == "}")
        {
            // this drum's own lines from the preset replace the matching ones, or are added
            if (const auto bleed = bleedFor.find (place); bleed != bleedFor.end())
            {
                auto done = false;

                for (int k = padStart + 1; k < out.size(); ++k)
                    if (out[k].startsWith ("leakvolume "))
                    {
                        out.set (k, bleed->second);
                        done = true;
                    }

                if (! done)
                    out.insert (jmin (padStart + 2, out.size()), bleed->second);
            }

            if (const auto details = detailFor.find (pad); details != detailFor.end())
                for (const auto& detail : details->second)
                {
                    auto done = false;

                    for (int k = padStart + 1; k < out.size(); ++k)
                        if (firstWord (out[k]) == firstWord (detail))
                        {
                            out.set (k, detail);
                            done = true;
                        }

                    if (! done)
                        out.add (detail);
                }

            pad.clear();
            out.add (line);
        }
        else if (pad.isNotEmpty() && line.startsWith ("usemic ") && micsFor.find (place) != micsFor.end())
        {
            out.add (micsFor[place]);
        }
        else
        {
            out.add (line);
        }
    }

    setValue (out, "DrumsMixerPresetName", "\"" + preset.name + "\"");
    setValue (out, "PresetAltered", "0");
    write (processor, out.joinIntoString ("\n"));
    return true;
}

//==============================================================================
/*  Notes and velocity curves. Inside each instrument box:

        pads {
        pad snareR {
        ...
        veltrafooff            <- only if the curve below is switched off
        curve {
        0 0 0                  <- a point: its number, velocity OUT, velocity IN (each 0..1)
        1 0.6 0.25
        2 1 1
        }
        }
        alias snareR 38 70     <- the notes that play the pad ("CC4" is a controller, not a note)
        }

    All of this was settled by changing it and measuring what the plugin then played.
*/
namespace
{
struct PadAt
{
    String name;
    int first = -1, last = -1;              // the "pad x {" line and its closing brace
    int curveFirst = -1, curveLast = -1;    // "curve {" and its closing brace, if it has one
    int offLine = -1;                       // "veltrafooff"
    int levelLine = -1;                     // "pvolume 0.5": the pad's own level, as a gain (none: 0 dB)
    int polyLine = -1;                      // "maxpoly 8": a new level line goes just before it
};

struct PadsAt
{
    Array<PadAt> pads;
    std::map<String, int> aliasLine;
    int close = -1;                         // the brace that ends "pads {": new alias lines go just before it
};

PadsAt padsIn (const StringArray& lines, const Box& box)
{
    PadsAt found;
    auto inPads = false, inPad = false;
    auto depth = 0;

    for (int i = box.first; i <= box.last; ++i)
    {
        const auto line = lines[i].trim();

        if (! inPads)
        {
            inPads = line == "pads {";
            continue;
        }

        if (depth == 0)
        {
            if (line == "}")
            {
                found.close = i;
                break;
            }

            if (line.startsWith ("alias "))
                found.aliasLine[firstWord (line.substring (6).trim())] = i;

            inPad = line.startsWith ("pad ") && line.endsWith ("{");

            if (inPad)
            {
                PadAt pad;
                pad.name = firstWord (line.substring (4).trim());
                pad.first = i;
                found.pads.add (pad);
            }
        }
        else if (inPad && depth == 1)
        {
            auto& pad = found.pads.getReference (found.pads.size() - 1);

            if (line == "curve {")               pad.curveFirst = i;
            else if (line == "veltrafooff")      pad.offLine = i;
            else if (line.startsWith ("pvolume "))  pad.levelLine = i;
            else if (line.startsWith ("maxpoly "))  pad.polyLine = i;
        }

        const auto before = depth;

        for (const auto c : line)
            depth += c == '{' ? 1 : c == '}' ? -1 : 0;

        if (inPad && depth < before && line == "}")
        {
            auto& pad = found.pads.getReference (found.pads.size() - 1);

            if (depth == 1 && pad.curveFirst >= 0 && pad.curveLast < 0)   pad.curveLast = i;
            else if (depth == 0)                                          pad.last = i;
        }
    }

    // a pad or a curve that never closed means the text isn't as expected: have nothing to do with it
    for (const auto& pad : found.pads)
        if (pad.last < 0 || (pad.curveFirst >= 0 && pad.curveLast < 0))
            return {};

    return found.close >= 0 ? found : PadsAt();
}

StringArray wordsOf (const String& line)
{
    auto words = StringArray::fromTokens (line.trim(), " \t", "\"");
    words.removeEmptyStrings();
    return words;
}

/*  The words after "alias <pad>": notes, and controllers (written "CC4", or as 128 + the controller's number). */
void readAlias (const String& line, Array<int>& notes, StringArray& controllers)
{
    const auto words = wordsOf (line);

    for (int w = 2; w < words.size(); ++w)
    {
        const auto& word = words[w];

        if (word.startsWithIgnoreCase ("CC"))                     controllers.add (word.toUpperCase());
        else if (! word.containsOnly ("0123456789"))              continue;
        else if (word.getIntValue() >= 128)                       controllers.add ("CC" + String (word.getIntValue() - 128));
        else                                                      notes.addIfNotAlreadyThere (word.getIntValue());
    }
}

/*  What each pad is called, from the lists the sound libraries keep ("snareSL  SS_R  Sidestick"). The names
    are the same from one library to the next, so they are all read into one list, once.
*/
String padLabel (const String& pad)
{
    static std::map<String, String> known;
    static bool read = false;

    if (! read)
    {
        read = true;

        for (const auto* root : { "/Library/Application Support/Superior Drummer", "/Library/Application Support/EZDrummer" })
            for (const auto& folder : File (root).findChildFiles (File::findDirectories, false))
            {
                auto inPads = false;

                for (const auto& raw : StringArray::fromLines (folder.getChildFile ("uberconf").loadFileAsString()))
                {
                    const auto line = raw.trim();

                    if (line == "pads {")   inPads = true;
                    else if (line == "}")   inPads = false;
                    else if (inPads)
                        if (const auto words = wordsOf (line); words.size() >= 3 && known.find (words[0]) == known.end())
                            known[words[0]] = words[2].unquoted().trim();
                }
            }
    }

    auto found = known.find (pad);

    if (found == known.end())   // the cymbals are listed once for all of them, as "crash$1RT" for crash1RT, crash2RT...
    {
        const auto digits = pad.indexOfAnyOf ("0123456789");
        const auto tail = digits >= 0 ? pad.substring (digits).trimCharactersAtStart ("0123456789") : String();
        found = digits >= 0 ? known.find (pad.substring (0, digits) + "$1" + tail) : found;
    }

    return found != known.end() && found->second.isNotEmpty() ? found->second : pad;
}

String noteName (int note)   { return String (note) + " (" + MidiMessage::getMidiNoteName (note, true, true, 3) + ")"; }

/*  A number between 0 and 1 as the plugin writes them: up to six decimals, no trailing noughts. */
String fraction (float value)
{
    auto text = String (jlimit (0.0f, 1.0f, value), 6);

    while (text.contains (".") && text.endsWithChar ('0'))
        text = text.dropLastCharacters (1);

    return text.endsWithChar ('.') ? text.dropLastCharacters (1) : text;
}

bool isControlPad (const PadsAt& pads, const PadAt& pad, const StringArray& lines)
{
    Array<int> notes;
    StringArray controllers;

    if (const auto alias = pads.aliasLine.find (pad.name); alias != pads.aliasLine.end())
        readAlias (lines[alias->second], notes, controllers);

    return ! controllers.isEmpty() || pad.name.endsWith ("Ctrl");
}

/*  Takes a pad's curve (and its "switched off" line) out and, if `curve` has lines, puts those in instead.
    Only touches lines at or after the pad's first, so pads are done from the last to the first.
*/
void replaceCurve (StringArray& lines, const PadAt& pad, const StringArray& curve)
{
    for (int k = curve.size(); --k >= 0;)
        lines.insert (pad.last, curve[k]);

    // whichever sits lower in the text goes first, so the other's line number is still right
    if (pad.offLine > pad.curveLast && pad.offLine >= 0)
        lines.remove (pad.offLine);

    if (pad.curveFirst >= 0)
        lines.removeRange (pad.curveFirst, pad.curveLast - pad.curveFirst + 1);

    if (pad.offLine >= 0 && pad.offLine < pad.curveLast)
        lines.remove (pad.offLine);
}

/*  Sets, adds or (given no words) removes one pad's alias line. */
void replaceAlias (StringArray& lines, const PadsAt& pads, const String& pad, const String& notesAndControllers)
{
    const auto line = "alias " + pad + " " + notesAndControllers.trim();
    const auto at = pads.aliasLine.find (pad);

    if (at == pads.aliasLine.end())
    {
        if (notesAndControllers.trim().isNotEmpty())
            lines.insert (pads.close, line);
    }
    else if (notesAndControllers.trim().isEmpty())   lines.remove (at->second);
    else                                             lines.set (at->second, line);
}
}

Array<PieceMap> mapping (const String& text)
{
    Array<PieceMap> pieces;
    const auto lines = StringArray::fromLines (text);

    for (const auto& box : boxesIn (lines))
    {
        PieceMap piece;
        piece.box = box.number;
        const auto pads = padsIn (lines, box);

        for (const auto& at : pads.pads)
        {
            Articulation a;
            a.pad = at.name;
            a.label = padLabel (at.name);
            a.curveOff = at.offLine >= 0;
            a.levelDb = at.levelLine >= 0 ? Decibels::gainToDecibels (lines[at.levelLine].trim().substring (8).getFloatValue(), -60.0f) : 0.0f;

            if (const auto alias = pads.aliasLine.find (at.name); alias != pads.aliasLine.end())
                readAlias (lines[alias->second], a.notes, a.controllers);

            for (int i = at.curveFirst + 1; at.curveFirst >= 0 && i < at.curveLast; ++i)
            {
                const auto words = wordsOf (lines[i]);

                if (words.size() == 2 && words[0] == "linear")   a.smooth = words[1].getIntValue() == 0;
                else if (words.size() == 3)                      a.curve.add ({ words[2].getFloatValue(), words[1].getFloatValue() });
            }

            piece.pads.add (a);
        }

        pieces.add (piece);
    }

    return pieces;
}

bool sameMapping (const String& a, const String& b)
{
    const auto one = mapping (a), other = mapping (b);

    if (one.size() != other.size())
        return false;

    for (int p = 0; p < one.size(); ++p)
    {
        const auto& x = one.getReference (p);
        const auto& y = other.getReference (p);

        if (x.box != y.box || x.pads.size() != y.pads.size())
            return false;

        for (int k = 0; k < x.pads.size(); ++k)
        {
            const auto& m = x.pads.getReference (k);
            const auto& n = y.pads.getReference (k);
            auto mine = m.notes, theirs = n.notes;
            mine.sort();
            theirs.sort();

            if (m.pad != n.pad || mine != theirs || m.controllers != n.controllers
                 || m.curveOff != n.curveOff || m.smooth != n.smooth || m.curve.size() != n.curve.size()
                 || std::abs (m.levelDb - n.levelDb) > 0.05f)
                return false;

            for (int i = 0; i < m.curve.size(); ++i)
                if (m.curve[i].getDistanceFrom (n.curve[i]) > 0.0005f)
                    return false;
        }
    }

    return true;
}

String withNotes (const String& text, int boxNumber, const String& padName, const Array<int>& notes, bool takeFromOthers, String& problem)
{
    problem.clear();
    auto lines = StringArray::fromLines (text);
    const auto boxes = boxesIn (lines);
    Array<int> wanted;

    for (const auto note : notes)
    {
        if (! isPositiveAndBelow (note, 128))
        {
            problem = "A note has to be between 0 and 127.";
            return {};
        }

        wanted.addIfNotAlreadyThere (note);
    }

    // find the pad, and anything else in the kit that already answers one of these notes
    struct Other { int box; String pad; Array<int> keeps; StringArray controllers; };
    Array<Other> others;
    auto found = false;
    String clash;
    const auto kit = describe (text);

    for (const auto& box : boxes)
    {
        const auto pads = padsIn (lines, box);

        for (const auto& at : pads.pads)
        {
            Array<int> has;
            StringArray controllers;

            if (const auto alias = pads.aliasLine.find (at.name); alias != pads.aliasLine.end())
                readAlias (lines[alias->second], has, controllers);

            if (box.number == boxNumber && at.name == padName)
            {
                found = true;

                if (isControlPad (pads, at, lines))
                {
                    problem = padLabel (padName) + " follows a controller, not a note.";
                    return {};
                }

                continue;
            }

            Other other { box.number, at.name, {}, controllers };

            for (const auto note : has)
            {
                if (! wanted.contains (note))
                {
                    other.keeps.add (note);
                }
                else if (clash.isEmpty())
                {
                    String piece;

                    for (const auto& p : kit.pieces)
                        if (p.box == box.number)
                            piece = p.label;

                    clash = "Note " + noteName (note) + " already plays " + piece + (piece.isNotEmpty() ? ": " : "") + padLabel (at.name) + ".";
                }
            }

            if (other.keeps.size() != has.size())
                others.add (other);
        }
    }

    if (! found)
    {
        problem = "That drum is no longer in the kit.";
        return {};
    }

    if (clash.isNotEmpty() && ! takeFromOthers)
    {
        problem = clash;
        return {};
    }

    const auto written = [] (const Array<int>& list, const StringArray& controllers)
    {
        StringArray words (controllers);

        for (const auto note : list)
            words.add (String (note));

        return words.joinIntoString (" ");
    };

    for (int b = boxes.size(); --b >= 0;)   // from the last, so earlier line numbers stay right
    {
        const auto& box = boxes.getReference (b);
        const auto pads = padsIn (lines, box);

        // within a box too: a line put in at the end first, then the existing lines from the lowest up
        std::map<int, std::pair<String, String>, std::greater<int>> edits;   // line number (or the end) -> pad, words
        const auto plan = [&] (const String& pad, const String& words)
        {
            const auto at = pads.aliasLine.find (pad);
            edits[at != pads.aliasLine.end() ? at->second : pads.close + 1 + (int) edits.size()] = { pad, words };
        };

        if (box.number == boxNumber)
            plan (padName, written (wanted, {}));

        for (const auto& other : others)
            if (other.box == box.number)
                plan (other.pad, written (other.keeps, other.controllers));

        for (const auto& edit : edits)
            replaceAlias (lines, pads, edit.second.first, edit.second.second);
    }

    setValue (lines, "PresetAltered", "1");
    return lines.joinIntoString ("\n");
}

String withCurve (const String& text, int boxNumber, const Array<Point<float>>& points, String& problem)
{
    problem.clear();

    // left to right from one edge to the other, every point inside the square
    auto sound = points.size() >= 2 && points.size() <= 16;

    for (int i = 0; sound && i < points.size(); ++i)
    {
        const auto p = points[i];
        sound = p.x >= 0.0f && p.x <= 1.0f && p.y >= 0.0f && p.y <= 1.0f               // (which also turns away anything that isn't a number)
                && (i == 0 ? p.x < 0.0005f : p.x > points[i - 1].x + 0.001f)
                && (i < points.size() - 1 || p.x > 0.9995f);
    }

    if (! sound)
    {
        problem = "That is not a curve Live Room can use.";
        return {};
    }

    StringArray pointLines;
    const auto straight = points.size() == 2 && points[0].y < 0.0005f && points[1].y > 0.9995f;

    for (int i = 0; i < points.size(); ++i)
        pointLines.add (String (i) + " " + fraction (points[i].y) + " " + fraction (i == 0 ? 0.0f : i == points.size() - 1 ? 1.0f : points[i].x));

    auto lines = StringArray::fromLines (text);
    const auto boxes = boxesIn (lines);
    auto found = false;

    for (int b = boxes.size(); --b >= 0;)
    {
        const auto& box = boxes.getReference (b);

        if (boxNumber >= 0 && box.number != boxNumber)
            continue;

        const auto pads = padsIn (lines, box);

        for (int k = pads.pads.size(); --k >= 0;)
            if (const auto& pad = pads.pads.getReference (k); ! isControlPad (pads, pad, lines))
            {
                // A pad's curve can say how the plugin joins its points ("linear 0": rounded). That is the
                // pad's own setting, not part of the shape being drawn here, so it stays as it was.
                String joined;

                for (int i = pad.curveFirst + 1; pad.curveFirst >= 0 && i < pad.curveLast; ++i)
                    if (lines[i].trim().startsWith ("linear "))
                        joined = lines[i];

                StringArray curve;

                // Straight through is a pad with no curve at all. (Even a rounded one: the plugin itself drops a
                // curve that runs corner to corner, so there is nothing to keep the setting on.)
                if (! straight)
                {
                    curve.add ("curve {");

                    if (joined.isNotEmpty())
                        curve.add (joined);

                    curve.addArray (pointLines);
                    curve.add ("}");
                }

                replaceCurve (lines, pad, curve);
                found = true;
            }
    }

    if (! found)
    {
        problem = "That drum is no longer in the kit.";
        return {};
    }

    setValue (lines, "PresetAltered", "1");
    return lines.joinIntoString ("\n");
}

String withPedalStarts (const String& text, const Array<int>& starts, String& problem, bool asItComes)
{
    problem.clear();

    for (int i = 0; ! asItComes && i < starts.size(); ++i)
        if (! isPositiveAndBelow (starts[i], 128) || (i > 0 && starts[i] < starts[i - 1]))
        {
            problem = "There is one pedal number for each sound after the first, from 0 to 127, and none lower than the one before.";
            return {};
        }

    auto lines = StringArray::fromLines (text);

    for (const auto& box : boxesIn (lines))
    {
        const auto pads = padsIn (lines, box);

        for (const auto& pad : pads.pads)
        {
            if (pad.curveFirst < 0 || ! isControlPad (pads, pad, lines) || ! padLabel (pad.name).containsIgnoreCase ("Pedal"))
                continue;

            // its points, first to last: "<number> <which sound, as a height> <pedal position>"
            Array<int> pointLines;

            for (int i = pad.curveFirst + 1; i < pad.curveLast; ++i)
                if (wordsOf (lines[i]).size() == 3)
                    pointLines.add (i);

            if (asItComes ? pointLines.size() < 3 : pointLines.size() != starts.size() + 2)
                continue;

            for (int k = 1; k < pointLines.size() - 1; ++k)
            {
                const auto words = wordsOf (lines[pointLines[k]]);
                lines.set (pointLines[k], words[0] + " " + words[1] + " " + (asItComes ? words[1] : fraction ((float) starts[k - 1] / 127.0f)));
            }

            setValue (lines, "PresetAltered", "1");
            return lines.joinIntoString ("\n");
        }
    }

    problem = "This kit's hi-hat doesn't have that many sounds.";
    return {};
}

String withKitDefaults (const String& text, const KitPreset* preset, bool notes, bool curves, int boxNumber, String& problem)
{
    problem.clear();

    // What the kit preset says. The newer kind is written like the settings themselves, drum by drum; the older
    // kind says nothing about notes or curves, and its library's own note map stands in.
    const auto block = preset != nullptr && ! preset->compound ? readBlock (*preset) : String();
    const auto presetLines = StringArray::fromLines (block);
    const auto presetBoxes = boxesIn (presetLines);
    const auto presetHasNotes = block.contains ("\nalias ");
    const auto libraryNotes = preset != nullptr ? defaultNotes (preset->file) : std::map<String, String>();

    if (notes && ! presetHasNotes && libraryNotes.empty())
    {
        problem = "Live Room can't tell which kit preset this is, so it doesn't know its usual notes.";
        return {};
    }

    // Without the preset there is no telling which curves the kit came with, and taking them all away would
    // not be "the kit's own". (The older kind of preset really has none: for those, straight is right.)
    if (curves && (preset == nullptr || (! preset->compound && presetBoxes.isEmpty())))
    {
        problem = "Live Room can't tell which kit preset this is, so it doesn't know its own curves.";
        return {};
    }

    auto lines = StringArray::fromLines (text);
    const auto boxes = boxesIn (lines);

    for (int b = boxes.size(); --b >= 0;)
    {
        const auto& box = boxes.getReference (b);
        const auto pads = padsIn (lines, box);
        PadsAt usual;

        for (const auto& candidate : presetBoxes)
            if (candidate.number == box.number)
                usual = padsIn (presetLines, candidate);

        const auto usualPad = [&usual] (const String& name) -> const PadAt*
        {
            for (const auto& pad : usual.pads)
                if (pad.name == name)
                    return &pad;

            return nullptr;
        };

        if (notes)   // always the whole kit
        {
            std::map<int, std::pair<String, String>, std::greater<int>> edits;

            for (const auto& pad : pads.pads)
            {
                String words;
                auto known = false;

                if (presetHasNotes && usualPad (pad.name) != nullptr)
                {
                    known = true;

                    if (const auto alias = usual.aliasLine.find (pad.name); alias != usual.aliasLine.end())
                        words = wordsOf (presetLines[alias->second]).joinIntoString (" ", 2);
                }
                else if (const auto fromLibrary = libraryNotes.find (pad.name); fromLibrary != libraryNotes.end())
                {
                    known = true;
                    words = fromLibrary->second;
                }

                if (known)
                {
                    const auto at = pads.aliasLine.find (pad.name);
                    edits[at != pads.aliasLine.end() ? at->second : pads.close + 1 + (int) edits.size()] = { pad.name, words };
                }
            }

            for (const auto& edit : edits)
                replaceAlias (lines, pads, edit.second.first, edit.second.second);
        }

        if (curves && (boxNumber < 0 || box.number == boxNumber))
        {
            // the notes may just have added or taken away lines, so find this box's pads afresh
            const auto now = padsIn (lines, boxesIn (lines).getReference (b));

            for (int k = now.pads.size(); --k >= 0;)
                if (const auto& pad = now.pads.getReference (k); ! isControlPad (now, pad, lines))
                {
                    StringArray curve;

                    if (const auto* was = usualPad (pad.name); was != nullptr && was->curveFirst >= 0)
                    {
                        if (was->offLine >= 0)
                            curve.add ("veltrafooff");

                        for (int i = was->curveFirst; i <= was->curveLast; ++i)
                            curve.add (presetLines[i]);
                    }

                    replaceCurve (lines, pad, curve);
                }
        }
    }

    const auto changed = lines.joinIntoString ("\n");

    if (sameMapping (changed, text))
        return text;   // already as the kit has it

    lines = StringArray::fromLines (changed);
    setValue (lines, "PresetAltered", "1");
    return lines.joinIntoString ("\n");
}

//==============================================================================
// Levels. Every way of hitting a drum (each pad) carries a level of its own, "pvolume <gain>"; a pad with no
// such line is at 0 dB. The drum's level in the plugin's window is all of them moved together.
namespace
{
float levelOf (const StringArray& lines, const PadAt& pad)
{
    return pad.levelLine >= 0 ? Decibels::gainToDecibels (lines[pad.levelLine].trim().substring (8).getFloatValue(), -60.0f) : 0.0f;
}

/*  Only touches the pad's own lines, so pads are done from the last to the first. */
void setLevel (StringArray& lines, const PadAt& pad, float levelDb)
{
    const auto line = "pvolume " + String (Decibels::decibelsToGain (jlimit (-60.0f, 12.0f, levelDb), -60.0f), 6);

    if (pad.levelLine >= 0)   lines.set (pad.levelLine, line);
    else                      lines.insert (pad.polyLine >= 0 ? pad.polyLine : pad.last, line);
}
}

String withLevel (const String& text, int boxNumber, float levelDb)
{
    auto lines = StringArray::fromLines (text);

    for (const auto& box : boxesIn (lines))
        if (box.number == boxNumber)
        {
            const auto pads = padsIn (lines, box);

            if (pads.pads.isEmpty())
                return text;

            // The drum's level is its first pad's that has one (as describe() reads it). Every pad moves by the
            // difference, so pads that have been balanced against each other keep that balance.
            auto now = 0.0f;

            for (const auto& pad : pads.pads)
                if (pad.levelLine >= 0)
                {
                    now = levelOf (lines, pad);
                    break;
                }

            const auto change = jlimit (-60.0f, 12.0f, levelDb) - now;

            for (int k = pads.pads.size(); --k >= 0;)
                setLevel (lines, pads.pads.getReference (k), levelOf (lines, pads.pads.getReference (k)) + change);

            setValue (lines, "PresetAltered", "1");
            return lines.joinIntoString ("\n");
        }

    return text;
}

String withPadLevel (const String& text, int boxNumber, const String& padName, float levelDb, String& problem)
{
    problem.clear();

    if (! (levelDb >= -60.0f && levelDb <= 12.0f))   // (which also turns away anything that isn't a number)
    {
        problem = "A level is between -60 and +12 dB.";
        return {};
    }

    auto lines = StringArray::fromLines (text);

    for (const auto& box : boxesIn (lines))
        if (box.number == boxNumber)
        {
            const auto pads = padsIn (lines, box);

            for (const auto& pad : pads.pads)
                if (pad.name == padName)
                {
                    setLevel (lines, pad, levelDb);
                    setValue (lines, "PresetAltered", "1");
                    return lines.joinIntoString ("\n");
                }
        }

    problem = "That drum is no longer in the kit.";
    return {};
}

String withPadLevels (const String& text, int boxNumber, const StringArray& padNames, float changeDb, String& problem)
{
    problem.clear();

    if (! (changeDb >= -72.0f && changeDb <= 72.0f) || padNames.isEmpty())
    {
        problem = "A level is between -60 and +12 dB.";
        return {};
    }

    auto lines = StringArray::fromLines (text);

    for (const auto& box : boxesIn (lines))
        if (box.number == boxNumber)
        {
            const auto pads = padsIn (lines, box);
            auto found = 0;

            for (const auto& pad : pads.pads)
                found += padNames.contains (pad.name) ? 1 : 0;

            if (found != padNames.size())
                break;   // one of them isn't there: none is changed

            for (int k = pads.pads.size(); --k >= 0;)   // from the last, so earlier line numbers stay right
                if (const auto& pad = pads.pads.getReference (k); padNames.contains (pad.name))
                    setLevel (lines, pad, levelOf (lines, pad) + changeDb);

            setValue (lines, "PresetAltered", "1");
            return lines.joinIntoString ("\n");
        }

    problem = "That drum is no longer in the kit.";
    return {};
}
}
