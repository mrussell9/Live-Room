#include "StagePanel.h"
#include "Studio/Studio.h"
#include "Studio/Project.h"
#include "PluginParameters.h"
#include "Presets.h"

/*  THE STAGE TAB. See StagePanel.h for how it is driven, and docs/stage3-plan.md for what is built in this stage
    and what is left out because the engine cannot back it yet.
*/

//==============================================================================
// THE WORDS. Every sentence the tab shows, for the screen and the help line, is here and only here, so the
// wording can be changed in one place (docs/glossary.md has the terms). A help line is a name and a sentence.
namespace
{
namespace words
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");

// the toolbar
const String perform = "Perform";
const String edit = "Edit";
const String modeName = "Perform / Edit";
const String modeHelp = "Perform is for playing; Edit adds the controls for changing the band. Sound is never interrupted." + dot + "P";
const String addPlayer = "Add player";
const String addPlayerHelp = "Adds a drummer, guitarist, bassist, keyboard player or singer to the room." + dot + "Shift Cmd N";
const String notWhileRecording = "Not while recording: press Stop first.";
const String addFirst = "Add a player first.";
const String previousScene = "Previous scene";
const String nextScene = "Next scene";
String recalls (const String& name)          { return "Recalls " + name + "." + dot + "Page Up / Page Down"; }
const String noScenes = "No scenes";
const String sceneName = "Scene";
const String sceneHelp = "A saved setup of the band: who is live, plugins, presets, levels and mixes." + dot + "Click: setlist" + dot + "Cmd S: update";
const String next = "Next";
String nextHelp (const String& name)         { return name + "." + dot + "Click: recall" + dot + "Page Down"; }
const String noNext = "This is the last scene.";
const String update = "Update";
const String updateName = "Update scene";
String updateHelp (const String& name)       { return "Replaces " + name + " with the band as it is now, tempo and click included." + dot + "Cmd S"; }
const String noSceneToUpdate = "There is no scene to update yet. Use Save as new.";
const String saveNew = "Save as new";
const String saveNewName = "Save as new scene";
const String saveNewHelp = "Keeps the band as it is now, tempo and click included, as a new scene." + dot + "Shift Cmd S";
const String sceneNameField = "Scene name";
const String sceneNameHelp = "Type the scene's name. Return keeps it, Escape keeps the name it has.";
const String clickName = "Click";
const String clickHelp = "Plays a click on every beat, in the mixes that have it switched on." + dot + "K";
const String tempoName = "Tempo";
const String tempoHelp = "The song's tempo; the click follows it." + dot + "Drag: change" + dot + "Shift-drag: fine" + dot + "Click: type";
const String signatureName = "Time signature";
const String signatureHelp = "Beats in a bar." + dot + "Click: choose";
const String tapName = "Tap tempo";
const String tapHelp = "Tap in time four times." + dot + "Shift T";
const String beatsName = "Beat";
const String beatsHelp = "The beat of the bar, while the click or the song runs.";

// the scene menu (until the setlist popover)
const String setlist = "Setlist";
const String rename = "Rename...";
const String moveEarlier = "Move earlier";
const String moveLater = "Move later";
const String deleteScene = "Delete...";
String deleteTitle (const String& name)      { return "Delete " + name + "?"; }
const String cantUndo = "This can't be undone.";
const String deleteButton = "Delete";
const String cancel = "Cancel";

// the markers
String markerHelp (int n)                    { return String (n) + (n == 1 ? " instrument" : " instruments") + dot + "Click: select" + dot + "(Edit) Drag: move in the room"; }
const String gripHelp = "Drag to move this player in the room.";
const String addTo = "Add to ";
const String addToHelp = "A microphone, an audio source or another instrument.";
const String liveName = "Live";
const String liveOnHelp = "The instrument being played now." + dot + "Edit: click to put it on standby";
const String standbyHelp = "On standby: loaded but silent." + dot + "Click: switch to this instrument";
const String alreadyLive = "Already live. To silence it, press M.";
String instrumentHelp (const String& player, const String& instrument)
{
    return player + "'s " + instrument.toLowerCase() + "." + dot + "Click: select" + dot + "Double-click: open the plugin window";
}
String levelName (const String& instrument)  { return instrument + " level"; }
const String levelHelp = "In every mix.";
const String lockedHover = "Locked while performing. Press P to change levels. Phones can still change it.";
const String lockedSaid = "Levels are locked while you perform, so a stray click can't change them. Click Edit (or press P) to change them. "
                          "Players can still change their own from their phone.";
const String muteName = "Mute";
const String muteHelp = "Silences this channel in every mix." + dot + "M" + dot + "Opt-click: all channels";
const String recName = "Recording";
String recHelp (const String& take)          { return "This instrument is being recorded" + (take.isNotEmpty() ? " into " + take.toLowerCase() : String()) + "."; }
const String meterHelp = "How loud this is right now, after its level and mute. The white line holds the last peak.";
const String soundName = "Sound";
const String noInput = "No input chosen";
const String noInputHelp = "Nothing is plugged in for this yet." + dot + "Click: choose the input";
const String noMidi = "No MIDI device chosen";
String deviceAway (const String& device)     { return device + " not connected"; }
const String deviceAwayHelp = "It plays again as soon as the device is back." + dot + "Click: choose another";
String loadingSound (const String& plugin)   { return "Loading " + plugin + "..."; }
String failed (const String& plugin)         { return plugin + " could not be loaded"; }
const String noSound = "No sound chosen";
const String noSoundHelp = "Nothing makes this one's sound yet." + dot + "Click: choose a plugin";
String soundHelp (const String& plugin, const String& preset)
{
    return plugin + (preset.isNotEmpty() ? ", preset " + preset : String()) + "." + dot + "Double-click the name: open the plugin window";
}
String unrecorded (const StringArray& who)
{
    return who.joinIntoString (", ") + (who.size() == 1 ? " won't be recorded." : " won't be recorded.");
}
String hasNoInput (const String& player, const String& instrument)   { return player + "'s " + instrument.toLowerCase() + " has no input chosen"; }
String hasNoSound (const String& player, const String& instrument)   { return player + "'s " + instrument.toLowerCase() + " has no sound chosen"; }

// the add menu on a marker
const String microphone = "Microphone";
const String audioSource = "Audio source (tablet, phone, player)";
const String electric = "Electric guitar";
const String acoustic = "Acoustic guitar";

// the empty room
const String emptyTitle = "The room is empty";
const String emptyText = "Add each person in the band. Then choose the input they plug into and the sound they play through.";
const String playsThrough = "Sound plays through: ";
const String change = "Change...";
const String audioHelp = "The audio device everything plays through." + dot + "Click: Audio settings";
}
}

//==============================================================================
/** A small control drawn by a function: the scene selector, the Next read-out, the click button, the beat lights. */
class StagePanel::Drawn final : public Component
{
public:
    Drawn()
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
    }

    void paint (Graphics& g) override       { if (draw != nullptr) draw (g, *this); }
    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && onClick != nullptr && getLocalBounds().contains (e.getPosition()) && ! e.mods.isPopupMenu())
            onClick();
    }

    std::function<void (Graphics&, Drawn&)> draw;
    std::function<void()> onClick;
};

