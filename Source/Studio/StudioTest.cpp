#include "StudioView.h"
#include "../StageArt.h"
#include "../Presets.h"
#include "../Looks.h"

/*  A developer's aid, only in a test copy (LIVEROOM_DATA_DIR set) started with LIVEROOM_STUDIO_TEST=<folder>.

    The Studio's editing is done with the mouse, and a test can't hold one. So this watches the folder for a
    file called run.txt, plays its lines into the view as real mouse and key events (the same mouseDown,
    mouseDrag, mouseUp and keyPressed the user's hand would cause), and writes done.txt when it has finished.
    A test then reads the project back to see that the edit really happened.

      wait <ms>
      mouse <lanes|ruler|headers|view> <down|drag|up|move|double> <x> <y> [shift] [alt] [cmd]
      wheel <lanes|ruler|headers> <x> <y> <deltaX> <deltaY> [shift] [alt] [cmd]
      magnify <lanes|ruler> <x> <y> <scale>
      key <description>             e.g.  key cmd + d     key spacebar     key delete     key shift + cmd + z
      shot <file.png>               a picture of the whole window
      menubar <index> <file.png>    the window's own menu bar (Windows): that menu dropped down, a picture of the
                                    window with it open over it, and the menu closed again
      dump <file.json>              where everything is: zoom, scroll, each row and clip with its rectangle in the lanes
      stats <file.json> [reset]     how long drawing has been taking
      do <fit | fitsel | export | settings | newproject | rename | close | selectall | deselect>
      do zone <mixer|editor|effects|close> [max]    the lower zone, as X, E, D (Shift: max) and closing do
      do panel <inspector|browser> <on|off>         a side panel
      do browser <tab effects|files | search <words> | select <row> | return | drop <x> <y>>
                                    the browser; drop hands the selected row's drag to the target under x y (in the view),
                                    as a drag does, with the plugin view hidden first and shown again after
      mouse zone <down|drag|up|double> <x> <y>      the lower zone (its divider is its top 5 px)
      do select <clip id> ...
      do zoom <pixels per second>   do scroll <sample> <y>   do tool <split|pointer>   do snap <on|off>
      do take <clip id>             choose that take
      do notefield <clip|pitch|start|length|velocity> <text>    the Editor's typed fields, then Return
      do rename <clip id> <name>
      do tab <stage|mixer|studio>
      do mixertab <words>           the Mixes tab (MixerPanel::test): mix, select, fader, scroll, key, moreme, copy, undocopy, fold,
                                    output, openoutput, closemenu, clicktick, mutedlink <id> (its "Muted for everyone ›" note), dump <file.json>; pan (Design/04 1.4.1):
                                    pandrag <id> <dx> [shift], pandouble <id>, panalt <id> (Option-click), panwheel <id> <notches>,
                                    panread <id> (opens the read-out for typing: then type and editkey), panclick <id>; mute in this
                                    mix: mute <id> (a click on M), mutemenu <id> <0|1|2> (answers the M menu: 0 Escape), note <id>
                                    (a click on the state note), forgethint (the one-time Main mix pan line); and
                                    (MainComponent::testMixer) hover <x> <y>, unhover, windowkey <key> (a key as the whole window gets it)
      do stagetab <words>           the Stage tab (StagePanel::test), with the same hover, unhover and windowkey; warning <id> clicks
                                    a row's line ("Muted in your mix" opens that player's mix); standsat <player> [show | <place>]
                                    (Stands at's rows read, its menu shown, or a row chosen); sheet wish <place|none>
      do effects <words>            a track's effects panel: open <track> <effect>, show [off], dump <file.json>, turn <effect> <control> <0..1>, and (EffectsPanel::test)
                                    press <button>, fold <effect>, light <effect>, height <points>, place wants <w> <h>
      do engine <words>             the mix engine itself, with no screen (docs/mixes-headroom-plan.md): pan <id> <-1..1> (Main mix),
                                    sendpan <owner> <id> <-1..1>, sendmute <owner> <id> <on|off> (a player's mix),
                                    mainoutput <code|off>, dump <file.json> (every pan, send, mute in a mix, single-output state,
                                    each mix's limiter and each channel's meter before and after the Main mix volume);
                                    a stand-in for a doubled amp (docs/nam-plan.md 5e section 5): doubled <id> <on|off|amp>,
                                    leftonly <id> (the channel's right side silent until it is next wired);
                                    places in the room (StagePlaces.h): station <player> <place> (Stands at), undomove,
                                    places <file.json> (each player's station, notInRoom, kind; the undo; the last notice;
                                    every instrument's amp picture as chosen and as the rooms draw it, looks::rigOf);
                                    the band's room (docs/rooms-plan.md; Engine.h): room <room id> (Engine::setRoom: a move, or a
                                    new band's choice), roomfit <room id> <file.json> (Engine::canSetRoom), addplayer <type>
                                    (Engine::addPlayer), addsaved <uid>, scenefit <scene> <file.json> (Engine::sceneFit), save
                                    (the band's file written now, Engine::save, not a few seconds after the change); the
                                    places dump has the room under "band", a scene refused for it under "roomRefusal", and the
                                    counts of Members, graph nodes and slots under "made";
                                    amp pictures (Looks.h): look <instrument> <head|-> <cab|-> <board|-> (Engine::setAmpLook,
                                    - for not chosen), ampshown <instrument> <on|off> (Engine::setAmpShown);
                                    pieces <catalogue folder> <file.json> (the band laid out on that catalogue's spots by
                                    stage::layout, StageArt.h: no picture is read or made, and no path may hold a space);
                                    pieces <catalogue folder> <file.json> equipment <player> <instrument> (that player's gear
                                    in an equipment room's catalogue, stage::layoutEquipment; instrument 0: the live one);
                                    rooms <live catalogue> <equipment catalogue> <w> <h> <player> <file.json> (what the two
                                    rooms' pictures cost together at w x h pixels, stage::measureRooms: no window)
      type <text>                   replaces what is in the text field that is open (a rename, the tempo, a name panel)
      editkey <description>         a key pressed while that field has the keyboard: the field first, then whatever is above it
      do nameproject <new|rename> <name>     what the project-name panel does when its button is pressed
*/
namespace studio
{
namespace
{
class TestDriver final : public Timer
{
public:
    TestDriver (StudioView& v, const File& f)  : view (v), folder (f)
    {
        folder.createDirectory();
        startTimer (50);
    }

private:
    /** The effects panel, and whether its track stands in sight above it. */
    void dumpEffects (const File& file)
    {
        const auto d = view.effects.describe();

        if (auto* o = d.getDynamicObject())
        {
            if (const auto p = view.arrange.daw.effectProcessor ((int) d["effect"]); p != nullptr && ! p->getParameters().isEmpty())
                o->setProperty ("control", p->getParameters()[0]->getValue());   // (the open effect's first control)

            o->setProperty ("viewHeight", view.arrange.viewHeight);
            o->setProperty ("windowHeight", view.getTopLevelComponent()->getHeight());
            o->setProperty ("marked", view.arrange.panelTrack);

            for (auto& row : view.arrange.rows())
                if (row.id == view.effects.trackShown())
                {
                    o->setProperty ("rowTop", row.y - view.arrange.scrollY);
                    o->setProperty ("rowHeight", row.height);
                }
        }

        file.replaceWithText (JSON::toString (d));
    }

