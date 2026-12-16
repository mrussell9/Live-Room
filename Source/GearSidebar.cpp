#include "GearSidebar.h"
#include "StageArt.h"
#include "PluginParameters.h"
#include "Studio/Studio.h"
#include "AmpPage.h"
#include "Looks.h"

namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 "), angle = String::fromUTF8 ("\xe2\x80\xb9 ");
const String notWhileRecording = "Not while recording: press Stop first.";
const Colour amber { 0xfff0a24c }, amberGround { 0xff3a2a16 };
constexpr int margin = 12, inner = GearSidebar::width - 1 - 2 * margin;

int widthOf (const String& text, const Font& font)   { return GlyphArrangement::getStringWidthInt (font, text) + 1; }

/** Whether it makes no sound worth playing until a plugin is chosen: a guitar or bass has no amp, keys and drums nothing at all. */
bool wantsPlugin (const Member& m)
{
    return ! m.plugin && m.type != InstrumentType::vocals && ! m.isAcoustic();
}

var boxOf (Rectangle<int> r)
{
    auto* o = new DynamicObject();
    o->setProperty ("x", r.getX());
    o->setProperty ("y", r.getY());
    o->setProperty ("w", r.getWidth());
    o->setProperty ("h", r.getHeight());
    return var (o);
}
}

//==============================================================================
namespace gear
{
File folder()
{
    return stage::artFolder (stage::Room::equipment);
}

String itemForPlugin (const String& name, InstrumentType type)
{
    if (name.containsIgnoreCase ("Tone King"))          return "toneking_cream";
    if (name.containsIgnoreCase ("Nolly"))              return "nolly_crunch_crunch";
    if (name.containsIgnoreCase ("Darkglass"))          return "darkglass_2x10";
    if (name.containsIgnoreCase ("Superior Drummer") && type == InstrumentType::drums)   return "drums_black";
    return "unit";
}

String itemForSound (const Member& m)
{
    if (! m.plugin)
        return "unit";

    // its amp as the room draws it (looks::rigOf: the player's amp picture, a look-alike's colour, head and cabinet, the
    // built-in amp's looks, a generic stack for any other plugin); with none (No amp, keys, drums), by the plugin's name
    if (const auto rig = looks::rigOf (m); ! rig.amp.isEmpty())
        return rig.amp[0];

    return itemForPlugin (m.plugin->name, m.type);
}

/** A cut-out of its own, or the amp's picture in the equipment room (every head and cabinet has one, not every one a cut-out). */
static File pictureOf (const String& item)
{
    if (folder() == File())
        return {};

    const auto cutout = folder().getChildFile ("cutouts").getChildFile (item + ".png");
    return cutout.existsAsFile() ? cutout : folder().getChildFile ("layers/eq.amp").getChildFile (item + ".png");
}

String lookName (InstrumentType type, int model)
{
    static const StringArray guitars { "Sunburst", "Black", "Red", "Natural" }, basses { "White", "Green" }, kits { "Blue", "Black" };
    const auto& names = type == InstrumentType::guitar ? guitars : type == InstrumentType::bass ? basses : kits;
    return names[jlimit (0, names.size() - 1, model)];
}

Array<int> looksFor (const Member& m)
{
    if (m.type == InstrumentType::guitar)   return m.isAcoustic() ? Array<int>() : Array<int> { 0, 1, 2 };
    if (m.type == InstrumentType::bass)     return { 0, 1 };   // (a third bass has no picture in the room)
    if (m.type == InstrumentType::drums)    return { 0, 1 };
    return {};
}

/** The part of a small picture that tells one thing from another at 40 to 80 wide: a guitar's body, a microphone's head,
    all of anything else; as wide as the place it is for. */
static Rectangle<int> partShown (const Image& image, const String& item, float aspect)
{
    static std::map<String, Rectangle<int>> found;   // (message thread; the gear without the empty ground around it)

    if (found.count (item) == 0)
    {
        auto box = image.getBounds();
        const Image::BitmapData data (image, Image::BitmapData::readOnly);
        int left = box.getWidth(), top = box.getHeight(), right = 0, bottom = 0;

        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x)
                if (data.getPixelColour (x, y).getAlpha() > 24)
                {
                    left = jmin (left, x);    right = jmax (right, x + 1);
                    top = jmin (top, y);      bottom = jmax (bottom, y + 1);
                }

        found[item] = right > left ? Rectangle<int>::leftTopRightBottom (left, top, right, bottom) : box;
    }

    auto r = found[item].toFloat();

    if (StringArray { "strat", "lespaul", "es335", "acoustic", "pbass", "pjbass" }.contains (item))   // (the neck runs on out of the top, the stand out of the foot)
        r = r.withTop (r.getY() + r.getHeight() * 0.40f).withHeight (r.getHeight() * 0.42f);
    else if (item == "mic")
        r = r.withHeight (r.getHeight() * 0.36f);

    r = r.getWidth() < r.getHeight() * aspect ? r.withSizeKeepingCentre (r.getHeight() * aspect, r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), r.getWidth() / aspect);
    return r.expanded (r.getWidth() * 0.03f, r.getHeight() * 0.03f).getSmallestIntegerContainer();
}

void drawCutout (Graphics& g, Rectangle<int> area, const String& item)
{
    g.setColour (ui::bg3);
    g.fillRoundedRectangle (area.toFloat(), ui::corner);

    if (const auto file = pictureOf (item); file.existsAsFile())
        if (const auto image = ImageCache::getFromFile (file); image.isValid())
        {
            const auto place = area.reduced (1);
            const auto part = partShown (image, item, (float) place.getWidth() / (float) jmax (1, place.getHeight()));
            Graphics::ScopedSaveState state (g);
            g.setColour (ui::bg5);   // (black gear must be seen on it)
            g.fillRoundedRectangle (area.toFloat(), ui::corner);
            g.reduceClipRegion (place);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            const auto k = (float) place.getWidth() / (float) part.getWidth();
            g.drawImageTransformed (image, AffineTransform::translation ((float) -part.getX(), (float) -part.getY()).scaled (k).translated ((float) place.getX(), (float) place.getY()));
            return;
        }

    // no picture yet: an outline of the kind of thing it is
    const auto b = area.toFloat().withSizeKeepingCentre ((float) jmin (area.getWidth(), area.getHeight() * 4 / 3) * 0.8f, (float) jmin (area.getHeight(), area.getWidth() * 3 / 4) * 0.8f);
    const auto at = [&b] (float x, float yy, float w, float h) { return Rectangle<float> (b.getX() + x * b.getWidth(), b.getY() + yy * b.getHeight(), w * b.getWidth(), h * b.getHeight()); };
    g.setColour (ui::text3);

    if (item.startsWith ("drums"))
    {
        g.drawEllipse (at (0.32f, 0.4f, 0.36f, 0.55f), 1.4f);
        g.drawEllipse (at (0.12f, 0.42f, 0.18f, 0.2f), 1.4f);
        g.drawEllipse (at (0.36f, 0.16f, 0.14f, 0.2f), 1.4f);
        g.drawEllipse (at (0.52f, 0.16f, 0.14f, 0.2f), 1.4f);
        g.drawEllipse (at (0.7f, 0.42f, 0.18f, 0.2f), 1.4f);
    }
    else if (item == "keys")
    {
        g.drawRect (at (0.08f, 0.36f, 0.84f, 0.26f), 1.4f);

        for (int i = 1; i < 8; ++i)
            g.fillRect (at (0.08f + 0.105f * (float) i, 0.36f, 0.008f, 0.26f));
    }
    else if (item == "mic")
    {
        g.drawEllipse (at (0.42f, 0.06f, 0.16f, 0.26f), 1.4f);
        g.fillRect (at (0.49f, 0.32f, 0.02f, 0.58f));
        g.fillRect (at (0.36f, 0.88f, 0.28f, 0.04f));
    }
    else if (StringArray { "strat", "lespaul", "es335", "acoustic", "pbass", "pjbass" }.contains (item))
    {
        g.drawEllipse (at (0.34f, 0.62f, 0.32f, 0.34f), 1.4f);
        g.drawEllipse (at (0.38f, 0.46f, 0.24f, 0.24f), 1.4f);
        g.fillRect (at (0.485f, 0.06f, 0.03f, 0.42f));
    }
    else if (item == "unit")
    {
        g.drawRect (at (0.06f, 0.36f, 0.88f, 0.28f), 1.4f);

        for (int i = 0; i < 3; ++i)
            g.fillEllipse (at (0.14f + 0.14f * (float) i, 0.44f, 0.08f, 0.12f));
    }
    else if (item.isNotEmpty())   // an amp
    {
        g.drawRect (at (0.2f, 0.08f, 0.6f, 0.84f), 1.4f);
        g.fillRect (at (0.2f, 0.3f, 0.6f, 0.02f));

        for (int i = 0; i < 4; ++i)
            g.fillEllipse (at (0.28f + 0.12f * (float) i, 0.16f, 0.05f, 0.07f));
    }
}
}

//==============================================================================
/** Something that can be pressed. A Button, so VoiceOver reads and presses it; a click never takes the keyboard. */
class GearSidebar::Item final : public Button
{
public:
    explicit Item (const String& key)  : Button (key)   { setWantsKeyboardFocus (false); }

    void clicked (const ModifierKeys& mods) override
    {
        if (mods.isPopupMenu())   { if (menu != nullptr) menu(); }
        else if (press != nullptr) press (*this);
    }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds();
        over = over && isEnabled();

        if (paintIt != nullptr)
            return paintIt (g, r, over);

        if (look.link)
        {
            g.setFont (font);
            g.setColour (! isEnabled() ? ui::textOff : look.warn ? amber : over ? ui::text1 : ui::text2);
            g.drawText (text, r, justification, true);
            const auto w = jmin (r.getWidth(), widthOf (text, font));
            g.fillRect (justification.testFlags (Justification::right) ? r.getRight() - w : r.getX(), r.getCentreY() + 8, w, 1);
            return;
        }

        const auto box = r.toFloat().reduced (0.5f);
        g.setColour (! isEnabled() ? ui::bg3 : look.primary ? (over ? ui::litHover : ui::lit) : down ? ui::bg3 : over ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (look.warn ? ui::warn : ui::lineCtl);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        auto a = r.reduced (8, 0);

        if (look.menu)
        {
            const auto c = a.removeFromRight (8).toFloat().getCentre();
            Path arrow;
            arrow.addTriangle (c.x - 3.0f, c.y - 1.6f, c.x + 3.0f, c.y - 1.6f, c.x, c.y + 1.8f);
            g.setColour (isEnabled() ? ui::text3 : ui::textOff);
            g.fillPath (arrow);
            a.removeFromRight (4);
        }

        g.setFont (look.menu ? ui::body() : ui::strong());
        g.setColour (! isEnabled() ? ui::textOff : look.primary ? ui::textOnLit : look.danger ? ui::dangerText : look.warn ? amber : ui::text1);
        g.drawText (text, a, look.menu ? Justification::centredLeft : Justification::centred, true);
    }

    Look look;
    String text;
    Font font { ui::small() };
    Justification justification { Justification::centredLeft };
    std::function<void (Item&)> press;
    std::function<void()> menu;
    std::function<void (Graphics&, Rectangle<int>, bool over)> paintIt;
};

/** What scrolls: the words and grounds, under the pieces that can be pressed. */
class GearSidebar::Body final : public Component
{
public:
    explicit Body (GearSidebar& s)  : side (s)   {}

    void paint (Graphics& g) override
    {
        for (auto& d : side.drawn)
            d (g);

        if (side.meterAt >= 0)
            ui::drawMeter (g, meterArea().toFloat(), side.level, false, side.shownPeak);
    }

    Rectangle<int> meterArea() const   { return { margin + 84, side.meterAt, inner - 84, 6 }; }

    GearSidebar& side;
};