//==============================================================================
/** The tempo: a number in a well. Drag up or down (Shift: fine), scroll, or click to type. */
class StagePanel::TempoField final : public Component
{
public:
    explicit TempoField (Engine& e)  : engine (e)
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        ui::setHelp (*this, words::tempoName, words::tempoHelp);
    }

    void paint (Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (isMouseOver() ? ui::tick : ui::lineSoft);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        if (editor != nullptr)
            return;

        auto r = getLocalBounds().reduced (6, 0);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("bpm", r.removeFromRight (24), Justification::centredRight, false);
        g.setColour (ui::text1);
        g.setFont (ui::numbers (12.0f));
        g.drawText (String (engine.transport.bpm.load(), 1), r.withTrimmedRight (3), Justification::centredRight, false);
    }

    void mouseDown (const MouseEvent&) override   { atDown = engine.transport.bpm.load(); dragged = false; }

    void mouseDrag (const MouseEvent& e) override
    {
        const auto distance = -e.getDistanceFromDragStartY();

        if (! dragged && std::abs (distance) < 3)
            return;

        dragged = true;
        engine.setBpm (jlimit (30.0f, 300.0f, std::round ((atDown + (float) distance * (e.mods.isShiftDown() ? 0.05f : 0.5f)) * 10.0f) / 10.0f));
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (! dragged && getLocalBounds().contains (e.getPosition()))
            type();
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& d) override
    {
        if (d.isInertial || std::abs (d.deltaY) < 0.01f)
            return;

        engine.setBpm (jlimit (30.0f, 300.0f, engine.transport.bpm.load() + (d.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f)));
        repaint();
    }

    void type()
    {
        editor = std::make_unique<TextEditor>();
        addAndMakeVisible (*editor);
        editor->setFont (ui::numbers (12.0f));
        editor->setJustification (Justification::centredRight);
        editor->setIndents (4, 3);
        editor->setColour (TextEditor::outlineColourId, ui::sel);
        editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        editor->setText (String (engine.transport.bpm.load(), 1), false);
        editor->setBounds (getLocalBounds());
        editor->selectAll();
        editor->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<TempoField> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->editor == nullptr)
                    return;

                const auto text = safe->editor->getText().retainCharacters ("0123456789.,").replaceCharacter (',', '.');
                safe->editor.reset();

                if (keep && text.containsAnyOf ("0123456789"))
                    safe->engine.setBpm (jlimit (30.0f, 300.0f, text.getFloatValue()));

                safe->repaint();
            });
        };

        editor->onReturnKey = [finish] { finish (true); };
        editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
        repaint();
    }

    bool typing() const   { return editor != nullptr; }

private:
    Engine& engine;
    float atDown = 120.0f;
    bool dragged = false;
    std::unique_ptr<TextEditor> editor;
};


//==============================================================================
/** A player's MARKER on the floor in front of their gear: a header (the identity stripe, the name; in Edit a grip
    to move them and a plus to give them more), then one compact strip per instrument with, under each one that
    sounds, the line saying what it plays through. The rows are ChannelStrips (Size::row); the marker draws the rest.
*/
class StagePanel::Marker final : public Component
{
public:
    Marker (StagePanel& p, int owner)  : panel (p), ownerId (owner)
    {
        setWantsKeyboardFocus (false);
        addChildComponent (plus);
        plus.setWantsKeyboardFocus (false);
        ui::setStyle (plus, "flat");
        plus.onClick = [this] { panel.showAttachMenu (ownerId, &plus); };
    }

    static constexpr int headHeight = 22, lineHeight = 17, wideWidth = 340, narrowWidth = 196;

    int idealHeight() const
    {
        auto h = headHeight + 2;

        for (const auto& r : rows)
            h += ChannelStrip::rowHeight + (r.line.isNotEmpty() ? lineHeight : 0);

        return h;
    }

    void layout()
    {
        auto area = getLocalBounds().reduced (1).withTrimmedLeft (2);
        auto head = area.removeFromTop (headHeight);
        plus.setVisible (panel.isEditing());
        plus.setBounds (head.removeFromRight (headHeight + 8).reduced (1, 2));

        for (auto& r : rows)
        {
            r.strip->setBounds (area.removeFromTop (ChannelStrip::rowHeight));
            r.lineArea = r.line.isNotEmpty() ? area.removeFromTop (lineHeight) : Rectangle<int>();
        }
    }

    void resized() override   { layout(); }

    void paint (Graphics& g) override
    {
        const auto selected = panel.room.selectedId == ownerId;
        const auto bounds = getLocalBounds();
        g.setColour (selected ? ui::bg3 : ui::bg2);
        g.fillRect (bounds);

        auto head = bounds.reduced (1).withTrimmedLeft (2).withHeight (headHeight);
        g.setColour (selected ? ui::bg5 : ui::bg3);
        g.fillRect (head);
        g.setColour (ui::lineSoft);
        g.fillRect (head.withTop (head.getBottom() - 1));
        auto text = head.reduced (8, 0);

        if (panel.isEditing())   // the grip: a little field of dots
        {
            auto grip = text.removeFromLeft (8).withSizeKeepingCentre (8, 10);
            g.setColour (ui::text3);

            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 2; ++x)
                    g.fillRect ((float) grip.getX() + (float) x * 4.0f + 1.0f, (float) grip.getY() + (float) y * 4.0f + 1.0f, 1.5f, 1.5f);

            text.removeFromLeft (6);
        }

        g.setColour (ui::text1);
        g.setFont (ui::heading());
        g.drawText (name, text.withTrimmedRight (plus.isVisible() ? 20 : 0), Justification::centredLeft, true);

        for (const auto& r : rows)
        {
            if (r.lineArea.isEmpty())
                continue;

            auto line = r.lineArea.withTrimmedLeft (22).withTrimmedRight (8);
            const auto dim = r.quiet ? 0.45f : 1.0f;

            if (! r.wash.isTransparent())
            {
                g.setColour (r.wash);
                g.fillRect (r.lineArea);
            }

            if (r.selected)
            {
                g.setColour (ui::bg3);
                g.fillRect (r.lineArea);
            }

            if (! r.dot.isTransparent())
            {
                g.setColour (r.dot.withMultipliedAlpha (dim));
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) line.getX() + 3.0f, (float) line.getCentreY() - 1.0f }));
                line.removeFromLeft (10);
            }

            g.setColour ((r.dot.isTransparent() ? ui::text3 : r.dot == ui::bad ? ui::dangerText : ui::warn).withMultipliedAlpha (dim));
            g.setFont (ui::small());
            g.drawText (r.line, line.withTrimmedBottom (3), Justification::centredLeft, true);
        }

        // the identity stripe down the left edge, the outline (light blue when selected)
        g.setColour (identity);
        g.fillRect (bounds.withWidth (3));
        g.setColour (selected ? ui::sel : ui::lineDark);
        g.drawRect (bounds, 1);
    }

    void mouseMove (const MouseEvent& e) override
    {
        String title = name, text = words::markerHelp (rows.size());

        if (panel.isEditing() && e.x < 26 && e.y < headHeight)
            text = words::gripHelp;

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()))
            {
                title = words::soundName;
                text = r.lineHelp;
            }

        if (getProperties()[ui::helpTextId].toString() != text)
            ui::setHelp (*this, title, text);
    }

    void mouseDown (const MouseEvent& e) override
    {
        dragged = false;

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()))
                return panel.select (r.id);

        panel.select (ownerId);

        if (auto* owner = panel.engine.find (ownerId))
            atDown = owner->pos;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        auto* owner = panel.engine.find (ownerId);

        if (owner == nullptr || ! panel.isEditing() || e.y > headHeight + 40 || ! e.mouseWasDraggedSinceMouseDown() || e.getMouseDownY() > headHeight)
            return;

        const auto area = panel.room.imageArea();
        const auto delta = (e.getScreenPosition() - e.getMouseDownScreenPosition()).toFloat();
        owner->pos = panel.room.constrain ({ atDown.x + delta.x / area.getWidth(), atDown.y + delta.y / area.getHeight() });
        dragged = true;
        panel.room.layoutMembers();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (std::exchange (dragged, false))
        {
            panel.engine.touch();
            return;
        }

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()) && getLocalBounds().contains (e.getPosition()))
                panel.soundLineClicked (r.id, localAreaToGlobal (r.lineArea));
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()) && panel.onActivate != nullptr)
                if (auto* m = panel.engine.find (r.id); m != nullptr && m->processor() != nullptr)
                    panel.onActivate (r.id, this);
    }

    struct Row
    {
        int id = 0;
        std::unique_ptr<ChannelStrip> strip;
        String line, lineHelp;
        Colour dot, wash;
        bool quiet = false, selected = false;
        Rectangle<int> lineArea;
    };

    StagePanel& panel;
    const int ownerId;
    String name;
    Colour identity;
    bool narrow = false;
    std::vector<Row> rows;
    TextButton plus { "+" };

private:
    Point<float> atDown;
    bool dragged = false;
};