    void timerCallback() override
    {
        if (lines.isEmpty())
        {
            const auto script = folder.getChildFile ("run.txt");

            if (! script.existsAsFile())
                return;

            lines = StringArray::fromLines (script.loadFileAsString());
            // done.txt goes first, run.txt second: a test that sees run.txt gone must never find an old done.txt
            folder.getChildFile ("done.txt").deleteFile();
            script.deleteFile();
            errors.clear();
            waitUntil = 0;
            running = true;
        }

        while (! lines.isEmpty() && Time::getMillisecondCounter() >= waitUntil)
        {
            const auto line = lines[0].trim();
            lines.remove (0);

            if (line.isNotEmpty() && ! line.startsWithChar ('#'))
                run (line);

            waitUntil = jmax (waitUntil, Time::getMillisecondCounter() + 15);   // let what it set off happen
        }

        if (lines.isEmpty() && running)
        {
            // once per script, after its last line (not on every idle tick, which let a stale "ok" outlive the next run)
            running = false;
            folder.getChildFile ("done.txt").replaceWithText (errors.isEmpty() ? String ("ok\n") : errors);
        }
    }

    Component* target (const String& name)
    {
        if (name == "lanes")     return &view.lanes;
        if (name == "ruler")     return &view.ruler;
        if (name == "headers")   return &view.headers;
        if (name == "piano")     return &view.pianoRoll;
        if (name == "songs")     return &view.songs;
        if (name == "zone")      return &view.zone;

        if (name == "recordband" && view.getParentComponent() != nullptr)
            if (auto* control = view.getParentComponent()->findChildWithID ("recordBand"))
                return control;

        if (name == "window" && view.getParentComponent() != nullptr)   return view.getParentComponent();
        return &view;
    }

    static ModifierKeys modsIn (const StringArray& words, int from, int buttons)
    {
        auto flags = buttons;

        for (int i = from; i < words.size(); ++i)
        {
            if (words[i] == "shift")   flags |= ModifierKeys::shiftModifier;
            if (words[i] == "alt")     flags |= ModifierKeys::altModifier;
            if (words[i] == "cmd")     flags |= ModifierKeys::commandModifier;
        }

        return ModifierKeys (flags);
    }

    MouseEvent event (Component& c, Point<float> at, ModifierKeys mods, int clicks, bool dragged) const
    {
        return { Desktop::getInstance().getMainMouseSource(), at, mods, MouseInputSource::defaultPressure,
                 MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
                 &c, &c, Time::getCurrentTime(), dragged ? downAt : at, downTime, clicks, dragged };
    }