//==============================================================================
GearSidebar::GearSidebar (Engine& e)  : engine (e)
{
    setTitle ("Gear");
    setFocusContainerType (FocusContainerType::focusContainer);
    body = std::make_unique<Body> (*this);
    port.setViewedComponent (body.get(), false);
    port.setScrollBarsShown (true, false);
    port.setScrollBarThickness (6);
    addAndMakeVisible (port);

    for (auto* f : { &name, &searchField })
    {
        f->setFont (ui::body());
        f->setIndents (6, 0);
        f->setJustification (Justification::centredLeft);
        f->setColour (TextEditor::backgroundColourId, ui::well);
        f->setColour (TextEditor::outlineColourId, ui::line);
        f->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        f->setColour (TextEditor::textColourId, ui::text1);
    }

    body->addChildComponent (name);
    addChildComponent (searchField);
    name.setSelectAllWhenFocused (true);
    name.setTitle ("Name");
    ui::setHelp (name, "Name.", "What the player is called everywhere in Live Room.");
    name.onFocusLost = [this] { commitName(); };
    name.onReturnKey = [this] { commitName(); name.giveAwayKeyboardFocus(); };
    name.onEscapeKey = [this]
    {
        if (auto* p = player())
            name.setText (p->name, dontSendNotification);

        name.giveAwayKeyboardFocus();
    };
    searchField.setTextToShowWhenEmpty ("Search", ui::text3);
    searchField.setTitle ("Search the plugins");
    ui::setHelp (searchField, "Search.", "Type a part of the plugin's name." + dot + "Up and Down: move" + dot + "Return: choose" + dot + "Escape: back");
    searchField.onTextChange = [this] { search = searchField.getText().trim(); highlighted = search.isEmpty() ? -1 : 0; lay(); };
    searchField.onEscapeKey = [this] { escape(); };
    searchField.onReturnKey = [this]
    {
        if (isPositiveAndBelow (highlighted, listed.size()))
            choosePlugin (PluginDescription (listed.getReference (highlighted)));
    };
}

GearSidebar::~GearSidebar()   { port.setViewedComponent (nullptr, false); }

bool GearSidebar::recording() const   { return pretendTake || ! engine.pluginChangesAllowed(); }

Member* GearSidebar::player() const
{
    auto* m = instrument();
    return m != nullptr && m->ownerId != 0 ? engine.find (m->ownerId) : m;
}

void GearSidebar::show (int instrumentId)
{
    const auto same = shownId == instrumentId;

    if (! same && name.hasKeyboardFocus (true))   // (a name half typed is theirs, not the next player's)
        commitName();

    auto* before = player();
    shownId = engine.find (instrumentId) != nullptr ? instrumentId : 0;

    if (! same)
    {
        lookSaid.clear();
        changedId = 0;
    }

    if (ampOpenFor != shownId)   // (Amp picture folds when another instrument is chosen: V3)
        ampOpenFor = 0;

    if (auto* now = player(); before != now)
        switchSaid.clear();

    if (newId != 0 && (player() == nullptr || player()->id != newId))
        newId = 0;

    if (! same || page == Page::add)
        page = Page::player;

    if (auto* p = player(); p != before)
    {
        port.setViewPosition (0, 0);
        name.setText (p != nullptr ? p->name : String(), dontSendNotification);
    }

    lay();
}

void GearSidebar::showPlayer()
{
    page = Page::player;
    search.clear();
    lay();
}

void GearSidebar::showPlugins()
{
    if (instrument() == nullptr)
        return;

    if (recording())
    {
        if (say != nullptr) say (notWhileRecording);
        return;
    }

    page = Page::plugins;
    search.clear();
    searchField.setText ({}, false);
    highlighted = -1;
    port.setViewPosition (0, 0);
    lay();

    if (isShowing())
        searchField.grabKeyboardFocus();
}

void GearSidebar::startAdding (const String& place)
{
    page = Page::add;
    wish = place;
    savedWanted.clear();
    movedSaid.clear();
    shownId = newId = 0;
    port.setViewPosition (0, 0);
    lay();
}

void GearSidebar::finishAdding()
{
    commitName();
    newId = 0;
    lay();
}

bool GearSidebar::escape()
{
    if (page == Page::plugins)
    {
        showPlayer();
        return true;
    }

    if (page == Page::add)
    {
        if (onCancelled != nullptr)   // (the page stays until the screen has gone: show (0))
            onCancelled();

        return true;
    }

    return false;
}

void GearSidebar::addKind (InstrumentType type, bool acoustic)
{
    if (recording())
    {
        if (say != nullptr) say (notWhileRecording);
        return;
    }

    // in the band at once, with nothing chosen for them that they would not notice (T7): the bar asks for the rest
    // (The room's limit is the engine's: in a full room nothing is made, and this page shows the full room's words
    //  and the move in place of the tiles: layFull, Design/09-rooms.md R4.)
    auto* added = engine.addPlayer (type, acoustic);

    if (added == nullptr)
        return;

    auto& m = *added;

    if (wish.isNotEmpty())
        engine.standAtIfFree (m, wish);

    wish.clear();
    newId = shownId = m.id;
    heard = false;
    page = Page::player;
    engine.touch();
    port.setViewPosition (0, 0);

    if (onAdded != nullptr)
        onAdded (newId);

    lay();

    if (isShowing())
        name.grabKeyboardFocus();
}

void GearSidebar::commitName()
{
    auto* p = player();

    if (p == nullptr || ! nameShown)
        return;

    const auto typed = name.getText().trim();

    if (typed == p->name)
        return;

    p->name = typed.isNotEmpty() ? typed : defaultMemberName (p->type);
    engine.touch();
}

void GearSidebar::renameInstrument (int id)
{
    auto* m = engine.find (id);

    if (m == nullptr)
        return;

    auto* box = new AlertWindow ("What is this instrument called?", "Clear the name to go back to the usual one.", MessageBoxIconType::NoIcon, this);
    box->addTextEditor ("name", engine.instrumentName (*m));
    box->addButton ("Rename", 1, KeyPress (KeyPress::returnKey));
    box->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    box->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<GearSidebar> (this), box, id] (int result)
    {
        if (safe != nullptr && result == 1)
            if (auto* c = safe->engine.find (id))
                safe->engine.setInstrumentName (*c, box->getTextEditorContents ("name").trim());
    }), true);
}

/** What would go: a player's first instrument cannot go without them. */
String GearSidebar::removeWords (const Member& m) const   { return "Remove " + (m.ownerId == 0 ? m.name : engine.instrumentName (m)) + "..."; }

void GearSidebar::showRowMenu (int id)
{
    auto* m = engine.find (id);

    if (m == nullptr)
        return;

    const auto free = ! recording();
    const auto hasState = m->type != InstrumentType::vocals;   // (a microphone or an audio source is always live)
    PopupMenu menu;
    menu.addItem (1, "Rename...");

    if (hasState)
        menu.addItem (2, m->standby ? "Make live" : "Put on standby", free);

    menu.addSeparator();
    menu.addItem (3, removeWords (*m), free);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(), [safe = SafePointer<GearSidebar> (this), id] (int chosen)
    {
        auto* c = safe != nullptr ? safe->engine.find (id) : nullptr;

        if (c == nullptr)                                             return;
        if (chosen == 1)                                              safe->renameInstrument (id);
        else if (chosen == 2 && c->standby && safe->onSelect != nullptr)   safe->onSelect (id);   // (made live by being chosen: Engine::chooseLive)
        else if (chosen == 2 && safe->onState != nullptr)             safe->onState (id, false);
        else if (chosen == 3 && safe->onAskToRemove != nullptr)       safe->onAskToRemove (id);
    });
}

//==============================================================================
// CHOOSING A PLUGIN (T5, T6)
void GearSidebar::choosePlugin (const PluginDescription& wanted)
{
    changePlugin (shownId, wanted);
}

void GearSidebar::chooseNoPlugin()
{
    changePlugin (shownId, {});
}

void GearSidebar::putBack()
{
    if (auto* m = instrument(); m != nullptr && ! m->kept.empty())
        changePlugin (shownId, m->kept.front().plugin);
}

/** Nothing is asked: the engine keeps the settings of the one that goes, and gives a plugin it has had before its own
    back (Engine::choosePlugin). */
void GearSidebar::changePlugin (int id, std::optional<PluginDescription> wanted)
{
    auto* c = engine.find (id);

    if (c == nullptr)
        return;

    if (recording())
    {
        if (say != nullptr) say (notWhileRecording);
        return;
    }

    const auto hadInput = c->inputChannel >= 0;
    const auto gone = c->plugin ? c->plugin->name : String();

    if (! engine.choosePlugin (*c, wanted ? &*wanted : nullptr))
        return;

    const auto whose = needs::possessive (engine, *c);

    if (wanted)
    {
        // The engine starts an amp on input 1. Not when somebody else plays into that one: then it stays to be chosen, in orange
        if (! hadInput && c->inputChannel >= 0)
            for (auto* other : engine.members)
                if ((other->ownerId != 0 ? other->ownerId : other->id) != (c->ownerId != 0 ? c->ownerId : c->id)
                    && ! other->isInstrumentPlugin() && (other->inputChannel == c->inputChannel || other->inputRight == c->inputChannel))
                {
                    engine.setInput (*c, -1);
                    break;
                }

        // played over MIDI with no device chosen: the only one there is, or all of them (as Add player always did)
        if (wanted->isInstrument && c->midiInput.isEmpty())
            if (const auto devices = engine.midiInputNames(); ! devices.isEmpty())
                engine.setMidiInput (*c, devices.size() == 1 ? devices[0] : String (Member::everyMidiDevice));
    }

    engine.touch();
    changedId = c->id;   // (said on the card and in the list, where the person is looking: the foot shows what is under the pointer)
    changedTo = wanted ? wanted->name : String();

    if (say != nullptr)
    {
        const auto keeps = ! c->kept.empty() && gone.isNotEmpty() && c->kept.front().plugin.name == gone;
        say (whose + (wanted ? " now " + String (needs::isMany (engine, *c) ? "play" : "plays") + " through " + wanted->name + "."
                             : " " + needs::isOrAre (engine, *c) + " without a plugin now: the plain sound.")
             + (keeps ? " " + gone + "'s settings are kept." : String()));
    }

    lay();
}

void GearSidebar::showHeadphonesMenu (Rectangle<int> screenArea)
{
    auto* p = player();

    if (p == nullptr)
        return;

    // who plays from an output already: any overlap counts, a pair holds two single outputs
    const auto channels = [] (int code) { const auto c = Engine::firstChannelOf (code); return Range<int> (c, c + (Engine::isStereoOutput (code) ? 2 : 1)); };
    const auto whoAt = [&] (int code)
    {
        StringArray names;

        if (engine.mainOutput >= 0 && channels (code).intersects (channels (engine.mainOutput)))
            names.add ("Main mix");

        for (auto* m : engine.members)
            if (m->ownerId == 0 && m != p && m->mixOutput >= 0 && channels (code).intersects (channels (m->mixOutput)))
                names.add (m->name);

        return names.isEmpty() ? String ("free") : names.joinIntoString (", ");
    };

    PopupMenu menu;
    menu.addItem (1, "No headphones", true, p->mixOutput < 0);
    const auto choices = engine.outputChoices();

    if (p->mixOutput >= 0 && ! choices.contains (p->mixOutput))   // (what was chosen stays chosen: it works again when its interface is back)
        menu.addItem (p->mixOutput + 2, Engine::outputName (p->mixOutput) + ", not connected", false, true);

    for (const auto stereo : { true, false })
    {
        auto first = true;

        for (const auto code : choices)
            if (Engine::isStereoOutput (code) == stereo)
            {
                if (std::exchange (first, false))
                {
                    menu.addSeparator();

                    if (! stereo)
                        menu.addSectionHeader ("One output: the same sound in both ears");
                }

                PopupMenu::Item i (Engine::outputName (code));
                i.itemID = code + 2;
                i.isTicked = code == p->mixOutput;
                i.shortcutKeyDescription = whoAt (code);
                menu.addItem (i);
            }
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea).withMinimumWidth (screenArea.getWidth()), [safe = SafePointer<GearSidebar> (this), id = p->id] (int chosen)
    {
        if (safe != nullptr && chosen > 0)
            if (auto* c = safe->engine.find (id))
            {
                safe->engine.setMixOutput (*c, chosen - 2);
                safe->engine.touch();
                safe->lay();
            }
    });
}

void GearSidebar::openMenu (needs::Fix fix)
{
    if (fix == needs::Fix::plugin)
        return showPlugins();

    showPlayer();

    const String key = fix == needs::Fix::headphones ? "headphones" : "input";
    opened = key;
    areaOf (key);   // (scrolled into view first, so that the menu opens beside its field)

    for (auto* i : items)
        if (i->getName() == key && i->isEnabled())
            return i->press (*i);
}

Rectangle<int> GearSidebar::areaOf (const String& key)
{
    for (auto* i : items)
        if (i->getName() == key)
        {
            const auto b = i->getBounds();

            if (b.getBottom() + 12 > port.getViewPositionY() + port.getHeight() || b.getY() < port.getViewPositionY())
                port.setViewPosition (0, jmax (0, b.getBottom() + 60 - port.getHeight()));

            return i->getScreenBounds();
        }

    return getScreenBounds();
}

