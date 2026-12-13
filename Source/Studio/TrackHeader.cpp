#include "TrackHeader.h"

namespace studio
{
namespace
{
const char* const colourNames[] = { "Blue", "Orange", "Green", "Rose", "Violet", "Yellow", "Teal", "Pink" };
const char* const colourValues[] = { "ff4f9df7", "fff7a64f", "ff5fd38d", "ffe5647a", "ffb58cf2", "ffe8d24a", "ff4fd3d9", "fff28cc8" };
}

/** How far up a meter a level reaches: nothing at -54 dB, full at 0 dB (the same scale as the mixer's meters). */
float meterPosition (float gain)
{
    return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (gain, -60.0f) + 54.0f) / 54.0f);
}

//==============================================================================
MiniSlider::MiniSlider (double minimum, double maximum, double restingValue, bool fromCentre)
    : value (restingValue), low (minimum), high (maximum), resting (restingValue), centred (fromCentre)
{
    setWantsKeyboardFocus (false);
}

double MiniSlider::proportion() const
{
    return std::pow (jlimit (0.0, 1.0, (value - low) / (high - low)), skew);
}

void MiniSlider::setValue (double v)
{
    v = jlimit (low, high, v);

    if (! dragging && ! approximatelyEqual (v, value))
    {
        value = v;
        repaint();
    }
}

void MiniSlider::paint (Graphics& g)
{
    // (the one drawing, shared with the Mixes tab's pan bar)
    look::drawMiniSlider (g, getLocalBounds().toFloat(), proportion(), centred, isMouseOverOrDragging(), automated);
}

void MiniSlider::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;

    dragging = true;
    valueAtDown = proportion();

    if (onDragStart != nullptr)
        onDragStart();
}

void MiniSlider::mouseDrag (const MouseEvent& e)
{
    if (! dragging)
        return;

    // shift makes it finer
    const auto moved = (double) e.getDistanceFromDragStartX() / jmax (1.0, (double) getWidth() - 6.0) * (e.mods.isShiftDown() ? 0.25 : 1.0);
    const auto p = jlimit (0.0, 1.0, valueAtDown + moved);
    auto v = low + (high - low) * std::pow (p, 1.0 / skew);

    if (centred && std::abs (v - resting) < (high - low) * 0.03)
        v = resting;   // the middle is easy to find

    v = std::round (v * 100.0) / 100.0;

    if (! approximatelyEqual (v, value))
    {
        value = v;
        repaint();

        if (onDrag != nullptr)
            onDrag();
    }
}

void MiniSlider::mouseUp (const MouseEvent&)
{
    if (std::exchange (dragging, false) && onDragEnd != nullptr)
        onDragEnd();
}

void MiniSlider::mouseDoubleClick (const MouseEvent&)
{
    if (onDragStart != nullptr)
        onDragStart();

    value = resting;
    repaint();

    if (onDrag != nullptr)
        onDrag();

    if (onDragEnd != nullptr)
        onDragEnd();
}

//==============================================================================
TrackHeader::TrackHeader (Arrange& arrange, const ValueTree& t)  : track (t), a (arrange)
{
    addAndMakeVisible (name);
    name.setFont (ui::heading());
    name.setEditable (false, true, false);
    name.setMinimumHorizontalScale (1.0f);
    name.setBorderSize ({ 0, 0, 0, 0 });
    name.setInterceptsMouseClicks (true, true);
    name.addMouseListener (this, false);   // so a right-click on the name opens the track's menu too
    name.onTextChange = [this]
    {
        if (name.getText().trim().isNotEmpty())
            setOnTrack (ids::name, name.getText().trim(), "Rename track");
        else
            refresh();
    };

    for (auto* b : { &armButton, &muteButton, &soloButton })
    {
        addAndMakeVisible (b);
        b->label = b->getName();
        b->outlined = true;
    }

    armButton.lit = ui::red;
    armButton.litText = Colours::white;
    muteButton.lit = look::mutedLit;
    soloButton.lit = ui::solo;
    soloButton.litText = ui::textOnLit;
    muteButton.litText = Colours::white;
    armButton.setTooltip ("Record this player when Record is pressed");
    muteButton.setTooltip ("Mute this track");
    soloButton.setTooltip ("Solo: hear only the soloed tracks");

    armButton.onClick = [this]
    {
        if (auto* m = member())
            a.daw.armMember (m->id, ! flagIn (track, ids::armed),   // a player's tracks are recorded together
                             a.project.folderOf (track).isValid() && a.project.folderOf (track) == a.daw.bandFolder (false));
        else
            a.say ("This track's player is not in the room: add them on the Stage to record them");
    };

    muteButton.onClick = [this] { const auto on = ! flagIn (track, ids::mute); setOnTrack (ids::mute, on, on ? "Mute track" : "Unmute track"); };
    soloButton.onClick = [this] { const auto on = ! flagIn (track, ids::solo); setOnTrack (ids::solo, on, on ? "Solo track" : "Unsolo track"); };

    for (auto* b : { &takesButton, &autoButton })
    {
        addAndMakeVisible (b);
        b->iconSize = 12.0f;
        b->quiet = true;
    }

    // a folder's own controls: the triangle that opens it and, on the band's folder, which take is heard
    for (auto* b : { &openButton, &previousTake, &nextTake, &takeChooser })
    {
        addChildComponent (b);
        b->iconSize = 12.0f;
    }

    takeChooser.outlined = true;
    takeChooser.chevron = true;
    openButton.onClick = [this] { a.setFolderOpen ((int) numberIn (track, ids::id), ! flagIn (track, ids::open)); };
    previousTake.onClick = [this] { a.chooseBandTake (jmax (0, (a.chosenBandTake() < 0 ? a.bandTakes().size() : a.chosenBandTake()) - 1)); };
    nextTake.onClick = [this] { a.chooseBandTake (jmin (a.bandTakes().size() - 1, a.chosenBandTake() + 1)); };
    takeChooser.onClick = [this] { showBandTakeMenu(); };

    addAndMakeVisible (effectsButton);
    effectsButton.label = "FX";
    effectsButton.quiet = true;
    effectsButton.onClick = [this] { showEffectsMenu(); };

    takesButton.onClick = [this] { a.showTakes ((int) numberIn (track, ids::id), a.takesOpen.count ((int) numberIn (track, ids::id)) == 0); };
    autoButton.onClick = [this] { showAutomationMenu(); };

    addAndMakeVisible (volume);
    volume.skew = 2.0;
    volume.setTooltip ("Track volume (double-click for 0 dB)");
    volume.onDragStart = [this] { a.project.beginEdit ("Track volume"); };
    volume.onDrag = [this] { a.project.set (track, ids::gainDb, volume.value); a.say ("Volume " + look::decibels (volume.value)); };

    addAndMakeVisible (pan);
    pan.setTooltip ("Pan (double-click for the middle)");
    pan.onDragStart = [this] { a.project.beginEdit ("Track pan"); };
    pan.onDrag = [this] { a.project.set (track, ids::pan, pan.value); a.say ("Pan " + look::panText (pan.value)); };

    refresh();
}