    void run (const String& line)
    {
        const auto words = StringArray::fromTokens (line, " ", "\"");
        const auto what = words[0];
        const auto number = [&words] (int i) { return words[i].getDoubleValue(); };

        if (what == "wait")
        {
            waitUntil = Time::getMillisecondCounter() + (uint32) words[1].getIntValue();
        }
        else if (what == "mouse")
        {
            auto* area = target (words[1]);
            const auto kind = words[2];
            const Point<float> inArea ((float) number (3), (float) number (4));

            if (kind == "down" || kind == "move" || kind == "double")
            {
                // whatever is under that point takes it, as with a real mouse
                auto* under = area->getComponentAt (inArea.toInt());
                pressed = under != nullptr ? under : area;
                downAt = pressed->getLocalPoint (area, inArea);
                downTime = Time::getCurrentTime();
                const auto mods = modsIn (words, 5, kind == "move" ? 0 : ModifierKeys::leftButtonModifier);

                if (kind == "down")          pressed->mouseDown (event (*pressed, downAt, mods, 1, false));
                else if (kind == "move")     pressed->mouseMove (event (*pressed, downAt, mods, 0, false));
                else
                {
                    pressed->mouseDown (event (*pressed, downAt, mods, 2, false));
                    pressed->mouseDoubleClick (event (*pressed, downAt, mods, 2, false));
                    pressed->mouseUp (event (*pressed, downAt, modsIn (words, 5, 0), 2, false));
                }
            }
            else if (pressed != nullptr)
            {
                const auto at = pressed->getLocalPoint (area, inArea);

                if (kind == "drag")   pressed->mouseDrag (event (*pressed, at, modsIn (words, 5, ModifierKeys::leftButtonModifier), 1, true));
                else                  pressed->mouseUp (event (*pressed, at, modsIn (words, 5, 0), 1, true));
            }
        }
        else if (what == "wheel")
        {
            auto* area = target (words[1]);
            MouseWheelDetails details;
            details.deltaX = (float) number (4);
            details.deltaY = (float) number (5);
            details.isReversed = false;
            details.isSmooth = true;
            details.isInertial = false;
            area->mouseWheelMove (event (*area, { (float) number (2), (float) number (3) }, modsIn (words, 6, 0), 0, false), details);
        }
        else if (what == "magnify")
        {
            auto* area = target (words[1]);
            area->mouseMagnify (event (*area, { (float) number (2), (float) number (3) }, ModifierKeys(), 0, false), (float) number (4));
        }
        else if (what == "key")
        {
            const auto key = KeyPress::createFromDescription (line.fromFirstOccurrenceOf ("key ", false, false));

            if (! key.isValid() || ! view.keyPressed (key))
                errors << "key not taken: " << line << "\n";
        }
        else if (what == "type" || what == "editkey")
        {
            // the text field that is open in the Studio (a rename, the tempo, a name panel)
            std::function<TextEditor* (Component&)> find = [&find] (Component& c) -> TextEditor*
            {
                for (auto* child : c.getChildren())
                    if (child->isVisible())
                    {
                        if (auto* editor = dynamic_cast<TextEditor*> (child); editor != nullptr && ! (bool) editor->getProperties()["alwaysShown"])
                            return editor;   // (not the browser's search or the Editor's note fields: those have verbs of their own)
                        if (auto* inside = find (*child))                       return inside;
                    }

                return nullptr;
            };

            // (anywhere in the window: the field for a new song's name can be in the top bar)
            auto* editor = view.getParentComponent() != nullptr ? find (*view.getParentComponent()) : find (view);
            keyTaker = "no text field";

            if (editor == nullptr)
            {
                errors << "no text field open: " << line << "\n";
            }
            else if (what == "type")
            {
                editor->selectAll();
                editor->insertTextAtCaret (line.fromFirstOccurrenceOf ("type ", false, false));
            }
            else
            {
                // As the system does it: the field has first refusal, then each component above it in turn.
                const auto key = KeyPress::createFromDescription (line.fromFirstOccurrenceOf ("editkey ", false, false));
                const Component::SafePointer<Component> safe (editor);
                keyTaker = "nobody";

                if (editor->keyPressed (key))
                {
                    keyTaker = "the text field";
                }
                else
                {
                    for (auto* c = safe != nullptr ? safe->getParentComponent() : nullptr; c != nullptr; c = c->getParentComponent())
                        if (c->keyPressed (key))
                        {
                            keyTaker = c == &view ? "the Studio" : "another component";
                            break;
                        }
                }
            }
        }
        else if (what == "size")
        {
            // size <width> <height>: the window's contents at that size, as --size sets it at the start (a window resized by hand)
            if (auto* window = view.getParentComponent())
                if (auto* top = dynamic_cast<ResizableWindow*> (window->getTopLevelComponent()))
                    top->setContentComponentSize ((int) number (1), (int) number (2));
        }
        else if (what == "shot")
        {
            if (auto* window = view.getParentComponent())
            {
                const auto image = window->createComponentSnapshot (window->getLocalBounds(), true, 2.0f);
                const File file (line.fromFirstOccurrenceOf ("shot ", false, false).trim());
                file.deleteFile();
                FileOutputStream out (file);
                PNGImageFormat().writeImageToStream (image, out);
            }
        }
        else if (what == "menubar")
        {
            // menubar <index> <file.png>: the window's own menu bar (Windows; the Mac's is the system's, outside the
            // window). That menu drops down, as a click on its name does, a picture is taken at once of the whole window,
            // menu bar included, with the menu drawn where it hangs, and the menu is closed again, as Escape does. (At
            // once: a menu closes by itself when its window is not the front one, as a test copy's often is not.)
            auto* top = dynamic_cast<DocumentWindow*> (view.getTopLevelComponent());
            auto* bar = top != nullptr ? dynamic_cast<MenuBarComponent*> (top->getMenuBarComponent()) : nullptr;

            if (bar == nullptr)
            {
                errors << "no menu bar in the window: " << line << "\n";
            }
            else
            {
                bar->showMenu ((int) number (1));
                auto* menu = Component::getCurrentlyModalComponent();
                const auto at = menu != nullptr && menu != top ? menu->getScreenBounds() - top->getScreenPosition() : Rectangle<int>();
                const auto whole = top->getLocalBounds().getUnion (at);
                const auto scale = 2.0f;
                Image image (Image::ARGB, roundToInt ((float) whole.getWidth() * scale), roundToInt ((float) whole.getHeight() * scale), true);
                {
                    Graphics g (image);
                    g.drawImageAt (top->createComponentSnapshot (top->getLocalBounds(), true, scale),
                                   roundToInt ((float) -whole.getX() * scale), roundToInt ((float) -whole.getY() * scale));

                    if (! at.isEmpty())
                        g.drawImageAt (menu->createComponentSnapshot (menu->getLocalBounds(), true, scale),
                                       roundToInt ((float) (at.getX() - whole.getX()) * scale), roundToInt ((float) (at.getY() - whole.getY()) * scale));
                }

                PopupMenu::dismissAllActiveMenus();

                if (at.isEmpty())
                    errors << "menubar: no menu opened: " << line << "\n";

                const File file (words[2]);
                file.deleteFile();
                FileOutputStream out (file);
                PNGImageFormat().writeImageToStream (image, out);
            }
        }
        else if (what == "shotdialog")
        {
            // the front dialog window (audio settings, say), which is not part of the main window's picture
            for (int i = TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
                if (auto* dialog = dynamic_cast<DialogWindow*> (TopLevelWindow::getTopLevelWindow (i)))
                {
                    const auto image = dialog->createComponentSnapshot (dialog->getLocalBounds(), true, 2.0f);
                    const File file (line.fromFirstOccurrenceOf ("shotdialog ", false, false).trim());
                    file.deleteFile();
                    FileOutputStream out (file);
                    PNGImageFormat().writeImageToStream (image, out);
                    dialog->closeButtonPressed();

                    break;
                }
        }
        else if (what == "dump")
        {
            File (line.fromFirstOccurrenceOf ("dump ", false, false).trim()).replaceWithText (JSON::toString (describe()));
        }
        else if (what == "rulertext")
        {
            // rulertext <file>: the ruler's words as the last paint drew them (after repainting it whole)
            view.ruler.repaint();
            Image probe (Image::ARGB, jmax (1, view.ruler.getWidth()), jmax (1, view.ruler.getHeight()), true);
            Graphics pg (probe);
            view.ruler.paintEntireComponent (pg, false);
            Array<var> list;

            for (const auto& t : view.ruler.drawnText)
            {
                auto* o = new DynamicObject();
                o->setProperty ("text", t.text);
                o->setProperty ("x", t.area.getX());
                o->setProperty ("y", t.area.getY());
                o->setProperty ("w", t.area.getWidth());
                o->setProperty ("h", t.area.getHeight());
                list.add (var (o));
            }

            File (words[1]).replaceWithText (JSON::toString (var (list)));
        }
        else if (what == "stats")
        {
            auto* o = new DynamicObject();
            const auto& s = view.lanes.stats;
            o->setProperty ("lanePaints", s.paints);
            o->setProperty ("laneMsTotal", s.totalMs);
            o->setProperty ("laneMsAverage", s.paints > 0 ? s.totalMs / s.paints : 0.0);
            o->setProperty ("laneMsSlowest", s.slowestMs);
            o->setProperty ("lanePixelsAverage", s.paints > 0 ? s.pixels / s.paints : 0.0);
            o->setProperty ("lanePixelsWhole", (double) view.lanes.getWidth() * view.lanes.getHeight());
            o->setProperty ("frames", view.frameStats.frames);
            o->setProperty ("frameMsAverage", view.frameStats.frames > 0 ? view.frameStats.totalMs / view.frameStats.frames : 0.0);
            o->setProperty ("frameMsSlowest", view.frameStats.slowestMs);
            o->setProperty ("pianoPaints", view.pianoRoll.stats.paints);
            o->setProperty ("pianoMsAverage", view.pianoRoll.stats.paints > 0 ? view.pianoRoll.stats.totalMs / view.pianoRoll.stats.paints : 0.0);
            o->setProperty ("pianoMsSlowest", view.pianoRoll.stats.slowestMs);
            o->setProperty ("firstPictureMs", view.arrange.peaks.firstPictureMs());
            o->setProperty ("allPicturesMs", view.arrange.peaks.allPicturesMs());
            File (words[1]).replaceWithText (JSON::toString (var (o)));

            if (words[2] == "reset")
            {
                view.lanes.stats = {};
                view.pianoRoll.stats = {};
                view.frameStats = {};
            }
        }
        else if (what == "do")
        {
            auto& a = view.arrange;
            const auto verb = words[1];

            if (verb == "fit")               a.zoomToFit();
            else if (verb == "fitsel")       a.zoomToSelection();
            else if (verb == "export")       view.showExport();
            else if (verb == "settings")     view.showSettings();
            else if (verb == "mixer")        view.showMixer (true);
            else if (verb == "zone")         // zone <mixer|editor|effects|close> [max]: as its keys do
                view.showZone (words[2] == "mixer" ? LowerZone::Tab::mixer : words[2] == "editor" ? LowerZone::Tab::editor
                                 : words[2] == "effects" ? LowerZone::Tab::effects : LowerZone::Tab::none, words[3] == "max");
            else if (verb == "heights")      // heights <small|medium|large>: the corner's menu
                view.setAllHeights (words[2] == "small" ? look::stage4::trackSmall : words[2] == "large" ? look::stage4::trackLarge : look::stage4::trackMedium);
            else if (verb == "panel")        // panel <inspector|browser> <on|off>
                (words[2] == "browser" ? (void) view.showBrowser (words[3] != "off") : (void) view.showInspector (words[3] != "off"));
            else if (verb == "browser" && words[2] == "drop")
            {
                const Point<int> at (words[3].getIntValue(), words[4].getIntValue());
                const auto dragged = view.browser.dragDescription();
                auto* under = view.getComponentAt (at);
                DragAndDropTarget* found = nullptr;

                for (auto* c = under; c != nullptr && found == nullptr; c = c->getParentComponent())
                    found = dynamic_cast<DragAndDropTarget*> (c);

                if (dragged.isEmpty())
                    errors << "browser drop: no row chosen\n";
                else if (found == nullptr)
                    errors << "browser drop: nothing takes a drop there\n";
                else
                {
                    auto* target = dynamic_cast<Component*> (found);
                    const DragAndDropTarget::SourceDetails details (dragged, &view.browser, target->getLocalPoint (&view, at));

                    if (view.browser.onDragStarting != nullptr)
                        view.browser.onDragStarting();

                    keyTaker = found->isInterestedInDragSource (details) ? "taken" : "refused";

                    if (keyTaker == "taken")
                    {
                        found->itemDragEnter (details);   // (as a real drag: entered, moved over, dropped)
                        found->itemDragMove (details);
                        found->itemDropped (details);
                    }

                    keyTaker << ((bool) view.effects.describe()["dragging"] ? ", plugin view hidden" : ", plugin view shown");

                    view.dragOperationEnded (details);
                }
            }
            else if (verb == "browser")
            {
                StringArray rest (words);
                rest.removeRange (0, 2);
                view.browser.test (rest, errors);
            }
            else if (verb == "effects")
            {
                StringArray rest (words);
                rest.removeRange (0, 2);

                if (rest[0] == "open")         view.openEffectInPanel (rest[1].getIntValue(), rest[2].getIntValue());
                else if (rest[0] == "show")    view.showEffects (rest[1] != "off");
                else if (rest[0] == "menu")    showEffectsMenu (a, a.project.trackWithId (rest[1].getIntValue()), &view.headers);
                else if (rest[0] == "dump")    dumpEffects (File (line.fromFirstOccurrenceOf ("dump ", false, false).trim()));
                else if (rest[0] == "turn")    // a person turning a control of the effect's own
                {
                    if (const auto p = a.daw.effectProcessor (rest[1].getIntValue()); p != nullptr && isPositiveAndBelow (rest[2].getIntValue(), p->getParameters().size()))
                        p->getParameters()[rest[2].getIntValue()]->setValueNotifyingHost (rest[3].getFloatValue());
                    else
                        errors << "no such control\n";
                }
                else                           errors << view.effects.test (rest);
            }
            else if (verb == "newsong")      { if (! a.daw.newSong (line.fromFirstOccurrenceOf ("newsong ", false, false))) errors << "newSong refused\n"; }
            else if (verb == "renamesong")   { if (! a.daw.renameSong (line.fromFirstOccurrenceOf ("renamesong ", false, false))) errors << "renameSong refused\n"; }
            else if (verb == "switchsong")   { if (! a.daw.switchSong (line.fromFirstOccurrenceOf ("switchsong ", false, false))) errors << "switchSong refused\n"; }
            else if (verb == "closesong")    a.daw.closeSongTab (line.fromFirstOccurrenceOf ("closesong ", false, false));
            else if (verb == "recordband")   { if (! a.daw.recordBand()) errors << "recordBand refused: " << a.daw.message() << "\n"; }
            else if (verb == "bandtake")     a.chooseBandTake ((int) number (2));
            else if (verb == "renamebandtake") a.renameBandTake ((int) number (2), line.fromFirstOccurrenceOf (words[2] + " ", false, false));
            else if (verb == "deletebandtake") a.deleteBandTake ((int) number (2));
            else if (verb == "folder")       a.setFolderOpen ((int) number (2), words[3] != "closed");
            else if (verb == "newfolder")    a.addFolder();
            else if (verb == "close")        view.closeSheet();
            else if (verb == "selectall")    a.selectAll();
            else if (verb == "deselect")     a.select ({});
            else if (verb == "zoom")         a.setZoom (number (2), 0.0);
            else if (verb == "scroll")       a.setScroll (number (2), (int) number (3));
            else if (verb == "take")         a.chooseTake ((int) number (2));
            else if (verb == "rename")       a.rename ((int) number (2), line.fromFirstOccurrenceOf (words[2] + " ", false, false));
            else if (verb == "marker")       a.addMarker ((int64) number (2), line.fromFirstOccurrenceOf (words[2] + " ", false, false));
            else if (verb == "renamemarker") a.renameMarker ((int) number (2), line.fromFirstOccurrenceOf (words[2] + " ", false, false));
            else if (verb == "deletemarker") a.removeMarker ((int) number (2));
            else if (verb == "topnewsong")
            {
                if (auto* window = dynamic_cast<MainComponent*> (view.getParentComponent()))
                    window->startNewSongInTopBar();
            }
            else if (verb == "bandtakeid")   a.chooseBandTake (a.bandTakeWithId ((int) number (2)));
            else if (verb == "deletebandtakeid") a.deleteBandTake (a.bandTakeWithId ((int) number (2)));
            else if (verb == "tab")
            {
                if (auto* window = dynamic_cast<MainComponent*> (view.getParentComponent()))
                {
                    if (words[2] == "audio")         window->showAudioSettings();
                    else if (words[2] == "studio")   window->showStudio();
                    else                        window->showMixer (words[2] == "mixer");
                }
            }
            else if (verb == "mixertab")
            {
                // the Mixes tab (MixerPanel::test): mix <id|0>, select <id|mix|none>, fader <id|mix> <dB>, output <code|off>,
                // clicktick, mutedlink <id>, key <description>, dump <file.json>
                if (auto* window = dynamic_cast<MainComponent*> (view.getParentComponent()))
                {
                    StringArray rest (words);
                    rest.removeRange (0, 2);
                    errors << window->testMixer (rest);
                }
            }
            else if (verb == "engine")
            {
                StringArray rest (words);
                rest.removeRange (0, 2);
                errors << testEngine (rest);
            }
            else if (verb == "stagetab")
            {
                // the Stage tab (StagePanel::test): select, live, mute, state, menu, warning, drag, scene, ..., dump <file.json>
                if (auto* window = dynamic_cast<MainComponent*> (view.getParentComponent()))
                {
                    StringArray rest (words);
                    rest.removeRange (0, 2);
                    errors << window->testStage (rest);
                }
            }
            else if (verb == "tempo")        a.applyTempo (number (2));
            else if (verb == "asktempo")     a.requestTempo (number (2));
            else if (verb == "piano")        view.openPianoRoll ((int) number (2));
            else if (verb == "strength")     view.pianoRoll.strength = number (2) / 100.0;
            else if (verb == "notefield")    // notefield <clip|pitch|start|length|velocity> <text>: typed, then Return
            {
                if (! view.pianoRoll.typeInto (words[2], words.joinIntoString (" ", 3)))
                    errors << "no such field shown: " << line << "\n";
            }
            else if (verb == "grid")         // grid <auto | bar | beat | half | quarter | eighth | sixteenth | n: the menu's nth choice, from 0>
            {
                const auto& choices = Arrange::gridChoices();
                const auto w = words[2];
                a.grid = w == "auto" ? Arrange::Grid::automatic : w == "bar" ? Arrange::Grid::bar : w == "half" ? Arrange::Grid::half
                       : w == "quarter" ? Arrange::Grid::quarter : w == "eighth" ? Arrange::Grid::eighth : w == "sixteenth" ? Arrange::Grid::sixteenth
                       : w.containsOnly ("0123456789") && w.isNotEmpty() && w.getIntValue() < (int) choices.size() ? choices[(size_t) w.getIntValue()]
                       : Arrange::Grid::beat;
                a.onChange (Arrange::view);
            }
            else if (verb == "takes")        a.showTakes ((int) number (2), words[3] != "off");
            else if (verb == "automation")   a.showAutomation ((int) number (2), words[3] == "pan", words[4] != "off");
            else if (verb == "usetake")      a.useWholeTake ((int) number (2), (int) number (3));
            else if (verb == "deletetake")   a.deleteTake ((int) number (2), (int) number (3));
            else if (verb == "nametake")     a.renameTake ((int) number (2), (int) number (3), line.fromFirstOccurrenceOf (words[3] + " ", false, false));
            else if (verb == "flatten")      a.flattenTakes ((int) number (2));
            else if (verb == "tool" || verb == "snap")
            {
                (verb == "tool" ? a.splitTool : a.snapOn) = words[2] == "split" || words[2] == "on";

                if (a.onChange != nullptr)
                    a.onChange (Arrange::view);
            }
            else if (verb == "select")
            {
                std::set<int> ids;

                for (int i = 2; i < words.size(); ++i)
                    ids.insert (words[i].getIntValue());

                a.select (ids);
            }
            else
            {
                errors << "unknown: " << line << "\n";
            }
        }
        else
        {
            errors << "unknown: " << line << "\n";
        }
    }

    /*  The mix engine with no screen in between: what the Mixes tab and the phones will call (Engine.h: setPan,
        setSendPan, setSendMuted, mainIsMono, mixIsMono, Member::mixLimiterDb, Member::sendLevel).
    */
    String testEngine (const StringArray& w)
    {
        auto& engine = view.engine;
        const auto verb = w[0];
        const auto person = [&engine] (const String& id) { auto* m = engine.find (id.getIntValue()); return m != nullptr && m->ownerId == 0 ? m : nullptr; };

        if (verb == "pan")
        {
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such channel: " + w[1] + "\n";

            engine.setPan (*m, w[2].getFloatValue());
        }
        else if (verb == "sendpan" || verb == "sendmute")
        {
            auto* owner = person (w[1]);

            if (owner == nullptr)
                return "no such player: " + w[1] + "\n";

            if (verb == "sendpan")   engine.setSendPan (*owner, w[2].getIntValue(), w[3].getFloatValue());
            else                     engine.setSendMuted (*owner, w[2].getIntValue(), w[3] == "on");
        }
        else if (verb == "mainoutput")
        {
            engine.setMainOutput (w[1] == "off" ? -1 : w[1].getIntValue());
        }
        else if (verb == "doubled" || verb == "leftonly")
        {
            // A stand-in for a doubled amp (docs/nam-plan.md 5e, section 5), so that the engine's rules for one can be
            // tried on any channel. doubled <id> <on|off|amp>: the channel is taken as doubled, or as not, whatever its
            // plugin says (amp: as its plugin says again). Nothing else is called: the gains follow at the engine's
            // next meter tick, as for a switch nobody announced. leftonly <id>: the right side of what reaches the
            // channel's volume stage is taken away (silence) until it is next wired, so its two sides differ.
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such channel: " + w[1] + "\n";

            if (verb == "doubled")
            {
                if (w[2] == "amp")   engine.doubledForTest.erase (m->id);
                else                 engine.doubledForTest[m->id] = w[2] == "on";
            }
            else if (m->gainNode != nullptr)
            {
                for (auto& c : engine.audioGraph().getConnections())
                    if (c.destination.nodeID == m->gainNode->nodeID && c.destination.channelIndex == 1)
                        engine.audioGraph().removeConnection (c);
            }
        }
        else if (verb == "station")
        {
            // station <player id> <place id>: Stands at (Engine::setStation); the answer goes in the places dump as lastMove
            auto* owner = person (w[1]);

            if (owner == nullptr)
                return "no such player: " + w[1] + "\n";

            lastMove = moveWord (engine.setStation (*owner, w[2]));
        }
        else if (verb == "picture")
        {
            // picture <instrument id> <model>: how it looks (Engine::setPicture); the answer goes in the places dump as lastMove
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such instrument: " + w[1] + "\n";

            lastMove = engine.setPicture (*m, w[2].getIntValue()) ? "changed" : "refused";
        }
        else if (verb == "look" || verb == "ampshown")
        {
            // look <instrument id> <head|-> <cab|-> <board|->: how its amp looks (Engine::setAmpLook; "-": not chosen);
            // ampshown <instrument id> <on|off>: No amp, or an amp again (Engine::setAmpShown). The answer goes in the
            // places dump as lastMove
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such instrument: " + w[1] + "\n";

            const auto word = [&w] (int i)   { return w[i] == "-" ? String() : w[i]; };
            lastMove = (verb == "look" ? engine.setAmpLook (*m, word (2), word (3), word (4)) : engine.setAmpShown (*m, w[2] == "on")) ? "changed" : "refused";
        }
        else if (verb == "putback")
        {
            // putback <instrument id> [which]: Put it back, as the sidebar does it: Engine::choosePlugin with the
            // description that is in the list of kept settings itself (the first one's, or the one at that index)
            auto* m = engine.find (w[1].getIntValue());
            const auto which = (size_t) jmax (0, w[2].getIntValue());

            if (m == nullptr || which >= m->kept.size())
                return "nothing kept there: " + w[1] + " " + w[2] + "\n";

            lastMove = engine.choosePlugin (*m, &m->kept[which].plugin) ? "chosen" : "nothing";
        }
        else if (verb == "keepedited")
        {
            // keepedited <instrument id> [name...]: Engine::keepEdited, as just before a preset is loaded
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such instrument: " + w[1] + "\n";

            lastMove = engine.keepEdited (*m, w.joinIntoString (" ", 2).trim()) ? "kept" : "nothing";
        }
        else if (verb == "editedback")
        {
            // editedback <instrument id> [as [name...]]: Engine::putEditedBack; with "as", what is there now is kept
            // in turn under that name (the name kept already can be asked for with "as same", which passes the
            // string that is in Member::edited itself)
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr)
                return "no such instrument: " + w[1] + "\n";

            if (w[2] != "as")
                lastMove = engine.putEditedBack (*m) ? "back" : "nothing";
            else if (w[3] == "same" && m->edited)
                lastMove = engine.putEditedBack (*m, &m->edited->name) ? "back" : "nothing";
            else
            {
                const auto name = w.joinIntoString (" ", 3).trim();
                lastMove = engine.putEditedBack (*m, &name) ? "back" : "nothing";
            }
        }
        else if (verb == "page")
        {
            // page <instrument id> pedals|amp|cab|<number>: Engine::showPluginPage, or the page with that number as it is
            // (presets::showPage, for finding out which number is which page)
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr || m->processor() == nullptr)
                return "no running plugin there: " + w[1] + "\n";

            if (w[2] == "pedals" || w[2] == "amp" || w[2] == "cab")
                lastMove = engine.showPluginPage (*m, w[2] == "amp" ? PluginPage::amp : w[2] == "cab" ? PluginPage::cab : PluginPage::pedals) ? "shown" : "nothing";
            else
                lastMove = presets::showPage (*m->processor(), w[2].getIntValue()) ? "shown" : "nothing";
        }
        else if (verb == "mark")
        {
            // mark <instrument id> true|false: the plugin's own state handed back with its "preset changed" mark set so
            // (presets::handChangedMark, for finding out what the plugin does with it)
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr || m->processor() == nullptr)
                return "no running plugin there: " + w[1] + "\n";