//==============================================================================
// LAYING THE PAGE
void GearSidebar::refresh()   { lay(); }

void GearSidebar::tick()
{
    gone.clear();   // (no click of theirs can still be running)
    auto* m = instrument();

    if (m == nullptr || ! isVisible())
        return;

    const auto now = m->standby ? 0.0f : ui::meterPosition (m->sendLevel);
    const auto held = peak.update (now);

    if (meterAt >= 0 && (std::abs (now - level) > 0.002f || ! approximatelyEqual (held, shownPeak)))
    {
        level = now;
        shownPeak = held;
        body->repaint (body->meterArea());
    }

    if (settingUp() && ! heard && now > 0.2f)   // (about -48 dB: a note, not the noise of an open input)
    {
        heard = true;
        lay();
    }

    if (++ticks % 10 == 0)   // (a load that ended, a level or a name from a phone: nobody tells)
        lay();
}

/** What the sound is now, as far as it is chosen here: while this stays the same, "The sound is the same." is true. */
String GearSidebar::soundNow() const
{
    auto* m = instrument();

    if (m == nullptr)
        return {};

    const auto preset = presetOf != nullptr ? presetOf (*m) : Preset();
    return (m->plugin ? m->plugin->createIdentifierString() : String()) + "|" + preset.name + (preset.edited ? "*" : "") + "|" + (ampText != nullptr ? ampText (*m) : String());
}

void GearSidebar::lay()
{
    // (whoever changed it: here, the header, a phone)
    if (lookSaid.isNotEmpty() && soundNow() != lookSaidFor)
        lookSaid.clear();

    if (auto* m = instrument(); changedId != 0 && (m == nullptr || m->id != changedId || (m->plugin ? m->plugin->name : String()) != changedTo))
        changedId = 0;

    const auto run = [this] (bool make)
    {
        making = make;
        writing.clear();
        y = 0;
        meterAt = -1;

        switch (page)
        {
            case Page::player:    layPlayer(); break;
            case Page::plugins:   layPlugins(); break;
            case Page::add:       layAdd(); break;
        }
    };

    run (false);

    if (writing != signature)
    {
        signature = writing;

        for (auto* i : items)
            body->removeChildComponent (i);

        while (! items.isEmpty())
            gone.add (items.removeAndReturn (0));

        drawn.clear();
        nameShown = false;
        run (true);
        making = false;
        name.setVisible (nameShown);
        body->setSize (width - 1, y);
        body->repaint();
        repaint();
        resized();
    }

    if (auto* p = player(); p != nullptr && ! name.hasKeyboardFocus (true) && name.getText() != p->name)
        name.setText (p->name, dontSendNotification);
}