bool TrackHeader::isBandFolder() const
{
    return isFolder() && a.daw.bandFolder (false) == track;
}

void TrackHeader::showBandTakeMenu()
{
    enum { renameIt = 1000, remove };
    const auto takes = a.bandTakes();
    const auto chosen = a.chosenBandTake();
    Array<int> takeIds;   // (the menu answers later: by then the list may have changed, so it holds ids, not places in the list)
    PopupMenu menu;
    menu.addSectionHeader ("Takes of the whole band");

    for (int i = 0; i < takes.size(); ++i)
    {
        takeIds.add ((int) numberIn (takes[i], ids::id));
        menu.addItem (i + 1, textIn (takes[i], ids::name), true, i == chosen);
    }

    if (takes.isEmpty())
        menu.addItem (-1, "None yet: press Record take", false);

    menu.addSeparator();
    menu.addItem (renameIt, "Rename this take...", chosen >= 0);
    menu.addItem (remove, "Delete this take", chosen >= 0);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (takeChooser), [&arrange = a, takeIds, chosenId = chosen >= 0 ? takeIds[chosen] : 0] (int result)
    {
        if (result == remove)
        {
            arrange.deleteBandTake (arrange.bandTakeWithId (chosenId));
        }
        else if (result == renameIt && arrange.askName != nullptr)
        {
            if (const auto index = arrange.bandTakeWithId (chosenId); index >= 0)
                arrange.askName ("Rename band take", textIn (arrange.bandTakes()[index], ids::name),
                                 [&arrange, chosenId] (const String& name) { arrange.renameBandTake (arrange.bandTakeWithId (chosenId), name); });
        }
        else if (result > 0 && result <= takeIds.size())
        {
            arrange.chooseBandTake (arrange.bandTakeWithId (takeIds[result - 1]));
        }
    });
}

const TrackRow* TrackHeader::row() const
{
    for (const auto& r : a.rows())
        if (r.node == track)
            return &r;

    return nullptr;
}

void TrackHeader::showAutomationMenu()
{
    const auto id = (int) numberIn (track, ids::id);
    const auto bits = a.automationOpen[id];
    PopupMenu menu;
    menu.addSectionHeader ("Automation lanes");
    menu.addItem (1, "Volume", true, (bits & 1) != 0);
    menu.addItem (2, "Pan", true, (bits & 2) != 0);

    // (the header may be gone by the time the menu answers: only the arrange state and the track's id are kept)
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (autoButton), [&arrange = a, id, bits] (int result)
    {
        if (result > 0)
            arrange.showAutomation (id, result == 2, (bits & result) == 0);
    });
}

Member* TrackHeader::member() const
{
    const auto uid = textIn (track, ids::member);

    if (uid.isNotEmpty())
        for (auto* m : a.engine.members)
            if (m->uid == uid)
                return m;

    return nullptr;
}

void TrackHeader::setOnTrack (const Identifier& property, const var& value, const String& what)
{
    a.project.beginEdit (what);
    a.project.set (track, property, value);
}

String TrackHeader::subtitle() const
{
    const auto midi = textIn (track, ids::kind) == "midi";
    const auto dry = ! midi && textIn (track, ids::source) == "dry";
    const auto* m = member();

    if (a.project.isMaster (track))   return "Everything passes through it";
    if (a.project.isBus (track))      return "Bus: tracks play into it";

    if (textIn (track, ids::member).isEmpty())
        return midi ? "MIDI track" : "Audio track";

    if (m == nullptr)
        return midi ? "Silent: its player is not in the room" : dry ? "Bare input, as it came from the interface" : "Sound as it was recorded";

    const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
    const auto player = holder != nullptr ? holder->name : m->name;

    if (midi)
        return "Plays " + player + "'s " + (m->type == InstrumentType::drums ? "kit" : "instrument") + " as it is set now";

    if (dry)
        return player + "'s bare input, as it came from the interface";

    if (const auto pair = a.project.pluginOutOf (track); pair > 0)
        return "Output " + String (pair * 2 - 1) + "/" + String (pair * 2) + " of " + player + "'s plugin, on its own";

    return player + "'s sound as it was recorded";
}

