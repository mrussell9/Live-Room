#include "GearSidebar.h"
#include "PluginParameters.h"
#include "Studio/Studio.h"
#include "AmpPage.h"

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
    auto* added = engine.addPlayer (type, acoustic);

    if (added == nullptr)
        return;

    auto& m = *added;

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
            case Page::plugins:   layPlugins(); break;
            case Page::player:    // (the player's own page and Add player's went with the old Stage: the player tabs have
            case Page::add:       //  their own, docs/stage-tabs-plan.md c1; the sidebar is now the plugin list only)
                break;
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
        row.paintIt = [name = d.name, sub, inUse, lit = index == highlighted, loading = inUse && m->loading] (Graphics& g, Rectangle<int> r, bool over)
        {
            g.setColour (inUse ? ui::selRow : over || lit ? ui::bg3 : Colours::transparentBlack);
            g.fillRoundedRectangle (r.toFloat(), ui::corner);

            if (inUse || lit)
            {
                g.setColour (ui::sel.withAlpha (lit ? 0.9f : 0.45f));
                g.drawRoundedRectangle (r.toFloat().reduced (0.5f), ui::corner, 1.0f);
            }

            r = r.reduced (12, 4);   // (no pictures of gear: they went with the old Stage, docs/stage-tabs-plan.md c1)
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
        writing << (index == highlighted ? 1 : 0) << (m->loading ? 1 : 0) << (inUse ? 1 : 0) << "\n";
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







bool GearSidebar::keyPressed (const KeyPress& key)
{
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