            lastMove = presets::handChangedMark (*m->processor(), w[2] == "true") ? "handed" : "nothing";
        }
        else if (verb == "arrived")
        {
            // arrived <instrument id> <file>: the state the plugin arrived with (Member::arrivedState; an empty line if
            // none is held) and its state now, one to a line, as a saved band writes a state
            auto* m = engine.find (w[1].getIntValue());

            if (m == nullptr || m->processor() == nullptr)
                return "no running plugin there: " + w[1] + "\n";

            MemoryBlock now;
            m->processor()->getStateInformation (now);
            File (w[2]).replaceWithText (m->arrivedState.toBase64Encoding() + "\n" + now.toBase64Encoding() + "\n");
        }
        else if (verb == "undomove")
        {
            lastMove = engine.undoMove() ? "undone" : "nothing";
        }
        else if (verb == "save")
        {
            // save: writes the band's file now (Engine::save), as the timed save does a few seconds after a change
            engine.save();
        }
        else if (verb == "room")
        {
            // room <room id>: moves the band to that room, or chooses a new band's (Engine::setRoom); the answer
            // ("ok", "same", "unknownRoom", "tooManyPlayers", "recording") goes in the places dump as lastMove
            lastMove = roomWord (engine.setRoom (w[1]));
        }
        else if (verb == "roomfit")
        {
            // roomfit <room id> <file.json>: what a move there would answer, and who would have no place (Engine::canSetRoom). Changes nothing
            const auto fit = engine.canSetRoom (w[1]);
            auto* root = new DynamicObject();
            Array<var> out;

            for (int i = 0; i < fit.notSeated.size(); ++i)
            {
                auto* o = new DynamicObject();
                o->setProperty ("name", fit.notSeated[i]);
                o->setProperty ("kind", stage::kindName (fit.notSeatedKind[(size_t) i]));
                out.add (var (o));
            }

            root->setProperty ("answer", roomWord (fit.answer));
            root->setProperty ("players", fit.players);
            root->setProperty ("most", fit.most);
            root->setProperty ("notSeated", out);
            File (w.joinIntoString (" ", 2).unquoted()).replaceWithText (JSON::toString (var (root)));
            return {};
        }
        else if (verb == "addplayer")
        {
            // addplayer <type number>: a new player through the engine's one door (Engine::addPlayer; drums 0, guitar 1,
            // bass 2, keys 3, vocals 4). lastMove: "added <id>", or "refused" when the band's room is full
            auto* m = engine.addPlayer ((InstrumentType) jlimit (0, 4, w[1].getIntValue()));
            lastMove = m != nullptr ? "added " + String (m->id) : String ("refused");
        }
        else if (verb == "addsaved")
        {
            // addsaved <uid>: a saved player (Engine::addSavedMember). lastMove: "added <id>", or "refused" (no such
            // player, or the band's room is full)
            auto* m = engine.addSavedMember (w[1]);
            lastMove = m != nullptr ? "added " + String (m->id) : String ("refused");
        }
        else if (verb == "scenefit")
        {
            // scenefit <scene index> <file.json>: how that scene stands to the band's room (Engine::sceneFit). Changes nothing
            const auto fit = engine.sceneFit (w[1].getIntValue());
            auto* root = new DynamicObject();
            root->setProperty ("players", fit.players);
            root->setProperty ("most", fit.most);
            root->setProperty ("fits", fit.fits());
            root->setProperty ("room", fit.roomFor != nullptr ? fit.roomFor->roomId : String());
            root->setProperty ("refused", engine.sceneRefusedNow (w[1].getIntValue()));
            File (w.joinIntoString (" ", 2).unquoted()).replaceWithText (JSON::toString (var (root)));
            return {};
        }
        else if (verb == "places")
        {
            // places <file.json>: every player's place (StagePlaces.h), the undo, and what the engine last said
            auto* root = new DynamicObject();
            Array<var> players;

            for (auto* m : engine.members)
                if (m->ownerId == 0)
                {
                    auto* o = new DynamicObject();
                    o->setProperty ("id", m->id);
                    o->setProperty ("name", m->name);
                    o->setProperty ("uid", m->uid);
                    o->setProperty ("station", m->station);
                    o->setProperty ("place", Engine::placeName (m->station));
                    o->setProperty ("notInRoom", Engine::notInRoom (*m));
                    o->setProperty ("kind", stage::kindName (engine.stationKind (*m)));
                    o->setProperty ("bassFirst", engine.bassFirst (*m));
                    players.add (var (o));
                }

            root->setProperty ("players", players);

            {
                auto* pictures = new DynamicObject();   // every instrument's picture, by id (Member::model)

                for (auto* m : engine.members)
                    pictures->setProperty (String (m->id), m->model);

                root->setProperty ("pictures", var (pictures));
            }

            {
                auto* amps = new DynamicObject();   // every instrument's amp picture, by id: as chosen, and as the rooms draw it

                for (auto* m : engine.members)
                {
                    auto* o = new DynamicObject();
                    o->setProperty ("head", m->ampHead);
                    o->setProperty ("cab", m->ampCab);
                    o->setProperty ("board", m->ampBoard);
                    o->setProperty ("shown", m->amp != noAmp);
                    o->setProperty ("showsAmp", m->showsAmp());
                    o->setProperty ("rig", looks::describe (looks::rigOf (*m)));
                    o->setProperty ("rigIfShown", looks::describe (looks::rigIfShown (*m)));
                    amps->setProperty (String (m->id), var (o));
                }

                root->setProperty ("amps", var (amps));
            }

            root->setProperty ("canUndo", engine.canUndoMove());
            root->setProperty ("roomUndoBlocked", engine.roomUndoBlocked());
            root->setProperty ("undoName", engine.undoMoveName());
            root->setProperty ("lastMove", lastMove);
            root->setProperty ("notice", engine.notice);
            root->setProperty ("room", engine.room().roomId);

            {
                // the band's room (Engine.h, "the band's room"): what the Stage's picker, its plate and the phones' /state will read
                auto* band = new DynamicObject();
                band->setProperty ("id", engine.room().roomId);
                band->setProperty ("name", engine.room().name);
                band->setProperty ("holds", engine.room().most);
                band->setProperty ("players", engine.playerCount());
                band->setProperty ("chosen", engine.roomChosen());
                band->setProperty ("full", ! engine.canAddPlayer());
                band->setProperty ("bigger", engine.biggerRoom() != nullptr ? engine.biggerRoom()->roomId : String());
                band->setProperty ("suggested", engine.suggestedRoom() != nullptr ? engine.suggestedRoom()->roomId : String());
                band->setProperty ("currentScene", engine.currentScene);
                root->setProperty ("band", var (band));

                auto* refused = new DynamicObject();   // the last scene refused for the room (scene -1: none)
                refused->setProperty ("scene", engine.roomRefusal.scene);
                refused->setProperty ("players", engine.roomRefusal.players);
                refused->setProperty ("most", engine.roomRefusal.most);
                refused->setProperty ("room", engine.roomRefusal.roomId);
                root->setProperty ("roomRefusal", var (refused));

                // what a refusal must leave as it was: how many Members, graph nodes and mixer slots there are
                auto* made = new DynamicObject();
                Array<var> slots;

                for (auto* m : engine.members)
                    slots.add (m->slot);

                made->setProperty ("members", engine.members.size());
                made->setProperty ("nodes", engine.audioGraph().getNumNodes());
                made->setProperty ("connections", (int) engine.audioGraph().getConnections().size());
                made->setProperty ("slots", slots);
                root->setProperty ("made", var (made));
            }

            File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
            return {};
        }
        else if (verb == "rooms")
        {
            if (const auto wrong = stage::measureRooms (File (w[1]), File (w[2]), w[3].getIntValue(), w[4].getIntValue(), engine, w[5].getIntValue(), File (w[6])); wrong.isNotEmpty())
                return wrong + "\n";

            return {};
        }
        else if (verb == "pieces")
        {
            // pieces <catalogue folder> <file.json>: what stands on each spot for the band as it is (stage::layout);
            // with "equipment <player> <instrument>" after it, that player's gear in the equipment room (layoutEquipment)
            String error;
            const auto equipment = w[3] == "equipment";
            const auto catalogue = stage::Catalogue::read (File (w[1]), error, equipment ? stage::Room::equipment : stage::Room::live, &engine.room());
            auto* root = new DynamicObject();
            Array<var> pieces;

            if (catalogue != nullptr)
                for (auto& p : equipment ? stage::layoutEquipment (*catalogue, engine, w[4].getIntValue(), w[5].getIntValue())
                                         : stage::layout (*catalogue, engine))
                {
                    auto* o = new DynamicObject();
                    o->setProperty ("spot", p.spot);
                    o->setProperty ("item", p.item);
                    o->setProperty ("place", p.station);
                    o->setProperty ("order", p.order);
                    o->setProperty ("owner", p.ownerId);
                    o->setProperty ("member", p.memberId);
                    o->setProperty ("house", p.house);
                    o->setProperty ("faded", p.faded);
                    o->setProperty ("group", p.group);   // (a board and its loose pedals; a pedal's paint: docs/room-pedals-plan.md section 8)

                    if (! p.paint.isTransparent())
                    {
                        o->setProperty ("paint", "#" + p.paint.toDisplayString (false));
                        o->setProperty ("sheen", p.sheen);
                    }

                    if (auto* spot = catalogue->spot (p.spot))
                        o->setProperty ("kind", spot->kind);

                    pieces.add (var (o));
                }

            root->setProperty ("error", error);
            root->setProperty ("pieces", pieces);
            File (w[2]).replaceWithText (JSON::toString (var (root)));
            return {};
        }
        else if (verb == "dump")
        {
            auto* root = new DynamicObject();
            root->setProperty ("mainMono", engine.mainIsMono());
            root->setProperty ("mainTwoSides", Engine::isStereoOutput (engine.mainOutput));
            root->setProperty ("mainOutput", engine.mainOutput);
            root->setProperty ("limiterDb", engine.limiterDb);
            Array<var> channels, mixes, outputs;

            for (const auto code : engine.outputChoices())
                outputs.add (code);

            root->setProperty ("outputChoices", outputs);

            for (auto* m : engine.members)
            {
                float left = 0.0f, right = 0.0f;
                engine.liveMainGains (*m, left, right);
                auto* o = new DynamicObject();
                o->setProperty ("id", m->id);
                o->setProperty ("owner", m->ownerId);
                o->setProperty ("name", m->name);
                o->setProperty ("uid", m->uid);
                o->setProperty ("slot", m->slot);
                o->setProperty ("gainDb", m->gainDb);
                o->setProperty ("pan", engine.pan (*m));
                o->setProperty ("gainLeft", left);        // (what the volume stage was handed for each side)
                o->setProperty ("gainRight", right);
                o->setProperty ("doubled", engine.isDoubled (*m));
                o->setProperty ("doubledPushed", m->doubled);    // (as the gains last pushed were worked out)
                o->setProperty ("mainPlayedSide", m->gainNode != nullptr && static_cast<GainProcessor*> (m->gainNode->getProcessor())->mainPlaysPlayedSide());
                o->setProperty ("muted", m->muted);
                o->setProperty ("standby", m->standby);
                o->setProperty ("level", m->level);          // after the Main mix volume and pan
                o->setProperty ("sendLevel", m->sendLevel);  // before them: what the players' mixes are given
                channels.add (var (o));
            }

            for (auto* owner : engine.members)
            {
                if (owner->ownerId != 0)
                    continue;

                auto* o = new DynamicObject();
                o->setProperty ("owner", owner->id);
                o->setProperty ("name", owner->name);
                o->setProperty ("mixIndex", owner->mixIndex);
                o->setProperty ("output", owner->mixOutput);
                o->setProperty ("mono", engine.mixIsMono (*owner));
                o->setProperty ("hearsTwoSides", engine.hearsTwoSides (*owner));
                o->setProperty ("levelDb", owner->mixLevelDb);
                o->setProperty ("level", owner->mixMeter);
                o->setProperty ("limiterDb", owner->mixLimiterDb);
                Array<var> sends;

                const auto add = [&] (int id)
                {
                    float left = 0.0f, right = 0.0f;
                    engine.sendGains (*owner, id, left, right);
                    auto* s = new DynamicObject();
                    s->setProperty ("id", id);
                    s->setProperty ("db", engine.sendDb (*owner, id));
                    s->setProperty ("pan", engine.sendPan (*owner, id));
                    s->setProperty ("mutedHere", engine.sendMuted (*owner, id));
                    s->setProperty ("gainLeft", left);
                    s->setProperty ("gainRight", right);
                    sends.add (var (s));
                };

                for (auto* m : engine.members)
                    add (m->id);

                add (Engine::studioChannelId);
                o->setProperty ("sends", sends);
                mixes.add (var (o));
            }

            root->setProperty ("channels", channels);
            root->setProperty ("mixes", mixes);
            File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
            return {};
        }
        else
        {
            return "unknown: engine " + w.joinIntoString (" ") + "\n";
        }