void TrackHeader::refresh()
{
    const auto midi = textIn (track, ids::kind) == "midi";
    const auto dry = ! midi && textIn (track, ids::source) == "dry";
    const auto muted = flagIn (track, ids::mute);

    if (! name.isBeingEdited())
        name.setText (textIn (track, ids::name), dontSendNotification);

    name.setColour (Label::textColourId, muted ? ui::dimText : ui::text);
    armButton.setToggleState (flagIn (track, ids::armed), dontSendNotification);
    muteButton.setToggleState (muted, dontSendNotification);
    soloButton.setToggleState (flagIn (track, ids::solo), dontSendNotification);
    armButton.setEnabled (! a.locked (false) && textIn (track, ids::member).isNotEmpty());
    volume.setValue ((double) track.getProperty (ids::gainDb));
    pan.setValue ((double) track.getProperty (ids::pan));

    // While a recording is going on nothing about a track may be changed: its controls are shown disabled.
    lockedShown = a.locked (false);

    effectsButton.setVisible (hasEffects());
    effectsButton.setToggleState (hasEffects() && ! a.project.effectsOf (track).isEmpty(), dontSendNotification);

    for (auto* c : std::initializer_list<Component*> { &armButton, &muteButton, &soloButton, &volume, &pan, &takesButton, &autoButton, &effectsButton, &previousTake, &nextTake, &takeChooser })
    {
        c->setEnabled (! lockedShown);
        c->setAlpha (lockedShown ? 0.45f : 1.0f);
    }

    name.setEditable (false, ! lockedShown, false);

    // a folder: a triangle, a name, mute and solo for everything inside; and on the band's, which take is heard
    const auto folder = isFolder(), band = isBandFolder();
    openButton.setVisible (folder);
    openButton.icon = ! track.hasProperty (ids::open) || flagIn (track, ids::open) ? icons::chevron() : icons::chevronRight();

    for (auto* c : std::initializer_list<Component*> { &armButton, &volume, &pan, &autoButton })
        c->setVisible (! folder);

    for (auto* c : std::initializer_list<Component*> { &previousTake, &nextTake, &takeChooser })
        c->setVisible (band);

    if (band)
    {
        const auto takes = a.bandTakes();
        const auto chosen = a.chosenBandTake();
        takeChooser.label = takes.isEmpty() ? String ("No takes yet") : chosen >= 0 ? textIn (takes[chosen], ids::name) + " of " + String (takes.size())
                                                                                   : String (takes.size()) + (takes.size() == 1 ? " take" : " takes");
        previousTake.setEnabled (! lockedShown && takes.size() > 1 && chosen != 0);
        nextTake.setEnabled (! lockedShown && takes.size() > 1 && chosen < takes.size() - 1);
    }

    const auto id = (int) numberIn (track, ids::id);
    const auto* r = row();
    takesButton.setVisible (! folder && r != nullptr && ! r->takes.empty());
    takesButton.setToggleState (a.takesOpen.count (id) != 0, dontSendNotification);
    const auto found = a.automationOpen.find (id);
    autoButton.setToggleState (found != a.automationOpen.end() && found->second != 0, dontSendNotification);

    // The full story of what kind of track this is, for anyone who rests the pointer on it.
    const auto story = midi ? "MIDI: the notes that were played. They play the instrument's plugin as it is set now, so the kit or sound can still be changed. "
                              "Muted to begin with, because the wet track already holds the sound as it was recorded."
                     : dry  ? "Dry: the bare input, straight from the interface, with nothing on it. Add effects (FX) to build a new sound from it. "
                              "Muted to begin with, because the wet track already holds the sound as it was recorded."
                     : a.project.isMaster (track) ? "Master: every audio track and bus in the song passes through it last. Its volume and effects are on the whole song."
                     : a.project.isBus (track)    ? "Bus: other tracks play into it (their Output) or send a share of their sound to it (their Sends), so they can share a volume or an effect."
                            : "Wet: the sound as it was recorded, after the player's plugin. It plays straight into the mix.";
    name.setTooltip (story);
    setTooltip (story);
    repaint();
}

void TrackHeader::resized()
{
    const auto w = getWidth(), h = jmin (getHeight(), mainHeight);
    const auto left = 14, right = w - 20;

    if (isFolder())
    {
        // one line: triangle, name, mute, solo; the band's take chooser on a second line when there is room
        const auto twoLines = isBandFolder() && h >= 60;
        const auto y = twoLines ? 6 : (h - 22) / 2;
        openButton.setBounds (8, y, 22, 22);
        soloButton.setBounds (right - 24, y, 24, 22);
        muteButton.setBounds (right - 52, y, 24, 22);
        name.setBounds (34, y + 2, muteButton.getX() - 40 - (isBandFolder() && ! twoLines ? 124 : 0), 18);
        meterArea = {};
        badgeArea = {};
        subtitleArea = {};

        auto chooser = twoLines ? Rectangle<int> (34, h - 9 - 24, right - 34, 24) : Rectangle<int> (name.getRight() + 4, y - 1, 120, 24);
        previousTake.setBounds (chooser.removeFromLeft (twoLines ? 24 : 0));
        nextTake.setBounds (chooser.removeFromRight (twoLines ? 24 : 0));
        takeChooser.setBounds (chooser.reduced (twoLines ? 4 : 0, 0));
        return;
    }

    meterArea = { w - 12, 7, 5, jmax (4, h - 15) };
    const auto compact = h < 50;        // one line: name, then the three buttons
    const auto roomy = h >= 72;         // room for the line that says what the track is

    badgeArea = { right - 36, compact ? (h - 15) / 2 : (roomy ? 9 : 6), 36, 15 };
    subtitleArea = roomy ? Rectangle<int> (left, 27, right - left, 14) : Rectangle<int>();

    if (compact)
    {
        const auto y = (h - 20) / 2;
        name.setBounds (left, y, 84, 20);
        auto x = left + 88;

        for (auto* b : { &armButton, &muteButton, &soloButton })
        {
            b->setBounds (x, y, 22, 20);
            x += 25;
        }

        volume.setVisible (false);
        pan.setVisible (false);
        takesButton.setBounds ({});
        autoButton.setBounds ({});
        effectsButton.setBounds ({});
        return;
    }

    // the two small switches for the lanes beneath the clips sit before the kind badge
    const auto effectsWidth = hasEffects() ? 28 : 0;
    auto switches = Rectangle<int> (badgeArea.getX() - 50 - effectsWidth, badgeArea.getY() - 2, 46 + effectsWidth, 19);
    autoButton.setBounds (switches.removeFromRight (22));
    takesButton.setBounds (switches.removeFromRight (22));
    effectsButton.setBounds (switches.removeFromRight (effectsWidth).withTrimmedRight (hasEffects() ? 2 : 0));
    name.setBounds (left, roomy ? 7 : 4, badgeArea.getX() - left - 6 - 48 - effectsWidth, 18);
    const auto y = h - 9 - 22;
    auto x = left;

    for (auto* b : { &armButton, &muteButton, &soloButton })
    {
        b->setBounds (x, y, 24, 22);
        x += 28;
    }

    volume.setVisible (true);
    pan.setVisible (true);
    pan.setBounds (right - 46, y, 46, 22);
    volume.setBounds (x + 6, y, pan.getX() - x - 14, 22);
}