//==============================================================================
/** With nobody in the room: a title, a sentence, Add player, and where the sound plays through. */
class StagePanel::EmptyCard final : public Component
{
public:
    explicit EmptyCard (StagePanel& p)  : panel (p)
    {
        addAndMakeVisible (add);
        addAndMakeVisible (change);
        ui::setStyle (add, "primary");
        ui::setStyle (change, "flat");
        ui::setHelp (add, words::addPlayer, words::addPlayerHelp);
        ui::setHelp (change, words::change, words::audioHelp);
        add.onClick = [this] { if (panel.onAddPlayer != nullptr) panel.onAddPlayer (&add); };
        change.onClick = [this] { if (panel.onAudioSettings != nullptr) panel.onAudioSettings(); };
        setSize (520, 150);
    }

    void paint (Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour (ui::bg2.withAlpha (0.94f));
        g.fillRect (area);
        g.setColour (ui::lineDark);
        g.drawRect (area, 1);
        area = area.reduced (20, 16);
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (words::emptyTitle, area.removeFromTop (20), Justification::centred);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawFittedText (words::emptyText, area.removeFromTop (36), Justification::centred, 2);

        auto line = Rectangle<int> (0, change.getY(), getWidth(), change.getHeight());
        const auto device = deviceName();
        const auto text = words::playsThrough + (device.isNotEmpty() ? device : String ("nothing")) + ".";
        const auto w = GlyphArrangement::getStringWidthInt (ui::small(), text) + 6 + change.getWidth();
        line = line.withSizeKeepingCentre (w, line.getHeight());
        g.setColour (builtIn() || device.isEmpty() ? ui::warn : ui::text3);
        g.setFont (ui::small());
        g.drawText (text, line.withWidth (w - change.getWidth()), Justification::centredLeft, false);
    }

    void resized() override
    {
        add.setBounds (Rectangle<int> (100, ui::controlHeight).withCentre ({ getWidth() / 2, 92 }));
        const auto device = deviceName();
        const auto text = words::playsThrough + (device.isNotEmpty() ? device : String ("nothing")) + ".";
        const auto w = GlyphArrangement::getStringWidthInt (ui::small(), text) + 6 + 64;
        change.setBounds ((getWidth() - w) / 2 + w - 64, 116, 64, 20);
    }

    String deviceName() const
    {
        auto* device = panel.engine.deviceManager.getCurrentAudioDevice();
        return device != nullptr ? device->getName() : String();
    }

    bool builtIn() const
    {
        const auto name = deviceName();
        return name.containsIgnoreCase ("MacBook") || name.containsIgnoreCase ("Built-in") || name.containsIgnoreCase ("Speakers")
            || name.containsIgnoreCase ("iMac") || name.containsIgnoreCase ("Mac mini") || name.containsIgnoreCase ("Mac Studio");
    }

    StagePanel& panel;
    TextButton add { "Add player" }, change { "Change..." };
};

//==============================================================================
namespace
{
void drawDropArrow (Graphics& g, Point<float> c, Colour colour)
{
    Path p;
    p.addTriangle (c.x - 3.0f, c.y - 1.6f, c.x + 3.0f, c.y - 1.6f, c.x, c.y + 1.8f);
    g.setColour (colour);
    g.fillPath (p);
}

/** The metronome: a tall triangle with its arm. */
void drawMetronome (Graphics& g, Rectangle<float> box, Colour colour)
{
    const auto c = box.getCentre();
    Path body;
    body.addTriangle (c.x - 4.5f, c.y + 6.0f, c.x + 4.5f, c.y + 6.0f, c.x, c.y - 6.5f);
    g.setColour (colour);
    g.strokePath (body, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawLine (c.x, c.y + 3.5f, c.x + 4.5f, c.y - 4.0f, 1.3f);
}

/** Asks before something that can't be undone; `then` runs only on yes. */
void confirm (Component& near, const String& title, const String& message, const String& button, std::function<void()> then)
{
    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon).withTitle (title).withMessage (message)
                                               .withButton (button, 1).withButton (words::cancel, 0).withAssociatedComponent (&near),
                            [then] (int result) { if (result == 1 && then != nullptr) then(); });
}
}

//==============================================================================
StagePanel::StagePanel (Engine& e)  : room (e), engine (e), strip (e, room)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (room);
    addAndMakeVisible (strip);

    room.onSelectionChanged = [this] { strip.refresh(); resized(); };
    room.onContextMenu = [this] (int id, Component* target) { if (onContextMenu != nullptr) onContextMenu (id, target); };
    room.onActivate = [this] (int id, Component* target) { if (onActivate != nullptr) onActivate (id, target); };
    room.onPick = [this] (int id) { select (id); };
    room.onLayout = [this] { placeMarkers(); };
    picker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (menuTarget); });
    emptyCard = std::make_unique<EmptyCard> (*this);
    addChildComponent (*emptyCard);
    loadViewSettings();

    // --- the toolbar
    for (auto* b : { &performButton, &editButton, &addButton, &previousButton, &nextButton, &updateButton, &saveNewButton, &signatureButton, &tapButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
    }

    performButton.setConnectedEdges (Button::ConnectedOnRight);
    editButton.setConnectedEdges (Button::ConnectedOnLeft);
    ui::setHelp (performButton, words::modeName, words::modeHelp);
    ui::setHelp (editButton, words::modeName, words::modeHelp);
    performButton.onClick = [this] { setEditing (false); };
    editButton.onClick = [this] { setEditing (true); };

    addButton.onClick = [this] { if (onAddPlayer != nullptr) onAddPlayer (&addButton); };

    ui::setStyle (previousButton, "previous");
    ui::setStyle (nextButton, "next");
    previousButton.setConnectedEdges (Button::ConnectedOnRight);
    nextButton.setConnectedEdges (Button::ConnectedOnLeft);
    previousButton.onClick = [this] { engine.stepScene (-1); };
    nextButton.onClick = [this] { engine.stepScene (1); };

    updateButton.onClick = [this]
    {
        if (isPositiveAndBelow (engine.currentScene, engine.scenes.size()))
            engine.updateScene (engine.currentScene);
    };
    saveNewButton.onClick = [this] { saveNewScene(); };

    ui::setHelp (signatureButton, words::signatureName, words::signatureHelp);
    signatureButton.onClick = [this]
    {
        PopupMenu menu;

        for (int beats = 2; beats <= 7; ++beats)
            menu.addItem (beats, String (beats) + "/4", true, engine.transport.beatsPerBar.load() == beats);

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (signatureButton), [safe = SafePointer<StagePanel> (this)] (int chosen)
        {
            if (safe != nullptr && chosen > 0)
            {
                safe->engine.setBeatsPerBar (chosen);
                safe->refresh();
            }
        });
    };

    ui::setStyle (tapButton, "ghost");
    ui::setHelp (tapButton, words::tapName, words::tapHelp);
    tapButton.onClick = [this] { engine.tapTempo(); refresh(); };

    sceneSelector = std::make_unique<Drawn>();
    addAndMakeVisible (*sceneSelector);
    ui::setHelp (*sceneSelector, words::sceneName, words::sceneHelp);
    sceneSelector->setMouseCursor (MouseCursor::PointingHandCursor);
    sceneSelector->onClick = [this] { showSceneMenu(); };
    sceneSelector->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
        const auto enabled = d.isEnabled();
        g.setColour (! enabled ? ui::bg3 : d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
        auto r = d.getLocalBounds().reduced (8, 0);
        drawDropArrow (g, { (float) r.removeFromRight (8).getCentreX(), area.getCentreY() }, enabled ? ui::text3 : ui::textOff);
        r.removeFromRight (4);

        if (auto* scene = engine.scenes[engine.currentScene])
        {
            g.setColour (ui::text3);
            g.setFont (ui::numbers (11.0f));
            const auto number = String (engine.currentScene + 1);
            g.drawText (number, r.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::numbers (11.0f), number) + 6), Justification::centredLeft, false);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (scene->name, r, Justification::centredLeft, true);
        }
        else
        {
            g.setColour (enabled ? ui::text3 : ui::textOff);
            g.setFont (ui::body());
            g.drawText (engine.scenes.isEmpty() ? words::noScenes : words::setlist, r, Justification::centredLeft, true);
        }
    };

    nextReadout = std::make_unique<Drawn>();
    addAndMakeVisible (*nextReadout);
    nextReadout->setMouseCursor (MouseCursor::PointingHandCursor);
    nextReadout->onClick = [this] { engine.stepScene (1); };
    nextReadout->draw = [this] (Graphics& g, Drawn& d)
    {
        auto r = d.getLocalBounds();
        const auto index = engine.currentScene + 1;
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (words::next, r.removeFromLeft (30), Justification::centredLeft, false);

        if (auto* scene = engine.scenes[index]; scene != nullptr && engine.currentScene >= 0)
        {
            g.setFont (ui::numbers (11.0f));
            g.drawText (String (index + 1), r.removeFromLeft (14), Justification::centredLeft, false);
            g.setColour (d.isMouseOver() ? ui::text1 : ui::text2);
            g.setFont (ui::small());
            g.drawText (scene->name, r, Justification::centredLeft, true);
        }
        else
        {
            g.setColour (ui::textOff);
            g.drawText (String::fromUTF8 ("\xe2\x80\x94"), r, Justification::centredLeft, false);
        }
    };

    clickButton = std::make_unique<Drawn>();
    addAndMakeVisible (*clickButton);
    ui::setHelp (*clickButton, words::clickName, words::clickHelp);
    clickButton->onClick = [this] { engine.setClick (! engine.transport.clickOn.load()); refresh(); };
    clickButton->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto on = engine.transport.clickOn.load();
        const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (on ? (d.isMouseOver() ? ui::litHover : ui::lit) : d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
        drawMetronome (g, area, on ? ui::textOnLit : ui::text2);
    };

    tempo = std::make_unique<TempoField> (engine);
    addAndMakeVisible (*tempo);

    beatLights = std::make_unique<Drawn>();
    addAndMakeVisible (*beatLights);
    ui::setHelp (*beatLights, words::beatsName, words::beatsHelp);
    beatLights->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto beats = jlimit (1, 7, engine.transport.beatsPerBar.load());
        const auto now = engine.transport.beatInBar.load();
        auto x = 2.0f;

        for (int i = 0; i < beats; ++i)
        {
            const auto dot = Rectangle<float> (x, (float) d.getHeight() * 0.5f - 3.5f, 7.0f, 7.0f);
            g.setColour (i == now ? ui::lit : ui::bg0);
            g.fillEllipse (dot);

            if (i != now)
            {
                g.setColour (ui::lineSoft);
                g.drawEllipse (dot.reduced (0.5f), 1.0f);
            }

            x += 10.0f;
        }
    };

    setEditing (false);
}

