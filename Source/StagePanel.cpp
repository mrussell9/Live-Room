#include "StagePanel.h"
#include "Studio/Studio.h"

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
    room.select (memberId);
}

void StagePanel::update()
{
    stale = false;
    room.sync();
    strip.refresh();
    fillToolbar();
    resized();
    repaint();
}

void StagePanel::tick()
{
    if (said.isNotEmpty() && Time::getMillisecondCounterHiRes() - saidAt > 8000.0)
        say ({});

    if (stale)
        update();

    room.refreshMeters();

    if (const auto beat = engine.transport.beatInBar.load(); beat != shownBeat)
    {
        shownBeat = beat;
        beatLights->repaint();
    }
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
    strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    room.setBounds (area);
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
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else
    {
        return "unknown: stagetab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