        engine.sendChangeMessage();
        return {};
    }

    String lastMove;   // (the last station or undomove's answer)

    static String roomWord (Engine::RoomMove m)
    {
        switch (m)
        {
            case Engine::RoomMove::ok:              return "ok";
            case Engine::RoomMove::same:            return "same";
            case Engine::RoomMove::unknownRoom:     return "unknownRoom";
            case Engine::RoomMove::tooManyPlayers:  return "tooManyPlayers";
            case Engine::RoomMove::recording:       return "recording";
        }

        return {};
    }

    static String moveWord (stage::Move m)
    {
        switch (m)
        {
            case stage::Move::ok:               return "ok";
            case stage::Move::same:             return "same";
            case stage::Move::unknownPlace:     return "unknownPlace";
            case stage::Move::wrongKind:        return "wrongKind";
            case stage::Move::otherCannotSwap:  return "otherCannotSwap";
        }

        return {};
    }

    var describe()
    {
        auto& a = view.arrange;
        auto* root = new DynamicObject();
        root->setProperty ("pixelsPerSecond", a.pixelsPerSecond);
        root->setProperty ("scrollX", a.scrollX);
        root->setProperty ("scrollY", a.scrollY);
        root->setProperty ("width", view.lanes.getWidth());
        root->setProperty ("height", view.lanes.getHeight());
        root->setProperty ("position", view.shownPosition());
        root->setProperty ("status", a.statusText);
        root->setProperty ("undo", a.project.undo.getUndoDescription());
        root->setProperty ("redo", a.project.undo.getRedoDescription());
        root->setProperty ("snap", a.snapOn);
        root->setProperty ("splitTool", a.splitTool);
        root->setProperty ("sheet", view.sheetOpen());
        root->setProperty ("songs", view.songs.describe());
        root->setProperty ("currentSong", a.daw.currentSong());
        root->setProperty ("recordingBand", a.daw.isRecordingBand());
        root->setProperty ("chosenBandTake", a.chosenBandTake());
        Array<var> bandTakeList;

        Array<var> bandTakeIds;

        for (const auto& take : a.bandTakes())
        {
            bandTakeList.add (textIn (take, ids::name));
            bandTakeIds.add ((int) numberIn (take, ids::id));
        }

        root->setProperty ("bandTakeIds", bandTakeIds);
        root->setProperty ("locked", a.locked (false));

        root->setProperty ("bandTakes", bandTakeList);
        root->setProperty ("typing", view.textFieldOpen());
        root->setProperty ("keyTaker", keyTaker);
        root->setProperty ("heightScale", a.heightScale);
        Array<var> markerList;

        for (const auto& marker : a.markers())
            markerList.add (textIn (marker, ids::name) + " @ " + String (numberIn (marker, ids::t)));

        root->setProperty ("markers", markerList);
        Array<var> selected;

        for (const auto id : a.selected)
            selected.add (id);

        root->setProperty ("selected", selected);
        Array<var> rows;

        for (const auto& row : a.rows())
        {
            auto* r = new DynamicObject();
            r->setProperty ("id", row.id);
            r->setProperty ("y", row.y - a.scrollY);
            r->setProperty ("height", row.height);
            r->setProperty ("midi", row.midi);
            r->setProperty ("folder", row.folder);
            r->setProperty ("band", row.band);
            r->setProperty ("open", row.open);
            r->setProperty ("depth", row.depth);
            r->setProperty ("inside", (int) row.inside.size());
            r->setProperty ("beneath", (int) row.beneath.size());
            r->setProperty ("laneHeight", row.laneHeight);
            r->setProperty ("gainNow", a.automatedValue (row.node, false, a.daw.position()));
            r->setProperty ("panNow", a.automatedValue (row.node, true, a.daw.position()));
            Array<var> subs, takes;

            for (const auto& lane : row.subs)
            {
                auto* l = new DynamicObject();
                l->setProperty ("kind", lane.kind == SubLane::Kind::take ? "take" : lane.kind == SubLane::Kind::pan ? "pan" : "gain");
                l->setProperty ("y", row.y - a.scrollY + lane.y);
                l->setProperty ("height", lane.height);
                l->setProperty ("pass", lane.pass);
                subs.add (var (l));
            }

            for (const auto& take : row.takes)
            {
                auto* t = new DynamicObject();
                t->setProperty ("number", take.number);
                t->setProperty ("name", take.name);
                Array<var> pieces;

                for (const auto& piece : take.pieces)
                {
                    auto* p = new DynamicObject();
                    p->setProperty ("id", piece.id);
                    p->setProperty ("start", piece.start);
                    p->setProperty ("end", piece.end());
                    p->setProperty ("heard", piece.heard);
                    pieces.add (var (p));
                }

                t->setProperty ("pieces", pieces);
                takes.add (var (t));
            }

            r->setProperty ("subs", subs);
            r->setProperty ("takes", takes);
            Array<var> clips;

            for (const auto& clip : row.clips)
            {
                const auto rect = view.lanes.rectOf (clip, row);
                auto* c = new DynamicObject();
                c->setProperty ("id", clip.id);
                c->setProperty ("x", rect.getX());
                c->setProperty ("y", rect.getY());
                c->setProperty ("w", rect.getWidth());
                c->setProperty ("h", rect.getHeight());
                c->setProperty ("start", clip.start);
                c->setProperty ("length", clip.length);
                c->setProperty ("takes", clip.takes.size());
                c->setProperty ("takeDepth", clip.takeDepth);
                c->setProperty ("pass", clip.pass);
                c->setProperty ("picture", clip.peaks == nullptr ? "none" : clip.peaks->state.load() == PeakFile::State::ready ? "ready"
                                                                 : clip.peaks->state.load() == PeakFile::State::missing ? "missing" : "loading");
                clips.add (var (c));
            }

            r->setProperty ("clips", clips);
            rows.add (var (r));
        }

        root->setProperty ("rows", rows);
        root->setProperty ("piano", view.pianoRoll.isVisible() ? view.pianoRoll.describe() : var());

        // the frame (step V1): every part describes itself; this only calls them
        auto* frame = new DynamicObject();
        view.describeFrame (*frame);
        root->setProperty ("frame", var (frame));
        return var (root);
    }

    StudioView& view;
    File folder;
    StringArray lines;
    String errors, keyTaker;
    bool running = false;
    uint32 waitUntil = 0;
    Component::SafePointer<Component> pressed;
    Point<float> downAt;
    Time downTime;
};
}

std::unique_ptr<Timer> makeTestDriver (StudioView& view)
{
    const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {});

    if (folder.isEmpty() || SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty())
        return nullptr;

    return std::make_unique<TestDriver> (view, File (folder));
}
}