GearSidebar::Item& GearSidebar::item (const String& key, Rectangle<int> area, const String& text, Look look, std::function<void (Item&)> press, const String& help)
{
    writing << key << "|" << text << "|" << area.toString() << "|" << (look.enabled ? 1 : 0) << (look.warn ? 1 : 0) << (look.on ? 1 : 0) << (look.primary ? 1 : 0) << "|" << help << "\n";

    if (! making)
    {
        if (unmade == nullptr)
            unmade = std::make_unique<Item> ("unmade");

        return *unmade;
    }

    auto* i = items.add (new Item (key));
    i->look = look;
    i->text = text;
    i->press = press == nullptr ? nullptr : std::function<void (Item&)> ([this, press = std::move (press)] (Item& pressed)
    {
        if (name.hasKeyboardFocus (true))   // (a press elsewhere ends the typing: Space and R are the band's again, not letters of the name)
            name.giveAwayKeyboardFocus();

        switchSaid.clear();   // (the switch notice stays until the next action: U2)
        movedSaid.clear();    // (and the move's line on the adding page: R4)
        press (pressed);
    });
    i->setEnabled (look.enabled);
    i->setBounds (area);
    i->setTitle (text);
    i->setMouseCursor (look.enabled ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    ui::setHelp (*i, text.trimCharactersAtEnd (".") + ".", look.enabled || ! recording() ? (help) : notWhileRecording);
    body->addAndMakeVisible (i);
    return *i;
}

void GearSidebar::words (Rectangle<int> area, const String& text, Font font, Colour colour, Justification where, int lines)
{
    writing << text << "|" << area.toString() << "|" << colour.toString() << "\n";

    if (making)
        drawn.push_back ([=] (Graphics& g)
        {
            g.setFont (font);
            g.setColour (colour);

            if (lines > 1)   g.drawFittedText (text, area, where, lines, 1.0f);
            else             g.drawText (text, area, where, true);
        });
}

void GearSidebar::ground (Rectangle<int> area, Colour fill, Colour edge)
{
    writing << "g" << area.toString() << fill.toString() << "\n";

    if (making)
        drawn.push_back ([=] (Graphics& g)
        {
            g.setColour (fill);
            g.fillRoundedRectangle (area.toFloat(), ui::corner);
            g.setColour (edge);
            g.drawRoundedRectangle (area.toFloat().reduced (0.5f), ui::corner, 1.0f);
        });
}

void GearSidebar::picture (Rectangle<int> area, const String& gearItem)
{
    writing << "p" << gearItem << "\n";

    if (making)
        drawn.push_back ([=] (Graphics& g) { gear::drawCutout (g, area, gearItem); });
}

void GearSidebar::rule()
{
    y += 10;
    const auto at = y;

    if (making)
        drawn.push_back ([at] (Graphics& g) { g.setColour (ui::lineDark); g.fillRect (0, at, width, 1); });

    y += 9;
}

void GearSidebar::heading (const String& text, const String& action, std::function<void (Item&)> press, const String& help)
{
    words ({ margin, y, inner, 18 }, text, ui::heading(), ui::text1);

    if (action.isNotEmpty())
    {
        const auto w = widthOf (action, ui::small());
        Look look;
        look.enabled = ! recording();
        look.link = true;
        auto& i = item (action, { margin + inner - w, y, w, 18 }, action, look, std::move (press), help);
        i.justification = Justification::centredRight;
    }

    y += 24;
}

void GearSidebar::menuRow (const String& key, const String& caption, const String& text, Look look, std::function<void (Item&)> press, const String& help)
{
    look.menu = true;
    const auto indent = caption.isEmpty() ? 0 : 84;

    if (caption.isNotEmpty())
        words ({ margin, y, indent - 6, ui::controlHeight }, caption, ui::body(), ui::text2);

    item (key, { margin + indent, y, inner - indent, ui::controlHeight }, text, look, std::move (press), help);
    y += ui::controlHeight + 6;
}

/** The same words as the warning line's link (PlayerNeeds): a drum kit, a keyboard, an input. */
static String chooseWhat (const Member& m)
{
    return ! m.isInstrumentPlugin() ? "Choose an input" : m.type == InstrumentType::drums ? "Choose your electronic kit" : m.type == InstrumentType::keys ? "Choose your keyboard" : "Choose a MIDI device";
}

/** The bar at the top: recording, what a new player still lacks (each word goes to its field), or that they are ready. */
void GearSidebar::layBar()
{
    auto* p = player();
    auto* m = instrument();

    if (recording())
    {
        ground ({ 0, 0, width - 1, 30 }, ui::bg4);
        words ({ margin, 0, inner, 30 }, "Recording. Press Stop to change gear.", ui::body(), ui::text1);
        y = 38;
        return;
    }

    if (! settingUp() || p == nullptr || m == nullptr)
    {
        y = 10;
        return;
    }

    struct Part { String text; needs::Fix fix; };
    std::vector<Part> lacks;

    if (wantsPlugin (*m))                                                       lacks.push_back ({ "a plugin", needs::Fix::plugin });
    if (studio::Studio::notChosen (*m).isNotEmpty() && ! (wantsPlugin (*m) && (m->type == InstrumentType::drums || m->type == InstrumentType::keys)))
        lacks.push_back ({ chooseWhat (*m).fromFirstOccurrenceOf (" ", false, false), needs::Fix::input });
    if (needs::ears (engine, *p) != needs::Ears::fine)                          lacks.push_back ({ "headphones", needs::Fix::headphones });

    const auto ready = lacks.empty() && heard;
    const auto tall = 62;
    ground ({ 0, 0, width - 1, tall }, ready ? Colour (0xff1d3324) : amberGround);

    if (! lacks.empty())
    {
        // "Choose a plugin, an input and headphones.": the last three are links
        auto x = margin;
        const auto font = ui::body();
        const auto put = [&] (const String& text) { const auto w = widthOf (text, font); words ({ x, 6, w + 4, 22 }, text, font, amber); x += w; };
        put ("Choose ");

        for (size_t i = 0; i < lacks.size(); ++i)
        {
            if (i > 0)
                put (i + 1 == lacks.size() ? " and " : ", ");

            const auto w = widthOf (lacks[i].text, font);
            Look look;
            look.link = look.warn = true;
            auto& link = item ("lacks " + lacks[i].text, { x, 6, w, 22 }, lacks[i].text, look, [this, fix = lacks[i].fix] (Item&) { openMenu (fix); }, "Click: go to it");
            link.font = font;
            x += w;
        }

        put (".");
    }
    else
    {
        words ({ margin, 6, inner, 22 }, ready ? p->name + " is ready to play." : String ("Play something: the bar should move."), ui::body(), ready ? ui::text1 : amber);
    }

    Look look;
    look.primary = ready;
    const String text = ready ? "Done" : "Finish later";
    const auto w = widthOf (text, ui::strong()) + 24;
    item ("finish", { margin, 32, w, ui::controlHeight }, text, look, [this] (Item&)
    {
        finishAdding();

        if (onFinished != nullptr)
            onFinished();
    }, ready ? "Back to the live room." : p->name + " stays in the band. What is missing is shown in orange until it is chosen.");
    y = tall + 10;
}

/** "The sound changed: Archetype Nolly X.", and the way back with what it brings back, all in sight. The list says it only after
    a change; the card offers the way back for as long as there is one. */
void GearSidebar::layChanged (const Member& m)
{
    if (changedId == m.id)
    {
        words ({ margin, y, inner, 18 }, "The sound changed: " + (changedTo.isNotEmpty() ? changedTo : String ("no plugin")) + ".", ui::small(), ui::text1);
        y += 19;
    }

    if (! m.kept.empty())
    {
        const auto text = "Put " + m.kept.front().plugin.name + " back";
        const String with = "with the settings it had";
        const auto w = jmin (inner, widthOf (text, ui::small()));
        const auto beside = w + 6 + widthOf (with, ui::small()) <= inner;
        Look link;
        link.link = true;
        link.enabled = ! recording();
        item ("put back", { margin, y, w, 18 }, text, link, [this] (Item&) { putBack(); }, "With the settings it had.");
        words (beside ? Rectangle<int> (margin + w + 6, y, inner - w - 6, 18) : Rectangle<int> (margin, y + 17, inner, 18), with, ui::small(), ui::text3);
        y += beside ? 24 : 41;
    }
    else if (changedId == m.id)
    {
        y += 5;
    }
}

//==============================================================================
// AMP PICTURE (Design/03-stage.md revision V, V2 to V13; mockup Design/mockups/amp-looks.html frames A to F): which amp and
// pedals stand in the room for a guitar or bass. Only a picture. It sets nothing but Engine::setAmpLook and setAmpShown
// (and Tone King's colour, through the Stage's own menu, unchanged); every word in it is what the room draws now.
namespace
{
/** "nam_<head>_<cab>" read back into its two words; both empty for anything else. */
std::pair<String, String> stackWords (const looks::Rig& rig)
{
    for (const auto& item : rig.amp)
        if (item.startsWith ("nam_"))
        {
            const auto rest = item.fromFirstOccurrenceOf ("nam_", false, false);
            return { rest.upToFirstOccurrenceOf ("_", false, false), rest.fromFirstOccurrenceOf ("_", false, false) };
        }

    return {};
}

String pedalWords (int n)   { return n <= 0 ? String ("no pedals") : n == 1 ? String ("1 pedal") : String (n) + " pedals"; }

/** The short name of a look-alike's plugin, as the folded row says it ("Matches the plugin (Tone King)"). */
String shortPluginName (const Member& m)
{
    return m.followsToneKing() ? String ("Tone King") : m.followsNolly() ? String ("Nolly") : m.followsDarkglass() ? String ("Darkglass")
         : m.plugin ? m.plugin->name : String();
}

/** One button of a row of them (.lr-btngroup of .lr-btn): lit is what the room draws (V5). Grey: the amp is hidden (V8). */
std::function<void (Graphics&, Rectangle<int>, bool)> segment (const String& text, bool on, bool grey, bool enabled)
{
    return [text, on, grey, enabled] (Graphics& g, Rectangle<int> r, bool over)
    {
        const auto live = enabled && ! grey;
        const auto b = r.toFloat();
        g.setColour (on ? (live ? (over ? ui::litHover : ui::lit) : ui::bg5) : ! live ? ui::bg3 : over ? ui::bg5 : ui::bg4);   // (grey and lit: still read as the one drawn)
        g.fillRect (b);
        g.setColour (ui::lineCtl);
        g.drawRect (b, 1.0f);
        g.setFont (on ? ui::strong() : ui::small());
        g.setColour (on ? (live ? ui::textOnLit : ui::text2) : live ? ui::text1 : ui::textOff);
        g.drawText (text, r.reduced (2, 0), Justification::centred, true);
    };
}
}

int GearSidebar::wrapped (Rectangle<int> area, const String& before, const String& link, const String& after, Colour colour, bool draw,
                          std::function<void (Item&)> press, const String& linkHelp, bool linkEnabled)
{
    // greedy, word by word; the link is one piece that is never broken, with what follows it ("." ) kept on its line
    const auto font = ui::small();
    const auto lineHeight = 16, space = widthOf (" ", font);
    struct Piece { String text; bool link = false; };
    std::vector<Piece> pieces;

    for (const auto& w : StringArray::fromTokens (before, " ", ""))
        if (w.isNotEmpty())
            pieces.push_back ({ w, false });

    if (link.isNotEmpty())
        pieces.push_back ({ link, true });

    struct Placed { String text; bool link; int line, x; };
    std::vector<Placed> placed;
    auto line = 0, x = 0;

    for (size_t i = 0; i < pieces.size(); ++i)
    {
        const auto w = widthOf (pieces[i].text, font) + (pieces[i].link ? widthOf (after, font) : 0);

        if (x > 0 && x + space + w > area.getWidth())
        {
            ++line;
            x = 0;
        }

        placed.push_back ({ pieces[i].text, pieces[i].link, line, x + (x > 0 ? space : 0) });
        x += (x > 0 ? space : 0) + w;
    }

    if (link.isEmpty() && after.isNotEmpty() && ! placed.empty())
        placed.back().text << after;

    if (draw)
    {
        // the words of each line in one run, up to the link
        for (int l = 0; l <= line; ++l)
        {
            String run;
            auto from = -1;

            for (auto& p : placed)
                if (p.line == l && ! p.link)
                {
                    if (from < 0)
                        from = p.x;

                    run << (run.isEmpty() ? "" : " ") << p.text;
                }

            if (run.isNotEmpty())
                words ({ area.getX() + from, area.getY() + l * lineHeight, area.getWidth() - from, lineHeight }, run, font, colour);
        }

        for (auto& p : placed)
            if (p.link)
            {
                Look look;
                look.link = true;
                look.enabled = linkEnabled;
                // (18 high, as every link here: its underline is drawn 8 under the middle)
                auto& i = item (p.text, { area.getX() + p.x, area.getY() + p.line * lineHeight - 1, widthOf (p.text, font), 18 }, p.text, look, std::move (press), linkHelp);
                i.font = font;
                words ({ area.getX() + p.x + widthOf (p.text, font) - 1, area.getY() + p.line * lineHeight, widthOf (after, font) + 2, lineHeight }, after, font, colour);
            }
    }

    return placed.empty() ? 0 : line + 1;
}

void GearSidebar::ampPictureChanged (bool changed)
{
    if (! changed)
        return;   // (refused: during a take the row is grey and says why)

    lookSaid = "Only the picture changed. The sound is the same.";
    lookSaidFor = soundNow();
    changedId = 0;
    lay();
}

int GearSidebar::layAmpPicture (const Member& c, int top, bool draw)
{
    if (c.type != InstrumentType::guitar && c.type != InstrumentType::bass)
        return 0;   // (keys, drums, a microphone, an audio source: nothing, as before: V2)

    const auto x0 = margin + 4, w = inner - 8;
    const auto cid = c.id;
    const auto free = ! recording();
    auto yy = top;

    // --- Direct: no amp in this sound, said in grey, not a control (V2)
    if (! c.plugin)
    {
        if (draw)
        {
            words ({ x0, yy, 80, ui::controlHeight }, "Amp picture", ui::body(), ui::text2);
            const String none = "none (no amp in this sound)";
            Look look;
            auto& i = item ("amp picture", { x0 + 84, yy, w - 84, ui::controlHeight }, none, look, nullptr, "This sound has no amp, so no amp stands at this place.");
            i.paintIt = [none] (Graphics& g, Rectangle<int> r, bool) { g.setFont (ui::small()); g.setColour (ui::text3); g.drawText (none, r, Justification::centredLeft, true); };
            i.setMouseCursor (MouseCursor::NormalCursor);
            ui::setHelp (i, "Amp picture: none.", "This sound has no amp, so no amp stands at this place.");
        }

        return ui::controlHeight + 2;
    }

    const auto shown = c.amp != noAmp;
    const auto rig = looks::rigIfShown (c);   // (what the room draws; hidden: what Hide amp would bring back, shown grey: V8)
    const auto asked = looks::askedFor (c);
    const auto stack = stackWords (rig);
    const auto headNow = stack.first, cabNow = stack.second;
    const auto following = c.ampHead.isEmpty() && c.ampCab.isEmpty();
    const auto open = ampOpenFor == cid;
    const auto whose = needs::possessive (engine, c);
    auto* owner = c.ownerId != 0 ? engine.find (c.ownerId) : &c;
    const auto ownerName = owner != nullptr ? owner->name : String ("Their");
    const auto pluginName = c.plugin->name;
    const auto builtIn = rig.boardKind == "real";
    const auto pedalsNow = c.ampBoard == "none" ? 0 : builtIn ? asked.pedals : rig.board.startsWith ("nam_board_") ? rig.board.getTrailingIntValue() : 0;
    const auto drawn = shown && ! rig.amp.isEmpty() ? rig.amp[0] : String();
    const auto summary = ! shown ? String ("No amp")
                       : ! rig.generic ? "Matches the plugin (" + shortPluginName (c) + ")"
                       : amp::lookWords (headNow) + dot + amp::lookWords (cabNow) + dot + pedalWords (pedalsNow);
    const String hiddenWords = "The amp is hidden. Click Hide amp to show it again.";

    // --- folded: the caption over one field, the stack's cut-out, what the room draws in words, and Change (V3)
    if (draw)
    {
        writing << "amp picture " << drawn << "\n";
        words ({ x0, yy, w, 16 }, "Amp picture", ui::small(), ui::text2);
        Look look;
        look.enabled = free;
        look.on = open;
        auto& field = item ("amp picture", { x0, yy + 16, w, 26 }, summary, look, [this, cid] (Item&) { ampOpenFor = ampOpenFor == cid ? 0 : cid; lay(); },
                            "Which amp and pedals stand in the room for " + whose + ". Picture only: the sound is the same." + dot + (open ? "Click: done" : "Click: change"));
        field.setTitle ("Amp picture, " + summary.replace (dot, ", ").replace (" x ", " by ") + ". " + (open ? "Done" : "Change"));
        ui::setHelp (field, "Amp picture.", free ? field.getProperties()[ui::helpTextId].toString() : notWhileRecording);
        field.paintIt = [drawn, summary, open, free] (Graphics& g, Rectangle<int> r, bool over)
        {
            const auto box = r.toFloat().reduced (0.5f);
            g.setColour (! free ? ui::bg3 : over ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (box, ui::corner);
            g.setColour (ui::lineCtl);
            g.drawRoundedRectangle (box, ui::corner, 1.0f);
            auto a = r.reduced (3, 2);

            if (drawn.isNotEmpty())
            {
                Graphics::ScopedSaveState state (g);

                if (! free)
                    g.setOpacity (0.4f);

                gear::drawCutout (g, a.removeFromLeft (32), drawn);
                a.removeFromLeft (8);
            }
            else
            {
                a.removeFromLeft (5);
            }

            const String change = open ? "Done" : "Change";
            const auto cw = widthOf (change, ui::small());
            auto right = a.removeFromRight (cw + 6).withTrimmedRight (6);
            g.setFont (ui::small());
            g.setColour (free ? ui::text1 : ui::textOff);
            g.drawText (change, right, Justification::centredRight, false);
            g.fillRect (right.getRight() - cw, right.getCentreY() + 7, cw, 1);
            g.setFont (ui::body());
            g.setColour (free ? ui::text1 : ui::textOff);
            g.drawText (summary, a.withTrimmedRight (6), Justification::centredLeft, true);
        };
    }

    yy += 16 + 26 + 2;

    if (! open)
        return yy - top;

    // --- open: the picker (V4)
    yy += 4;

    if (draw)
        words ({ x0, yy, w, 16 }, "Picture only: the sound is the same.", ui::small(), ui::text3);

    yy += 18;

    if (shown && ! rig.generic)   // a look-alike stands: no head or cab is lit, so say what is drawn instead (V5)
    {
        const auto colour = c.followsToneKing() && ampText != nullptr ? ampText (c) : String();
        const auto now = "Now: " + pluginName + "'s own amp" + (colour.isNotEmpty() ? ", " + colour : String()) + ". Choose a head or cab to use one of ours.";
        yy += wrapped ({ x0, yy, w, 0 }, now, {}, {}, ui::text3, draw) * 16 + 4;
    }

    const auto xr = x0 + 72, wr = w - 72;
    const auto grey = ! shown;

    const auto clicked = [this, cid, hiddenWords] (std::function<bool (Member&)> act)
    {
        return [this, cid, hiddenWords, act] (Item&)
        {
            if (auto* t = engine.find (cid))
            {
                if (t->amp == noAmp)   // (a grey part: the amp is hidden, V8)
                {
                    if (say != nullptr)
                        say (hiddenWords);

                    return;
                }

                ampPictureChanged (act (*t));
            }
        };
    };

    const auto group = [&] (const String& keyPrefix, Rectangle<int> area, const StringArray& texts, const StringArray& values, int lit,
                            std::function<bool (Member&, const String&)> act, std::function<std::pair<String, String> (int)> help)
    {
        if (! draw)
            return;

        const auto n = texts.size();
        const auto each = area.getWidth() / n;

        for (int i = 0; i < n; ++i)
        {
            Look look;
            look.enabled = free;
            look.on = i == lit;
            const auto x = area.getX() + i * each;
            const auto right = i == n - 1 ? area.getRight() : x + each + 1;
            const auto value = values[i];
            const auto [title, words_] = help (i);
            auto& b = item (keyPrefix + " " + (value.isEmpty() ? texts[i].toLowerCase() : value), { x, area.getY(), right - x, area.getHeight() }, texts[i], look,
                            clicked ([act, value, on = i == lit] (Member& t) { return ! on && act (t, value); }), grey ? hiddenWords : words_);
            b.paintIt = segment (texts[i], i == lit, grey, free);
            b.setTitle (keyPrefix.substring (0, 1).toUpperCase() + keyPrefix.substring (1) + ", " + texts[i].replace (" x ", " by ") + (i == lit ? ", shown" : ""));

            if (free)
                ui::setHelp (b, title, grey ? hiddenWords : words_);
        }
    };

    // the stack, in its well; empty while the amp is hidden
    if (draw)
    {
        if (drawn.isNotEmpty())
        {
            picture ({ x0, yy, 64, 48 }, drawn);
        }
        else
        {
            ground ({ x0, yy, 64, 48 }, ui::bg3);
            words ({ x0 + 4, yy, 56, 48 }, "No amp in the room", ui::small(), ui::text3, Justification::centred, 2);
        }
    }

    // Head and Cab: lit is what the room draws; a click on another stores both parts as drawn now, so Matches turns off (V5, V9)
    const auto heads = amp::headLooks(), cabs = amp::cabLooks();
    StringArray headWords, cabWords;

    for (auto& h : heads)   headWords.add (amp::lookWords (h));
    for (auto& k : cabs)    cabWords.add (amp::lookWords (k));

    const auto follows = rig.follows == "sound" ? String ("Matches the amp sound") : rig.follows == "plugin" ? String ("Matches the plugin") : String();
    const auto choose = String ("Picture only: the sound is the same.") + dot + "Click: choose it" + (following && follows.isNotEmpty() ? ". " + follows + " turns off." : String());

    if (draw)
    {
        words ({ xr, yy, 34, 22 }, "Head", ui::small(), ui::text2);
        words ({ xr, yy + 26, 34, 22 }, "Cab", ui::small(), ui::text2);
    }

    group ("head", { xr + 34, yy, wr - 34, 22 }, headWords, heads, rig.generic ? heads.indexOf (headNow) : -1,
           [this, cab = cabNow] (Member& t, const String& h) { return engine.setAmpLook (t, h, cab, t.ampBoard); },
           [&] (int i) { return std::pair<String, String> (headWords[i] + ".", rig.generic && heads[i] == headNow ? String ("Picture only: the sound is the same.") : choose); });
    group ("cab", { xr + 34, yy + 26, wr - 34, 22 }, cabWords, cabs, rig.generic ? cabs.indexOf (cabNow) : -1,
           [this, head = headNow] (Member& t, const String& k) { return engine.setAmpLook (t, head, k, t.ampBoard); },
           [&] (int i) { return std::pair<String, String> (cabWords[i] + ".", rig.generic && cabs[i] == cabNow ? String ("Picture only: the sound is the same.") : choose); });
    yy += 52;

    // Hide amp under the stack; the following choice beside it, where there is something to follow (V6, V8)
    if (draw)
    {
        Look look;
        look.enabled = free;
        look.on = ! shown;
        auto& hide = item ("hide amp", { x0, yy, 64, 22 }, "Hide amp", look, [this, cid] (Item&)
        {
            if (auto* t = engine.find (cid))
                ampPictureChanged (engine.setAmpShown (*t, t->amp == noAmp));
        }, "No amp or pedals stand in the room for " + whose + ". The sound is the same." + dot + (shown ? "Click: hide" : "Click: show the amp"));
        hide.paintIt = segment ("Hide amp", ! shown, false, free);
        hide.setTitle (String ("Hide amp, ") + (shown ? "off" : "on"));

        if (follows.isNotEmpty())
        {
            Look m;
            m.enabled = free;
            m.on = following;
            auto& toggle = item ("matches", { xr, yy, wr, 22 }, follows, m, clicked ([this, on = following] (Member& t) { return ! on && engine.setAmpLook (t, {}, {}, t.ampBoard); }),
                                 grey ? hiddenWords
                                      : (rig.follows == "sound" ? "The head and cab follow the amp sound and the cab " + ownerName + " has loaded."
                                                                : "The amp looks like the one in " + pluginName + ".") + (following ? String() : dot + "Click: follow again"));
            toggle.paintIt = segment (follows, following, grey, free);
            toggle.setTitle (follows + (following ? ", on" : ", off"));
        }
    }

    yy += 26;

    // Tone King's colours, while the look follows the plugin: today's menu, unchanged (V6)
    if (c.followsToneKing() && following && ampText != nullptr)
    {
        if (draw)
        {
            words ({ xr, yy, 70, 22 }, "Amp colour", ui::small(), ui::text2);
            Look menu;
            menu.menu = true;
            menu.enabled = free;
            item ("amp colour", { xr + 70, yy, wr - 70, 22 }, ampText (c), menu, [this, cid] (Item& i) { if (onAmpMenu != nullptr) onAmpMenu (cid, i.getScreenBounds()); },
                  "How the amp looks in the room. The sound does not change." + dot + "Click: choose");
        }

        yy += 26;
    }

    // The pedals: what the row offers is which board the room draws (V7)
    const auto picture_ = rig.boardKind == "picture";

    if (draw)
        words ({ x0, yy, 64, 22 }, "Pedals", ui::small(), ui::text2);

    if (picture_)
    {
        const StringArray texts { "None", "1", "2", "3", "4" }, values { "none", "1", "2", "3", "4" };
        group ("pedals", { xr, yy, wr, 22 }, texts, values, c.ampBoard == "none" ? 0 : jlimit (1, 4, pedalsNow),
               [this] (Member& t, const String& v) { return engine.setAmpLook (t, t.ampHead, t.ampCab, v); },
               [&] (int i) { return std::pair<String, String> (i == 0 ? String ("No pedals.") : pedalWords (i).substring (0, 1).toUpperCase() + pedalWords (i).substring (1) + ".",
                                                               "Just a picture. Your pedals are inside " + pluginName + "." + dot + (i == 0 ? String ("Click: show none") : "Click: show " + String (i))); });
    }
    else
    {
        group ("pedals", { xr, yy, wr, 22 }, { "Shown", "None" }, { "", "none" }, c.ampBoard == "none" ? 1 : 0,   // (Shown only clears a "none")
               [this] (Member& t, const String& v) { return engine.setAmpLook (t, t.ampHead, t.ampCab, v); },
               [&] (int i) { return std::pair<String, String> (i == 0 ? "Shown." : "None.", i == 0 ? (builtIn ? "The pedals on " + ownerName + "'s board, as on the Pedals page." : String ("The pedalboard that goes with the plugin's amp."))
                                                                                                 : String ("No pedals stand in the room. The sound is the same.")); });
    }

    yy += 26;

    // ...and the line under them: a picture only, or the player's real board (V7)
    if (picture_)
    {
        yy += wrapped ({ xr, yy, wr, 0 }, "Just a picture. Your pedals are inside " + pluginName + ".", {}, {}, ui::text3, draw) * 16 + 2;
    }
    else if (builtIn && c.processor() != nullptr)
    {
        const auto openPedals = [this, cid] (Item&)
        {
            if (auto* t = engine.find (cid))
            {
                engine.showPluginPage (*t, PluginPage::pedals);

                if (onOpenPlugin != nullptr)
                    onOpenPlugin (cid);
            }
        };
        const auto before = asked.pedals > 0 ? "The " + (asked.pedals == 1 ? String ("one pedal") : pedalWords (asked.pedals)) + " on " + ownerName + "'s board, as on the"
                                             : ownerName + "'s board is empty, so no pedals stand here. Add them on the";
        yy += wrapped ({ xr, yy, wr, 0 }, before, "Pedals page", ".", ui::text3, draw, openPedals, "Where the pedals on the board are chosen." + dot + "Click: open it") * 16 + 2;
    }

    return yy - top;
}

void GearSidebar::layPlayer()
{
    auto* m = instrument();
    auto* p = player();

    if (m == nullptr || p == nullptr)
        return;

    const auto id = m->id, playerId = p->id;
    const auto free = ! recording();
    layBar();

    const auto nameField = [this]
    {
        words ({ margin, y, 78, ui::controlHeight }, "Name", ui::body(), ui::text2);

        if (making)
        {
            name.setBounds (margin + 84, y, inner - 84, ui::controlHeight);
            nameShown = true;
        }

        y += ui::controlHeight + 6;
    };

    if (settingUp())
    {
        nameField();
        rule();
    }

    // --- Instruments
    heading ("Instruments", "+ Add instrument", [this, playerId] (Item& i) { if (onAddInstrumentMenu != nullptr) onAddInstrumentMenu (playerId, i); },
             "A microphone, an audio source or another instrument for " + p->name + "." + dot + "Click: choose");

    for (auto* c : engine.members)
        if (c->id == playerId || c->ownerId == playerId)
        {
            const auto cid = c->id;
            const auto chosen = cid == id;
            const auto top = y;
            const auto looks = chosen ? gear::looksFor (*c) : Array<int>();
            const auto hasLooks = looks.size() > 1;
            const auto ampTall = chosen ? layAmpPicture (*c, 0, false) : 0;   // (Amp picture: its height first, for the row's ground)
            const auto said = chosen && (hasLooks || ampTall > 0) && lookSaid.isNotEmpty();
            const auto note = chosen && notShownNote != nullptr ? notShownNote (*c) : String();
            const auto tall = 44 + (hasLooks ? 22 + 62 + 6 : 0) + (ampTall > 0 ? (hasLooks ? 0 : 22) + ampTall + 4 : 0) + (said ? 20 : 0) + (note.isNotEmpty() ? 36 : 0);
            const Rectangle<int> box { margin - 4, top, inner + 8, tall };

            if (chosen)
                ground (box, ui::selRow, ui::sel.withAlpha (0.45f));

            const auto title = engine.instrumentName (*c);
            const auto why = needs::shortWords (engine, *c);
            const auto under = c->standby ? String ("standby") : why.isNotEmpty() ? why : needs::soundName (*c);
            const auto state = c->standby ? String ("Make live") : String ("Live");   // (a click on the row makes it live: Engine::chooseLive; U2's link)
            const auto stateWidth = widthOf (state, ui::small());
            const auto art = stage::itemFor (*c);
            const auto wrong = needs::isProblem (needs::whatIsWrong (engine, *c)) && ! c->standby;
            Look look;
            look.on = chosen;
            auto& row = item ("instrument " + String (cid), box.withHeight (44), title, look,
                              [this, cid] (Item&) { if (onSelect != nullptr) onSelect (cid); },
                              under + (c->standby ? ", on standby." : ", live.") + (chosen ? String() : c->standby ? dot + "Click: make it live (the others go to standby)" : dot + "Click: show its gear")
                                  + dot + "Right-click: rename, standby, remove");
            row.menu = [this, cid] { showRowMenu (cid); };
            row.paintIt = [title, under, state, stateWidth, art, chosen, wrong, standby = c->standby] (Graphics& g, Rectangle<int> r, bool over)
            {
                if (over && ! chosen)
                {
                    g.setColour (ui::bg3);
                    g.fillRoundedRectangle (r.toFloat(), ui::corner);
                }

                r = r.reduced (5, 4);
                gear::drawCutout (g, r.removeFromLeft (48), art);
                r.removeFromLeft (10);

                g.setFont (ui::small());
                g.setColour (standby ? ui::text1 : ui::text2);
                auto stateArea = r.removeFromRight (stateWidth + 4);
                g.drawText (state, stateArea, Justification::centredRight, false);

                if (standby)   // (Make live, underlined as a link: the whole row does it)
                    g.fillRect (stateArea.getRight() - stateWidth, stateArea.getCentreY() + 7, stateWidth, 1);

                if (! standby)
                {
                    g.setColour (wrong ? ui::warn : ui::mon);
                    g.fillEllipse (r.removeFromRight (12).toFloat().withSizeKeepingCentre (7.0f, 7.0f));
                }

                g.setColour (standby ? ui::text2 : ui::text1);
                g.setFont (ui::body());
                g.drawText (title, r.removeFromTop (19), Justification::centredLeft, true);
                g.setFont (ui::small());
                g.setColour (wrong ? amber : ui::text3);
                g.drawText (under, r, Justification::centredLeft, true);
            };
            writing << under << state << (wrong ? 1 : 0) << art << "\n";

            y = top + 44;

            if (hasLooks)
            {
                words ({ margin + 4, y, inner - 8, 18 }, "How it looks (picture only)", ui::small(), ui::text2);
                y += 22;
                const auto each = (inner - 8 - 6 * (looks.size() - 1)) / looks.size();
                auto x = margin + 4;

                for (const auto model : looks)
                {
                    Look one;
                    one.enabled = free;
                    one.on = model == c->model;
                    Member shown;
                    shown.type = c->type;
                    shown.model = model;
                    const auto look_ = gear::lookName (c->type, model);
                    auto& b = item ("look " + String (model), { x, y, each, 62 }, look_, one, [this, cid, model] (Item&)
                    {
                        if (auto* t = engine.find (cid); t != nullptr && t->model != model)
                        {
                            engine.setPicture (*t, model);
                            lookSaid = "Only the picture changed. The sound is the same.";
                            lookSaidFor = soundNow();
                            changedId = 0;

                            if (say != nullptr)
                                say (needs::possessive (engine, *t) + " looks different in the room. The sound is the same.");

                            lay();
                        }
                    }, "How it looks in the room. The sound does not change.");
                    b.paintIt = [art = stage::itemFor (shown), on = one.on] (Graphics& g, Rectangle<int> r, bool over)
                    {
                        gear::drawCutout (g, r, art);

                        if (on || over)
                        {
                            g.setColour (on ? ui::sel : ui::text3);
                            g.drawRoundedRectangle (r.toFloat().reduced (1.0f), ui::corner, on ? 2.0f : 1.0f);
                        }
                    };
                    x += each + 6;
                }

                y += 62 + 6;
            }

            if (ampTall > 0)   // (Design/03-stage.md V2: in place of Amp shown; an acoustic has no pictures of its own, so the heading stands over it alone)
            {
                if (! hasLooks)
                {
                    words ({ margin + 4, y, inner - 8, 18 }, "How it looks (picture only)", ui::small(), ui::text2);
                    y += 22;
                }

                layAmpPicture (*c, y, true);
                y += ampTall + 4;
            }

            if (said)   // ("Only the picture changed. The sound is the same.", under whichever was changed last)
            {
                words ({ margin + 4, y - 2, inner - 8, 18 }, lookSaid, ui::small(), ui::text2);
                y += 20;
            }

            if (note.isNotEmpty())
            {
                words ({ margin + 4, y, inner - 8, 34 }, note, ui::small(), ui::text3, Justification::topLeft, 2);
                y += 36;
            }

            y = top + tall + 4;
        }

    if (switchSaid.isNotEmpty())
    {
        const auto two = widthOf (switchSaid, ui::small()) > inner;
        words ({ margin, y, inner, two ? 34 : 18 }, switchSaid, ui::small(), ui::text2, Justification::topLeft, 2);
        y += two ? 36 : 22;

        if (auto* back = engine.find (switchBack))
        {
            const auto text = "Back to the " + needs::instrumentWords (engine, *back);
            Look link;
            link.link = true;
            link.enabled = free;
            item ("switch back", { margin, y - 2, jmin (inner, widthOf (text, ui::small())), 18 }, text, link, [this, id = switchBack] (Item&) { if (onSelect != nullptr) onSelect (id); },
                  "Makes it live again; the other goes to standby.");
            y += 22;
        }
    }

    rule();

    const auto whose = needs::possessive (engine, *m), are = needs::isOrAre (engine, *m);

    // --- Input, and Headphones directly under it, before Sound, so that the smallest window shows both
    const auto onlyForModule = ! m->plugin && (m->type == InstrumentType::drums || m->type == InstrumentType::keys);
    const auto notChosen = studio::Studio::notChosen (*m);
    const auto away = m->isInstrumentPlugin() && engine.midiInputAway (*m);
    const auto source = notChosen.isNotEmpty() ? (onlyForModule ? String ("None") : chooseWhat (*m))
                      : m->isInstrumentPlugin() ? (m->midiInput == Member::everyMidiDevice ? String ("All MIDI devices") : m->midiInput + (away ? " is not connected" : ""))
                      : engine.inputName (m->inputChannel) + (m->takesPair() && m->inputRight >= 0 ? " + " + String (m->inputRight % Engine::secondInputBase + 1) : String());
    Look in;
    in.enabled = free;
    in.warn = free && ! m->standby && ! onlyForModule && (notChosen.isNotEmpty() || away);

    menuRow ("input", "Input", source, in, [this, id] (Item& i) { if (onInputMenu != nullptr) onInputMenu (id, i.getScreenBounds()); },
             m->isInstrumentPlugin() ? "The MIDI device " + whose + " " + are + " played from." + dot + "Click: choose"
                                     : "Where " + whose + " " + (are == "are" ? "plug" : "plugs") + " in: the number on the interface's front." + dot + "Click: choose");
    meterAt = y - 2;
    y += 10;

    const auto hears = needs::ears (engine, *p);
    Look ears;
    ears.warn = hears != needs::Ears::fine;
    ears.enabled = p->mixIndex >= 0;   // (past the eighth player: no mix to send anywhere)
    menuRow ("headphones", "Headphones", p->mixIndex < 0 ? String ("No mix of their own") : hears == needs::Ears::notChosen ? String ("Choose headphones") : hears == needs::Ears::noOutputs ? needs::earsWords (engine, *p) : Engine::outputName (p->mixOutput), ears, [this] (Item& i) { showHeadphonesMenu (i.getScreenBounds()); },
             p->mixIndex < 0 ? "Live Room can carry eight player mixes, and they are all taken. " + p->name + " hears another player's mix or the Main mix."
             : hears == needs::Ears::noOutputs ? p->name + " hears nothing: " + needs::earsReason (engine, *p) + " choose other headphones." + dot + "Click: choose"
                                             : "The output " + p->name + "'s headphones are plugged into." + dot + "Click: choose");

    if (m->isInstrumentPlugin())
    {
        const String text = "MIDI monitor...";
        Look link;
        link.link = true;
        item (text, { margin + 84, y - 2, widthOf (text, ui::small()), 18 }, text, link, [this] (Item& i) { if (onMidiMonitor != nullptr) onMidiMonitor (i); }, "Shows every MIDI message that arrives.");
        y += 20;
    }

    rule();


    // --- Sound: the plugin
    const auto failed = m->plugin && ! m->loading && m->processor() == nullptr && m->loadError.isNotEmpty();
    const auto missing = failed && m->loadFailure == LoadFailure::missing;
    heading ("Sound");
    picture ({ margin, y, 76, 56 }, gear::itemForSound (*m));
    words ({ margin + 86, y + 8, inner - 86, 20 }, needs::soundName (*m), ui::strong(), ui::text1);
    auto* builtIn = dynamic_cast<amp::Processor*> (m->processor());
    const auto soundName = [this] (const amp::Processor::Chosen& c) { const auto s = engine.ampSounds().find (c.id); return s ? s->name : c.name; };

    // Neural Amp Modeler: where other plugins have their maker, what is loaded ("Crunch · 2 x 12"), or that there is
    // nothing yet, in grey: it plays, and nothing is broken (Design/07 A6, A10)
    const auto second = builtIn == nullptr ? String()
                      : builtIn->ampSound().id.isEmpty() ? String (engine.ampSounds().sounds (false).isEmpty() ? "No amp sound yet" : "No amp sound chosen")
                      : soundName (builtIn->ampSound()) + (builtIn->cab().id.isNotEmpty() ? dot + soundName (builtIn->cab()) : String());
    words ({ margin + 86, y + 28, inner - 86, 18 }, m->loading ? "Loading" : builtIn != nullptr ? second : m->plugin ? m->plugin->manufacturerName
                                                    : needs::isDirect (*m) ? needs::directLine : "No sound yet", ui::small(), ui::text3);
    y += 64;

    if (builtIn != nullptr && ! m->loading && (builtIn->ampSound().missing || builtIn->cab().missing))
    {
        // A9: a sound the band file names that this computer does not have. The amp sound: silent, said in orange.
        // The cab: it plays without it, said in grey. Either way the file can be found.
        const auto ampGone = builtIn->ampSound().missing;
        const auto text = ampGone ? whose + " " + are + " silent: the amp sound " + soundName (builtIn->ampSound()) + " is not on this computer."
                                  : "The cab " + soundName (builtIn->cab()) + " is not on this computer. Playing without its cab until it is found.";
        words ({ margin, y, inner, 34 }, text, ui::small(), ampGone ? amber : ui::text3, Justification::topLeft, 2);
        y += 36;
        const String find = "Find the file...";
        Look link;
        link.link = true;
        item ("find file", { margin, y - 2, widthOf (find, ui::small()), 18 }, find, link, [this, id, ampGone] (Item&)
        {
            if (auto* c = engine.find (id))
                if (auto* a = dynamic_cast<amp::Processor*> (c->processor()))
                    amp::findMissing (*a, ! ampGone, [safe = Component::SafePointer<GearSidebar> (this)] (const String& said)
                    {
                        if (safe != nullptr && safe->say != nullptr && said.isNotEmpty())
                            safe->say (said);
                        if (safe != nullptr)
                            safe->lay();
                    });
        }, "Choose the file on this computer. It is recognised by what is in it, whatever it is called.");
        y += 24;
    }

    if (m->loading)
    {
        words ({ margin, y, inner, 18 }, whose + " " + are + " silent until it is ready.", ui::small(), ui::text2);
        y += 22;
    }
    else if (failed)
    {
        words ({ margin, y, inner, 34 }, whose + " " + are + " silent: " + m->plugin->name + (missing ? " is not installed on this Mac." : " could not be loaded."), ui::small(), amber, Justification::topLeft, 2);
        y += 38;
    }

    {
        Look main, other;
        main.primary = true;
        other.enabled = free;
        const auto choose = [this] (Item&) { showPlugins(); };

        if (! m->plugin)
        {
            item ("choose", { margin, y, inner, ui::largeHeight }, "Choose a plugin...", other, choose, "The amp, the effects or the instrument " + p->name + " plays through.");
        }
        else
        {
            const auto again = failed && ! missing;
            main.enabled = again ? free : m->processor() != nullptr;
            const auto side = widthOf ("Change...", ui::strong()) + 18;
            const auto shown = pluginShown != nullptr && pluginShown();   // (beside the plugin: Close, as the back button. U2)
            const auto byName = (shown ? "Close " : "Open ") + m->plugin->name;
            const auto open = widthOf (byName, ui::strong()) + 14 <= inner - side - 8 ? byName : String (shown ? "Close plugin" : "Open plugin");

            if (! missing)
                item (again ? "again" : "open", { margin, y, inner - side - 8, ui::largeHeight }, again ? "Load it again" : open, main, [this, id, again] (Item&)
                {
                    if (! again)
                    {
                        if (pluginShown != nullptr && pluginShown())
                        {
                            if (onClosePlugin != nullptr)
                                onClosePlugin();
                        }
                        else if (onOpenPlugin != nullptr)
                        {
                            onOpenPlugin (id);
                        }
                    }
                    else if (auto* c = engine.find (id))
                    {
                        engine.loadPluginAgain (*c);
                        lay();
                    }
                }, again ? m->loadError : pluginShown != nullptr && pluginShown() ? String ("Back to the equipment room, as the back button.") : m->plugin->name + ", with all its controls.");

            item ("choose", missing ? Rectangle<int> (margin, y, inner, ui::largeHeight) : Rectangle<int> (margin + inner - side, y, side, ui::largeHeight), missing ? "Choose another..." : "Change...", other, choose,
                  "Another plugin in its place." + dot + "Click: see them");
        }

        y += ui::largeHeight + 8;
    }

    layChanged (*m);

    if (const auto preset = presetOf != nullptr ? presetOf (*m) : Preset(); preset.shown && m->plugin && ! failed)
    {
        // During a take an amp or effect preset may change (verse to chorus); a drum kit may not (its samples load)
        const auto kitDuringTake = ! engine.presetLoadAllowed (*m) || (! free && isSuperior (*m));   // (! free: a picture's pretended take too)
        Look look;
        look.enabled = ! kitDuringTake && m->processor() != nullptr;

        if (builtIn != nullptr)
        {
            // Neural Amp Modeler (07 A8): the band's presets, with < > at the row's right to step through them, and while
            // the row reads edited, Save as a new preset... under it
            const auto top = y;
            words ({ margin, y, 78, ui::controlHeight }, "Preset", ui::body(), ui::text2);
            const auto arrows = 2 * 26 + 4;
            item ("preset", { margin + 84, y, inner - 84 - arrows - 6, ui::controlHeight }, (preset.name.isEmpty() ? String ("No preset") : preset.name) + (preset.edited && preset.name.isNotEmpty() ? ", edited" : ""),
                  [look] { auto l = look; l.menu = true; return l; }(),
                  [this, id] (Item& i) { if (onPresetMenu != nullptr) onPresetMenu (id, i.getScreenBounds()); },
                  "Everything on the amp's three pages, saved. The band's presets: every player can use them." + dot + "Click: choose another");
            item ("preset previous", { margin + inner - arrows, top, 26, ui::controlHeight }, String::fromUTF8 ("\xe2\x80\xb9"), look,
                  [this, id] (Item&) { if (onPresetStep != nullptr) onPresetStep (id, -1); }, "The band's preset before this one.");
            item ("preset next", { margin + inner - 26, top, 26, ui::controlHeight }, String::fromUTF8 ("\xe2\x80\xba"), look,
                  [this, id] (Item&) { if (onPresetStep != nullptr) onPresetStep (id, 1); }, "The band's preset after this one.");
            y += ui::controlHeight + 6;

            if (preset.edited || preset.name.isEmpty())
            {
                const String text = "Save as a new preset...";
                Look link;
                link.link = true;
                link.enabled = m->processor() != nullptr;
                item ("save preset", { margin + 84, y - 2, widthOf (text, ui::small()), 18 }, text, link, [this, id] (Item&) { if (onSaveNewPreset != nullptr) onSaveNewPreset (id); },
                      "Keeps these settings under a name of their own, for every player.");
                y += 22;
            }
        }
        else
        menuRow ("preset", "Preset", (preset.name.isEmpty() ? String ("None") : preset.name) + (preset.edited && preset.name.isNotEmpty() ? ", edited" : ""), look,
                 [this, id] (Item& i) { if (onPresetMenu != nullptr) onPresetMenu (id, i.getScreenBounds()); },
                 kitDuringTake ? notWhileRecording : "A saved sound of the plugin's." + dot + "Click: choose another");

        if (preset.kept.isNotEmpty())   // (an edited one another preset was loaded over)
        {
            Look link;
            link.link = true;
            link.enabled = look.enabled;
            item ("edited back", { margin + 84, y - 2, jmin (inner - 84, widthOf (preset.kept, ui::small())), 18 }, preset.kept, link, [this, id] (Item&) { if (onEditedBack != nullptr) onEditedBack (id); },
                  "The settings as they were before the last preset was chosen.");
            y += 22;
        }
    }

    if (m->type == InstrumentType::drums && isSuperior (*m))
    {
        const auto half = (inner - 8) / 2;
        item ("pads", { margin, y, half, ui::controlHeight }, "Drum pads...", {}, [this, id] (Item&) { if (onDrumNotes != nullptr) onDrumNotes (id); }, "Which sound each pad of your kit plays.");
        item ("hat", { margin + half + 8, y, half, ui::controlHeight }, "Hi-hat pedal...", {}, [this] (Item&) { if (onHatPedal != nullptr) onHatPedal(); }, "How far the hi-hat opens as the pedal moves.");
        y += ui::controlHeight + 6;
    }

    rule();

    // --- the player
    if (! settingUp())
    {
        heading (p->name);
        nameField();
    }

    // (no "Stands at": a drag in the live room moves a player, with undo; the owner's word of 2026-12-11. A player with
    //  no place keeps the note why)
    if (const auto note = standsAtNote != nullptr ? standsAtNote (*p) : String(); note.isNotEmpty())
    {
        words ({ margin, y, inner, 48 }, note, ui::small(), ui::text3, Justification::topLeft, 3);
        y += 50;
    }

    // Out of the way, as a link: a copy in Add player's list (changes are kept by themselves; the owner's word of 2026-12-11)
    const auto keepText = (engine.isSaved (*p) ? "Keep a new copy of " : "Keep a copy of ") + p->name + " for later";
    Look keepLook;
    keepLook.link = true;
    y += 2;
    item ("save", { margin, y, jmin (inner, widthOf (keepText, ui::small())), 18 }, keepText, keepLook, [this, playerId] (Item&)
    {
        if (auto* c = engine.find (playerId))
        {
            engine.saveMember (playerId);

            if (say != nullptr)
                say ("A copy of " + c->name + " is in Add player's list, to add back later.");

            lay();
        }
    }, "Puts " + p->name + ", with all their gear and sounds, in Add player's list, to add back later. Your changes are kept by themselves: you never need this to keep them.");
    y += 18 + 12;

    Look removing;
    removing.enabled = free;
    removing.danger = true;
    const auto removeText = "Remove " + p->name + "...";
    const auto removeWidth = jmin (inner, widthOf (removeText, ui::strong()) + 18);
    item ("remove", { margin, y, removeWidth, ui::controlHeight }, removeText, removing, [this, playerId] (Item&) { if (onAskToRemove != nullptr) onAskToRemove (playerId); },
          "Takes " + p->name + " out of the band. Asks first.");
    y += ui::controlHeight + 12;
}

void GearSidebar::saySwitched (int nowId, int wasId)
{
    auto* now = engine.find (nowId);
    auto* was = engine.find (wasId);
    auto* p = now != nullptr ? engine.find (now->ownerId != 0 ? now->ownerId : now->id) : nullptr;

    if (now == nullptr || was == nullptr || p == nullptr)
        return;

    switchSaid = p->name + " now plays the " + needs::instrumentWords (engine, *now) + ". The " + needs::instrumentWords (engine, *was) + " is on standby.";
    switchBack = wasId;
    lay();
}

void GearSidebar::layPlugins()
{
    auto* m = instrument();

    if (m == nullptr)
        return;

    int madeFor = 0;
    const auto all = engine.pluginChoices (m->type, &madeFor);
    listed.clearQuick();
    y = 10;
    auto section = -1;

    if (changedId == m->id && search.isEmpty())
    {
        const auto top = y, tall = 19 + 12 + (m->kept.empty() ? 5 : widthOf ("Put " + m->kept.front().plugin.name + " back", ui::small()) + 6 + widthOf ("with the settings it had", ui::small()) <= inner ? 24 : 41);
        ground ({ margin - 6, top, inner + 12, tall }, ui::bg4);
        y += 7;
        layChanged (*m);
        y = top + tall + 10;
    }

    for (int i = 0; i < all.size(); ++i)
    {
        const auto& d = all.getReference (i);

        if (search.isNotEmpty() && ! (d.name + " " + d.manufacturerName).containsIgnoreCase (search))
            continue;

        if (const auto s = i < madeFor ? 0 : 1; s != section)
        {
            if (section >= 0)
                rule();

            section = s;
            heading (s == 0 ? "Made for " + needs::instrumentWords (engine, *m) : String ("Other plugins"));
        }

        const auto index = listed.size();
        listed.add (d);
        const auto inUse = m->plugin && isSamePlugin (*m->plugin, d);
        const auto keeps = Engine::pluginSettingsKept (*m, d);
        const auto maker = amp::isAmp (d) && engine.ampSounds().sounds (false).isEmpty() ? String::fromUTF8 ("Built in \xc2\xb7 no amp sounds yet") : d.manufacturerName;   // (07 A10)
        const auto sub = maker + (! inUse && keeps ? dot + "settings kept" : String());
        Look look;
        look.on = inUse;
        auto& row = item ("plugin " + d.name, { margin - 4, y, inner + 8, 52 }, d.name, look, [this, d] (Item&)
        {
            choosePlugin (d);
        }, sub + (inUse ? String (". In use.") : "." + dot + "Click: choose it"));
        row.paintIt = [name = d.name, sub, inUse, art = inUse ? gear::itemForSound (*m) : gear::itemForPlugin (d.name, m->type), lit = index == highlighted, loading = inUse && m->loading] (Graphics& g, Rectangle<int> r, bool over)
        {
            g.setColour (inUse ? ui::selRow : over || lit ? ui::bg3 : Colours::transparentBlack);
            g.fillRoundedRectangle (r.toFloat(), ui::corner);

            if (inUse || lit)
            {
                g.setColour (ui::sel.withAlpha (lit ? 0.9f : 0.45f));
                g.drawRoundedRectangle (r.toFloat().reduced (0.5f), ui::corner, 1.0f);
            }

            r = r.reduced (4, 4);
            gear::drawCutout (g, r.removeFromLeft (60), art);
            r.removeFromLeft (10);
            g.setFont (ui::small());
            g.setColour (ui::text2);

            if (inUse)
                g.drawText (loading ? "Loading" : "In use", r.removeFromRight (52), Justification::centredRight, false);

            r = r.withSizeKeepingCentre (r.getWidth(), 38);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (name, r.removeFromTop (20), Justification::centredLeft, true);
            g.setFont (ui::small());
            g.setColour (ui::text3);
            g.drawText (sub, r, Justification::centredLeft, true);
        };
        writing << (index == highlighted ? 1 : 0) << (m->loading ? 1 : 0) << (inUse ? gear::itemForSound (*m) : String()) << "\n";
        y += 54;
    }

    if (listed.isEmpty())
    {
        const auto none = all.isEmpty();
        words ({ margin, y, inner, 36 }, ! none ? String ("No plugin by that name.") : engine.isScanning() ? String ("Looking for plugins...")
                                       : "No plugins for " + needs::instrumentWords (engine, *m) + " on this Mac. Install one, then look again.", ui::body(), ui::text2, Justification::topLeft, 2);
        y += 42;

        if (none && ! engine.isScanning())
        {
            item ("scan", { margin, y, 180, ui::controlHeight }, "Look for new plugins", {}, [this] (Item&) { engine.startScan(); lay(); }, "Goes through the plugins installed on this Mac.");
            y += ui::controlHeight + 6;
        }
    }

    if (search.isEmpty())
    {
        rule();
        Look look;
        look.on = ! m->plugin;
        // an amp or effect instrument without a plugin is "Direct" (the owner's word of 2026-12-11); a MIDI one has no sound
        const auto silent = m->type == InstrumentType::drums || m->type == InstrumentType::keys;
        const String noneName = silent ? "No plugin" : "Direct";
        auto& row = item ("no plugin", { margin - 4, y, inner + 8, 44 }, noneName, look, [this] (Item&) { chooseNoPlugin(); },
                          (silent ? String ("No sound.") : String (needs::directHelp)) + dot + "Click: choose it");
        row.paintIt = [on = look.on, silent, noneName] (Graphics& g, Rectangle<int> r, bool over)
        {
            g.setColour (on ? ui::selRow : over ? ui::bg3 : Colours::transparentBlack);
            g.fillRoundedRectangle (r.toFloat(), ui::corner);
            r = r.reduced (74, 3).withRight (r.getRight() - 6);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (noneName, r.removeFromTop (20), Justification::centredLeft, true);
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (silent ? "No sound" : needs::directLine, r, Justification::centredLeft, true);
        };
        y += 50;

        if (m->type != InstrumentType::drums && m->type != InstrumentType::keys)   // (a MIDI instrument is never offered an effect)
        {
            const auto on = engine.anyPlugin;
            Look tick;
            tick.on = on;
            auto& box = item ("every", { margin, y, inner, 24 }, "Show every amp and effect plugin", tick, [this] (Item&) { engine.setAnyPlugin (! engine.anyPlugin); lay(); }, "Also those not made for this instrument.");
            box.paintIt = [on] (Graphics& g, Rectangle<int> r, bool over)
            {
                const auto b = r.removeFromLeft (14).toFloat().withSizeKeepingCentre (13.0f, 13.0f);
                g.setColour (on ? ui::lit : ui::bg0);
                g.fillRoundedRectangle (b, ui::corner);
                g.setColour (over ? ui::text2 : ui::tick);
                g.drawRoundedRectangle (b, ui::corner, 1.0f);

                if (on)
                {
                    Path t;
                    t.startNewSubPath (b.getX() + 3.0f, b.getCentreY());
                    t.lineTo (b.getX() + 5.5f, b.getBottom() - 3.5f);
                    t.lineTo (b.getRight() - 3.0f, b.getY() + 3.5f);
                    g.setColour (ui::textOnLit);
                    g.strokePath (t, PathStrokeType (1.6f));
                }

                g.setColour (over ? ui::text1 : ui::text2);
                g.setFont (ui::body());
                g.drawText ("Show every amp and effect plugin", r.withTrimmedLeft (8), Justification::centredLeft, true);
            };
            y += 30;
        }
    }

    y += 8;
}

bool GearSidebar::roomFull() const
{
    return ! engine.canAddPlayer() && engine.biggerRoom() != nullptr;
}

void GearSidebar::wantSaved (const String& uid)
{
    savedWanted = uid;
    lay();
}

void GearSidebar::addSaved (const String& uid)
{
    if (auto* m = recording() ? nullptr : engine.addSavedMember (uid))
    {
        savedWanted.clear();
        newId = shownId = m->id;
        heard = false;
        page = Page::player;

        if (onAdded != nullptr)
            onAdded (newId);

        lay();
    }
}

void GearSidebar::moveToBigger()
{
    auto* bigger = engine.biggerRoom();

    if (bigger == nullptr || recording())
        return;

    const auto name = bigger->name;

    if (engine.setRoom (bigger->roomId) != Engine::RoomMove::ok)
        return;

    if (const auto uid = savedWanted; uid.isNotEmpty())
    {
        if (say != nullptr)
            say ("The band moved to the " + name + ".");   // (no Cmd Z: once the saved player is in, the move can't be undone, R4)

        return addSaved (uid);   // (one step for the person: moved, then added as saved)
    }

    if (say != nullptr)
        say ("The band moved to the " + name + "." + dot + "Cmd Z: undo");

    movedSaid = "The band is in the " + name + " now.";   // (the adding goes on where it was: R4, frame g2)
    lay();
}

int GearSidebar::layFull()
{
    // Design/09-rooms.md R4: in place of "What do they play?", its tiles and Saved players
    const auto& room = engine.room();
    auto* bigger = engine.biggerRoom();
    const auto players = engine.playerCount();
    const auto top = y;
    String savedName;

    for (const auto& s : engine.savedMembers())
        if (s.uid == savedWanted)
            savedName = s.name;

    Array<Member*> band;

    for (auto* m : engine.members)
        if (m->ownerId == 0)
            band.add (m);

    const auto solo = room.most == 1;
    const auto only = solo && ! band.isEmpty() ? band.getFirst()->name : String();
    heading (solo ? "The Solo room is for one player" : "The " + room.name + " is full");

    const auto para = [this] (const String& text, Colour colour, Font)
    {
        y += 16 * jmax (1, wrapped ({ margin, y, inner, 400 }, text, {}, {}, colour, true)) + 6;
    };

    if (savedName.isNotEmpty())
    {
        para ((solo ? only + " plays here." : "It holds " + String (room.most) + " players, and the band has " + String (players) + ".")
              + " To add " + savedName + ", move the band to a bigger room.", ui::text2, ui::small());
    }
    else if (solo)
    {
        para (only + " plays here.", ui::text2, ui::small());
        auto* p = band.getFirst();
        Look link;
        link.link = true;
        link.enabled = ! recording();
        y += 16 * wrapped ({ margin, y, inner, 400 }, "Does " + only + " also sing or play something else? Don't add " + only + " again: add another instrument or a microphone in",
                           only + "'s gear", ".", ui::text3, true, [this, id = p->id] (Item&) { if (onOpenPlayer != nullptr) onOpenPlayer (id); },
                           "Opens " + only + "'s gear, where an instrument or a microphone is added.", ! recording()) + 6;
    }
    else
    {
        para ("It holds " + String (room.most) + " players, and the band has " + String (players) + ".", ui::text2, ui::small());
        para ("Does someone already in the band also sing or play something else? Don't add them again: give them another instrument in their gear.", ui::text3, ui::small());

        // one link for each player, side by side, wrapping
        auto x = 0;
        Look link;
        link.link = true;
        link.enabled = ! recording();

        for (auto* p : band)
        {
            const auto text = p->name + "'s gear";
            const auto w = widthOf (text, ui::small());

            if (x > 0 && x + w > inner)
            {
                x = 0;
                y += 18;
            }

            auto& i = item ("gear " + p->name, { margin + x, y, w, 18 }, text, link, [this, id = p->id] (Item&) { if (onOpenPlayer != nullptr) onOpenPlayer (id); },
                            "Opens " + p->name + "'s gear, where another instrument or a microphone is added.");
            i.font = ui::small();   // (18 high, as every link here: its underline is drawn 8 under the middle)
            x += w + 14;
        }

        y += 22;
    }

    rule();

    if (bigger != nullptr)
    {
        Look main;
        main.primary = true;
        main.enabled = ! recording();
        const auto text = "Move the band to the " + bigger->name;
        const auto help = (bigger->most == 0 ? String ("Holds a band of any size.") : "Holds up to " + String (bigger->most) + " players.")
                        + " Only the picture and where everyone stands change." + dot + "Click or Return";
        item ("move room", { margin, y, inner, 28 }, text, main, [this] (Item&) { moveToBigger(); }, help);
        y += 36;
        const auto after = savedName.isNotEmpty() ? "Nobody sounds any different, and songs and takes are not touched. Then " + savedName + " is added back with their instruments, sound and mix."
                         : solo ? "Nobody sounds any different: " + only + " keeps every instrument, sound and mix, and songs and takes are not touched. Then you add the new player here."
                                : String ("Nobody sounds any different: everyone keeps their instruments, sound and mixes, and songs and takes are not touched. Then you add the new player here.");
        y += 16 * wrapped ({ margin, y, inner, 400 }, after, {}, {}, ui::text3, true);
    }

    y += 10;
    return y - top;
}

void GearSidebar::layAdd()
{
    y = 10;

    if (roomFull())   // (a full room: said in the place where the band adds someone, R4)
    {
        layFull();
        return;
    }

    savedWanted.clear();   // (the room has space again by other means: the saved player is one click away below, never added by a layout pass)

    if (movedSaid.isNotEmpty())
    {
        words ({ margin, y, inner, 16 }, movedSaid, ui::small(), ui::text3);
        y += 22;
    }

    heading ("What do they play?");
    struct Tile { const char* text; InstrumentType type; bool acoustic; const char* art; };
    static const Tile tiles[] { { "Electric", InstrumentType::guitar, false, "strat" }, { "Acoustic", InstrumentType::guitar, true, "acoustic" }, { "Bass", InstrumentType::bass, false, "pjbass" },
                                { "Drums", InstrumentType::drums, false, "drums_blue" }, { "Keys", InstrumentType::keys, false, "keys" }, { "Vocals", InstrumentType::vocals, false, "mic" } };
    const auto each = (inner - 12) / 3;

    for (int i = 0; i < 6; ++i)
    {
        const auto& t = tiles[i];
        auto& b = item (String ("kind ") + t.text, { margin + (i % 3) * (each + 6), y + (i / 3) * 98, each, 92 }, t.text, {}, [this, type = t.type, acoustic = t.acoustic] (Item&) { addKind (type, acoustic); },
                        "A new player. Their name, plugin, input and headphones come next.");
        b.paintIt = [text = String (t.text), art = String (t.art)] (Graphics& g, Rectangle<int> r, bool over)
        {
            g.setColour (over ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (r.toFloat(), ui::corner);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (text, r.removeFromBottom (24), Justification::centred, false);
            gear::drawCutout (g, r.reduced (6, 4), art);
        };
    }

    y += 2 * 98 + 2;
    words ({ margin, y, inner, 18 }, "They can have more than one instrument: add those next.", ui::small(), ui::text3);
    y += 22;
    const auto saved = engine.savedMembers();

    if (saved.isEmpty())
        return;

    rule();
    heading ("Saved players");

    for (const auto& s : saved)
    {
        const auto forget = widthOf ("Forget", ui::small());
        auto& row = item ("saved " + s.name, { margin - 4, y, inner + 8 - forget - 12, 42 }, s.name, {}, [this, uid = s.uid] (Item&) { addSaved (uid); },
                          s.summary + "." + dot + "Click: add them as they were saved");
        row.paintIt = [name = s.name, summary = s.summary] (Graphics& g, Rectangle<int> r, bool over)
        {
            g.setColour (over ? ui::bg3 : Colours::transparentBlack);
            g.fillRoundedRectangle (r.toFloat(), ui::corner);
            r = r.reduced (6, 3);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (name, r.removeFromTop (19), Justification::centredLeft, true);
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (summary, r, Justification::centredLeft, true);
        };
        Look link;
        link.link = true;
        item ("forget " + s.name, { margin + inner - forget, y + 11, forget, 20 }, "Forget", link, [this, s] (Item&)
        {
            if (onAsk != nullptr)
                onAsk ("Forget " + s.name + "?", "The saved copy is deleted. This can't be undone.", "Forget", [safe = SafePointer<GearSidebar> (this), uid = s.uid]
                {
                    if (safe != nullptr)
                    {
                        safe->engine.forgetSavedMember (uid);
                        safe->lay();
                    }
                });
        }, "Deletes the saved copy of " + s.name + ". Asks first.");
        y += 46;
    }

    y += 8;
}

bool GearSidebar::keyPressed (const KeyPress& key)
{
    if (page == Page::add && roomFull() && key.isKeyCode (KeyPress::returnKey))   // (the move is the page's default button: R4)
    {
        moveToBigger();
        return true;
    }

    // (the search field hands on what it has no use for: Up and Down move through the list, Return chooses: its own)
    if (page != Page::plugins || listed.isEmpty() || ! (key.isKeyCode (KeyPress::upKey) || key.isKeyCode (KeyPress::downKey)))
        return false;

    highlighted = jlimit (0, listed.size() - 1, highlighted + (key.isKeyCode (KeyPress::downKey) ? 1 : -1));
    lay();

    for (auto* i : items)
        if (i->getName() == "plugin " + listed.getReference (highlighted).name)
        {
            const auto b = i->getBounds();

            if (b.getY() < port.getViewPositionY())                            port.setViewPosition (0, b.getY() - 4);
            else if (b.getBottom() > port.getViewPositionY() + port.getHeight())   port.setViewPosition (0, b.getBottom() + 4 - port.getHeight());
        }

    return true;
}

//==============================================================================
void GearSidebar::paint (Graphics& g)
{
    g.fillAll (ui::bg2);
    g.setColour (ui::lineDark);
    g.fillRect (0, 0, 1, getHeight());

    if (page == Page::player)
        return;

    g.setColour (ui::bg3);
    g.fillRect (1, 0, getWidth() - 1, 30);
    g.setColour (ui::lineDark);
    g.fillRect (1, 29, getWidth() - 1, 1);

    if (page == Page::plugins)
        g.fillRect (1, 30 + 37, getWidth() - 1, 1);
}

void GearSidebar::paintOverChildren (Graphics& g)
{
    // the field has the keyboard as soon as the list opens, and then a text field shows no word of its own
    if (page != Page::plugins || ! searchField.isVisible() || ! searchField.isEmpty() || ! searchField.hasKeyboardFocus (false))
        return;

    g.setColour (ui::text3);
    g.setFont (ui::body());
    g.drawText ("Search", searchField.getBounds().reduced (9, 0), Justification::centredLeft, false);
}

void GearSidebar::visibilityChanged()
{
    if (! isVisible())
        ampOpenFor = 0;
}

void GearSidebar::resized()
{
    auto area = getLocalBounds().withTrimmedLeft (1);

    // the list's and the adding page's bar: the way back, at the left, and what this is
    if (back == nullptr)
    {
        back = std::make_unique<Item> ("back");
        back->paintIt = [this] (Graphics& g, Rectangle<int> r, bool over)
        {
            const auto list = page == Page::plugins;
            g.setFont (ui::body());
            g.setColour (over ? ui::text1 : ui::text2);
            auto* m = instrument();
            const auto way = list ? angle + (m != nullptr ? engine.instrumentName (*m) : String ("Back")) : String ("Cancel");
            auto a = r.reduced (margin, 0);
            g.drawText (way, a, list ? Justification::centredLeft : Justification::centredRight, true);
            g.setColour (ui::text1);
            g.setFont (ui::heading());

            if (list)   g.drawText ("Choose a plugin", a.withTrimmedLeft (widthOf (way, ui::body()) + 14), Justification::centredLeft, true);
            else        g.drawText ("Add player", a, Justification::centredLeft, true);
        };
        back->press = [this] (Item&) { escape(); };
        addChildComponent (*back);
    }

    back->setVisible (page != Page::player);
    back->setTitle (page == Page::plugins ? "Back" : "Cancel");
    ui::setHelp (*back, page == Page::plugins ? "Back." : "Cancel.", page == Page::plugins ? "To the rest of the gear." + dot + "Escape" : "Nobody is added." + dot + "Escape");

    if (page != Page::player)
        back->setBounds (area.removeFromTop (30).withTrimmedBottom (1));

    searchField.setVisible (page == Page::plugins);

    if (page == Page::plugins)
        searchField.setBounds (area.removeFromTop (38).withTrimmedBottom (1).reduced (margin, 7));

    port.setBounds (area);
}

//==============================================================================
var GearSidebar::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("page", page == Page::player ? "player" : page == Page::plugins ? "plugins" : "add");
    o->setProperty ("shown", shownId);
    o->setProperty ("settingUp", settingUp());
    o->setProperty ("heard", heard);
    o->setProperty ("name", nameShown ? var (name.getText()) : var());
    o->setProperty ("height", body->getHeight());
    o->setProperty ("room", port.getHeight());
    o->setProperty ("text", signature);
    o->setProperty ("opened", opened);
    o->setProperty ("remove", instrument() != nullptr ? removeWords (*instrument()) : String());
    Array<var> list;

    for (auto* i : items)
    {
        auto* p = new DynamicObject();
        p->setProperty ("key", i->getName());
        p->setProperty ("text", i->text);
        p->setProperty ("enabled", i->isEnabled());
        p->setProperty ("warn", i->look.warn);
        p->setProperty ("on", i->look.on);
        p->setProperty ("help", i->getProperties()[ui::helpTextId]);
        p->setProperty ("box", boxOf (getLocalArea (body.get(), i->getBounds())));
        list.add (var (p));
    }

    o->setProperty ("items", list);
    return var (o);
}

String GearSidebar::test (const StringArray& w)
{
    const auto rest = w.joinIntoString (" ", 1);

    if (w[0] == "press")
    {
        for (auto* i : items)
            if (i->getName() == rest || i->text == rest)
            {
                if (! i->isEnabled())
                    return "cannot be pressed: " + rest + "\n";

                i->press (*i);
                return {};
            }

        return "nothing called " + rest + "\n";
    }

    if (w[0] == "back")      return escape() ? String() : "nothing to close\n";
    if (w[0] == "search")    { searchField.setText (rest, true); return {}; }
    if (w[0] == "name")      { name.setText (rest, false); commitName(); lay(); return {}; }
    if (w[0] == "rename")    { if (auto* m = instrument()) engine.setInstrumentName (*m, rest); lay(); return {}; }
    if (w[0] == "key")       return keyPressed (KeyPress::createFromDescription (rest)) ? String() : "key not taken\n";
    if (w[0] == "scroll")    { port.setViewPosition (0, w[1].getIntValue()); return {}; }
    return "gear: press <what> | back | search <text> | name <text> | key <key> | scroll <y>\n";
}