void TrackHeader::paint (Graphics& g)
{
    const auto h = getHeight();
    const auto midi = textIn (track, ids::kind) == "midi";
    const auto dry = ! midi && textIn (track, ids::source) == "dry";
    const auto muted = flagIn (track, ids::mute);
    const auto colour = look::colourOf (track);

    g.fillAll (a.panelTrack != 0 && a.panelTrack == (int) numberIn (track, ids::id) ? ui::selRow : ui::panel);   // (marked: its effects are in the panel)

    if (isFolder())
    {
        // a folder's header: a touch lighter than a track's, with a light edge on the band's
        g.setColour (Colours::white.withAlpha (0.03f));
        g.fillRect (getLocalBounds());
        g.setColour ((isBandFolder() ? ui::lit : ui::dimText).withMultipliedAlpha (muted ? 0.45f : 1.0f));
        g.fillRect (0, 0, 4, h - 1);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (0, h - 1, getWidth(), 1);
        return;
    }

    // the lanes open beneath the clips, each named here
    if (const auto* r = row())
        for (const auto& lane : r->subs)
        {
            g.setColour (Colours::black.withAlpha (0.22f));
            g.fillRect (4, lane.y, getWidth() - 4, lane.height);
            g.setColour (Colours::black.withAlpha (0.35f));
            g.fillRect (4, lane.y, getWidth() - 4, 1);
            const auto area = Rectangle<int> (26, lane.y, getWidth() - 44, lane.height);
            g.setFont (ui::font (10.5f, ui::Weight::medium));

            if (lane.kind == SubLane::Kind::take && isPositiveAndBelow (lane.pass - 1, (int) r->takes.size()))
            {
                const auto& take = r->takes[(size_t) lane.pass - 1];
                auto heard = false;

                for (const auto& piece : take.pieces)
                    heard = heard || piece.heard;

                g.setColour (heard ? colour.interpolatedWith (Colours::white, 0.3f) : ui::dimText);
                icons::draw (g, icons::layers(), Rectangle<float> (10.0f, (float) lane.y, 12.0f, (float) lane.height), 10.0f);
                g.setColour (heard ? ui::text.withAlpha (0.92f) : ui::dimText);
                g.drawText ("Take " + String (take.number) + (take.name.isNotEmpty() ? String::fromUTF8 ("  \xc2\xb7  ") + take.name : String()),
                            area, Justification::centredLeft, true);
            }
            else if (lane.kind != SubLane::Kind::take)
            {
                const auto isPan = lane.kind == SubLane::Kind::pan;
                const auto now = a.automatedValue (track, isPan, a.daw.position());
                g.setColour (ui::dimText.brighter (0.3f));
                icons::draw (g, icons::curve(), Rectangle<float> (10.0f, (float) lane.y, 12.0f, (float) lane.height), 10.0f);
                g.drawText (isPan ? "Pan" : "Volume", area, Justification::centredLeft, true);
                g.setColour (a.hasAutomation (track, isPan) ? ui::sel : ui::dimText);
                g.drawText (isPan ? look::panText (now) : look::decibels (now), area, Justification::centredRight, true);
            }
        }

    if (flagIn (track, ids::armed))
    {
        g.setColour (ui::red.withAlpha (0.07f));
        g.fillRect (getLocalBounds());
    }

    g.setColour (colour.withMultipliedAlpha (muted ? 0.45f : 1.0f));
    g.fillRect (0, 0, 4, h - 1);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRect (0, h - 1, getWidth(), 1);

    // what kind of track: WET is a filled chip (a finished sound), DRY and MIDI are hollow (raw material: the bare input, the notes)
    const auto chip = badgeArea.toFloat().reduced (0.5f);
    const auto word = a.project.isMaster (track) ? "Main" : a.project.isBus (track) ? "Bus" : midi ? "MIDI" : dry ? "Dry" : a.project.pluginOutOf (track) > 0 ? "Out" : "Wet";

    if (! midi && ! dry)
    {
        g.setColour (colour.withAlpha (muted ? 0.14f : 0.26f));
        g.fillRoundedRectangle (chip, ui::corner);
    }
    else
    {
        g.setColour (colour.withAlpha (muted ? 0.35f : 0.7f));
        g.drawRoundedRectangle (chip, ui::corner, 1.0f);
    }

    g.setColour (colour.interpolatedWith (Colours::white, 0.45f).withMultipliedAlpha (muted ? 0.6f : 1.0f));
    g.setFont (ui::caption());
    g.drawText (word, badgeArea, Justification::centred, false);

    if (! subtitleArea.isEmpty())
    {
        const auto silent = member() == nullptr && textIn (track, ids::member).isNotEmpty() && midi;
        g.setColour (silent ? ui::warn : ui::dimText);
        g.setFont (ui::small());
        g.drawText (subtitle(), subtitleArea, Justification::centredLeft, true);
    }

    // the meter
    shownLevel = a.levelOf ((int) numberIn (track, ids::id));
    const auto bar = meterArea.toFloat();
    const auto level = meterPosition (shownLevel);
    g.setColour (ui::well);
    g.fillRect (bar);

    const auto zone = [&] (float from, float to, Colour c)
    {
        to = jmin (to, level);

        if (to > from)
        {
            g.setColour (c);
            g.fillRect (bar.withTop (bar.getBottom() - bar.getHeight() * to).withBottom (bar.getBottom() - bar.getHeight() * from));
        }
    };

    zone (0.0f, 0.8f, ui::meterLo);
    zone (0.8f, 0.95f, ui::meterMid);
    zone (0.95f, 1.0f, ui::meterHi);
}