StagePanel::~StagePanel() = default;

//==============================================================================
void StagePanel::setEditing (bool shouldEdit)
{
    editing = shouldEdit;
    refresh();
    update();
}

void StagePanel::say (const String& text)
{
    said = text;
    saidAt = Time::getMillisecondCounterHiRes();

    if (onMessage != nullptr)
        onMessage (text);
}

void StagePanel::select (int memberId)
{
    // a player (their own instrument), one of their instruments, or nobody
    auto* m = engine.find (memberId);
    selectedId = m != nullptr ? m->id : 0;
    room.select (m == nullptr ? 0 : m->ownerId != 0 ? m->ownerId : m->id);
    fillMarkers();
}

void StagePanel::update()
{
    stale = false;

    if (selectedId != 0 && engine.find (selectedId) == nullptr)
        select (0);

    room.sync();
    strip.refresh();
    fillToolbar();

    if (structure() != shownStructure)
        rebuildMarkers();

    fillMarkers();
    resized();
    repaint();
}

void StagePanel::tick()
{
    if (said.isNotEmpty() && Time::getMillisecondCounterHiRes() - saidAt > 8000.0)
        say ({});

    if (stale)
        update();

    for (auto* marker : markers)
        for (auto& r : marker->rows)
            r.strip->tick();

    if (engine.studio().isRecording() && ++recordingTicks % 4 == 0)   // (the R lights blink through the count-in)
        fillMarkers();

    if (pulseUntil != 0 && Time::getMillisecondCounter() > pulseUntil)
    {
        pulseUntil = 0;
        repaint (performButton.getBounds().getUnion (editButton.getBounds()).expanded (3));
    }

    if (++presetTicks % 30 == 0)
        readPresets();

    if (const auto beat = engine.transport.beatInBar.load(); beat != shownBeat)
    {
        shownBeat = beat;
        beatLights->repaint();
    }
}

void StagePanel::locked()
{
    say (words::lockedSaid);
    pulseUntil = Time::getMillisecondCounter() + 700;
    repaint (performButton.getBounds().getUnion (editButton.getBounds()).expanded (3));
}

void StagePanel::setLevelsLocked (bool shouldLock)
{
    lockLevels = shouldLock;
    saveViewSettings();
    fillMarkers();
}

void StagePanel::loadViewSettings()
{
    if (auto xml = parseXML (engine.dataFolder().getChildFile ("stage-view.xml")))
        lockLevels = xml->getBoolAttribute ("lockLevels", true);
}

void StagePanel::saveViewSettings() const
{
    XmlElement xml ("StageView");
    xml.setAttribute ("lockLevels", lockLevels);
    xml.writeTo (engine.dataFolder().getChildFile ("stage-view.xml"));
}

Colour StagePanel::colourOf (const Member& m) const
{
    const auto& schemes = studio::colourSchemes();
    const auto& scheme = schemes[(size_t) jlimit (0, (int) schemes.size() - 1, engine.studioColourScheme)];
    return Colour (scheme.colours[jlimit (0, 7, (int) m.type)]);
}

//==============================================================================
String StagePanel::structure() const
{
    String text;
    text << (int) isEditing() << (int) narrowMarkers << "|";

    for (auto* owner : engine.members)
        if (owner->ownerId == 0)
        {
            text << owner->id << ":";

            for (auto* m : engine.members)
                if (m == owner || m->ownerId == owner->id)
                    text << m->id << ",";

            text << ";";
        }

    return text;
}

void StagePanel::rebuildMarkers()
{
    shownStructure = structure();
    markers.clear();

    for (auto* owner : engine.members)
    {
        if (owner->ownerId != 0)
            continue;

        auto* marker = markers.add (new Marker (*this, owner->id));
        marker->narrow = narrowMarkers;
        addAndMakeVisible (marker);

        for (auto* m : engine.members)
        {
            if (m != owner && m->ownerId != owner->id)
                continue;

            Marker::Row row;
            row.id = m->id;
            row.strip = std::make_unique<ChannelStrip>();
            auto& strip = *row.strip;
            strip.size = ChannelStrip::Size::row;
            strip.hasFader = ! narrowMarkers;
            const auto id = m->id;

            strip.readLevel = [this, id] { auto* c = engine.find (id); return c != nullptr ? c->level : 0.0f; };
            strip.onFader = [this, id] (float db) { if (auto* c = engine.find (id)) engine.setGainDb (*c, db); refresh(); };
            strip.onLocked = [this] { locked(); };
            strip.onSelect = [this, id] (bool doubleClick)
            {
                select (id);

                if (doubleClick && onActivate != nullptr)
                    for (auto* mk : markers)
                        for (auto& r : mk->rows)
                            if (r.id == id)
                                onActivate (id, r.strip.get());
            };
            strip.onLetter = [this, id] (int letter, const ModifierKeys& mods)
            {
                auto* c = engine.find (id);

                if (c == nullptr || letter != (int) (engine.studio().isRecordingMember (c->uid) ? 1 : 0))
                    return;   // (R is a light, not a button)

                const auto mute = ! c->muted;

                if (mods.isAltDown())   // every channel
                {
                    for (auto* other : engine.members)
                        if (! other->standby)
                            engine.setMuted (*other, mute);
                }
                else
                {
                    engine.setMuted (*c, mute);
                }

                refresh();
            };
            strip.onLive = [this, id]
            {
                auto* c = engine.find (id);
                auto* owner = c != nullptr ? (c->ownerId != 0 ? engine.find (c->ownerId) : c) : nullptr;

                if (owner == nullptr || c->type == InstrumentType::vocals)
                    return;

                if (c->standby)                engine.setActive (*owner, id);
                else if (isEditing())          engine.setActive (*owner, -1);
                else                           say (words::alreadyLive);

                refresh();
            };
            strip.onClearAllClips = [this]
            {
                for (auto* mk : markers)
                    for (auto& r : mk->rows)
                        r.strip->clearClip();
            };

            marker->addAndMakeVisible (strip);
            marker->rows.push_back (std::move (row));
        }
    }
}

