#include "Presets.h"
#include "Amp.h"

namespace presets
{
namespace
{
constexpr uint32 xmlMagic = 0x21324356;   // "VC2!": how JUCE marks a block of settings stored as XML
constexpr const char* pageField = "selectedSection";   // at the top of the settings: which page of the window is showing
constexpr const char* changedField = "presetChanged";   // in subModels/preset: the plugin's own mark that its preset was changed
constexpr const char* uidField = "presetUid";   // at the top: which preset file the settings came from (the hash of its path; 0 none)

std::unique_ptr<XmlElement> xmlFromBlock (const void* data, size_t size)
{
    if (size <= 8 || ByteOrder::littleEndianInt (data) != xmlMagic)
        return {};

    const auto length = (size_t) ByteOrder::littleEndianInt (addBytesToPointer (data, 4));

    if (length == 0 || length > size - 8)
        return {};

    return parseXML (String::fromUTF8 (static_cast<const char*> (data) + 8, (int) length));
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

/*  A hosted VST3's state is an XML wrapper around the plugin's own state; for these plugins that inner
    state is itself XML, an <appModel>. This opens both layers, and can put a changed model back.
*/
struct OpenedState
{
    std::unique_ptr<XmlElement> wrapper, model;
    XmlElement* component = nullptr;

    explicit OpenedState (AudioProcessor& processor)
    {
        MemoryBlock state;
        processor.getStateInformation (state);
        open (state);
    }

    explicit OpenedState (const MemoryBlock& state)   { open (state); }   // (a state the plugin gave earlier)

    void open (const MemoryBlock& state)
    {
        wrapper = xmlFromBlock (state.getData(), state.getSize());
        component = wrapper != nullptr ? wrapper->getChildByName ("IComponent") : nullptr;

        if (component == nullptr)
            return;

        MemoryBlock inner;

        if (inner.fromBase64Encoding (component->getAllSubText().trim()))
            model = xmlFromBlock (inner.getData(), inner.getSize());

        if (model != nullptr && ! model->hasTagName ("appModel"))
            model.reset();
    }

    bool valid() const   { return model != nullptr; }

    void store (AudioProcessor& processor)
    {
        component->deleteAllTextElements();
        component->addTextElement (blockFromXml (*model).toBase64Encoding());
        const auto block = blockFromXml (*wrapper);
        processor.setStateInformation (block.getData(), (int) block.getSize());
    }

    /*  The plugin's own mark that its preset was changed (the star before the name in its preset box): where it is
        in the settings, or nullptr if these settings have none. */
    XmlElement* ownMark() const
    {
        auto* sub = model != nullptr ? model->getChildByName ("subModels") : nullptr;
        auto* own = sub != nullptr ? sub->getChildByName ("preset") : nullptr;
        return own != nullptr && own->hasAttribute (changedField) ? own : nullptr;
    }

    /*  store(), and the plugin's mark ends as these settings have it. What the three plugins do, measured
        (Tests/plugin_page.py --star): handed settings that change one of their values, they set the mark themselves,
        whatever mark was handed (a preset loaded shows as "* Autowah"; Nolly, newly made, does it at its first
        hand-over of any kind); handed their own settings back with only the mark different, they take the mark.
        So if the mark came out other than handed, the plugin is given its own settings once more with the mark
        put right: a second hand-over that changes no value. Only then; a page turned costs one hand-over. */
    void storeKeepingMark (AudioProcessor& processor)
    {
        const auto* mark = ownMark();
        const auto wanted = mark != nullptr ? mark->getStringAttribute (changedField) : String();
        store (processor);

        if (mark != nullptr)
            putMarkRight (processor, wanted);
    }

    /*  The second hand-over, made only if the plugin's mark is not the one wanted. */
    static void putMarkRight (AudioProcessor& processor, const String& wanted)
    {
        OpenedState after (processor);

        if (auto* now = after.ownMark(); now != nullptr && now->getStringAttribute (changedField) != wanted)
        {
            now->setAttribute (changedField, wanted);
            after.store (processor);
        }
    }
};

/*  Copies a preset's settings over the plugin's current ones, leaving alone anything the preset doesn't
    mention (which tab is showing, the metronome, and so on).
*/
void overlay (XmlElement& onto, const XmlElement& from)
{
    for (int i = 0; i < from.getNumAttributes(); ++i)
        onto.setAttribute (from.getAttributeName (i), from.getAttributeValue (i));

    for (auto* child : from.getChildIterator())
    {
        if (auto* match = onto.getChildByName (child->getTagName()))
            overlay (*match, *child);
        else
            onto.addChildElement (new XmlElement (*child));
    }
}

void addFolder (const File& folder, const String& group, Array<Preset>& into)
{
    auto files = folder.findChildFiles (File::findFiles, false, "*.xml");
    files.sort();

    for (const auto& f : files)
        into.add ({ f.getFileNameWithoutExtension(), group, f });

    auto folders = folder.findChildFiles (File::findDirectories, false);
    folders.sort();

    // at the top level: the maker's own presets first, then the user's, then the artists'
    if (group.isEmpty())
        for (const auto* first : { "User", "Neural DSP" })
            for (int i = 0; i < folders.size(); ++i)
                if (folders[i].getFileName() == first)
                    folders.move (i, 0);

    for (const auto& sub : folders)
        addFolder (sub, group.isEmpty() ? sub.getFileName() : group + " - " + sub.getFileName(), into);
}
}

Array<Preset> listFor (const String& pluginName)
{
    Array<Preset> list;

    // Neural Amp Modeler, built in: its presets are files of ours, the band's own (Amp.h)
    if (pluginName == amp::pluginName)
    {
        for (const auto& preset : amp::presetFiles())
            list.add ({ preset.name, preset.group, preset.file });

        return list;
    }

    for (const auto& root : { File ("/Library/Audio/Presets/Neural DSP"),
                              File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Neural DSP") })
        if (const auto folder = root.getChildFile (pluginName); pluginName.isNotEmpty() && folder.isDirectory())
            addFolder (folder, {}, list);

    return list;
}

/*  True if everything the preset sets is still set that way. Numbers are compared as numbers (the plugin
    writes them back with more or fewer digits than the file has), anything else as text.
*/
static bool matches (const XmlElement& now, const XmlElement& preset, bool isRoot)
{
    if (! isRoot)   // the top level only records things like which tab is showing
        for (int i = 0; i < preset.getNumAttributes(); ++i)
        {
            const auto& name = preset.getAttributeName (i);

            if (! now.hasAttribute (name))
                continue;

            const auto a = now.getStringAttribute (name), b = preset.getAttributeValue (i);

            if (a == b)
                continue;

            const auto numeric = [] (const String& t) { return t.isNotEmpty() && t.containsOnly ("0123456789.-+eE"); };

            if (! numeric (a) || ! numeric (b))
                return false;

            const auto x = a.getDoubleValue(), y = b.getDoubleValue();

            if (std::abs (x - y) > 1.0e-4 * jmax (1.0, std::abs (x), std::abs (y)))
                return false;
        }

    for (auto* child : preset.getChildIterator())
        if (auto* match = now.getChildByName (child->getTagName()))
            if (! matches (*match, *child, false))
                return false;

    return true;
}

/*  A preset file's settings as XML, read once and kept until the file changes. */
static const XmlElement* settingsOf (const File& file)
{
    struct Kept { Time modified; std::unique_ptr<XmlElement> xml; };
    static std::map<String, Kept> kept;

    auto& entry = kept[file.getFullPathName()];
    const auto modified = file.getLastModificationTime();

    if (entry.xml == nullptr || entry.modified != modified)
    {
        entry.modified = modified;
        entry.xml.reset();
        MemoryBlock data;

        if (file.loadFileAsData (data))
            if (const auto settings = ValueTree::readFromData (data.getData(), data.getSize()).getChildWithName ("appModel"); settings.isValid())
                entry.xml = settings.createXml();
    }

    return entry.xml.get();
}

Status statusOf (AudioProcessor& processor, const Array<Preset>& list)
{
    Status status;

    // Neural Amp Modeler, built in: its settings name the preset they came from (it has no pages in its settings)
    if (auto* own = dynamic_cast<amp::Processor*> (&processor))
    {
        for (int i = 0; i < list.size(); ++i)
            if (list.getReference (i).name == own->presetName())
            {
                status.index = i;
                status.edited = amp::presetEdited (*own, list.getReference (i).file);
                break;
            }

        return status;
    }

    if (list.isEmpty())
        return status;

    const OpenedState state (processor);

    if (! state.valid())
        return status;

    status.page = state.model->getIntAttribute (pageField, -1);
    const auto uid = state.model->getStringAttribute (uidField).getLargeIntValue();

    for (int i = 0; i < list.size(); ++i)
        if (list.getReference (i).file.getFullPathName().hashCode64() == uid)
        {
            status.index = i;

            if (const auto* settings = settingsOf (list.getReference (i).file))
                status.edited = ! matches (*state.model, *settings, true);

            break;
        }

    return status;
}

bool load (AudioProcessor& processor, const Preset& preset)
{
    if (auto* own = dynamic_cast<amp::Processor*> (&processor))   // Neural Amp Modeler, built in
        return amp::loadPreset (*own, preset.file);

    MemoryBlock data;

    if (! preset.file.loadFileAsData (data))
        return false;

    const auto tree = ValueTree::readFromData (data.getData(), data.getSize());
    const auto settings = tree.getChildWithName ("appModel");
    OpenedState state (processor);

    if (! settings.isValid() || ! state.valid())
        return false;

    if (const auto xml = settings.createXml())
    {
        overlay (*state.model, *xml);
        state.model->setAttribute (uidField, String (preset.file.getFullPathName().hashCode64()));

        // A preset just loaded is not a changed one. The plugin's own mark for that (the star before the name in
        // its preset box) is in its state, not in the preset file, and the plugin sets it by itself when it is handed
        // settings with other values: so a preset loaded by Live Room showed as "* Autowah" in Tone King while
        // Live Room, rightly, said Autowah was not edited. Handed as not changed, and kept so (storeKeepingMark).
        if (auto* own = state.ownMark())
            own->setAttribute (changedField, "false");

        state.storeKeepingMark (processor);
        return true;
    }

    return false;
}

//==============================================================================
/*  The pages in the order of the pictures along the top of each window, counted from 0 (Tone King has a wah before
    its pedals), and whether a window that is already made follows the page all the way. Read from the plugins'
    states and parameter order, then looked at in pictures: Tests/plugin_page.py --observe and --nolly.
    interrupts: this plugin is never handed a page, because being handed settings silences it for a moment and
    that was judged too much for a click on a picture. A plugin is marked here and nowhere else. None is marked
    today: Darkglass Ultimate does go silent (62 to 83 ms at each turn, up to 433 ms with its window in view:
    Tests/plugin_page.py --sound), and the owner accepted that on 2026-12-11, to revisit if it bothers the band.
    Its `false` below is the one word to change then. */
struct KnownPages { const char* name; int pedals, amp; bool openFollows, interrupts; };

static const KnownPages* knownPages (const String& pluginName)
{
    static const KnownPages known[] = { { "Tone King Imperial MKII X", 1, 2, true,  false },
                                        { "Archetype Nolly X",         0, 1, false, false },
                                        { "Darkglass Ultimate",        0, 1, true,  false } };   // (goes silent at each turn: accepted, see above)

    for (const auto& k : known)
        if (pluginName == k.name)
            return &k;

    return nullptr;
}

int pageNumber (const String& pluginName, Page page)
{
    if (const auto* k = knownPages (pluginName))
        return page == Page::amp ? k->amp : k->pedals;

    return -1;
}

bool openWindowFollowsPage (const String& pluginName)
{
    const auto* k = knownPages (pluginName);
    return k != nullptr && k->openFollows;
}

bool pageTurnInterruptsSound (const String& pluginName)
{
    const auto* k = knownPages (pluginName);
    return k != nullptr && k->interrupts;
}

int pageOf (AudioProcessor& processor)
{
    const OpenedState state (processor);
    return state.valid() ? state.model->getIntAttribute (pageField, -1) : -1;
}

bool showPage (AudioProcessor& processor, int number)
{
    OpenedState state (processor);

    if (! state.valid() || number < 0 || ! state.model->hasAttribute (pageField))
        return false;

    state.model->setAttribute (pageField, number);
    state.storeKeepingMark (processor);   // (a page turned leaves the plugin's "preset changed" mark as it was)
    return true;
}

void putBack (AudioProcessor& processor, const MemoryBlock& state)
{
    // Neural Amp Modeler, built in: Input and Output level are the player's and stay as they are now (Amp.h)
    if (auto* own = dynamic_cast<amp::Processor*> (&processor); own != nullptr && amp::putBack (*own, state))
        return;

    handState (processor, state);
}

void handState (AudioProcessor& processor, const MemoryBlock& state)
{
    processor.setStateInformation (state.getData(), (int) state.getSize());

    // (only a state that has the mark is read back from the plugin: Superior Drummer's and every other plugin's
    // is handed over as before, once, and nothing is asked of the plugin)
    if (const OpenedState handed (state); const auto* mark = handed.ownMark())
        OpenedState::putMarkRight (processor, mark->getStringAttribute (changedField));
}

bool handChangedMark (AudioProcessor& processor, bool changed)
{
    OpenedState state (processor);

    if (! state.valid())
        return false;

    auto* own = state.ownMark();

    if (own == nullptr)
        return false;

    own->setAttribute (changedField, changed ? "true" : "false");
    state.store (processor);
    return true;
}

bool sameButPage (const MemoryBlock& a, const MemoryBlock& b, bool orWhichPreset)
{
    if (a == b)
        return true;

    OpenedState one (a), other (b);

    if (! one.valid() || ! other.valid())
        return false;

    // everything around the plugin's own settings must agree as it stands
    one.component->deleteAllTextElements();
    other.component->deleteAllTextElements();

    if (! one.wrapper->isEquivalentTo (other.wrapper.get(), true))
        return false;

    // The page, and the plugin's own "changed" mark on its preset: Archetype Nolly sets that by itself whenever it
    // is handed settings, its own unchanged ones included (measured, Tests/plugin_page.py --states), so it says
    // nothing about whether anybody turned a knob. A knob turned differs in its own value.
    for (auto* model : { one.model.get(), other.model.get() })
    {
        model->removeAttribute (pageField);

        // A plugin newly made says "no preset" (0) and names its Default a moment later, by itself, with no setting
        // changed (measured, Tests/plugin_page.py --fresh): for "is it still as it arrived" that is no difference.
        if (orWhichPreset)
            model->removeAttribute (uidField);

        if (auto* sub = model->getChildByName ("subModels"))
            if (auto* preset = sub->getChildByName ("preset"))
                preset->removeAttribute (changedField);
    }

    return one.model->isEquivalentTo (other.model.get(), true);
}
}