void TrackHeader::tick()
{
    if (isFolder())
        return;

    const auto level = a.levelOf ((int) numberIn (track, ids::id));

    if (std::abs (meterPosition (level) - meterPosition (shownLevel)) > 0.004f)
        repaint (meterArea);

    // With automation, the fader and pan show the value at the playhead and move with it.
    const auto position = a.daw.position();

    for (const auto isPan : { false, true })
    {
        auto& slider = isPan ? pan : volume;
        const auto automatedNow = a.hasAutomation (track, isPan);

        if (automatedNow != slider.automated)
        {
            slider.automated = automatedNow;
            slider.repaint();
        }

        if (automatedNow)
        {
            const auto before = slider.value;
            slider.setValue (a.automatedValue (track, isPan, position));

            if (! approximatelyEqual (before, slider.value))
                if (const auto* r = row())
                    for (const auto& lane : r->subs)
                        if (lane.kind == (isPan ? SubLane::Kind::pan : SubLane::Kind::gain))
                            repaint (0, lane.y, getWidth(), lane.height);   // the read-out beside the lane
        }
    }
}

void TrackHeader::mouseMove (const MouseEvent& e)
{
    setMouseCursor (e.eventComponent == this && e.y >= getHeight() - 5 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
}

void TrackHeader::mouseDown (const MouseEvent& e)
{
    if (a.onTrackClicked != nullptr)
        a.onTrackClicked ((int) numberIn (track, ids::id));

    if (a.locked())   // (no menu, no resizing, no dragging to another place)
        return;

    if (e.mods.isPopupMenu())
    {
        // on a take's name: that take's menu
        if (const auto* r = row(); r != nullptr && e.eventComponent == this)
            if (const auto* lane = r->subAt (e.y); lane != nullptr && lane->kind == SubLane::Kind::take)
            {
                showTakeMenu (a, r->id, lane->pass);
                return;
            }

        showMenu();
        return;
    }

    if (e.eventComponent == this && e.y >= getHeight() - 5)
    {
        // the bottom edge: drag it to make the track taller or shorter
        resizing = true;
        heightAtDown = mainHeight;
        a.project.beginEdit ("Resize track");
    }
}

void TrackHeader::mouseDrag (const MouseEvent& e)
{
    if (a.locked (false))
        return;

    if (resizing)
    {
        a.project.set (track, ids::height, jlimit (30.0, 400.0, (double) (heightAtDown + e.getDistanceFromDragStartY()) / a.heightScale));
        return;
    }

    // Dragged up or down by its body: the track is being moved to another place in the list. A line shows where.
    if (e.mods.isPopupMenu() || (! reordering && std::abs (e.getDistanceFromDragStartY()) < 8))
        return;

    reordering = true;
    setMouseCursor (MouseCursor::DraggingHandCursor);
    const auto y = e.getEventRelativeTo (getParentComponent()).y + a.scrollY;
    const auto& rows = a.rows();
    auto line = (int) rows.size();

    for (size_t i = 0; i < rows.size(); ++i)
        if (y < rows[i].y + rows[i].height / 2)
        {
            line = (int) i;
            break;
        }

    // at the foot of an open folder, holding the pointer to the right drops the track inside it; to the left, after it
    const auto into = e.getEventRelativeTo (getParentComponent()).x > 60;

    if (line != a.dropLine || into != a.dropInto)
    {
        a.dropLine = line;
        a.dropInto = into;
        getParentComponent()->repaint();
    }
}

void TrackHeader::mouseUp (const MouseEvent&)
{
    resizing = false;

    if (std::exchange (reordering, false))
    {
        const auto line = std::exchange (a.dropLine, -1);
        setMouseCursor (MouseCursor::NormalCursor);
        getParentComponent()->repaint();

        if (line >= 0)
            a.dropTrack ((int) numberIn (track, ids::id), line, a.dropInto);
    }
}

void TrackHeader::mouseDoubleClick (const MouseEvent& e)
{
    if (isFolder() && e.eventComponent == this)
    {
        a.setFolderOpen ((int) numberIn (track, ids::id), ! flagIn (track, ids::open));
        return;
    }

    if (a.locked())
        return;

    if (e.eventComponent == this && e.y >= getHeight() - 5)
    {
        a.project.beginEdit ("Resize track");
        a.project.set (track, ids::height, 80);
    }
}

bool TrackHeader::hasEffects() const
{
    return textIn (track, ids::kind) == "audio";
}

namespace
{
/** The effect plugins to choose from, numbered from `first`: the installed ones, then the ones that come with macOS. */
PopupMenu effectChoicesMenu (const Array<PluginDescription>& choices, int first)
{
    PopupMenu add, apple;

    for (int i = 0; i < choices.size(); ++i)
    {
        const auto& choice = choices.getReference (i);

        if (choice.pluginFormatName == "AudioUnit" && choice.manufacturerName == "Apple")
            apple.addItem (first + i, choice.name.startsWith ("AU") ? choice.name.substring (2) : choice.name);
        else
            add.addItem (first + i, choice.name + (choice.manufacturerName.isNotEmpty() ? "  -  " + choice.manufacturerName : String()));
    }

    if (apple.getNumItems() > 0)
    {
        add.addSeparator();
        add.addSubMenu ("Built into macOS", apple);
    }

    if (choices.isEmpty())
        add.addItem (-1, "No effect plugins are installed", false);

    return add;
}

void addChosenEffect (Arrange& a, const ValueTree& track, const PluginDescription& choice)
{
    const auto id = (int) numberIn (track, ids::id);

    if (! a.daw.addEffect (id, choice))
        return a.say ("Effects can't be changed while recording or exporting");

    if (const auto all = a.project.effectsOf (track); a.showEffectInPanel != nullptr && ! all.isEmpty())
        a.showEffectInPanel (id, (int) numberIn (all.getLast(), ids::id));   // (the new one opens in the panel)
}
}

void showAddEffectMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.locked())
        return;

    const auto choices = a.daw.effectChoices();
    effectChoicesMenu (choices, 1).showMenuAsync (PopupMenu::Options().withTargetComponent (target), [&arrange = a, node = track, choices] (int result)
    {
        if (node.getParent().isValid() && isPositiveAndBelow (result - 1, choices.size()))
            addChosenEffect (arrange, node, choices.getReference (result - 1));
    });
}

void showEffectsMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.locked())
        return;

    // ids: 1.. add the n-th plugin of the list; then, for the k-th effect on the track, three in a row
    enum { firstChoice = 1, firstEffect = 100000, open = 0, onOff = 1, removeIt = 2, earlier = 3, later = 4, each = 5 };
    const auto choices = a.daw.effectChoices();
    const auto effects = a.project.effectsOf (track);
    PopupMenu menu;
    menu.addSectionHeader ("Effects on " + textIn (track, ids::name));

    for (int k = 0; k < effects.size(); ++k)
    {
        const auto& effect = effects.getReference (k);
        const auto status = a.daw.effectStatus ((int) numberIn (effect, ids::id));
        const auto off = flagIn (effect, ids::bypass);
        PopupMenu sub;
        sub.addItem (firstEffect + k * each + open, "Open...", status.isEmpty());
        sub.addItem (firstEffect + k * each + onOff, off ? "Turn on" : "Turn off");
        sub.addSeparator();
        sub.addItem (firstEffect + k * each + earlier, "Move earlier", k > 0);
        sub.addItem (firstEffect + k * each + later, "Move later", k < effects.size() - 1);
        sub.addSeparator();
        sub.addItem (firstEffect + k * each + removeIt, "Remove");
        menu.addSubMenu (String (k + 1) + ".  " + effectName (effect) + (status.isNotEmpty() ? "  (" + status + ")" : off ? String ("  (off)") : String()), sub,
                         true, nullptr, false, status.isEmpty() || a.showEffectInPanel != nullptr ? firstEffect + k * each + open : 0);   // (a click on its name opens it)
    }

    if (effects.isEmpty())
        menu.addItem (-1, "None yet: the track plays as it was recorded", false);

    menu.addSeparator();
    menu.addSubMenu ("Add effect", effectChoicesMenu (choices, firstChoice));

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
                        [&arrange = a, node = track, choices, effects] (int result)
    {
        if (! node.getParent().isValid() || result <= 0)
            return;

        if (result >= firstEffect)
        {
            const auto& effect = effects.getReference ((result - firstEffect) / each);
            const auto id = (int) numberIn (effect, ids::id);

            if (! effect.getParent().isValid())
                return;

            switch ((result - firstEffect) % each)
            {
                case open:      arrange.openEffect ((int) numberIn (node, ids::id), id); break;
                case onOff:     arrange.daw.setEffectBypassed (id, ! flagIn (effect, ids::bypass)); break;
                case earlier:   arrange.daw.moveEffect (id, -1); break;
                case later:     arrange.daw.moveEffect (id, 1); break;
                default:        arrange.daw.removeEffect (id); break;
            }
        }
        else if (isPositiveAndBelow (result - firstChoice, choices.size()))
        {
            addChosenEffect (arrange, node, choices.getReference (result - firstChoice));
        }
    });
}

void showRoutingMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.project.isBus (track) || a.locked())
        return;

    enum { firstOutput = 1, firstSend = 1000, sendLevels = 8 };
    static const double sendDb[sendLevels] = { 0.0, -3.0, -6.0, -9.0, -12.0, -18.0, -24.0, -30.0 };
    const auto buses = a.project.buses();
    const auto output = a.project.outputOf (track);
    const auto sends = a.project.sendsOf (track);
    PopupMenu menu;
    menu.addSectionHeader ("Output of " + textIn (track, ids::name));
    menu.addItem (firstOutput, a.project.masterTrack().isValid() ? "Main mix (through the master)" : "Main mix", true, ! output.isValid());

    for (int i = 0; i < buses.size(); ++i)
        menu.addItem (firstOutput + 1 + i, textIn (buses.getReference (i), ids::name), true, output == buses.getReference (i));

    menu.addSeparator();
    menu.addSectionHeader ("Sends");

    for (int i = 0; i < buses.size(); ++i)
    {
        const Project::Send* has = nullptr;

        for (const auto& send : sends)
            if (send.bus == buses.getReference (i))
                has = &send;

        PopupMenu levels;
        levels.addItem (firstSend + i * (sendLevels + 1), "Off", true, has == nullptr);

        for (int level = 0; level < sendLevels; ++level)
            levels.addItem (firstSend + i * (sendLevels + 1) + 1 + level, look::decibels (sendDb[level]), true,
                            has != nullptr && std::abs (has->gainDb - sendDb[level]) < 0.05);

        menu.addSubMenu (textIn (buses.getReference (i), ids::name) + (has != nullptr ? "  (" + look::decibels (has->gainDb) + ")" : String()), levels, true, nullptr, has != nullptr);
    }

    if (buses.isEmpty())
        menu.addItem (-1, "Add a bus with the Track button to play into one or send to one", false);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [&arrange = a, node = track, buses] (int result)
    {
        if (! node.getParent().isValid() || result <= 0)
            return;

        if (result >= firstSend)
        {
            const auto which = (result - firstSend) / (sendLevels + 1), level = (result - firstSend) % (sendLevels + 1);

            if (isPositiveAndBelow (which, buses.size()))
            {
                arrange.project.beginEdit (level == 0 ? "Remove send" : "Send");
                arrange.project.setSend (node, buses.getReference (which), level > 0 ? sendDb[level - 1] : 0.0, level > 0);
            }
        }
        else
        {
            arrange.project.beginEdit ("Output");
            arrange.project.setOutput (node, isPositiveAndBelow (result - firstOutput - 1, buses.size()) ? buses.getReference (result - firstOutput - 1) : ValueTree());
        }
    });
}