void StagePanel::fillRow (ChannelStrip& strip, Member& m, bool narrow)
{
    auto* owner = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    const auto instrument = engine.instrumentName (m);
    const auto player = owner != nullptr ? owner->name : String();
    auto& studio = engine.studio();
    const auto recorded = studio.isRecording() && studio.isRecordingMember (m.uid);
    const auto blinkOff = studio.isCountingIn() && (Time::getMillisecondCounter() / 250) % 2 == 1;

    strip.name = instrument;
    strip.selected = m.id == selectedId;
    strip.standby = m.standby;
    strip.quiet = m.muted;
    strip.wash = recorded ? ui::rec.withAlpha (0.16f) : Colour();
    strip.live = m.type == InstrumentType::vocals ? ChannelStrip::Live::none : m.standby ? ChannelStrip::Live::hollow : ChannelStrip::Live::on;
    strip.liveHelpName = words::liveName;
    strip.liveHelp = m.standby ? words::standbyHelp : words::liveOnHelp;
    strip.plateHelp = words::instrumentHelp (player, instrument);
    strip.faderHelpName = words::levelName (instrument);
    strip.faderHelp = words::levelHelp;
    strip.lockedHelp = words::lockedHover;
    strip.faderLocked = lockLevels && ! isEditing();
    strip.meterHelp = words::meterHelp;
    strip.setFader (m.gainDb);

    Array<ChannelStrip::Letter> letters;

    if (recorded)
    {
        ChannelStrip::Letter r;
        r.letter = "R";
        r.lit = ui::rec;
        r.dim = ui::recDim;
        r.state = blinkOff ? ChannelStrip::Letter::implied : ChannelStrip::Letter::on;
        r.enabled = false;
        r.helpName = words::recName;
        r.help = words::recHelp (studio.recordingTakeName());
        letters.add (r);
    }

    ChannelStrip::Letter mute;
    mute.letter = "M";
    mute.lit = ui::mute;
    mute.dim = ui::muteDim;
    mute.state = m.muted ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
    mute.enabled = ! m.standby;
    mute.helpName = words::muteName;
    mute.help = words::muteHelp;
    letters.add (mute);

    const auto shapeChanged = letters.size() != strip.letters.size() || strip.hasFader == narrow;
    strip.letters = letters;
    strip.hasFader = ! narrow;

    if (shapeChanged)   strip.contentChanged();
    else                strip.repaint();
}

void StagePanel::fillMarkers()
{
    auto heightsChanged = false;

    for (auto* marker : markers)
    {
        auto* owner = engine.find (marker->ownerId);

        if (owner == nullptr)
            continue;

        marker->name = owner->name;
        marker->identity = colourOf (*owner);

        for (auto& r : marker->rows)
        {
            auto* m = engine.find (r.id);

            if (m == nullptr)
                continue;

            fillRow (*r.strip, *m, marker->narrow);
            Colour dot;
            const auto line = soundLine (*m, dot);
            const auto shown = ! m->standby || ! dot.isTransparent();
            heightsChanged = heightsChanged || (r.line.isNotEmpty() != shown);
            r.line = shown ? line : String();
            r.dot = dot;
            r.lineHelp = dot.isTransparent() && m->plugin ? words::soundHelp (m->plugin->name, presetNames[m->id])
                       : line == words::noSound ? words::noSoundHelp
                       : line == words::noInput || line == words::noMidi ? words::noInputHelp : words::deviceAwayHelp;
            r.quiet = m->muted;
            r.selected = m->id == selectedId;
            r.wash = r.strip->wash;
        }

        marker->repaint();
    }

    if (heightsChanged)
        placeMarkers();
}

String StagePanel::soundLine (const Member& m, Colour& dot) const
{
    dot = {};

    if (m.isInstrumentPlugin())
    {
        if (m.midiInput.isEmpty())        { dot = ui::warn; return words::noMidi; }
        if (engine.midiInputAway (m))     { dot = ui::warn; return words::deviceAway (m.midiInput == Member::everyMidiDevice ? String ("MIDI device") : m.midiInput); }
    }
    else if (m.inputChannel < 0)
    {
        dot = ui::warn;
        return words::noInput;
    }

    if (! m.plugin)                       return words::noSound;
    if (m.loading)                        return words::loadingSound (m.plugin->name);
    if (m.loadError.isNotEmpty())         { dot = ui::bad; return words::failed (m.plugin->name); }

    const auto it = presetNames.find (m.id);
    return m.plugin->name + (it != presetNames.end() && it->second.isNotEmpty() ? words::dot + it->second : String());
}

void StagePanel::readPresets()
{
    // One instrument each second: Superior Drummer's kit as last read, or a Neural DSP plugin's preset from its state.
    Array<Member*> withPlugins;

    for (auto* m : engine.members)
        if (m->processor() != nullptr)
            withPlugins.add (m);

    if (withPlugins.isEmpty())
        return;

    auto* m = withPlugins[presetTurn++ % withPlugins.size()];
    String name;

    if (isSuperior (*m))
    {
        name = m->seenPreset.upToFirstOccurrenceOf ("|", false, false);
    }
    else
    {
        static std::map<String, Array<presets::Preset>> lists;   // (each plugin's presets are read from disk once)
        auto found = lists.find (m->plugin->name);

        if (found == lists.end())
            found = lists.emplace (m->plugin->name, presets::listFor (m->plugin->name)).first;

        if (! found->second.isEmpty())
            if (const auto status = presets::statusOf (*m->processor(), found->second); isPositiveAndBelow (status.index, found->second.size()))
                name = found->second.getReference (status.index).name;
    }

    if (presetNames[m->id] != name)
    {
        presetNames[m->id] = name;
        fillMarkers();
    }
}

void StagePanel::placeMarkers()
{
    // Each marker stands on the floor just in front of its player's gear. They never overlap: a later one slides
    // sideways; if that is not enough (or the room is narrow), every marker takes the narrow form.
    const auto roomArea = room.getBounds();
    const auto wantNarrow = [&]
    {
        if (roomArea.getWidth() < 900)
            return true;

        Array<Rectangle<int>> placed;

        for (auto* marker : markers)
        {
            const auto mat = room.matOf (marker->ownerId) + room.getPosition().toFloat();
            auto r = Rectangle<int> (Marker::wideWidth, marker->idealHeight()).withCentre ({ roundToInt (mat.getCentreX()), 0 })
                         .withY (roundToInt (mat.getBottom()) + 4);
            r = r.constrainedWithin (roomArea.reduced (4));

            for (auto& other : placed)
                if (other.intersects (r))
                {
                    const auto right = r.withX (other.getRight() + 6), left = r.withRightX (other.getX() - 6);
                    r = right.getRight() <= roomArea.getRight() - 4 ? right : left;
                }

            for (auto& other : placed)
                if (other.intersects (r) || ! roomArea.reduced (2).contains (r))
                    return true;

            placed.add (r);
        }

        return false;
    }();

    if (wantNarrow != narrowMarkers)
    {
        narrowMarkers = wantNarrow;
        rebuildMarkers();
        fillMarkers();
    }

    Array<Rectangle<int>> placed;

    for (auto* marker : markers)
    {
        const auto mat = room.matOf (marker->ownerId) + room.getPosition().toFloat();
        const auto width = marker->narrow ? Marker::narrowWidth : Marker::wideWidth;
        auto r = Rectangle<int> (width, marker->idealHeight()).withCentre ({ roundToInt (mat.getCentreX()), 0 }).withY (roundToInt (mat.getBottom()) + 4);
        r = r.constrainedWithin (roomArea.reduced (4));

        for (auto& other : placed)
            if (other.intersects (r))
            {
                const auto right = r.withX (other.getRight() + 6), left = r.withRightX (other.getX() - 6);
                r = (right.getRight() <= roomArea.getRight() - 4 ? right : left).constrainedWithin (roomArea.reduced (4));
            }

        placed.add (r);
        marker->setBounds (r);
        marker->layout();
        marker->setVisible (room.isVisible() && ! mat.isEmpty());
    }

    // the selected player's marker on top
    for (auto* marker : markers)
        if (marker->ownerId == room.selectedId)
            marker->toFront (false);
}

//==============================================================================
void StagePanel::soundLineClicked (int memberId, Rectangle<int> screenArea)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    Colour dot;
    const auto line = soundLine (*m, dot);

    if (line == words::noSound)                         showPluginMenu (memberId, screenArea);
    else if (! dot.isTransparent() && dot != ui::bad)   showInputMenu (memberId, screenArea);
}

void StagePanel::showInputMenu (int memberId, Rectangle<int> screenArea)
{
    // the Stage's own input menu (ChannelControls builds it), borrowed: its hidden box is never shown
    menuTarget = memberId;
    picker->refresh();
    picker->inputBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                   [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (memberId) == nullptr)
            return;

        safe->menuTarget = memberId;
        safe->picker->refresh();
        safe->picker->inputBox.setSelectedId (chosen, sendNotificationSync);
        safe->refresh();
    });
}

void StagePanel::showPluginMenu (int memberId, Rectangle<int> screenArea)
{
    menuTarget = memberId;
    picker->refresh();
    picker->pluginBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                    [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (memberId) == nullptr)
            return;

        safe->menuTarget = memberId;
        safe->picker->refresh();
        safe->picker->pluginBox.setSelectedId (chosen, sendNotificationSync);
        safe->refresh();
    });
}

void StagePanel::showAttachMenu (int ownerId, Component* target)
{
    auto* owner = engine.find (ownerId);

    if (owner == nullptr)
        return;

    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    enum { mic = 100, source, acousticItem = 200 };
    PopupMenu menu;
    menu.addSectionHeader (words::addTo + owner->name);
    menu.addItem (mic, words::microphone, owner->type != InstrumentType::vocals && engine.micOf (ownerId) == nullptr);
    menu.addItem (source, words::audioSource);
    menu.addSeparator();

    for (auto type : allInstrumentTypes())
        if (type == InstrumentType::guitar)
        {
            menu.addItem ((int) type + 1, words::electric);
            menu.addItem (acousticItem, words::acoustic);
        }
        else if (type != InstrumentType::vocals)
        {
            menu.addItem ((int) type + 1, instrumentLabel (type));
        }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe = SafePointer<StagePanel> (this), ownerId] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;

        auto& engine = safe->engine;
        auto* o = engine.find (ownerId);

        if (o == nullptr)
            return;

        Member* added = nullptr;

        if (result == acousticItem)   added = &engine.attach (*o, InstrumentType::guitar, true);
        else if (result == source)    added = &engine.attach (*o, InstrumentType::vocals, false, true);
        else                          added = &engine.attach (*o, result == mic ? InstrumentType::vocals : (InstrumentType) (result - 1));

        safe->update();
        safe->select (added->id);
    });
}

void StagePanel::sayUnrecorded()
{
    StringArray who;
    auto& studio = engine.studio();

    for (auto* m : engine.members)
        if (! m->standby && ! studio.wouldRecordInBandTake (m->uid))
        {
            auto* owner = m->ownerId != 0 ? engine.find (m->ownerId) : m;
            const auto player = owner != nullptr ? owner->name : String();
            who.add (! m->plugin ? words::hasNoSound (player, engine.instrumentName (*m)) : words::hasNoInput (player, engine.instrumentName (*m)));
        }

    if (! who.isEmpty())
        say (words::unrecorded (who));
}

//==============================================================================
void StagePanel::fillToolbar()
{
    const auto edit = isEditing();
    const auto empty = engine.members.isEmpty();
    const auto recording = engine.studio().isRecording();
    const auto scenes = engine.scenes.size();
    const auto current = engine.currentScene;
    const auto hasCurrent = isPositiveAndBelow (current, scenes);

    performButton.setToggleState (! edit, dontSendNotification);
    editButton.setToggleState (edit, dontSendNotification);
    performButton.setEnabled (! empty);

    addButton.setVisible (edit);
    addButton.setEnabled (! recording);
    ui::setHelp (addButton, words::addPlayer, recording ? words::notWhileRecording : words::addPlayerHelp);

    previousButton.setEnabled (! empty && current > 0);
    nextButton.setEnabled (! empty && scenes > 0 && current < scenes - 1);
    ui::setHelp (previousButton, words::previousScene, empty ? words::addFirst : current > 0 ? words::recalls (engine.scenes[current - 1]->name) : String());
    ui::setHelp (nextButton, words::nextScene, empty ? words::addFirst : current + 1 < scenes ? words::recalls (engine.scenes[current + 1]->name) : String());
    sceneSelector->setEnabled (! empty || scenes > 0);
    ui::setHelp (*sceneSelector, words::sceneName, empty && scenes == 0 ? words::addFirst : words::sceneHelp);
    ui::setHelp (*nextReadout, words::nextScene, hasCurrent && current + 1 < scenes ? words::nextHelp (engine.scenes[current + 1]->name) : words::noNext);
    nextReadout->setEnabled (hasCurrent && current + 1 < scenes);

    updateButton.setVisible (edit);
    saveNewButton.setVisible (edit);
    updateButton.setEnabled (hasCurrent);
    saveNewButton.setEnabled (! empty);
    ui::setHelp (updateButton, words::updateName, hasCurrent ? words::updateHelp (engine.scenes[current]->name) : words::noSceneToUpdate);
    ui::setHelp (saveNewButton, words::saveNewName, empty ? words::addFirst : words::saveNewHelp);

    signatureButton.setButtonText (String (engine.transport.beatsPerBar.load()) + "/4");

    for (auto* c : std::initializer_list<Component*> { sceneSelector.get(), nextReadout.get(), clickButton.get(), tempo.get(), beatLights.get() })
        c->repaint();
}

void StagePanel::layoutToolbar()
{
    /*  Left to right: Perform / Edit | Add player | previous, scene, next, Next read-out | Update, Save as new |
        click, tempo, time signature, Tap, beat lights. When the window is narrow, items leave in this order:
        beat lights, Next read-out, Save as new, Add player's words (the plus stays), the time signature, Update.
    */
    const auto edit = isEditing();
    auto bar = Rectangle<int> (0, 0, getWidth(), barHeight).withTrimmedBottom (1).reduced (8, 0);
    bar.removeFromRight (toolbarRightReserve);
    const auto groupGap = 15;

    bool shed[6] {};   // beats, next, save as new, add words, signature, update
    const auto widthNeeded = [&]
    {
        auto w = 50 + 38;                                                     // Perform / Edit
        if (edit) w += groupGap + (shed[3] ? 26 : 96);                        // Add player
        w += groupGap + 22 + 2 + 190 + 2 + 22;                                 // previous, scene, next
        if (! shed[1]) w += 10 + 150;                                         // Next
        if (edit) w += groupGap + (shed[5] ? 0 : 58) + (shed[2] ? 0 : 4 + 86); // Update, Save as new
        w += groupGap + 26 + 4 + 82 + (shed[4] ? 0 : 4 + 36) + 4 + 38;          // click, tempo, signature, Tap
        if (! shed[0]) w += 8 + 70;                                           // beat lights
        return w;
    };

    for (int i = 0; i < 6 && widthNeeded() > bar.getWidth(); ++i)
        shed[i] = true;

    const auto inBar = [&bar] (int width) { return bar.removeFromLeft (width).withSizeKeepingCentre (width, ui::controlHeight); };
    dividers.clearQuick();
    const auto divide = [&] { bar.removeFromLeft (7); dividers.add (bar.getX()); bar.removeFromLeft (8); };

    performButton.setBounds (inBar (62));
    editButton.setBounds (inBar (38));

    if (edit)
    {
        divide();
        addButton.setButtonText (shed[3] ? "+" : "+  " + words::addPlayer);
        addButton.setBounds (inBar (shed[3] ? 26 : 96));
    }

    divide();
    previousButton.setBounds (inBar (22));
    bar.removeFromLeft (2);
    sceneSelector->setBounds (inBar (190));
    bar.removeFromLeft (2);
    nextButton.setBounds (inBar (22));

    if (sceneName != nullptr)
        sceneName->setBounds (sceneSelector->getBounds());

    nextReadout->setVisible (! shed[1]);

    if (! shed[1])
    {
        bar.removeFromLeft (10);
        nextReadout->setBounds (inBar (150));
    }

    updateButton.setVisible (edit && ! shed[5]);
    saveNewButton.setVisible (edit && ! shed[2]);

    if (edit && ! (shed[5] && shed[2]))
    {
        divide();

        if (! shed[5])   updateButton.setBounds (inBar (58));
        if (! shed[2])   { if (! shed[5]) bar.removeFromLeft (4); saveNewButton.setBounds (inBar (86)); }
    }

    divide();
    clickButton->setBounds (inBar (26));
    bar.removeFromLeft (4);
    tempo->setBounds (inBar (82));
    signatureButton.setVisible (! shed[4]);

    if (! shed[4])
    {
        bar.removeFromLeft (4);
        signatureButton.setBounds (inBar (36));
    }

    bar.removeFromLeft (4);
    tapButton.setBounds (inBar (38));
    beatLights->setVisible (! shed[0]);

    if (! shed[0])
    {
        bar.removeFromLeft (8);
        beatLights->setBounds (inBar (70));
    }
}

void StagePanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), barHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, barHeight - 1, getWidth(), 1);

    for (const auto x : dividers)
        g.fillRect (x, 0, 1, barHeight - 1);

    if (toolbarRightReserve > 0)
        g.fillRect (getWidth() - 8 - toolbarRightReserve + 1, 0, 1, barHeight - 1);
}

void StagePanel::resized()
{
    layoutToolbar();
    auto area = getLocalBounds().withTrimmedTop (barHeight);
    strip.setVisible (isEditing() && ! engine.members.isEmpty());

    if (strip.isVisible())
        strip.setBounds (area.removeFromBottom (strip.idealHeight()));

    room.setBounds (area);
    room.canMove = isEditing();
    emptyCard->setVisible (engine.members.isEmpty());
    emptyCard->setBounds (emptyCard->getBounds().withCentre (area.getCentre()));
    placeMarkers();
}

void StagePanel::paintOverChildren (Graphics& g)
{
    if (pulseUntil != 0)   // a locked fader was touched: this is where levels are unlocked
    {
        g.setColour (ui::sel);
        g.drawRoundedRectangle (performButton.getBounds().getUnion (editButton.getBounds()).toFloat().expanded (2.0f), ui::corner + 1.0f, 2.0f);
    }
}

//==============================================================================
void StagePanel::showSceneMenu()
{
    // the setlist: recall a scene, or rename, move or delete the current one
    enum { firstScene = 1, renameItem = 1000, earlierItem, laterItem, deleteItem };
    PopupMenu menu;
    menu.addSectionHeader (words::setlist);

    for (int i = 0; i < engine.scenes.size(); ++i)
        menu.addItem (firstScene + i, String (i + 1) + "  " + engine.scenes[i]->name, true, i == engine.currentScene);

    const auto current = engine.currentScene;
    const auto hasCurrent = isPositiveAndBelow (current, engine.scenes.size());
    menu.addSeparator();
    menu.addItem (renameItem, words::rename, hasCurrent);
    menu.addItem (earlierItem, words::moveEarlier, hasCurrent && current > 0);
    menu.addItem (laterItem, words::moveLater, hasCurrent && current < engine.scenes.size() - 1);
    menu.addSeparator();
    menu.addItem (deleteItem, words::deleteScene, hasCurrent);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (sceneSelector.get()), [safe = SafePointer<StagePanel> (this), current] (int chosen)
    {
        if (safe == nullptr || chosen <= 0)
            return;

        auto& engine = safe->engine;

        if (chosen == renameItem)          safe->startSceneRename (current);
        else if (chosen == earlierItem)    engine.moveScene (current, -1);
        else if (chosen == laterItem)      engine.moveScene (current, 1);
        else if (chosen == deleteItem && engine.scenes[current] != nullptr)
        {
            const auto name = engine.scenes[current]->name;
            confirm (*safe, words::deleteTitle (name), words::cantUndo, words::deleteButton, [safe, current, name]
            {
                if (safe != nullptr && safe->engine.scenes[current] != nullptr && safe->engine.scenes[current]->name == name)
                    safe->engine.deleteScene (current);
            });
        }
        else if (isPositiveAndBelow (chosen - firstScene, engine.scenes.size()))
            engine.recallScene (chosen - firstScene);

        safe->refresh();
    });
}

void StagePanel::saveNewScene()
{
    if (engine.members.isEmpty())
        return;

    const auto index = engine.addScene();
    update();
    startSceneRename (index);
}

void StagePanel::startSceneRename (int index)
{
    auto* scene = engine.scenes[index];

    if (scene == nullptr)
        return;

    sceneName = std::make_unique<TextEditor>();
    sceneName->getProperties().set ("scene", index);
    ui::setHelp (*sceneName, words::sceneNameField, words::sceneNameHelp);
    sceneName->setFont (ui::body());
    sceneName->setIndents (6, 3);
    sceneName->setColour (TextEditor::outlineColourId, ui::sel);
    sceneName->setColour (TextEditor::focusedOutlineColourId, ui::sel);
    sceneName->setText (scene->name, false);
    addAndMakeVisible (*sceneName);
    sceneName->setBounds (sceneSelector->getBounds());
    sceneName->selectAll();
    sceneName->grabKeyboardFocus();

    const auto finish = [safe = SafePointer<StagePanel> (this), index] (bool keep)
    {
        MessageManager::callAsync ([safe, index, keep]
        {
            if (safe == nullptr || safe->sceneName == nullptr)
                return;

            const auto name = safe->sceneName->getText().trim();
            safe->sceneName.reset();

            if (keep && name.isNotEmpty())
                safe->engine.renameScene (index, name);

            safe->refresh();

            if (safe->isShowing())
                safe->grabKeyboardFocus();
        });
    };

    sceneName->onReturnKey = [finish] { finish (true); };
    sceneName->onFocusLost = [finish] { finish (true); };
    sceneName->onEscapeKey = [finish] { finish (false); };
}

//==============================================================================
bool StagePanel::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (! mods.isAnyModifierKeyDown() && (key.getKeyCode() == 'P' || key.getTextCharacter() == 'p'))
    {
        if (! engine.members.isEmpty())
            setEditing (! editing);

        return true;
    }

    if (key.isKeyCode (KeyPress::escapeKey))
    {
        if (editing && ! engine.members.isEmpty())
        {
            setEditing (false);
            return true;
        }

        return false;
    }

    return false;
}

//==============================================================================
namespace
{
var rectIn (const Component& c, Rectangle<int> r, const Component& window)
{
    const auto at = window.getLocalArea (&c, r);
    auto* o = new DynamicObject();
    o->setProperty ("x", at.getX());
    o->setProperty ("y", at.getY());
    o->setProperty ("w", at.getWidth());
    o->setProperty ("h", at.getHeight());
    return var (o);
}
}