void TrackHeader::showEffectsMenu()
{
    if (hasEffects())
        studio::showEffectsMenu (a, track, effectsButton.isShowing() && ! effectsButton.getBounds().isEmpty() ? (Component*) &effectsButton : this);
}

void TrackHeader::showMenu()
{
    enum { renameIt = 1, moveUp, moveDown, remove, effectsIt, firstColour = 10, pluginOutsInUse = 500, firstPluginOut = 600,
           firstOutput = 1000, firstSend = 2000, sendLevels = 8 };
    static const double sendDb[sendLevels] = { 0.0, -3.0, -6.0, -9.0, -12.0, -18.0, -24.0, -30.0 };
    const auto index = a.project.tree.indexOf (track);
    PopupMenu colours;

    for (int i = 0; i < numElementsInArray (colourNames); ++i)
        colours.addItem (firstColour + i, colourNames[i], true, ownColourOf (track) == Colour::fromString (colourValues[i]));

    PopupMenu menu;
    menu.addSectionHeader (textIn (track, ids::name));
    menu.addItem (renameIt, "Rename...");
    if (a.engine.studioColourBy == (int) ColourBy::own)
        menu.addSubMenu ("Colour", colours);
    else
        menu.addItem (-1, a.engine.studioColourBy == (int) ColourBy::instrument ? "Colour: by instrument (Studio settings)" : "Colour: by player (Studio settings)", false);
    menu.addSeparator();
    if (hasEffects())
    {
        menu.addItem (effectsIt, "Effects...");
        menu.addSeparator();
    }

    // Where the track plays into, and what it sends to (see Project.h, buses). A bus or the master has neither.
    const auto buses = a.project.buses();
    const auto routable = textIn (track, ids::kind) == "audio" && ! a.project.isBus (track);

    if (routable)
    {
        const auto output = a.project.outputOf (track);
        const auto mainName = a.project.masterTrack().isValid() ? "Main mix (through the master)" : "Main mix";
        PopupMenu outputs;
        outputs.addItem (firstOutput, mainName, true, ! output.isValid());

        for (int i = 0; i < buses.size(); ++i)
            outputs.addItem (firstOutput + 1 + i, textIn (buses.getReference (i), ids::name), true, output == buses.getReference (i));

        if (buses.isEmpty())
            outputs.addItem (-1, "Add a bus with the Track button to play into one", false);

        menu.addSubMenu ("Output: " + (output.isValid() ? textIn (output, ids::name) : String ("main mix")), outputs);

        const auto sends = a.project.sendsOf (track);
        PopupMenu sendMenu;

        for (int i = 0; i < buses.size(); ++i)
        {
            const Project::Send* has = nullptr;

            for (const auto& send : sends)
                if (send.bus == buses.getReference (i))
                    has = &send;

            PopupMenu levels;
            levels.addItem (firstSend + i * (sendLevels + 1), "Off", true, has == nullptr);

            for (int level = 0; level < sendLevels; ++level)
                levels.addItem (firstSend + i * (sendLevels + 1) + 1 + level, look::decibels (sendDb[level]), true,
                                has != nullptr && std::abs (has->gainDb - sendDb[level]) < 0.05);

            sendMenu.addSubMenu (textIn (buses.getReference (i), ids::name) + (has != nullptr ? "  (" + look::decibels (has->gainDb) + ")" : String()), levels, true, nullptr, has != nullptr);
        }

        if (buses.isEmpty())
            sendMenu.addItem (-1, "Add a bus with the Track button to send to one", false);

        menu.addSubMenu (sends.isEmpty() ? String ("Sends") : "Sends (" + String (sends.size()) + ")", sendMenu);
        menu.addSeparator();
    }

    // A plugin with an output for each drum: tracks that record those outputs one by one (see Project.h, separate outputs).
    if (const auto pairs = a.daw.outputPairsOf (track); pairs > 1 && textIn (track, ids::kind) == "audio" && textIn (track, ids::source) != "dry"
                                                         && a.project.pluginOutOf (track) == 0 && ! a.project.isBus (track))
    {
        const auto inUse = a.daw.outputsInUse (track);
        std::set<int> there;

        for (const auto& other : a.project.outputTracksFor (textIn (track, ids::member)))
            if (a.project.folderOf (other) == a.project.folderOf (track))
                there.insert (a.project.pluginOutOf (other) - 1);

        PopupMenu separate;
        separate.addItem (pluginOutsInUse, inUse.size() > 1 ? "Add a track for each output in use (" + String (inUse.size()) + ")"
                                                              : String ("Add a track for each output in use"), inUse.size() > 1 && ! a.daw.isRecording());

        if (inUse.size() <= 1)
            separate.addItem (-1, "Everything comes out of one output: send the drums to", false),
            separate.addItem (-1, "outputs of their own in the plugin's mixer, then play", false);

        separate.addSeparator();

        for (int pair = 0; pair < pairs; ++pair)
            separate.addItem (firstPluginOut + pair, "Out " + String (pair * 2 + 1) + "/" + String (pair * 2 + 2) + (inUse.contains (pair) ? "   (in use)" : ""),
                              there.count (pair) == 0 && ! a.daw.isRecording(), there.count (pair) != 0);

        menu.addSubMenu ("Separate outputs", separate);
        menu.addSeparator();
    }

    menu.addItem (moveUp, "Move up", index > 0);
    menu.addItem (moveDown, "Move down", index >= 0 && index < a.project.numTracks() - 1);
    menu.addSeparator();
    menu.addItem (remove, isFolder() ? "Delete folder..." : "Delete track");

    // The headers are rebuilt whenever the list of tracks changes, so this one may be gone by the time the menu
    // answers. The answer works on the track, not on the header; only Rename needs the header, and checks for it.
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                        [safe = SafePointer<TrackHeader> (this), &arrange = a, node = track, index, buses] (int result)
    {
        if (! node.getParent().isValid())
            return;   // the track itself has gone

        if (result >= firstSend)
        {
            const auto which = (result - firstSend) / (sendLevels + 1), level = (result - firstSend) % (sendLevels + 1);

            if (isPositiveAndBelow (which, buses.size()))
            {
                arrange.project.beginEdit (level == 0 ? "Remove send" : "Send");
                arrange.project.setSend (node, buses.getReference (which), level > 0 ? sendDb[level - 1] : 0.0, level > 0);
            }

            return;
        }

        if (result >= firstOutput)
        {
            arrange.project.beginEdit ("Output");
            arrange.project.setOutput (node, isPositiveAndBelow (result - firstOutput - 1, buses.size()) ? buses.getReference (result - firstOutput - 1) : ValueTree());
            return;
        }

        if (result == pluginOutsInUse)   { arrange.daw.addOutputTracks (node, arrange.daw.outputsInUse (node)); return; }
        if (result >= firstPluginOut)    { arrange.daw.addOutputTracks (node, { result - firstPluginOut }); return; }

        if (result == renameIt)
        {
            if (safe != nullptr)
                safe->name.showEditor();
        }
        else if (result == effectsIt)
        {
            if (safe != nullptr)
                safe->showEffectsMenu();
        }
        else if (result == moveUp || result == moveDown)
        {
            arrange.project.beginEdit ("Move track");
            arrange.project.moveTrack (node, index + (result == moveUp ? -1 : 1));
        }
        else if (result == remove)
        {
            if (textIn (node, ids::kind) != "folder")
            {
                arrange.project.beginEdit ("Delete track");
                arrange.project.removeTrack (node);
                return;
            }

            // A folder goes with everything in it, so it is asked about first.
            const auto inside = arrange.project.tracksIn (node);
            auto clips = 0;

            for (const auto& t : inside)
                for (const auto& c : t)
                    clips += c.hasType (ids::CLIP) ? 1 : 0;

            const auto name = textIn (node, ids::name);
            const auto go = [&arrange, node]
            {
                if (! node.getParent().isValid() || arrange.daw.isRecording())
                    return;

                arrange.project.beginEdit ("Delete folder");
                arrange.project.removeFolder (node);
            };

            String text = inside.isEmpty() ? String ("The folder is empty.")
                                           : "Its " + String (inside.size()) + (inside.size() == 1 ? " track goes" : " tracks go") + " with it"
                                               + (clips > 0 ? ", and everything recorded on " + String (inside.size() == 1 ? "it" : "them") : String()) + ".";

            if (arrange.daw.bandFolder (false) == node && ! arrange.project.bandTakes().isEmpty())
                text << " This is where the band's takes are kept: they will be gone from the list of takes too.";

            text << " One undo puts everything back.";

            if (arrange.daw.isRecording())
                arrange.say ("Stop the recording before deleting a folder");
            else if (arrange.askConfirm != nullptr)
                arrange.askConfirm ("Delete the folder \"" + name + "\"?", text, "Delete folder", go);
            else
                go();
        }
        else if (result >= firstColour)
        {
            // every track of the same player changes colour together
            const auto uid = textIn (node, ids::member);
            arrange.project.beginEdit ("Track colour");

            for (const auto& other : arrange.project.tree)
                if (other.hasType (ids::TRACK) && (other == node || (uid.isNotEmpty() && textIn (other, ids::member) == uid)))
                    arrange.project.set (other, ids::colour, String (colourValues[result - firstColour]));
        }
    });
}