String StagePanel::test (const StringArray& w)
{
    update();
    const auto verb = w[0];

    if (verb == "select")
    {
        select (w[1] == "none" ? 0 : w[1].getIntValue());
    }
    else if (verb == "mode")
    {
        setEditing (w[1] == "edit");
    }
    else if (verb == "lock")
    {
        setLevelsLocked (w[1] != "off");
    }
    else if (verb == "live" || verb == "mute" || verb == "fader" || verb == "wheel" || verb == "doubleclick")
    {
        // live <id> | mute <id> [alt] | fader <id> <dB> (as a drag would) | wheel <id> | doubleclick <id>: on the marker's row
        ChannelStrip* strip = nullptr;

        for (auto* mk : markers)
            for (auto& r : mk->rows)
                if (r.id == w[1].getIntValue())
                    strip = r.strip.get();

        if (strip == nullptr)
            return "no marker row: " + w[1] + "\n";

        const auto at = [strip] (Rectangle<int> r) { return r.getCentre().toFloat(); };
        const auto event = [strip] (Point<float> p, ModifierKeys mods, int clicks = 1)
        {
            return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                               strip, strip, Time::getCurrentTime(), p, Time::getCurrentTime(), clicks, false);
        };

        if (verb == "live")
        {
            if (strip->onLive != nullptr) strip->onLive();
        }
        else if (verb == "mute")
        {
            const auto m = strip->letters.size() - 1;
            strip->onLetter (m, w[2] == "alt" ? ModifierKeys (ModifierKeys::altModifier) : ModifierKeys());
        }
        else if (verb == "fader")
        {
            // a real drag on the fader: down on the cap, across to the value wanted, up
            const auto f = strip->faderBounds();
            const auto from = Point<float> ((float) f.getX() + (float) f.getWidth() * ChannelStrip::positionOf (strip->fader()), (float) f.getCentreY());
            const auto to = Point<float> ((float) f.getX() + (float) f.getWidth() * ChannelStrip::positionOf (w[2].getFloatValue()), (float) f.getCentreY());
            Component::SafePointer<ChannelStrip> alive (strip);
            strip->mouseDown (event (from, ModifierKeys (ModifierKeys::leftButtonModifier)));

            if (alive == nullptr)
                return "the row was rebuilt on mouse-down\n";
            strip->mouseDrag (MouseEvent (Desktop::getInstance().getMainMouseSource(), to, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          strip, strip, Time::getCurrentTime(), from, Time::getCurrentTime(), 1, true));
            strip->mouseUp (event (to, {}));

            if (! strip->faderLocked && std::abs (strip->fader() - w[2].getFloatValue()) > 1.0f)
                return "the fader drag ended at " + String (strip->fader(), 1) + " (from " + String (from.x) + " to " + String (to.x) + " in " + f.toString() + ")\n";
        }
        else if (verb == "wheel")
        {
            MouseWheelDetails d { 0.0f, 0.2f, false, false, false };
            strip->mouseWheelMove (event (at (strip->faderBounds()), {}), d);
        }
        else
        {
            strip->mouseDoubleClick (event (at (strip->faderBounds()), {}, 2));
        }
    }
    else if (verb == "drag")
    {
        // drag <player id> <dx> <dy>: the player's gear dragged by that many pixels (Edit only, as by hand)
        for (auto* c : room.getChildren())
            if (auto* mc = dynamic_cast<MemberComponent*> (c); mc != nullptr && mc->memberId == w[1].getIntValue())
            {
                const auto p = mc->spriteArea.getCentre();
                const auto to = p + Point<float> (w[2].getFloatValue(), w[3].getFloatValue());
                mc->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                           mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
                // (the drag reads screen positions: move the event's source as far)
                mc->mouseDrag (MouseEvent (Desktop::getInstance().getMainMouseSource(), to, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                           mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, true));
                mc->mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), to, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, true));
                return {};
            }

        return "no such player in the room: " + w[1] + "\n";
    }
    else if (verb == "key")
    {
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 1));

        if (! key.isValid() || ! keyPressed (key))
            return "key not taken: " + w.joinIntoString (" ") + "\n";
    }
    else if (verb == "tempo")
    {
        engine.setBpm (w[1].getFloatValue());
    }
    else if (verb == "signature")
    {
        engine.setBeatsPerBar (w[1].getIntValue());
    }
    else if (verb == "scene")
    {
        // scene recall <n> | update | new [name] | rename <n> <name> | move <n> <delta> | delete <n>   (scenes count from 0)
        const auto what = w[1];
        const auto n = w[2].getIntValue();

        if (what == "recall")        engine.recallScene (n);
        else if (what == "update")   updateButton.onClick();
        else if (what == "new")      { saveNewScene(); if (sceneName != nullptr && w[2].isNotEmpty()) { sceneName->setText (w.joinIntoString (" ", 2)); sceneName->onReturnKey(); } }
        else if (what == "rename")   engine.renameScene (n, w.joinIntoString (" ", 3));
        else if (what == "move")     engine.moveScene (n, w[3].getIntValue());
        else if (what == "delete")   engine.deleteScene (n);
        else                         return "no such scene action: " + what + "\n";
    }
    else if (verb == "dump")
    {
        auto* window = getTopLevelComponent();
        auto* root = new DynamicObject();
        root->setProperty ("mode", isEditing() ? "edit" : "perform");
        root->setProperty ("selected", selected());
        root->setProperty ("room", rectIn (room, room.getLocalBounds(), *window));
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("said", said);
        root->setProperty ("bpm", engine.transport.bpm.load());
        root->setProperty ("beatsPerBar", engine.transport.beatsPerBar.load());
        root->setProperty ("click", engine.transport.clickOn.load());
        StringArray names;

        for (auto* scene : engine.scenes)
            names.add (scene->name);

        root->setProperty ("scenes", names);
        Array<var> items;

        for (auto* c : std::initializer_list<Component*> { &performButton, &editButton, &addButton, &previousButton, sceneSelector.get(), &nextButton,
                                                           nextReadout.get(), &updateButton, &saveNewButton, clickButton.get(), tempo.get(),
                                                           &signatureButton, &tapButton, beatLights.get() })
        {
            if (! c->isVisible())
                continue;

            auto* o = new DynamicObject();
            const auto name = c->getProperties()[ui::helpNameId].toString();
            o->setProperty ("name", dynamic_cast<TextButton*> (c) != nullptr && ui::styleOf (*c).isEmpty() ? dynamic_cast<TextButton*> (c)->getButtonText() : name);
            o->setProperty ("enabled", c->isEnabled());
            o->setProperty ("rect", rectIn (*c, c->getLocalBounds(), *window));
            items.add (var (o));
        }

        root->setProperty ("toolbar", items);
        root->setProperty ("lock", lockLevels);
        root->setProperty ("empty", engine.members.isEmpty());
        root->setProperty ("emptyCard", emptyCard->isVisible());
        root->setProperty ("stripShown", strip.isVisible());
        Array<var> list;

        for (auto* mk : markers)
        {
            auto* o = new DynamicObject();
            o->setProperty ("player", mk->ownerId);
            o->setProperty ("name", mk->name);
            o->setProperty ("narrow", mk->narrow);
            o->setProperty ("visible", mk->isVisible());
            o->setProperty ("plus", mk->plus.isVisible());
            o->setProperty ("rect", rectIn (*mk, mk->getLocalBounds(), *window));
            Array<var> rows;

            for (auto& r : mk->rows)
            {
                auto* ro = new DynamicObject();
                const auto& st = *r.strip;
                ro->setProperty ("id", r.id);
                ro->setProperty ("name", st.name);
                ro->setProperty ("live", st.live == ChannelStrip::Live::on ? "on" : st.live == ChannelStrip::Live::hollow ? "hollow" : "none");
                ro->setProperty ("standby", st.standby);
                ro->setProperty ("muted", st.quiet);
                ro->setProperty ("locked", st.faderLocked);
                ro->setProperty ("fader", st.hasFader ? var (st.fader()) : var());
                ro->setProperty ("selected", st.selected);
                ro->setProperty ("line", r.line);
                ro->setProperty ("dot", r.dot.isTransparent() ? String() : r.dot == ui::bad ? String ("red") : String ("orange"));
                StringArray letters;

                for (const auto& l : st.letters)
                    letters.add (l.letter + (l.state == ChannelStrip::Letter::off ? ":off" : ":on"));

                ro->setProperty ("letters", letters.joinIntoString (" "));
                ro->setProperty ("wash", ! st.wash.isTransparent());
                ro->setProperty ("rect", rectIn (st, st.getLocalBounds(), *window));

                if (st.hasFader)
                    ro->setProperty ("faderRect", rectIn (st, st.faderBounds(), *window));

                rows.add (var (ro));
            }

            o->setProperty ("rows", rows);
            list.add (var (o));
        }

        root->setProperty ("markers", list);
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else
    {
        return "unknown: stagetab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