//==============================================================================
HeaderList::HeaderList (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
}

void HeaderList::paint (Graphics& g)
{
    g.fillAll (ui::panel);
}

void HeaderList::paintOverChildren (Graphics& g)
{
    if (a.dropLine < 0)
        return;

    const auto& rows = a.rows();
    const auto y = (a.dropLine < (int) rows.size() ? rows[(size_t) a.dropLine].y : a.contentHeight()) - a.scrollY;

    // (indented when the track would land inside a folder)
    auto inside = a.dropLine < (int) rows.size() && rows[(size_t) a.dropLine].depth > 0;

    if (! inside && a.dropInto && a.dropLine > 0 && a.dropLine <= (int) rows.size())
        inside = rows[(size_t) a.dropLine - 1].depth > 0 || (rows[(size_t) a.dropLine - 1].folder && rows[(size_t) a.dropLine - 1].open);

    g.setColour (ui::sel);
    g.fillRect (inside ? 16 : 0, y - 1, getWidth() - (inside ? 16 : 0), 3);
}

void HeaderList::rebuild()
{
    const auto& rows = a.rows();
    auto same = headers.size() == (int) rows.size();

    for (int i = 0; same && i < headers.size(); ++i)
        same = headers[i]->track == rows[(size_t) i].node;

    if (! same)
    {
        headers.clear();

        for (const auto& row : rows)
            addAndMakeVisible (headers.add (new TrackHeader (a, row.node)));
    }

    refresh();
    layOut();
}

void HeaderList::refresh()
{
    for (auto* header : headers)
        header->refresh();
}

void HeaderList::layOut()
{
    const auto& rows = a.rows();

    for (int i = 0; i < headers.size() && i < (int) rows.size(); ++i)
    {
        const auto indent = rows[(size_t) i].depth * 14;   // a track inside a folder stands in from the edge
        headers[i]->mainHeight = rows[(size_t) i].laneHeight;
        headers[i]->setBounds (indent, rows[(size_t) i].y - a.scrollY, getWidth() - indent, rows[(size_t) i].height);
        headers[i]->resized();
    }
}

void HeaderList::tick()
{
    for (auto* header : headers)
        if (header->getBottom() > 0 && header->getY() < getHeight())
            header->tick();
}

void HeaderList::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (onWheel != nullptr)
        onWheel (e, wheel);
}
}
