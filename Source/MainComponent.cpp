#include "MainComponent.h"
#include "DrumNotesPanel.h"
#include "PluginParameters.h"
#include "Art.h"
#include "Studio/StudioView.h"

namespace
{
enum MenuIds { noPlugin = 1, rescan, openPlugin, removeMember, toggleMic, saveMember, drumNotesItem, firstPlugin = 100 };

using ui::drawMeter;
using ui::meterPosition;

/** A column or group label: small, sentence case, in the secondary colour. */
void drawCaption (Graphics& g, const String& text, Rectangle<int> area, Justification justification = Justification::centredLeft)
{
    g.setColour (ui::text3);
    g.setFont (ui::caption());
    g.drawText (text, area, justification);
}

/** A greyed, faded copy of an instrument's picture, for one its owner has switched away from. Simply fading the
    colour picture leaves a pale ghost on the bright floor; without its colour it reads as "set aside" instead.
    Each copy is made once and kept.
*/
const Image& standbyPicture (const Image& source)
{
    static std::map<ImagePixelData*, Image> copies;
    auto& copy = copies[source.getPixelData().get()];

    if (copy.isNull())
    {
        copy = source.createCopy();
        copy.desaturate();
        copy.multiplyAllAlphas (0.72f);
    }

    return copy;
}
}

//==============================================================================
MemberComponent::MemberComponent (RoomComponent& r, int id)  : memberId (id), room (r) {}

bool MemberComponent::hitTest (int x, int y)
{
    const Point<float> p ((float) x, (float) y);

    if (plateArea.contains (p))
        return true;

    auto* m = room.engine.find (memberId);

    if (m == nullptr)
        return false;

    // Only the instrument itself (and its shadow) is clickable, not the empty corners of its picture.
    auto hits = [p] (const Image& image, Rectangle<float> area)
    {
        if (area.isEmpty() || ! area.contains (p))
            return false;

        const auto ix = roundToInt ((p.x - area.getX()) / area.getWidth() * (float) image.getWidth());
        const auto iy = roundToInt ((p.y - area.getY()) / area.getHeight() * (float) image.getHeight());
        return image.getBounds().contains (ix, iy) && image.getPixelAt (ix, iy).getAlpha() > 40;
    };

    return hits (art::sprite (m->type, m->model).image, spriteArea);
}

void MemberComponent::paint (Graphics& g)
{
    auto* m = room.engine.find (memberId);

    if (m == nullptr)
        return;

    // Only the instrument is drawn here. The member's name plate is drawn by the room, over everything in it,
    // so that it can never be hidden behind somebody else's instrument (see RoomComponent::paintPlate).
    const auto& picture = art::sprite (m->type, m->model).image;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (m->standby ? standbyPicture (picture) : picture, spriteArea);
}

void MemberComponent::mouseDown (const MouseEvent& e)
{
    // Everything a member carries acts as one unit: clicking any of it selects them, dragging moves them.
    auto* m = room.engine.find (memberId);
    stationId = m != nullptr && m->ownerId != 0 ? m->ownerId : memberId;
    wasSelected = room.selectedId == stationId;
    room.select (stationId);
    dragged = false;

    if (auto* owner = room.engine.find (stationId))
        posAtDragStart = owner->pos;

    if (e.mods.isPopupMenu() && room.onContextMenu)
        room.onContextMenu (memberId, this);
}

void MemberComponent::mouseDrag (const MouseEvent& e)
{
    auto* owner = room.engine.find (stationId);

    if (owner == nullptr || e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
        return;

    const auto area = room.imageArea();
    const auto delta = (e.getScreenPosition() - e.getMouseDownScreenPosition()).toFloat();
    owner->pos = room.constrain ({ posAtDragStart.x + delta.x / area.getWidth(), posAtDragStart.y + delta.y / area.getHeight() });
    dragged = true;
    room.layoutMembers();
}

void MemberComponent::mouseUp (const MouseEvent& e)
{
    if (std::exchange (dragged, false))
    {
        room.engine.touch();
        return;
    }

    // Clicking an instrument that is off switches its member over to it. Clicking the live one switches it off,
    // but only if the member was already selected, so a first click just selects them.
    auto& engine = room.engine;
    auto* m = engine.find (memberId);
    auto* owner = m != nullptr ? (m->ownerId != 0 ? engine.find (m->ownerId) : m) : nullptr;

    if (owner == nullptr || e.mods.isPopupMenu() || m->type == InstrumentType::vocals)
        return;

    if (m->standby)
    {
        engine.setActive (*owner, memberId);
    }
    else if (wasSelected)
    {
        // Wait a moment in case this is the first half of a double-click (which opens the plugin instead).
        const auto serial = ++clickSerial;

        Timer::callAfterDelay (MouseEvent::getDoubleClickTimeout() + 20, [safe = SafePointer<MemberComponent> (this), serial]
        {
            if (safe == nullptr || safe->clickSerial != serial)
                return;

            auto& eng = safe->room.engine;

            if (auto* live = eng.find (safe->memberId); live != nullptr && ! live->standby)
                if (auto* holder = live->ownerId != 0 ? eng.find (live->ownerId) : live)
                    eng.setActive (*holder, -1);
        });
    }
}

void MemberComponent::mouseDoubleClick (const MouseEvent& e)
{
    ++clickSerial;   // this wasn't a single click after all

    if (! e.mods.isPopupMenu() && room.onActivate)
        room.onActivate (memberId, this);
}

//==============================================================================
RoomComponent::RoomComponent (Engine& e)  : engine (e)
{
    setOpaque (true);
}

Rectangle<float> RoomComponent::imageArea() const
{
    // The room picture always covers the whole component, cropping whichever dimension overflows.
    const auto w = (float) getWidth(), h = (float) getHeight();
    const auto height = jmax (h, w / art::roomAspect);
    return Rectangle<float> (height * art::roomAspect, height).withCentre ({ w * 0.5f, h * 0.5f });
}

Point<float> RoomComponent::constrain (Point<float> pos) const
{
    // Keep members on the floor and inside the part of the room that's on screen.
    const auto area = imageArea();
    const auto left = (60.0f - area.getX()) / area.getWidth(), right = ((float) getWidth() - 60.0f - area.getX()) / area.getWidth();
    const auto bottom = ((float) getHeight() - (float) labelHeight - 50.0f - area.getY()) / area.getHeight();   // room for the name plate
    return { jlimit (jmax (0.04f, left), jmin (0.96f, right), pos.x),
             jlimit (art::floorTop + 0.04f, jmax (art::floorTop + 0.05f, jmin (0.97f, bottom)), pos.y) };
}

void RoomComponent::paint (Graphics& g)
{
    g.fillAll (Colours::black);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (art::room(), imageArea());

    // Amps that live against the back wall go in first, so the whole band is drawn in front of them.
    for (auto& amp : backAmps)
    {
        g.drawImage (amp.standby ? standbyPicture (amp.image) : amp.image, amp.area);

        if (amp.head.isValid())   // a separate head standing on the cabinet
            g.drawImage (amp.standby ? standbyPicture (amp.head) : amp.head, amp.headArea);
    }

    // Each member's gear stands together on a patch of floor: a faint shadow normally, and ringed in the
    // selection colour when they are selected. The ring has a dark edge under it, to hold up on the wooden floor.
    for (auto& mat : mats)
    {
        const auto selected = mat.ownerId == selectedId;

        if (mat.visible)
        {
            g.setColour (Colours::black.withAlpha (0.11f));
            g.fillRoundedRectangle (mat.area, 10.0f);
        }

        if (selected)
        {
            g.setColour (Colours::black.withAlpha (0.28f));
            g.drawRoundedRectangle (mat.area, 10.0f, 4.0f);
            g.setColour (ui::sel);
            g.drawRoundedRectangle (mat.area, 10.0f, 2.0f);
        }
    }

    if (engine.members.isEmpty())
    {
        // On a dark card of its own: light text straight on the bright room would be hard to read.
        const auto card = Rectangle<float> (500.0f, 64.0f).withCentre ({ (float) getWidth() * 0.5f, (float) getHeight() * 0.66f });
        g.setColour (ui::bg2.withAlpha (0.94f));
        g.fillRect (card);
        g.setColour (ui::lineDark);
        g.drawRect (card, 1.0f);

        auto lines = card.toNearestInt().reduced (16, 12);
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText ("The stage is empty", lines.removeFromTop (20), Justification::centred);
        g.setColour (ui::text3);
        g.setFont (ui::body());
        g.drawText ("Use Add player to bring in a drummer, guitarist or anyone else in the band.", lines, Justification::centred);
    }
}

void RoomComponent::paintOverChildren (Graphics& g)
{
    for (auto* c : components)
        if (! c->plateArea.isEmpty())
            paintPlate (g, *c);
}

void RoomComponent::paintPlate (Graphics& g, MemberComponent& c)
{
    auto* owner = engine.find (c.memberId);

    if (owner == nullptr)
        return;

    auto* m = owner;

    if (auto* playing = engine.activeInstrument (*owner))   // the plate describes what they're playing right now
        m = playing;

    const auto selected = selectedId == c.memberId;
    String subtitle;
    auto subtitleColour = ui::text2;   // (a little lighter than the usual secondary text, to hold up over the bright room)

    if (m->loading)                         subtitle = "Loading " + m->plugin->name + "...";
    else if (m->loadError.isNotEmpty())   { subtitle = "Couldn't load " + m->plugin->name; subtitleColour = ui::dangerText; }
    else if (m->plugin)                     subtitle = m->plugin->name + (m->muted ? String::fromUTF8 ("  \xc2\xb7  muted") : String());
    else                                  { subtitle = "Double-click to choose a plugin"; subtitleColour = ui::warn; }

    const auto nameFont = ui::heading();
    const auto subFont = ui::small();
    const auto area = c.plateArea + c.getPosition().toFloat();
    const auto textWidth = jmax (GlyphArrangement::getStringWidth (nameFont, owner->name), GlyphArrangement::getStringWidth (subFont, subtitle));
    const auto plate = area.withSizeKeepingCentre (jmin (area.getWidth(), std::ceil (textWidth) + 24.0f), 38.0f).toNearestInt().toFloat();

    // A flat plate with a thin edge: one step lighter and outlined in the selection colour for whoever is selected.
    g.setColour ((selected ? ui::bg3 : ui::bg2).withAlpha (0.95f));
    g.fillRect (plate);
    g.setColour (selected ? ui::sel : ui::lineDark);
    g.drawRect (plate, 1.0f);

    auto textArea = plate.reduced (8.0f, 0.0f).withTrimmedTop (4.0f);
    g.setColour (ui::text1);
    g.setFont (nameFont);
    g.drawText (owner->name, textArea.removeFromTop (15.0f), Justification::centred, true);
    g.setColour (m->muted && subtitleColour == ui::text2 ? ui::text3 : subtitleColour);
    g.setFont (subFont);
    g.drawText (subtitle, textArea.removeFromTop (13.0f), Justification::centred, true);

    // Output level along the bottom of the plate
    c.lastPaintedLevel = m->level;
    drawMeter (g, { plate.getX() + 8.0f, plate.getBottom() - 6.0f, plate.getWidth() - 16.0f, 3.0f }, meterPosition (m->level), false);
}

void RoomComponent::mouseDown (const MouseEvent& e)
{
    draggedAmp = 0;
    ampMoved = false;

    for (auto& amp : backAmps)   // an amp selects whoever plays through it, and can be dragged along the wall
    {
        if (amp.area.reduced (amp.area.getWidth() * 0.12f, amp.area.getHeight() * 0.12f).contains (e.position))
        {
            if (auto* m = engine.find (amp.memberId))
            {
                draggedAmp = amp.memberId;
                ampStartX = m->ampX >= 0.0f ? m->ampX : 0.5f;
            }

            return select (amp.ownerId);
        }
    }

    for (auto& mat : mats)   // clicking a member's mat selects them; clicking bare floor selects nobody
        if (mat.area.contains (e.position))
            return select (mat.ownerId);

    select (0);
}

void RoomComponent::mouseDrag (const MouseEvent& e)
{
    if (auto* m = engine.find (draggedAmp); m != nullptr && e.mouseWasDraggedSinceMouseDown())
    {
        m->ampX = jlimit (0.04f, 0.96f, ampStartX + (float) e.getDistanceFromDragStartX() / imageArea().getWidth());
        ampMoved = true;
        layoutMembers();
    }
}

void RoomComponent::mouseUp (const MouseEvent&)
{
    if (std::exchange (ampMoved, false))
        engine.touch();

    draggedAmp = 0;
}

void RoomComponent::select (int memberId)
{
    if (selectedId == memberId)
        return;

    selectedId = memberId;
    repaint();

    if (onSelectionChanged)
        onSelectionChanged();
}

void RoomComponent::sync()
{
    for (int i = components.size(); --i >= 0;)
        if (engine.find (components[i]->memberId) == nullptr)
            components.remove (i);

    for (auto* m : engine.members)
    {
        auto exists = false;

        for (auto* c : components)
            exists = exists || c->memberId == m->id;

        if (! exists)
            addAndMakeVisible (components.add (new MemberComponent (*this, m->id)));
    }

    if (selectedId != 0 && engine.find (selectedId) == nullptr)
        select (0);

    layoutMembers();
    repaint();
}

void RoomComponent::layoutMembers()
{
    /*  Each member gets a compact "station": their instruments side by side, each one's amp directly
        behind it, their microphone at the front corner, all on one mat with one name plate.
        Distances here are in metres; `across` runs along the stage and `towardsAudience` out of it.
    */
    struct Item { Member* member; float across, towardsAudience; };

    auto widthOf = [] (const Member& m)
    {
        switch (m.type)
        {
            case InstrumentType::drums:   return 2.5f;
            case InstrumentType::keys:    return 1.5f;
            case InstrumentType::vocals:  return 0.4f;
            case InstrumentType::guitar:
            case InstrumentType::bass:    break;
        }
        return 0.46f;   // guitars stand close together, like a rack
    };

    auto componentFor = [this] (int id) -> MemberComponent*
    {
        for (auto* c : components)
            if (c->memberId == id)
                return c;

        return nullptr;
    };

    const auto area = imageArea();
    mats.clear();
    backAmps.clear();

    // Where each drum kit stands, as a stretch of the screen's width. Nothing at the back wall may sit behind one.
    Array<Range<float>> kits;

    for (auto* owner : engine.members)
    {
        if (owner->ownerId != 0 || owner->type != InstrumentType::drums)
            continue;

        const auto y = jmax (owner->pos.y, art::floorTop + 0.02f);
        const auto zoom = jmap (jlimit (art::floorTop, 1.0f, y), art::floorTop, 1.0f, art::zoomAtBack, art::zoomAtFront);
        const auto scale = art::pixelsPerMetre (y, area.getHeight()) * zoom;
        auto rowWidth = 0.0f;

        for (auto* m : engine.instrumentsOf (*owner))
            rowWidth += widthOf (*m);

        const auto kitCentre = area.getX() + owner->pos.x * area.getWidth() + (widthOf (*owner) - rowWidth) * 0.5f * scale;
        kits.add ({ kitCentre - 1.3f * scale, kitCentre + 1.3f * scale });
    }

    for (auto* owner : engine.members)
    {
        if (owner->ownerId != 0)
            continue;

        // Size follows the room's perspective, though things at the back are enlarged a little to stay readable.
        const auto y = jmax (owner->pos.y, art::floorTop + 0.02f);
        const auto zoom = jmap (jlimit (art::floorTop, 1.0f, y), art::floorTop, 1.0f, art::zoomAtBack, art::zoomAtFront);
        const auto pixelsPerMetre = art::pixelsPerMetre (y, area.getHeight()) * zoom;
        const auto depthPixels = art::depthToScreen * pixelsPerMetre;
        const Point<float> centre (area.getX() + owner->pos.x * area.getWidth(), area.getY() + y * area.getHeight());

        const auto instruments = engine.instrumentsOf (*owner);
        auto* mic = owner->type == InstrumentType::vocals ? owner : engine.micOf (owner->id);
        Array<Item> items;

        auto rowWidth = 0.0f;

        for (auto* m : instruments)
            rowWidth += widthOf (*m);

        auto left = -rowWidth * 0.5f, right = rowWidth * 0.5f, behind = 0.25f, inFront = 0.36f;
        auto x = left;

        for (auto* m : instruments)
        {
            const auto w = widthOf (*m);
            items.add ({ m, x + w * 0.5f, 0.0f });

            if (m->type == InstrumentType::drums)   { behind = jmax (behind, 1.15f); inFront = jmax (inFront, 0.8f); }
            if (m->type == InstrumentType::keys)    { behind = jmax (behind, 0.35f); inFront = jmax (inFront, 0.45f); }

            x += w;
        }

        if (mic != nullptr)
        {
            if (instruments.isEmpty())
            {
                items.add ({ mic, 0.0f, 0.0f });
                left = -0.32f;
                right = 0.32f;
            }
            else
            {
                // at the front corner nearer the middle of the stage
                const auto side = owner->pos.x < 0.5f ? 1.0f : -1.0f;
                const auto micX = side > 0 ? right + 0.12f : left - 0.12f;
                items.add ({ mic, micX, 0.22f });
                left = jmin (left, micX - 0.22f);
                right = jmax (right, micX + 0.22f);
                inFront = jmax (inFront, 0.5f);
            }
        }

        const auto margin = 0.1f;
        const Rectangle<float> mat (centre.x + (left - margin) * pixelsPerMetre, centre.y - behind * depthPixels,
                                    (right - left + margin * 2.0f) * pixelsPerMetre, (behind + inFront) * depthPixels);
        // The name plate hangs under the mat, but is kept on screen when the bottom strip grows over a member at the front.
        const Rectangle<float> plate (mat.getCentreX() - 110.0f, jmin (mat.getBottom() + 3.0f, (float) (getHeight() - labelHeight - 2)),
                                      220.0f, (float) labelHeight);

        // A lone drum kit already sits on its own rug, so it needs no mat.
        mats.add ({ owner->id, mat, ! (items.size() == 1 && owner->type == InstrumentType::drums) });

        for (auto& item : items)
        {
            auto* c = componentFor (item.member->id);

            if (c == nullptr)
                continue;

            const auto& sprite = art::sprite (item.member->type, item.member->model);
            const auto w = sprite.metresWide * pixelsPerMetre;
            const auto h = w * (float) sprite.image.getHeight() / (float) sprite.image.getWidth();
            const Point<float> feet (centre.x + item.across * pixelsPerMetre, centre.y + item.towardsAudience * depthPixels);
            const Rectangle<float> spriteArea (feet.x - w * 0.5f, feet.y - h * sprite.anchorY, w, h);
            auto bounds = spriteArea;

            const auto hasPlate = item.member == owner;

            if (hasPlate)
                bounds = bounds.getUnion (plate);

            const auto origin = bounds.getSmallestIntegerContainer().getPosition().toFloat();
            c->spriteArea = spriteArea - origin;
            c->plateArea = hasPlate ? plate - origin : Rectangle<float>();
            c->floorY = feet.y;
            c->setBounds (bounds.getSmallestIntegerContainer());
            c->repaint();

            if (item.member != owner)   // keep its saved position in step with where it now stands
                item.member->pos = { (feet.x - area.getX()) / area.getWidth(), (feet.y - area.getY()) / area.getHeight() };
        }
    }

    // The backline: every electric guitar and bass has its own amp in a row behind the band, a little way
    // off the back wall, on its owner's side of the room. Drag an amp to move it along the row.
    const auto backY = art::floorTop + 0.085f;
    const auto ampScale = art::pixelsPerMetre (backY, area.getHeight())
                            * jmap (backY, art::floorTop, 1.0f, art::zoomAtBack, art::zoomAtFront);

    for (auto* m : engine.members)
    {
        if (auto* amp = art::ampSprite (*m))
        {
            auto ampX = area.getX() + (m->ampX >= 0.0f ? m->ampX : 0.5f) * area.getWidth();

            // Never behind (or in front of) a drum kit: there it snaps to the nearer side of the kit.
            const auto half = (amp->footprint * 0.5f + 0.1f) * ampScale;

            for (auto& kit : kits)
                if (ampX + half > kit.getStart() && ampX - half < kit.getEnd())
                    ampX = ampX < (kit.getStart() + kit.getEnd()) * 0.5f ? kit.getStart() - half : kit.getEnd() + half;

            const auto aw = amp->metresWide * ampScale;
            const auto ah = aw * (float) amp->image.getHeight() / (float) amp->image.getWidth();
            const auto floorY = area.getY() + backY * area.getHeight();
            BackAmp entry { m->id, m->ownerId != 0 ? m->ownerId : m->id, amp->image,
                            { ampX - aw * 0.5f, floorY - ah * amp->anchorY, aw, ah }, m->standby, {}, {} };

            if (auto* head = art::ampHead (*m))
            {
                const auto hw = head->metresWide * ampScale;
                const auto hh = hw * (float) head->image.getHeight() / (float) head->image.getWidth();
                entry.head = head->image;
                entry.headArea = { ampX - hw * 0.5f, floorY - art::cabTop (*m) * ampScale - hh * head->anchorY, hw, hh };
            }

            backAmps.add (entry);
        }
    }

    // Whatever stands closest to the front is drawn on top.
    Array<MemberComponent*> order;
    order.addArray (components);
    std::stable_sort (order.begin(), order.end(), [] (auto* a, auto* b) { return a->floorY < b->floorY; });

    for (auto* c : order)
        c->toFront (false);

    repaint();
}

void RoomComponent::refreshMeters()
{
    for (auto* c : components)
        if (auto* m = engine.find (c->memberId))
            if (auto* playing = engine.activeInstrument (*m); ! c->plateArea.isEmpty()
                && ! approximatelyEqual ((playing != nullptr ? playing : m)->level, c->lastPaintedLevel))
                repaint ((c->plateArea + c->getPosition().toFloat()).getSmallestIntegerContainer());
}

//==============================================================================
ChannelControls::ChannelControls (Component& parent, Engine& e, std::function<Member*()> t)
    : engine (e), target (std::move (t))
{
    for (auto* c : std::initializer_list<Component*> { &pluginBox, &openButton, &inputBox, &volume, &muteButton })
        parent.addChildComponent (c);

    pluginBox.onChange = [this]
    {
        if (auto* m = target())
        {
            const auto id = pluginBox.getSelectedId();

            if (id == noPlugin)
                engine.clearPlugin (*m);
            else if (isPositiveAndBelow (id - firstPlugin, choices.size()))
                engine.assignPlugin (*m, choices[id - firstPlugin]);
        }
    };

    inputBox.onChange = [this]
    {
        if (auto* m = target())
        {
            const auto id = inputBox.getSelectedId();

            if (id >= noMidiDevice)      engine.setMidiInput (*m, id == noMidiDevice ? String() : id == everyMidiDevice ? String (Member::everyMidiDevice) : midiChoices[id - firstMidiDevice]);
            else if (id >= secondPair)   engine.setInputPair (*m, Engine::secondInputBase + id - secondPair, Engine::secondInputBase + id - secondPair + 1);
            else if (id >= secondSingle) engine.setInput (*m, Engine::secondInputBase + id - secondSingle);
            else if (id >= firstPair)    engine.setInputPair (*m, id - firstPair, id - firstPair + 1);
            else if (id >= noInput)      engine.setInput (*m, id - firstInput);
        }
    };

    openButton.onClick = [this]
    {
        if (auto* m = target())
            engine.openEditor (*m);
    };

    volume.setRange (-60.0, 12.0, 0.1);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setTextBoxStyle (Slider::TextBoxRight, false, 60, ui::controlHeight);
    volume.setTooltip ("Drag to change the level. Double-click to return to 0 dB; click the number to type one.");
    ui::setHelp (volume, "Level");
    ui::setHelp (pluginBox, "Plugin", "What this instrument plays through");
    ui::setHelp (inputBox, "Input", "Where this instrument comes in: an input of the audio interface, or a MIDI device");
    ui::setHelp (openButton, "Open plugin");
    volume.onValueChange = [this]
    {
        if (auto* m = target())
            engine.setGainDb (*m, (float) volume.getValue());
    };

    ui::setStyle (openButton, "ghost");
    ui::setStyle (muteButton, "mute");
    muteButton.setTooltip ("Silence this in every mix");
    ui::setHelp (muteButton, "Mute");

    muteButton.onClick = [this]
    {
        if (auto* m = target())
            engine.setMuted (*m, muteButton.getToggleState());
    };
}

void ChannelControls::refresh()
{
    auto* m = target();

    for (auto* c : std::initializer_list<Component*> { &pluginBox, &openButton, &inputBox, &volume, &muteButton })
        c->setVisible (m != nullptr);

    if (m == nullptr)
        return;

    auto madeFor = 0;
    choices = engine.pluginChoices (m->type, &madeFor);
    pluginBox.clear (dontSendNotification);
    pluginBox.addItem ("No plugin", noPlugin);
    auto selected = (int) noPlugin;

    for (int i = 0; i < choices.size(); ++i)
    {
        if (i == madeFor && i < choices.size())   // with the advanced option on: the plugins not made for this instrument
            pluginBox.addSectionHeading ("Other plugins");

        pluginBox.addItem (choices[i].name, firstPlugin + i);

        if (m->plugin && m->plugin->createIdentifierString() == choices[i].createIdentifierString())
            selected = firstPlugin + i;
    }

    if (m->plugin && selected == noPlugin)   // a plugin that isn't installed any more, or isn't offered for this instrument
    {
        pluginBox.addItem (m->plugin->name, 99);
        selected = 99;
    }

    pluginBox.setSelectedId (selected, dontSendNotification);

    // The input menu has two parts to click through: the audio interface and its inputs, and MIDI and its
    // devices. An instrument plugin is played over MIDI and anything else works on sound, so only the part
    // that suits what the member has can be opened.
    const auto overMidi = m->isInstrumentPlugin();
    const auto inputs = engine.inputChannelNames();
    const auto interface = engine.interfaceName();
    inputBox.clear (dontSendNotification);

    if (! overMidi)
        inputBox.addItem ("No input", noInput);

    PopupMenu audioMenu, midiMenu;

    for (int i = 0; i < inputs.size(); ++i)
        audioMenu.addItem (firstInput + i, inputs[i]);

    // An audio source (a tablet, a player, a drum module's own sound) can take two inputs as left and right.
    if (m->takesPair() && inputs.size() >= 2)
    {
        audioMenu.addSeparator();
        audioMenu.addSectionHeader ("Stereo");

        for (int i = 0; i + 1 < inputs.size(); i += 2)
            audioMenu.addItem (firstPair + i, String (i + 1) + " + " + String (i + 2));
    }

    // The second audio device, when one is set up (the gear menu): its channels are inputs too.
    PopupMenu secondMenu;
    const auto secondNames = engine.secondInputChannelNames();

    for (int i = 0; i < secondNames.size(); ++i)
        secondMenu.addItem (secondSingle + i, "Channel " + String (i + 1));

    if (m->takesPair() && secondNames.size() >= 2)
    {
        secondMenu.addSeparator();
        secondMenu.addSectionHeader ("Stereo");

        for (int i = 0; i + 1 < secondNames.size(); i += 2)
            secondMenu.addItem (secondPair + i, String (i + 1) + " + " + String (i + 2));
    }

    if (secondNames.isEmpty())
        secondMenu.addItem (-1, engine.secondInputError.isNotEmpty() ? engine.secondInputError : String ("Not connected"), false);

    if (inputs.isEmpty())
        audioMenu.addItem (-1, interface.isEmpty() ? "No audio interface" : "Not connected", false);

    midiChoices = engine.midiInputNames();

    const auto oneDevice = m->midiInput.isNotEmpty() && m->midiInput != Member::everyMidiDevice;

    if (oneDevice && ! midiChoices.contains (m->midiInput))
        midiChoices.add (m->midiInput);   // the one chosen, though it is not connected now

    midiMenu.addItem (noMidiDevice, "No MIDI device");

    // (every device at once is only a choice worth offering with two or more connected; it stays listed where it is what was chosen)
    if (engine.midiInputNames().size() >= 2 || m->midiInput == Member::everyMidiDevice)
        midiMenu.addItem (everyMidiDevice, "All MIDI devices");

    if (! midiChoices.isEmpty())
        midiMenu.addSeparator();

    for (int i = 0; i < midiChoices.size(); ++i)
        midiMenu.addItem (firstMidiDevice + i, midiChoices[i] + (engine.midiInputNames().contains (midiChoices[i]) ? "" : " (not connected)"));

    inputBox.getRootMenu()->addSubMenu (interface.isEmpty() ? String ("Audio interface") : interface, audioMenu, ! overMidi);

    if (engine.secondInputWanted.isNotEmpty())
        inputBox.getRootMenu()->addSubMenu (engine.secondInputWanted, secondMenu, ! overMidi);

    inputBox.getRootMenu()->addSubMenu ("MIDI", midiMenu, overMidi);

    if (overMidi)
    {
        // What was chosen is kept, and while it is not connected the box says so by showing no device: it
        // comes back by itself when the device does. (Nothing is selected then, so that picking "No MIDI
        // device" from the menu still counts as a change, and forgets the device.)
        const auto away = engine.midiInputAway (*m);
        inputBox.setTextWhenNothingSelected ("No MIDI device");
        inputBox.setSelectedId (away ? 0 : oneDevice ? firstMidiDevice + midiChoices.indexOf (m->midiInput) : m->midiInput.isEmpty() ? (int) noMidiDevice : (int) everyMidiDevice, dontSendNotification);
        inputBox.setTooltip (away ? (oneDevice ? m->midiInput + " is not connected. It plays this again as soon as it is back."
                                               : String ("No MIDI device is connected. Every device plays this once one is."))
                             : oneDevice ? "Played by " + m->midiInput + " alone"
                             : m->midiInput.isEmpty() ? "No MIDI device plays this yet. Pick one under MIDI."
                                                      : "Played by every connected MIDI device");
    }
    else
    {
        const auto second = m->inputChannel >= Engine::secondInputBase;
        const auto pair = m->takesPair() && m->inputRight >= 0;
        const auto there = second ? m->inputChannel - Engine::secondInputBase < secondNames.size() : m->inputChannel < inputs.size();
        inputBox.setTextWhenNothingSelected (engine.inputName (m->inputChannel) + (pair ? " + " + String (m->inputRight % Engine::secondInputBase + 1) : String()) + " (unavailable)");
        inputBox.setSelectedId (m->inputChannel < 0 ? (int) noInput
                                : ! there ? 0
                                : second ? (pair ? secondPair : secondSingle) + m->inputChannel - Engine::secondInputBase
                                : pair ? firstPair + m->inputChannel : m->inputChannel + firstInput, dontSendNotification);
        inputBox.setTooltip ({});
    }

    inputBox.setEnabled (true);

    openButton.setEnabled (m->processor() != nullptr);
    openButton.setTooltip (m->processor() != nullptr ? "Open the plugin's own window" : "Choose a plugin first");
    volume.setValue (m->gainDb, dontSendNotification);
    muteButton.setToggleState (m->muted, dontSendNotification);
}

//==============================================================================
RigRow::RigRow (Engine& e, RoomComponent& r, int id)
    : memberId (id), isMain (e.find (id) != nullptr && e.find (id)->ownerId == 0), engine (e), room (r)
{
    for (auto* c : std::initializer_list<Component*> { &activeButton, &name, &instrumentName, &ampBox, &addButton, &removeButton })
        addAndMakeVisible (c);

    name.setFont (isMain ? ui::heading() : ui::body());
    name.setMinimumHorizontalScale (1.0f);

    if (isMain)
    {
        // The member's name is a text field: it looks like one, so it is clear it can be typed in.
        name.setEditable (true);
        name.setBorderSize ({ 1, 8, 1, 6 });
        name.setColour (Label::backgroundColourId, ui::well);
        name.setColour (Label::outlineColourId, ui::line);
        name.setTooltip ("Click to rename");
        name.onTextChange = [this]
        {
            if (auto* m = member())
            {
                m->name = name.getText().trim().isNotEmpty() ? name.getText().trim() : defaultMemberName (m->type);
                engine.touch();
            }
        };
    }
    else
    {
        name.setBorderSize ({ 1, 9, 1, 6 });   // in line with the text of the name field above it
        name.setColour (Label::textColourId, ui::text2);
    }

    ui::setStyle (activeButton, "live");
    activeButton.setTooltip ("Live is the instrument being played now; the others are on standby. Click to switch this one on or off.");
    ui::setHelp (activeButton, "Live or standby");
    activeButton.onClick = [this]
    {
        auto* m = member();

        if (auto* o = owner(); o != nullptr && m != nullptr)
            engine.setActive (*o, m->standby ? memberId : -1);   // on if it was off; off if it was the live one
    };

    // The instrument's name is the player's to choose (it shows on their phone and in the mixer). The picture
    // in the room is only a picture, picked when the instrument was added, so there is nothing to choose here.
    instrumentName.setFont (ui::body());
    instrumentName.setMinimumHorizontalScale (1.0f);
    instrumentName.setEditable (true);
    instrumentName.setBorderSize ({ 1, 8, 1, 6 });
    instrumentName.setColour (Label::backgroundColourId, ui::well);
    instrumentName.setColour (Label::outlineColourId, ui::line);
    instrumentName.setTooltip ("What this instrument is called on its player's phone and in the mixer. Click to rename; clear it to go back to the usual name.");
    instrumentName.onTextChange = [this]
    {
        if (auto* m = member())
            engine.setInstrumentName (*m, instrumentName.getText());
    };

    ampBox.onChange = [this]
    {
        if (auto* m = member())
        {
            const auto choice = ampBox.getSelectedId() - 1;
            // an acoustic's menu, and a Nolly player's, is just "amp" or "no amp"

            if (m->followsToneKing())   // its menu is the four colours, then "No amp"
            {
                m->amp = choice < 4 ? 0 : noAmp;

                if (choice < 4)
                    m->toneKingColour = choice;
            }
            else
            {
                m->amp = choice == 0 ? 0 : noAmp;
            }

            engine.touch();
        }
    };

    addChildComponent (midiButton);
    ui::setStyle (midiButton, "ghost");
    midiButton.onClick = [this] { showMidiMenu(); };

    addButton.setVisible (isMain);
    addButton.setTooltip ("Give this player a microphone or another instrument");
    addButton.onClick = [this] { showAddMenu(); };

    // Removing the whole player is the one with red words.
    ui::setStyle (addButton, "ghost");
    ui::setStyle (removeButton, isMain ? "danger" : "ghost");
    removeButton.setTooltip (isMain ? "Remove this player and everything they play. Save them first if you want them back later."
                                    : "Remove this from the player");
    removeButton.onClick = [this] { engine.removeMember (memberId); };

    // Saving is asked for, never automatic: it keeps the member as they are now, to add back another time.
    addChildComponent (saveButton);
    saveButton.setVisible (isMain);
    ui::setStyle (saveButton, "ghost");
    saveButton.setTooltip ("Save this player as they are now, with their instruments, plugins and settings. Saved players can be added back from Add player.");
    saveButton.onClick = [this] { engine.saveMember (memberId); };
}

static constexpr int acousticChoice = 200;   // the menu item for an acoustic guitar, beside the instrument types

Member* RigRow::member() const   { return engine.find (memberId); }

Member* RigRow::owner() const
{
    auto* m = member();
    return m != nullptr && m->ownerId != 0 ? engine.find (m->ownerId) : m;
}

void RigRow::showMidiMenu()
{
    // For an instrument played over MIDI: what is arriving, and for a drum kit, what its hi-hat pedal sends.
    auto* m = member();

    if (m == nullptr)
        return;

    PopupMenu menu;
    menu.addSectionHeader ("MIDI (all devices)");
    menu.addItem (1, "MIDI monitor...");

    if (m->type == InstrumentType::drums)
        menu.addItem (2, "Hi-hat pedal...");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (midiButton), [safe = SafePointer<RigRow> (this)] (int result)
    {
        if (safe == nullptr)
            return;

        if (auto* main = safe->findParentComponentOfClass<MainComponent>())
        {
            if (result == 1)        main->showMidi (&safe->midiButton);
            else if (result == 2)   main->showHatPedal();
        }
    });
}

void RigRow::showAddMenu()
{
    auto* m = member();

    if (m == nullptr)
        return;

    PopupMenu menu;
    menu.addSectionHeader ("Add to " + m->name);
    menu.addItem (100, "Microphone", m->type != InstrumentType::vocals && engine.micOf (memberId) == nullptr);
    menu.addItem (101, "Audio source (tablet, phone, player)");
    menu.addSeparator();

    for (auto type : allInstrumentTypes())
        if (type == InstrumentType::guitar)
        {
            menu.addItem ((int) type + 1, "Electric guitar");
            menu.addItem (acousticChoice, "Acoustic guitar");
        }
        else if (type != InstrumentType::vocals)
        {
            menu.addItem ((int) type + 1, instrumentLabel (type));
        }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (addButton), [this] (int result)
    {
        if (auto* target = member(); target != nullptr && result > 0)
        {
            if (result == acousticChoice)   engine.attach (*target, InstrumentType::guitar, true);
            else if (result == 101)         engine.attach (*target, InstrumentType::vocals, false, true);
            else                            engine.attach (*target, result == 100 ? InstrumentType::vocals : (InstrumentType) (result - 1));
        }
    });
}

void RigRow::refresh()
{
    auto* m = member();
    auto* o = owner();

    if (m == nullptr || o == nullptr)
        return;

    const auto isMic = m->type == InstrumentType::vocals;

    if (isMain)
    {
        if (! name.isBeingEdited())
            name.setText (m->name, dontSendNotification);
    }
    else
    {
        name.setText (m->source ? "Audio source" : isMic ? "Microphone" : instrumentLabel (m->type), dontSendNotification);
    }

    // The switch only matters when there is more than one instrument to choose between.
    activeButton.setVisible (! isMic);
    activeButton.setToggleState (! m->standby, dontSendNotification);

    if (! instrumentName.isBeingEdited())
        instrumentName.setText (engine.instrumentName (*m), dontSendNotification);

    instrumentName.setVisible (! isMic || isMain);

    // An acoustic guitar only ever has the small acoustic amp, so its menu is just that or nothing.
    // Amps come from the plugin: Nolly's follow the plugin, Tone King's colour is chosen here, nothing else has one.
    const auto ampNames = m->followsNolly() ? StringArray { "From Nolly", "No amp" }
                        : m->followsDarkglass() ? StringArray { "From Darkglass", "No amp" }
                        : m->followsToneKing() ? StringArray { "Turquoise", "Red", "Brown", "Cream", "No amp" } : StringArray();
    ampBox.clear (dontSendNotification);
    const auto canHaveAmp = (m->type == InstrumentType::guitar || m->type == InstrumentType::bass) && m->followsPlugin();
    ampBox.setEnabled (canHaveAmp);
    ampBox.setTextWhenNothingSelected (String::fromUTF8 ("\xe2\x80\x94"));
    ampBox.setTooltip (canHaveAmp ? String() : "Amps appear for Archetype Nolly and Tone King");
    // The columns are the member's, not the row's, so their rows line up: an Amp column only if something they
    // carry is plugged in rather than played over MIDI (a kit or a keyboard has no amp), and a MIDI tools column
    // only if something is played over MIDI.
    auto anyPlugged = false, anyMidi = false;

    for (auto* other : engine.members)
        if (other->id == o->id || other->ownerId == o->id)
        {
            anyMidi = anyMidi || other->isInstrumentPlugin();
            anyPlugged = anyPlugged || (other->type != InstrumentType::vocals && ! other->isInstrumentPlugin());
        }

    if (std::exchange (ampColumn, anyPlugged) != anyPlugged || std::exchange (midiColumn, anyMidi) != anyMidi)
    {
        resized();
        repaint();
    }

    ampBox.setVisible (ampColumn && (! isMic || isMain));

    if (canHaveAmp)
    {
        ampBox.addItemList (ampNames, 1);
        ampBox.setSelectedId (m->followsToneKing() ? (m->amp == noAmp ? 5 : jlimit (0, 3, m->toneKingColour) + 1)
                              : (m->amp == noAmp ? 2 : 1), dontSendNotification);
        ampBox.setTooltip ({});
    }

    channel.refresh();

    // Played over MIDI: the tools for seeing what arrives, after the input.
    midiButton.setVisible (m->isInstrumentPlugin());
    midiButton.setTooltip (m->type == InstrumentType::drums ? "This is played over MIDI, from every connected device. See what arrives, or what the hi-hat pedal sends."
                                                            : "This is played over MIDI, from every connected device. See what arrives.");
}

void RigRow::paint (Graphics& g)
{
    if (! isMain)   // a hairline between one instrument and the next
    {
        g.setColour (ui::lineSoft);
        g.fillRect (0, 0, getWidth(), 1);
    }

    for (auto& [text, area] : captions)
        drawCaption (g, text, area);
}

void RigRow::resized()
{
    // Every row uses the same columns, so a member's instruments line up under one another.
    captions.clear();
    auto area = getLocalBounds().reduced (8, 0);
    const auto captionHeight = isMain ? mainHeight - extraHeight : 0;
    const auto top = captionHeight + (extraHeight - ui::controlHeight) / 2;

    auto place = [&] (Component& c, const String& caption, Rectangle<int> slot)
    {
        if (isMain && caption.isNotEmpty())
            captions.add ({ caption, slot.withHeight (captionHeight).withTrimmedTop (2).translated (1, 0) });

        c.setBounds (slot.withY (top).withHeight (ui::controlHeight));
    };

    auto fromRight = [&] (int width, int gap = ui::gap) { auto r = area.removeFromRight (width); area.removeFromRight (gap); return r; };
    auto fromLeft  = [&] (int width, int gap = ui::gap) { auto r = area.removeFromLeft (width);  area.removeFromLeft (gap);  return r; };

    // On the right: what you do to the row. Remove sits in the same place on every row; Add only on the member's own.
    place (removeButton,        {},           fromRight (62, 4));
    place (addButton,           {},           fromRight (52, 4));
    place (saveButton,          {},           fromRight (48, 12));
    place (channel.muteButton,  {},           fromRight (22, 12));   // (a square M, as on every strip)

    place (activeButton,        {},           fromLeft (58, 8));
    place (name,                "Player",     fromLeft (112, 8));
    place (instrumentName,      "Instrument", fromLeft (124));

    if (ampColumn)
        place (ampBox,          "Amp",        fromLeft (100, 14));

    place (channel.pluginBox,   "Plugin",     fromLeft (180, 6));
    place (channel.openButton,  {},           fromLeft (86, 14));
    place (channel.inputBox,    "Input",      fromLeft (ampColumn ? 118 : 140, midiColumn ? 6 : 14));

    if (midiColumn)
        place (midiButton,      {},           fromLeft (92, 14));

    place (channel.volume,      "Level",      area);
}

//==============================================================================
MemberStrip::MemberStrip (Engine& e, RoomComponent& r)  : engine (e), room (r) {}

int MemberStrip::idealHeight() const
{
    return 8 + RigRow::mainHeight + RigRow::extraHeight * jmax (0, rows.size() - 1);
}

void MemberStrip::refresh()
{
    // One row for the selected member, then one for each thing attached to them.
    Array<int> wanted;

    if (auto* m = engine.find (room.selectedId))
    {
        wanted.add (m->id);

        for (auto* extra : engine.attachmentsOf (m->id))
            wanted.add (extra->id);
    }

    Array<int> current;

    for (auto* row : rows)
        current.add (row->memberId);

    if (current != wanted)
    {
        rows.clear();

        for (auto id : wanted)
            addAndMakeVisible (rows.add (new RigRow (engine, room, id)));
    }

    for (auto* row : rows)
        row->refresh();

    resized();
    repaint();
}

void MemberStrip::paint (Graphics& g)
{
    g.fillAll (ui::bg2);
    g.setColour (ui::lineDark);
    g.fillRect (0, 0, getWidth(), 1);

    if (rows.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::body());
        g.drawText (engine.members.isEmpty() ? "Add a player to get started."
                                             : "Click a player to choose their plugin, input and level. Drag them to rearrange the room.",
                    getLocalBounds(), Justification::centred);
    }
}

void MemberStrip::resized()
{
    auto area = getLocalBounds().withTrimmedTop (3);

    for (auto* row : rows)
        row->setBounds (area.removeFromTop (row->isMain ? RigRow::mainHeight : RigRow::extraHeight));
}

//==============================================================================
TransportControls::TransportControls (Engine& e)  : engine (e)
{
    for (auto* c : std::initializer_list<Component*> { &playButton, &recordButton, &tapButton, &tempo, &signature, &clickButton })
        addAndMakeVisible (c);

    recordButton.setTooltip ("Record the band straight to WAV files, outside any song. Right-click for options and to find your recordings.");
    recordButton.addMouseListener (this, false);
    recordButton.onClick = [this]
    {
        if (std::exchange (menuClick, false))
            return;

        if (engine.isRecording())
            engine.stopRecording();
        else
            engine.startRecording();
    };

    playButton.setTooltip ("Play or stop the song, and with it the click and anything following the tempo (space bar)");
    playButton.onClick = [this] { engine.setPlaying (! engine.transport.playing.load()); };

    tempo.setRange (30.0, 300.0, 1.0);
    tempo.setTextBoxStyle (Slider::TextBoxLeft, false, 52, ui::controlHeight);
    tempo.setIncDecButtonsMode (Slider::incDecButtonsDraggable_Vertical);
    tempo.setTooltip ("Tempo in beats per minute");
    tempo.onValueChange = [this] { engine.setBpm ((float) tempo.getValue()); };

    tapButton.setTooltip ("Tap in time to set the tempo");
    tapButton.onClick = [this] { engine.tapTempo(); };

    for (int beats = 2; beats <= 7; ++beats)
        signature.addItem (String (beats) + "/4", beats);

    signature.setTooltip ("Beats in a bar");
    signature.onChange = [this] { engine.setBeatsPerBar (signature.getSelectedId()); };

    clickButton.setTooltip ("Play a click on every beat while playing (K)");
    clickButton.onClick = [this] { engine.setClick (clickButton.getToggleState()); };

    ui::setStyle (playButton, "play");
    ui::setStyle (recordButton, "record");
    ui::setStyle (tapButton, "ghost");
    ui::setStyle (clickButton, "pill");

    setSize (320, 132);
    engine.addChangeListener (this);
    refresh();
    startTimerHz (30);
}

TransportControls::~TransportControls()
{
    engine.removeChangeListener (this);
}

void TransportControls::refresh()
{
    const auto playing = engine.transport.playing.load();
    playButton.setButtonText (playing ? "Stop" : "Play");
    playButton.getProperties().set ("active", playing);       // the look-and-feel lights it green, with a stop square instead of a play triangle

    const auto recording = engine.isRecording();
    recordButton.getProperties().set ("active", recording);

    if (! recording)
        recordButton.setButtonText ("Record to WAV");

    if (! tempo.isMouseButtonDown())
        tempo.setValue (engine.transport.bpm.load(), dontSendNotification);

    signature.setSelectedId (engine.transport.beatsPerBar.load(), dontSendNotification);
    clickButton.setToggleState (engine.transport.clickOn.load(), dontSendNotification);
    repaint();
}

void TransportControls::mouseDown (const MouseEvent& e)
{
    if (e.eventComponent != &recordButton || ! e.mods.isPopupMenu())
        return;

    menuClick = true;
    PopupMenu menu;
    menu.addSectionHeader ("Recording");
    menu.addItem (1, "Also record a separate file for each player", ! engine.isRecording(), engine.recordStems);
    menu.addItem (2, "Show recordings in Finder");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (recordButton), [this] (int result)
    {
        menuClick = false;

        if (result == 1)
        {
            engine.recordStems = ! engine.recordStems;
            engine.touch();
        }

        if (result == 2)
        {
            engine.recordingsFolder().createDirectory();
            engine.recordingsFolder().revealToUser();
        }
    });
}

void TransportControls::timerCallback()
{
    if (engine.isRecording())
    {
        const auto seconds = (int) engine.recordingSeconds();
        recordButton.setButtonText (String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2));
    }

    if (const auto beat = engine.transport.beatInBar.load(); beat != shownBeat)
        repaint (lightsArea);
}

void TransportControls::paint (Graphics& g)
{
    drawCaption (g, "Tempo", { tempo.getX() - captionWidth, tempo.getY(), captionWidth, tempo.getHeight() });
    drawCaption (g, "Time", { signature.getX() - captionWidth, signature.getY(), captionWidth, signature.getHeight() });

    // One light per beat; the first beat of the bar lights white, the rest green.
    shownBeat = engine.transport.beatInBar.load();
    const auto beats = engine.transport.beatsPerBar.load();
    const auto size = jmin (8.0f, (float) lightsArea.getWidth() / (float) beats - 4.0f);

    for (int i = 0; i < beats; ++i)
    {
        const auto dot = Rectangle<float> (size, size).withCentre ({ (float) lightsArea.getX() + ((float) i + 0.5f) * (float) lightsArea.getWidth() / (float) beats,
                                                                     (float) lightsArea.getCentreY() });
        g.setColour (i == shownBeat ? (i == 0 ? ui::lit : ui::mon) : ui::bg4);
        g.fillEllipse (dot);
    }
}

void TransportControls::resized()
{
    auto area = getLocalBounds().reduced (12, 12);
    const auto rowHeight = ui::controlHeight, gap = 8;

    auto top = area.removeFromTop (ui::largeHeight);
    playButton.setBounds (top.removeFromLeft ((top.getWidth() - ui::gap) / 2));
    top.removeFromLeft (ui::gap);
    recordButton.setBounds (top);
    area.removeFromTop (gap + 4);

    auto middle = area.removeFromTop (rowHeight);
    middle.removeFromLeft (captionWidth);
    tapButton.setBounds (middle.removeFromRight (64));
    middle.removeFromRight (ui::gap);
    tempo.setBounds (middle);
    area.removeFromTop (gap);

    auto bottom = area.removeFromTop (rowHeight);
    bottom.removeFromLeft (captionWidth);
    signature.setBounds (bottom.removeFromLeft (72));
    bottom.removeFromLeft (ui::gap);
    clickButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (ui::gap);
    lightsArea = bottom;
}

//==============================================================================
struct SetlistBar::Chip final : public Component
{
    Chip (SetlistBar& b, int i, const String& t)  : bar (b), index (i), text (t)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    int idealWidth() const   { return jmax (56, roundToInt (GlyphArrangement::getStringWidth (ui::strong(), text)) + 36); }

    void paint (Graphics& g) override
    {
        // The scene that is live is the one lit button in this bar, so it can be found at a glance.
        const auto current = bar.engine.currentScene == index;
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (current ? (isMouseOver() ? ui::litHover : ui::lit) : isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        g.setFont (ui::numbers (11.0f));
        g.setColour (current ? ui::textOnLit.withAlpha (0.7f) : ui::text3);
        g.drawText (String (index + 1), 7, 0, 16, getHeight(), Justification::centredLeft);
        g.setFont (ui::strong());
        g.setColour (current ? ui::textOnLit : ui::text1);
        g.drawText (text, getLocalBounds().withTrimmedLeft (23).withTrimmedRight (8), Justification::centredLeft, true);
    }

    void mouseEnter (const MouseEvent&) override   { repaint(); }
    void mouseExit (const MouseEvent&) override    { repaint(); }

    void mouseUp (const MouseEvent& e) override
    {
        if (! contains (e.getPosition()))
            return;

        if (e.mods.isPopupMenu())
            bar.showChipMenu (index, *this);
        else
            bar.engine.recallScene (index);
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            bar.startRename (index);
    }

    SetlistBar& bar;
    const int index;
    const String text;
};

SetlistBar::SetlistBar (Engine& e)  : engine (e)
{
    for (auto* b : { &saveButton, &previousButton, &nextButton })
        addAndMakeVisible (b);

    ui::setStyle (saveButton, "ghost");
    ui::setStyle (previousButton, "previous");
    ui::setStyle (nextButton, "next");

    saveButton.setTooltip ("Save the band as it is now (who is live, plugins, levels, mixes) as a new scene");
    ui::setHelp (saveButton, "Save scene");
    ui::setHelp (previousButton, "Previous scene");
    ui::setHelp (nextButton, "Next scene");
    saveButton.onClick = [this] { saveNew(); };
    previousButton.setTooltip ("Recall the scene before this one in the setlist (Page Up, or the left arrow key)");
    previousButton.onClick = [this] { engine.stepScene (-1); };
    nextButton.setTooltip ("Recall the next scene in the setlist (Page Down, or the right arrow key)");
    nextButton.onClick = [this] { engine.stepScene (1); };
}

void SetlistBar::refresh()
{
    String names;

    for (auto* scene : engine.scenes)
        names << scene->name << "\n";

    if (names != shownNames)   // only rebuild the chips when the setlist itself changed
    {
        shownNames = names;
        const auto renaming = renameEditor != nullptr ? renameEditor->getProperties()["scene"] : var();
        renameEditor.reset();
        chips.clear();

        for (int i = 0; i < engine.scenes.size(); ++i)
            addAndMakeVisible (chips.add (new Chip (*this, i, engine.scenes[i]->name)));

        resized();

        if (! renaming.isVoid())
            startRename ((int) renaming);
    }

    previousButton.setEnabled (engine.currentScene > 0);
    nextButton.setEnabled (! engine.scenes.isEmpty() && engine.currentScene < engine.scenes.size() - 1);
    repaint();
}

void SetlistBar::paint (Graphics& g)
{
    drawCaption (g, "Scene", { 0, 0, captionWidth - 4, getHeight() - 1 }, Justification::centredRight);

    if (chips.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("No scenes yet. Set the band up for a song, then press Save scene.",
                    getLocalBounds().withTrimmedLeft (nextButton.getRight() + 8).withRight (saveButton.getX() - 8), Justification::centredLeft, true);
    }
}

void SetlistBar::resized()
{
    // "Scene", previous and next, the setlist's scenes in order, and Save scene after the last of them.
    auto area = getLocalBounds().withTrimmedBottom (1).withSizeKeepingCentre (getWidth(), ui::controlHeight);
    area.removeFromLeft (captionWidth);
    previousButton.setBounds (area.removeFromLeft (ui::controlHeight));
    area.removeFromLeft (1);
    nextButton.setBounds (area.removeFromLeft (ui::controlHeight));
    area.removeFromLeft (ui::gap);
    saveButton.setBounds (area.removeFromRight (78));
    area.removeFromRight (ui::gap);

    for (auto* chip : chips)
    {
        const auto w = chip->idealWidth();
        chip->setVisible (area.getWidth() >= w);
        chip->setBounds (area.removeFromLeft (w));
        area.removeFromLeft (2);
    }
}

void SetlistBar::showChipMenu (int index, Component& target)
{
    PopupMenu menu;
    menu.addSectionHeader (engine.scenes[index] != nullptr ? engine.scenes[index]->name : String());
    menu.addItem (1, "Update with the band as it is now");
    menu.addItem (2, "Rename");
    menu.addSeparator();
    menu.addItem (3, "Move earlier", index > 0);
    menu.addItem (4, "Move later", index < engine.scenes.size() - 1);
    menu.addSeparator();
    menu.addItem (5, "Delete scene");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [this, index] (int result)
    {
        if (result == 1)   engine.updateScene (index);
        if (result == 2)   startRename (index);
        if (result == 3)   engine.moveScene (index, -1);
        if (result == 4)   engine.moveScene (index, 1);
        if (result == 5)   engine.deleteScene (index);
    });
}

void SetlistBar::startRename (int index)
{
    refresh();   // make sure a chip exists for a scene that was only just added

    auto* chip = chips[index];

    if (chip == nullptr || engine.scenes[index] == nullptr)
        return;

    renameEditor = std::make_unique<TextEditor>();
    renameEditor->getProperties().set ("scene", index);
    renameEditor->setFont (ui::strong());
    renameEditor->setJustification (Justification::centredLeft);
    renameEditor->setIndents (6, 0);
    renameEditor->setText (engine.scenes[index]->name, false);
    renameEditor->setBounds (chip->getBounds().withWidth (jmax (140, chip->getWidth())));
    addAndMakeVisible (*renameEditor);
    renameEditor->selectAll();
    renameEditor->grabKeyboardFocus();

    auto finish = [this, index] (bool keep)
    {
        if (renameEditor == nullptr)
            return;

        const auto name = renameEditor->getText();
        MessageManager::callAsync ([safe = SafePointer<SetlistBar> (this), index, name, keep]
        {
            if (safe == nullptr)
                return;

            safe->renameEditor.reset();

            if (keep)
                safe->engine.renameScene (index, name);
        });
    };

    renameEditor->onReturnKey = [finish] { finish (true); };
    renameEditor->onFocusLost = [finish] { finish (true); };
    renameEditor->onEscapeKey = [finish] { finish (false); };
}

//==============================================================================
FaderStrip::FaderStrip()
{
    addAndMakeVisible (fader);
    addChildComponent (mute);
    fader.setRange (-60.0, 12.0, 0.1);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.setTextBoxStyle (Slider::TextBoxBelow, false, 60, ui::smallHeight);
    fader.setTextValueSuffix (" dB");
    fader.setTooltip ("Drag to change the level. Double-click to return to 0 dB; click the number to type one");
    ui::setHelp (fader, "Level");
    ui::setStyle (mute, "mute");
    mute.setTooltip ("Silence this in every mix");
    ui::setHelp (mute, "Mute");
}

void FaderStrip::setLevel (float db)
{
    if (! fader.isMouseButtonDown())
        fader.setValue (db, dontSendNotification);
}

void FaderStrip::tick()
{
    if (readLevel == nullptr)
        return;

    const auto level = readLevel();

    if (level >= 1.0f && ! clipped)   // full scale: the clip light comes on and stays on
    {
        clipped = true;
        repaint (clipArea);
    }

    if (! approximatelyEqual (level, shownLevel) || peak.held > meterPosition (level) + 0.001f)
        repaint (meterArea.expanded (1));
}

void FaderStrip::mouseDown (const MouseEvent& e)
{
    if (clipArea.expanded (6, 4).contains (e.getPosition()) && std::exchange (clipped, false))
        repaint (clipArea);
}

void FaderStrip::paint (Graphics& g)
{
    // A flush strip: the panel colour (one shade lighter for the mix's own strip), divided from the next by a line.
    g.fillAll (isMaster ? ui::bg3 : ui::bg2);
    g.setColour (ui::lineDark);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    if (isMaster)
        g.fillRect (0, 0, 1, getHeight());

    // the name plate
    g.setColour (isMaster ? ui::bg4 : ui::bg3);
    g.fillRect (plateArea);
    g.setColour (ui::lineSoft);
    g.fillRect (plateArea.withTop (plateArea.getBottom() - 1).withTrimmedRight (1));
    g.setColour (dimmed ? ui::text3 : ui::text1);
    g.setFont (ui::font (12.0f, ui::Weight::bold));
    g.drawText (title, plateArea.reduced (5, 0).withHeight (17).translated (0, 3), Justification::centredLeft, true);
    g.setColour (dimmed ? ui::textOff : ui::text3);
    g.setFont (ui::small());
    g.drawText (subtitle, plateArea.reduced (5, 0).withTrimmedTop (19).withHeight (14), Justification::centredLeft, true);

    if (status.isNotEmpty())   // why a strip is greyed: its instrument is muted, or on standby (plain words, no coloured tag)
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (status, 0, plateArea.getBottom() + 2, getWidth() - 1, 14, Justification::centred);
    }

    // The fader's scale at its left (signs left off, as on a console; 0 is bold). The numbers go when the strip is squeezed narrow.
    const auto cx = (float) fader.getBounds().getCentreX();
    const auto labelled = getWidth() >= 84;

    for (auto db : { 12, 6, 0, -6, -12, -24, -36, -48, -60 })
    {
        const auto y = std::floor ((float) fader.getY() + fader.getPositionOfValue ((double) db));
        g.setColour (db == 0 ? ui::text1 : ui::tick);
        g.fillRect (Rectangle<float> (cx - 17.0f, y, db == 0 ? 4.0f : 3.0f, 1.0f));

        if (labelled)
        {
            g.setColour (db == 0 ? ui::text1 : ui::text3);
            g.setFont (db == 0 ? ui::numbers (10.0f, ui::Weight::bold) : ui::scale());
            g.drawText (String (std::abs (db)), Rectangle<float> (cx - 40.0f, y - 6.0f, 20.0f, 12.0f), Justification::centredRight, false);
        }
    }

    // The meter at the fader's right, its own scale (dB below full) at its right: -60 at the bottom, 0 at the top,
    // a line at the peak it has held, and the clip light above it.
    shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
    const auto at = dimmed ? 0.0f : meterPosition (shownLevel);
    g.setOpacity (1.0f);
    drawMeter (g, meterArea.toFloat(), at, true, dimmed ? -1.0f : peak.update (at));
    ui::drawMeterScale (g, meterArea.toFloat().withX ((float) meterArea.getRight() + 1.0f).withWidth (20.0f), true, true, getWidth() >= 96);
    g.setColour (clipped ? ui::rec : ui::recDim);
    g.fillRect (clipArea);
}

void FaderStrip::resized()
{
    auto area = getLocalBounds().withTrimmedRight (1);
    plateArea = area.removeFromTop (38);
    area = area.reduced (6, 0);
    area.removeFromTop (24);
    area.removeFromBottom (6);

    if (mute.isVisible())
    {
        mute.setBounds (area.removeFromBottom (ui::smallHeight).withSizeKeepingCentre (ui::smallHeight, ui::smallHeight));   // a square M
        area.removeFromBottom (6);
    }

    // The fader in the middle, its scale on its left and the meter on its right.
    const auto centre = area.getCentreX() - (getWidth() >= 96 ? 4 : 0);
    fader.setBounds (area.withWidth (60).withCentre ({ centre, area.getCentreY() }));
    meterArea = Rectangle<int> (centre + 15, area.getY() + 6, 5, area.getHeight() - ui::smallHeight - 12);
    clipArea = { meterArea.getX(), meterArea.getY() - 6, meterArea.getWidth(), 4 };
}

//==============================================================================
MixerPanel::MixerPanel (Engine& e)  : engine (e)
{
    addAndMakeVisible (masterStrip);
    addAndMakeVisible (outputBox);
    addAndMakeVisible (clickBox);
    masterStrip.isMaster = true;

    masterStrip.fader.onValueChange = [this]
    {
        if (auto* owner = mixOwner())
            engine.setMixLevelDb (*owner, (float) masterStrip.fader.getValue());
        else
            engine.setMasterDb ((float) masterStrip.fader.getValue());
    };

    masterStrip.readLevel = [this]
    {
        auto* owner = mixOwner();
        return owner != nullptr ? owner->mixMeter : engine.masterLevel;
    };

    outputBox.setTooltip ("Which output, or pair of outputs, of the audio interface this mix plays from");
    ui::setHelp (outputBox, "Output");
    outputBox.onChange = [this]
    {
        const auto code = outputBox.getSelectedId() - 2;   // menu ids are output codes + 2, so "Off" (-1) is id 1

        if (auto* owner = mixOwner())
            engine.setMixOutput (*owner, code);
        else
            engine.setMainOutput (code);
    };

    clickBox.setTooltip ("Whether this player hears the click in their mix");
    clickBox.onClick = [this]
    {
        if (auto* owner = mixOwner())
            engine.setMixClick (*owner, clickBox.getToggleState());
    };
}

Member* MixerPanel::mixOwner() const   { return selectedMix != 0 ? engine.find (selectedMix) : nullptr; }

void MixerPanel::selectMix (int ownerId)
{
    selectedMix = ownerId;
    refresh();
}

void MixerPanel::refresh()
{
    if (selectedMix != 0 && engine.find (selectedMix) == nullptr)
        selectedMix = 0;

    // --- the list of mixes down the left: the main one, then one per band member
    String mixes;
    Array<int> ids { 0 };
    StringArray names { "Main mix" };

    for (auto* m : engine.members)
    {
        if (m->ownerId == 0)
        {
            ids.add (m->id);
            names.add (m->name);
        }
    }

    for (int i = 0; i < ids.size(); ++i)
        mixes << ids[i] << ":" << names[i] << "\n";

    if (mixes != shownMixes)
    {
        shownMixes = mixes;
        mixIds = ids;
        mixButtons.clear();

        for (int i = 0; i < ids.size(); ++i)
        {
            auto* b = mixButtons.add (new TextButton (names[i]));
            ui::setStyle (*b, "nav");
            b->onClick = [this, id = ids[i]] { selectMix (id); };
            addAndMakeVisible (b);
        }

        resized();
    }

    for (int i = 0; i < mixButtons.size(); ++i)
        mixButtons[i]->setToggleState (mixIds[i] == selectedMix, dontSendNotification);   // drawn as the current row of the list

    // --- one strip per instrument and microphone, each member's things kept together
    Array<Member*> channels;

    for (auto* m : engine.members)
    {
        if (m->ownerId != 0)
            continue;

        channels.add (m);
        channels.addArray (engine.attachmentsOf (m->id));
    }

    String signature (selectedMix);

    for (auto* m : channels)
        signature << "," << m->id << ":" << m->name << ":" << engine.instrumentName (*m);

    auto* owner = mixOwner();

    if (signature != shownChannels)
    {
        shownChannels = signature;
        strips.clear();

        for (auto* m : channels)
        {
            auto* strip = strips.add (new FaderStrip());
            const auto id = m->id;
            auto* holder = m->ownerId != 0 ? engine.find (m->ownerId) : m;
            strip->title = holder != nullptr ? holder->name : m->name;
            strip->subtitle = engine.instrumentName (*m);   // the player's name for it, not the picture's
            strip->readLevel = [this, id] { auto* c = engine.find (id); return c != nullptr ? c->level : 0.0f; };
            strip->mute.setVisible (owner == nullptr);   // muting is for the whole band, so it lives in the main mix

            strip->fader.onValueChange = [this, strip, id]
            {
                auto* channel = engine.find (id);

                if (channel == nullptr)
                    return;

                if (auto* mine = mixOwner())
                    engine.setSendDb (*mine, id, (float) strip->fader.getValue());
                else
                    engine.setGainDb (*channel, (float) strip->fader.getValue());
            };

            strip->mute.onClick = [this, strip, id]
            {
                if (auto* channel = engine.find (id))
                    engine.setMuted (*channel, strip->mute.getToggleState());
            };

            addAndMakeVisible (strip);
        }

        resized();
    }

    for (int i = 0; i < strips.size(); ++i)
    {
        auto* m = channels[i];
        strips[i]->setLevel (owner != nullptr ? engine.sendDb (*owner, m->id) : m->gainDb);
        strips[i]->mute.setToggleState (m->muted, dontSendNotification);
        strips[i]->dimmed = m->standby || m->muted;
        strips[i]->status = m->muted ? "Muted" : m->standby ? "Standby" : "";
        strips[i]->repaint();
    }

    // --- the mix's own level, where it plays from, and whether it carries the click
    masterStrip.title = owner != nullptr ? owner->name + "'s mix" : String ("Main mix");
    masterStrip.subtitle = "Level";
    masterStrip.setLevel (owner != nullptr ? owner->mixLevelDb : engine.masterDb);
    masterStrip.repaint();

    // Every mix, the main one included, can play from any single output or any stereo pair, or be off.
    const auto current = owner != nullptr ? owner->mixOutput : engine.mainOutput;
    const auto choices = engine.outputChoices();
    outputBox.clear (dontSendNotification);
    outputBox.addItem ("Off", 1);
    auto addedPairs = false;

    for (auto code : choices)
    {
        if (Engine::isStereoOutput (code) && ! std::exchange (addedPairs, true))
            outputBox.addSeparator();

        outputBox.addItem (Engine::outputName (code), code + 2);
    }

    outputBox.setTextWhenNothingSelected (Engine::outputName (current) + " (unavailable)");
    outputBox.setSelectedId (current < 0 || choices.contains (current) ? current + 2 : 0, dontSendNotification);

    if (owner != nullptr)
        clickBox.setToggleState (owner->mixClick, dontSendNotification);

    clickBox.setVisible (owner != nullptr);
    repaint();
}

void MixerPanel::tick()
{
    for (auto* strip : strips)
        strip->tick();

    masterStrip.tick();
}

void MixerPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    auto* owner = mixOwner();

    // the list of mixes, on a panel of its own down the left, under a panel header
    g.setColour (ui::bg2);
    g.fillRect (0, 0, listWidth, getHeight());
    g.setColour (ui::bg3);
    g.fillRect (0, 0, listWidth, ui::controlHeight);
    g.setColour (ui::lineDark);
    g.fillRect (listWidth - 1, 0, 1, getHeight());
    g.fillRect (0, ui::controlHeight - 1, listWidth, 1);
    g.setColour (ui::text2);
    g.setFont (ui::font (11.0f, ui::Weight::bold));
    g.drawText ("Mixes", 8, 0, listWidth - 16, ui::controlHeight - 1, Justification::centredLeft);

    // which mix this is, and what it is for, on a bar across the top of the strips
    g.setColour (ui::bg2);
    g.fillRect (listWidth, 0, getWidth() - listWidth, headerHeight);
    g.setColour (ui::lineDark);
    g.fillRect (listWidth, headerHeight - 1, getWidth() - listWidth, 1);
    const auto left = listWidth + 10;
    auto header = Rectangle<int> (left, 0, getWidth() - left - 10, headerHeight - 1);
    g.setColour (ui::text1);
    g.setFont (ui::title());
    const String mixName = owner != nullptr ? owner->name + "'s mix" : String ("Main mix");
    const auto nameWidth = roundToInt (GlyphArrangement::getStringWidth (ui::title(), mixName)) + 12;
    g.drawText (mixName, header.removeFromLeft (nameWidth), Justification::centredLeft);
    g.setColour (ui::text3);
    g.setFont (ui::small());
    const String purpose = owner != nullptr ? "What " + owner->name + " hears. Changes here affect nobody else's mix."
                                            : "What goes to the main outputs and into recordings.";
    g.drawText (purpose, header, Justification::centredLeft);

    // Anything the band should know about this mix is a notice at the right of the heading: tinted, so it is
    // seen, but not a line of red text floating over the faders.
    const auto output = owner != nullptr ? owner->mixOutput : engine.mainOutput;
    const auto sharers = engine.sharersOf (selectedMix);
    String notice;

    if (output < 0)                   notice = "This mix is off. Choose its output on the right to hear it.";
    else if (! sharers.isEmpty())     notice = "Shares its output with " + sharers.joinIntoString (", ") + ": whoever listens there hears both mixes added together.";

    if (notice.isNotEmpty())   // a judged read-out: an orange light for a mix that is off, a red one for a shared output
    {
        const auto room = header.getWidth() - roundToInt (GlyphArrangement::getStringWidth (ui::small(), purpose)) - 24;
        const auto width = jmin (room, roundToInt (GlyphArrangement::getStringWidth (ui::small(), notice)) + 22);

        if (width > 120)
        {
            const auto box = header.removeFromRight (width).toFloat();
            g.setColour (output < 0 ? ui::warn : ui::bad);
            g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre ({ box.getX() + 6.0f, box.getCentreY() }));
            g.setColour (ui::text1);
            g.drawText (notice, box.withTrimmedLeft (16.0f), Justification::centredLeft, true);
        }
    }

    if (strips.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::body());
        g.drawText ("Add players on the Stage tab and they will appear here.", getLocalBounds().withTrimmedLeft (listWidth), Justification::centred);
    }

    // the mix's own strip is pinned at the right, with its output (and click) on a panel under it
    const auto under = Rectangle<int> (masterStrip.getX(), masterStrip.getBottom(), masterStrip.getWidth(), getHeight() - masterStrip.getBottom());
    g.setColour (ui::bg3);
    g.fillRect (under);
    g.setColour (ui::lineDark);
    g.fillRect (under.withWidth (1));
    g.setColour (ui::lineSoft);
    g.fillRect (under.withHeight (1).withTrimmedLeft (1));
    drawCaption (g, "Output", outputBox.getBounds().translated (1, -17).withHeight (16));
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    auto list = area.removeFromLeft (listWidth).withTrimmedRight (1);
    list.removeFromTop (ui::controlHeight);

    for (auto* b : mixButtons)
        b->setBounds (list.removeFromTop (ui::controlHeight));

    area.removeFromTop (headerHeight);

    // the mix's own strip is pinned at the right, with its output choice and click underneath
    auto right = area.removeFromRight (112);
    right.removeFromBottom (6);

    if (mixOwner() != nullptr)   // only a player's mix can carry the click; the main mix has no such switch
    {
        clickBox.setBounds (right.removeFromBottom (ui::controlHeight).reduced (6, 0));
        right.removeFromBottom (2);
    }

    outputBox.setBounds (right.removeFromBottom (ui::controlHeight).reduced (6, 0));
    right.removeFromBottom (22);   // the "Output" caption
    masterStrip.setBounds (right);

    const auto width = strips.isEmpty() ? 96 : jlimit (72, 104, area.getWidth() / strips.size());

    for (auto* strip : strips)
    {
        strip->setVisible (area.getWidth() >= width);
        strip->setBounds (area.removeFromLeft (width));
    }
}

//==============================================================================
MidiMonitor::MidiMonitor (Engine& e)  : engine (e)
{
    addAndMakeVisible (list);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (copyButton);
    addAndMakeVisible (hint);

    list.setMultiLine (true);
    list.setReadOnly (true);
    list.setScrollbarsShown (true);
    list.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 12.5f, Font::plain)));
    ui::setStyle (clearButton, "ghost");
    ui::setStyle (copyButton, "ghost");

    hint.setText ("Everything the connected MIDI devices send, newest at the bottom. Hit a pad or grab a cymbal to see what arrives.", dontSendNotification);
    hint.setFont (ui::small());
    hint.setMinimumHorizontalScale (1.0f);
    hint.setColour (Label::textColourId, ui::dimText);

    clearButton.onClick = [this] { engine.midiLog.clear(); shown = -1; };
    copyButton.onClick = [this] { SystemClipboard::copyTextToClipboard (engine.midiLog.recent().joinIntoString ("\n")); };

    setSize (760, 420);
    startTimerHz (15);
    timerCallback();
}

void MidiMonitor::resized()
{
    auto area = getLocalBounds().reduced (14);
    auto bottom = area.removeFromBottom (ui::controlHeight);
    clearButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (ui::gap);
    copyButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (ui::gap);
    hint.setBounds (bottom.withTrimmedLeft (-4));
    area.removeFromBottom (10);
    list.setBounds (area);
}

void MidiMonitor::timerCallback()
{
    const auto total = engine.midiLog.total();
    const auto lines = engine.midiLog.recent();

    if (total == shown && ! lines.isEmpty())
        return;

    shown = total;
    list.setText (lines.isEmpty() ? String ("Nothing received yet.") : lines.joinIntoString ("\n"), false);
    list.moveCaretToEnd();
}

//==============================================================================
namespace hatColours
{
    const Colour alone = ui::sel, withHit = ui::warn, hit = ui::mon;   // (a picture of data, drawn in the cool, caution and signal colours)
}

HatPedalPanel::HatPedalPanel (Engine& e)  : engine (e)
{
    for (auto* c : std::initializer_list<Component*> { &verdict, &hint, &pauseButton, &clearButton, &copyButton })
        addAndMakeVisible (c);

    verdict.setFont (ui::font (13.0f, ui::Weight::medium));
    hint.setColour (Label::textColourId, ui::text3);
    verdict.setColour (Label::textColourId, ui::text);
    verdict.setMinimumHorizontalScale (1.0f);
    verdict.setJustificationType (Justification::topLeft);

    hint.setText ("First move the pedal slowly up and down without hitting anything. Then play closed, half-open and open hits.", dontSendNotification);
    hint.setFont (ui::small());
    hint.setMinimumHorizontalScale (1.0f);
    hint.setColour (Label::textColourId, ui::dimText);

    for (auto* b : { &pauseButton, &clearButton, &copyButton })
        ui::setStyle (*b, "ghost");

    pauseButton.setClickingTogglesState (true);
    pauseButton.setTooltip ("Hold the picture still to look at it. Everything is still kept meanwhile.");
    pauseButton.onClick = [this] { pauseButton.setButtonText (pauseButton.getToggleState() ? "Resume" : "Pause"); };
    clearButton.onClick = [this] { engine.hatTrace.clear(); };
    copyButton.setTooltip ("Copies every pedal message and hit kept, with its time, as text");
    copyButton.onClick = [this] { SystemClipboard::copyTextToClipboard (HatTrace::asText (engine.hatTrace.all())); };

    setSize (860, 500);
    startTimerHz (30);
    timerCallback();
}

void HatPedalPanel::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto bottom = area.removeFromBottom (ui::controlHeight);

    for (auto* b : { &clearButton, &copyButton, &pauseButton })
    {
        b->setBounds (bottom.removeFromRight (68));
        bottom.removeFromRight (ui::gap);
    }

    hint.setBounds (bottom.withTrimmedLeft (-4));
    area.removeFromBottom (10);
    verdict.setBounds (area.removeFromTop (38).withTrimmedLeft (-4));
    area.removeFromTop (6);
    legendArea = area.removeFromTop (18);
    area.removeFromTop (6);
    barArea = area.removeFromLeft (64);
    area.removeFromLeft (14);
    plotArea = area;
}

void HatPedalPanel::timerCallback()
{
    const auto total = engine.hatTrace.total();

    if (total != shown)
    {
        shown = total;
        events = engine.hatTrace.all();
        verdict.setText (HatTrace::verdict (HatTrace::summarise (events)), dontSendNotification);
    }

    if (! pauseButton.getToggleState())
        shownUntil = Time::getMillisecondCounterHiRes() * 0.001;

    repaint();
}

void HatPedalPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg2);

    // the legend
    {
        auto area = legendArea;
        g.setFont (ui::small());

        for (const auto& [colour, text] : { std::pair<Colour, const char*> { hatColours::alone, "Pedal position sent on its own" },
                                            { hatColours::withHit, "Pedal position sent with a hit" },
                                            { hatColours::hit, "Hit (its note number)" } })
        {
            g.setColour (colour);
            g.fillEllipse (area.removeFromLeft (10).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
            area.removeFromLeft (6);
            g.setColour (ui::dimText);
            const auto width = GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 18;
            g.drawText (text, area.removeFromLeft (width), Justification::centredLeft);
        }
    }

    // The pedal itself: open at the top, closed at the bottom, as on the phone.
    const auto hitLane = 26;
    const auto trackTop = (float) plotArea.getY() + 8.0f, trackBottom = (float) (plotArea.getBottom() - hitLane) - 8.0f;
    const auto yOf = [=] (int value) { return jmap ((float) value, 0.0f, 127.0f, trackTop, trackBottom); };
    const auto last = engine.drumHits.pedalPosition();

    {
        const auto track = Rectangle<float> ((float) barArea.getX() + 4.0f, trackTop, 18.0f, trackBottom - trackTop);
        g.setColour (ui::bg0);
        g.fillRect (track);
        g.setColour (ui::lineSoft);
        g.drawRect (track, 1.0f);
        g.setFont (ui::caption());
        g.setColour (ui::text3);
        g.drawText ("Open", Rectangle<float> (track.getRight() + 8.0f, trackTop - 4.0f, 44.0f, 12.0f), Justification::centredLeft);
        g.drawText ("Closed", Rectangle<float> (track.getRight() + 8.0f, trackBottom - 8.0f, 44.0f, 12.0f), Justification::centredLeft);

        if (last >= 0)
        {
            const auto y = yOf (last);
            g.setColour (ui::bg5);
            g.fillRect (track.withTop (y).reduced (1.0f, 0.0f).withTrimmedBottom (1.0f));
            g.setColour (ui::text1);
            g.fillRect (track.getX() - 3.0f, y - 1.0f, track.getWidth() + 6.0f, 2.0f);
            g.setFont (ui::numbers (13.0f, ui::Weight::bold));
            g.drawText (String (last), Rectangle<float> (track.getRight() + 8.0f, jlimit (trackTop + 12.0f, trackBottom - 28.0f, y - 9.0f), 40.0f, 18.0f), Justification::centredLeft);
        }
    }

    // the picture: the last twenty seconds, newest at the right
    const auto plot = plotArea.toFloat();
    g.setColour (ui::bg0);
    g.fillRect (plot);
    g.setColour (ui::lineSoft);
    g.drawRect (plot, 1.0f);

    const auto left = plot.getX() + 30.0f, right = plot.getRight() - 8.0f;
    const auto xOf = [=, this] (double at) { return right - (float) ((shownUntil - at) / span) * (right - left); };

    g.setFont (ui::small());

    for (const auto value : { 0, 32, 64, 96, 127 })
    {
        g.setColour (ui::lineSoft);
        g.fillRect (left, yOf (value), right - left, 1.0f);
        g.setColour (ui::text3);
        g.drawText (String (value), Rectangle<float> (plot.getX(), yOf (value) - 7.0f, 26.0f, 14.0f), Justification::centredRight);
    }

    for (int seconds = 5; seconds < (int) span; seconds += 5)
    {
        const auto x = xOf (shownUntil - seconds);
        g.setColour (ui::lineSoft);
        g.fillRect (x, trackTop, 1.0f, plot.getBottom() - trackTop - 4.0f);
        g.setColour (ui::text3);
        g.drawText (String (seconds) + " s ago", Rectangle<float> (x + 4.0f, plot.getY() + 2.0f, 60.0f, 12.0f), Justification::centredLeft);
    }

    const auto laneTop = plot.getBottom() - (float) hitLane;
    g.setColour (ui::lineSoft);
    g.fillRect (left, laneTop, right - left, 1.0f);
    g.setColour (ui::dimText);
    g.drawText ("hits", Rectangle<float> (plot.getX(), laneTop + 6.0f, 26.0f, 14.0f), Justification::centredRight);

    if (events.empty())
    {
        g.setColour (ui::dimText);
        g.setFont (ui::body());
        g.drawText ("Nothing received yet.", plotArea.withTrimmedBottom (hitLane), Justification::centred);
        return;
    }

    g.saveState();
    g.reduceClipRegion (Rectangle<float> (left - 4.0f, plot.getY(), right - left + 8.0f, plot.getHeight()).getSmallestIntegerContainer());

    // the pedal's path: it stays where it was last reported until the next report
    Path path;
    auto started = false;
    auto lastLabelX = -1000.0f;

    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];

        if (! e.pedal || e.at < shownUntil - span - 30.0 || e.at > shownUntil)
            continue;

        const auto x = xOf (e.at), y = yOf (e.value);

        if (! started)   path.startNewSubPath (x, y);
        else             { path.lineTo (x, path.getCurrentPosition().y); path.lineTo (x, y); }

        started = true;
    }

    if (started)
    {
        path.lineTo (right, path.getCurrentPosition().y);
        g.setColour (ui::tick);
        g.strokePath (path, PathStrokeType (1.0f));
    }

    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];

        if (e.at < shownUntil - span || e.at > shownUntil)
            continue;

        const auto x = xOf (e.at);

        if (e.pedal)
        {
            g.setColour (HatTrace::withHit (events, i) ? hatColours::withHit : hatColours::alone);
            g.fillEllipse (x - 3.0f, yOf (e.value) - 3.0f, 6.0f, 6.0f);
        }
        else
        {
            g.setColour (hatColours::hit);
            g.fillRect (x - 1.0f, laneTop + 3.0f, 2.0f, 9.0f);

            if (x - lastLabelX > 20.0f)   // (a number for each hit that has room for one)
            {
                g.setFont (ui::scale());
                g.drawText (String (e.note), Rectangle<float> (x - 12.0f, laneTop + 12.0f, 24.0f, 12.0f), Justification::centred);
                lastLabelX = x;
            }
        }
    }

    g.restoreState();
}

//==============================================================================
RemotePanel::RemotePanel (Remote& r) : remote (r), address (r.address())
{
    if (address.isNotEmpty())
        code = makeQrCode (address);

    for (auto* c : std::initializer_list<Component*> { &nameBox, &passwordBox, &listedButton, &clearPassword })
        addAndMakeVisible (c);

    nameBox.setFont (ui::body());
    nameBox.setText (remote.roomName(), dontSendNotification);
    nameBox.setTooltip ("What this room is called on phones");
    const auto applyName = [this] { remote.setRoomName (nameBox.getText()); nameBox.setText (remote.roomName(), dontSendNotification); };
    nameBox.onReturnKey = applyName;
    nameBox.onFocusLost = applyName;

    listedButton.setTooltip ("On: phones in other rooms on this network see this one and can move to it. Off: it is private, reached only by its address or QR code.");
    listedButton.onClick = [this] { remote.setListed (listedButton.getToggleState()); refresh(); };

    passwordBox.setFont (ui::body());
    passwordBox.setPasswordCharacter (0x2022);
    passwordBox.setTooltip ("Phones must type this before they are let in. Setting a new one asks every phone again.");
    const auto applyPassword = [this]
    {
        if (passwordBox.getText().isNotEmpty())
        {
            remote.setPassword (passwordBox.getText());
            passwordBox.clear();
            refresh();
        }
    };
    passwordBox.onReturnKey = applyPassword;
    passwordBox.onFocusLost = applyPassword;

    ui::setStyle (clearPassword, "ghost");
    clearPassword.setTooltip ("Let phones in without a password");
    clearPassword.onClick = [this] { remote.setPassword ({}); refresh(); };

    refresh();
    setSize (300, (code.isValid() ? 392 : 150) + 168);
}

void RemotePanel::refresh()
{
    listedButton.setToggleState (remote.isListed(), dontSendNotification);
    passwordBox.setTextToShowWhenEmpty (remote.hasPassword() ? "Set. Type a new one to change it" : "None. Type one to set it", ui::dimText);
    clearPassword.setVisible (remote.hasPassword());
    resized();
    repaint();
}

void RemotePanel::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (26);                                   // the heading

    nameLabel = area.removeFromTop (16);
    nameBox.setBounds (area.removeFromTop (ui::controlHeight));
    area.removeFromTop (8);
    listedButton.setBounds (area.removeFromTop (ui::controlHeight));
    area.removeFromTop (6);
    passwordLabel = area.removeFromTop (16);
    auto row = area.removeFromTop (ui::controlHeight);

    if (clearPassword.isVisible())
    {
        clearPassword.setBounds (row.removeFromRight (70));
        row.removeFromRight (6);
    }

    passwordBox.setBounds (row);
    area.removeFromTop (12);
    noteArea = area.removeFromTop (address.isEmpty() ? 80 : 52);
    codeArea = area;
}

void RemotePanel::paint (Graphics& g)
{
    auto area = getLocalBounds().reduced (16);

    g.setColour (ui::text);
    g.setFont (ui::title());
    g.drawText ("This room", area.removeFromTop (22), Justification::centredLeft);

    drawCaption (g, "Name", nameLabel);
    drawCaption (g, "Password", passwordLabel);

    g.setColour (ui::text2);
    g.setFont (ui::body());

    if (address.isEmpty())
    {
        g.drawFittedText ("Connect this computer to Wi-Fi (the same network as the phones), then open this panel again.",
                          noteArea, Justification::topLeft, 4, 1.0f);
        return;
    }

    g.drawFittedText ("On the same Wi-Fi as this computer, scan this with a phone's camera. Each person picks their name and controls their own sound and mix.",
                      noteArea, Justification::topLeft, 3, 1.0f);

    auto lower = codeArea;

    if (code.isValid())
    {
        const auto box = lower.removeFromTop (252).withSizeKeepingCentre (240, 240);
        g.setColour (Colours::white);   // (a QR code needs its white ground to be read)
        g.fillRoundedRectangle (box.toFloat(), ui::cornerLarge);
        g.setImageResamplingQuality (Graphics::lowResamplingQuality);
        g.drawImage (code, box.reduced (10).toFloat());
    }

    // the address, for anyone who would rather type it
    const auto pill = lower.removeFromTop (30).toFloat().reduced (14.0f, 1.0f);
    g.setColour (ui::bg0);
    g.fillRoundedRectangle (pill, ui::corner);
    g.setColour (ui::lineSoft);
    g.drawRoundedRectangle (pill.reduced (0.5f), ui::corner, 1.0f);
    g.setColour (ui::text1);
    g.setFont (ui::font (12.0f, ui::Weight::medium));
    g.drawText (address, pill, Justification::centred);
}

//==============================================================================
MasterControls::MasterControls (Engine& e)  : engine (e)
{
    addAndMakeVisible (volume);
    volume.setRange (-60.0, 6.0, 0.1);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setTextBoxStyle (Slider::TextBoxRight, false, textBoxWidth, ui::controlHeight);
    volume.setTooltip ("The level of everything that leaves Live Room. Drag to change it, double-click to return to 0 dB, click the number to type one.");
    ui::setHelp (volume, "Output master");
    volume.onValueChange = [this] { engine.setMasterDb ((float) volume.getValue()); };
    setTooltip ("The output level after the limiter, in dB below full scale, with the highest it has reached lately. Lim lights while the limiter is holding the output down.");
    ui::setHelp (*this, "Output meter");
}

void MasterControls::resized()
{
    // "Output", the meter over its scale, the limiter light, then the fader and its number.
    auto area = getLocalBounds();
    labelArea = area.removeFromLeft (40);
    volume.setBounds (area.removeFromRight (76 + 6 + textBoxWidth).withSizeKeepingCentre (76 + 6 + textBoxWidth, ui::controlHeight));
    area.removeFromRight (6);
    lightArea = area.removeFromRight (26).withSizeKeepingCentre (26, 14);
    area.removeFromRight (8);
    area.removeFromLeft (2);
    meterArea = { area.getX(), getHeight() / 2 - 7, area.getWidth(), 6 };
    scaleArea = { area.getX(), meterArea.getBottom() + 1, area.getWidth(), 12 };
}

void MasterControls::refresh()
{
    if (! volume.isMouseButtonDown() && ! approximatelyEqual ((float) volume.getValue(), engine.masterDb))
        volume.setValue (engine.masterDb, dontSendNotification);

    if (! approximatelyEqual (shownLevel, engine.masterLevel) || ! approximatelyEqual (shownLimit, engine.limiterDb)
        || peak.held > meterPosition (engine.masterLevel) + 0.001f)
    {
        repaint (meterArea.expanded (1));
        repaint (lightArea);
    }
}

void MasterControls::paint (Graphics& g)
{
    drawCaption (g, "Output", labelArea);

    shownLevel = engine.masterLevel;
    shownLimit = engine.limiterDb;
    const auto at = meterPosition (shownLevel);
    drawMeter (g, meterArea.toFloat(), at, false, peak.update (at));
    ui::drawMeterScale (g, scaleArea.toFloat(), false);

    // the limiter light: orange (a caution, not a fault) while the limiter is reducing the output
    const auto limiting = shownLimit > 0.3f;
    const auto light = lightArea.toFloat().reduced (0.5f);
    g.setColour (limiting ? ui::warn : ui::bg0);
    g.fillRoundedRectangle (light, ui::corner);
    g.setColour (limiting ? ui::warn : ui::lineSoft);
    g.drawRoundedRectangle (light, ui::corner, 1.0f);
    g.setColour (limiting ? ui::textOnLit : ui::textOff);
    g.setFont (ui::font (10.0f, ui::Weight::bold));
    g.drawText ("Lim", lightArea, Justification::centred);
}

//==============================================================================
void StatusReadout::set (Colour newLight, const String& strong, const String& text, const String& number, Colour textColour)
{
    if (newLight == light && strong == strongText && text == plainText && number == numberText && textColour == colour)
        return;

    light = newLight;
    strongText = strong;
    plainText = text;
    numberText = number;
    colour = textColour;
    repaint();
}

int StatusReadout::idealWidth() const
{
    auto w = 8 + 8;

    if (strongText.isNotEmpty())   w += 6 + GlyphArrangement::getStringWidthInt (ui::font (11.0f, ui::Weight::bold), strongText) + 1;
    if (plainText.isNotEmpty())    w += 6 + GlyphArrangement::getStringWidthInt (ui::small(), plainText) + 1;
    if (numberText.isNotEmpty())   w += 6 + GlyphArrangement::getStringWidthInt (ui::numbers (11.0f, ui::Weight::medium), numberText) + 1;

    return w + 8;
}

void StatusReadout::paint (Graphics& g)
{
    const auto over = onClick != nullptr && isMouseOver();

    if (over)
    {
        g.setColour (ui::bg4);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), ui::corner);
    }

    auto area = getLocalBounds().reduced (8, 0);
    g.setColour (light);
    g.fillEllipse (area.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));

    // The number is always shown whole (it is the clock); the words before it share what is left.
    if (numberText.isNotEmpty())
    {
        const auto font = ui::numbers (11.0f, ui::Weight::medium);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (numberText, area.removeFromRight (GlyphArrangement::getStringWidthInt (font, numberText) + 1), Justification::centredRight, false);
        area.removeFromRight (6);
    }

    if (strongText.isNotEmpty())
    {
        const auto font = ui::font (11.0f, ui::Weight::bold);
        area.removeFromLeft (6);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (strongText, area.removeFromLeft (jmin (area.getWidth(), GlyphArrangement::getStringWidthInt (font, strongText) + 1)), Justification::centredLeft, true);
    }

    if (plainText.isNotEmpty() && area.getWidth() > 20)
    {
        area.removeFromLeft (6);
        g.setColour (over && colour == ui::text2 ? ui::text1 : colour);
        g.setFont (ui::small());
        g.drawText (plainText, area, Justification::centredLeft, true);
    }
}

void StatusReadout::mouseUp (const MouseEvent& e)
{
    if (onClick != nullptr && contains (e.getPosition()) && ! e.mods.isPopupMenu())
        onClick();
}

//==============================================================================
HelpLine::HelpLine()
{
    setInterceptsMouseClicks (true, false);
    startTimerHz (12);
}

void HelpLine::setIdleText (const String& newIdle)
{
    if (idle != newIdle)
    {
        idle = newIdle;
        repaint();
    }
}

void HelpLine::setMessage (const String& newMessage, Colour light, const String& newState)
{
    if (message != newMessage || state != newState || light != messageLight)
    {
        message = newMessage;
        state = newState;
        messageLight = light;
        repaint();
    }
}

void HelpLine::timerCallback()
{
    if (! isShowing())
        return;

    // What is under the pointer, in any of the app's windows: the nearest thing, going up from it, that has
    // something to say. Its sentence is its "help" property or its tooltip; its name is its "helpName", or what a button is called.
    String newName, newText;

    for (auto* c = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c != nullptr && c != this; c = c->getParentComponent())
    {
        newName = c->getProperties()[ui::helpNameId].toString();
        newText = c->getProperties()[ui::helpTextId].toString();

        if (newText.isEmpty())
            if (auto* client = dynamic_cast<TooltipClient*> (c))
                newText = client->getTooltip();

        if (newName.isEmpty() && newText.isNotEmpty())
            if (auto* button = dynamic_cast<Button*> (c))
                newName = button->getButtonText().isNotEmpty() ? button->getButtonText() : button->getName();

        if (newName.isNotEmpty() || newText.isNotEmpty())
            break;
    }

    if (newName != name || newText != text)
    {
        name = newName;
        text = newText;
        repaint();
    }
}

void HelpLine::paint (Graphics& g)
{
    g.fillAll (ui::bg3);
    g.setColour (ui::lineDark);
    g.fillRect (0, 0, getWidth(), 1);
    auto area = getLocalBounds().withTrimmedTop (1).reduced (8, 0);

    // the right-hand end: whether everything is saved, and before it the latest message with its light
    if (state.isNotEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (state, area.removeFromRight (GlyphArrangement::getStringWidthInt (ui::small(), state) + 2), Justification::centredRight, false);
        area.removeFromRight (12);
    }

    messageArea = {};

    if (message.isNotEmpty())
    {
        const auto dismissable = onDismiss != nullptr;
        const auto width = jmin (area.getWidth() * 3 / 5, GlyphArrangement::getStringWidthInt (ui::small(), message) + 16 + (dismissable ? 16 : 0));
        messageArea = area.removeFromRight (width);
        area.removeFromRight (12);
        auto r = messageArea;
        g.setColour (messageLight);
        g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
        r.removeFromLeft (6);

        if (dismissable)   // a small cross: a click puts the message away
        {
            const auto c = r.removeFromRight (14).toFloat().getCentre();
            g.setColour (ui::text3);
            g.drawLine (c.x - 3.0f, c.y - 3.0f, c.x + 3.0f, c.y + 3.0f, 1.2f);
            g.drawLine (c.x - 3.0f, c.y + 3.0f, c.x + 3.0f, c.y - 3.0f, 1.2f);
        }

        g.setColour (ui::text1);
        g.setFont (ui::small());
        g.drawText (message, r, Justification::centredLeft, true);
    }

    // the left: the name of what is under the pointer, in bold, and a sentence about it
    if (name.isEmpty() && text.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (idle, area, Justification::centredLeft, true);
        return;
    }

    if (name.isNotEmpty())
    {
        const auto font = ui::font (11.0f, ui::Weight::bold);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (name, area.removeFromLeft (jmin (area.getWidth(), GlyphArrangement::getStringWidthInt (font, name) + 2)), Justification::centredLeft, true);
        area.removeFromLeft (10);
    }

    g.setColour (ui::text2);
    g.setFont (ui::small());
    g.drawText (text, area, Justification::centredLeft, true);
}

void HelpLine::mouseUp (const MouseEvent& e)
{
    if (onDismiss != nullptr && messageArea.contains (e.getPosition()))
        onDismiss();
}

//==============================================================================
/** RECORD TAKE, in the Stage and Mixer toolbar: the one record action. One press records every player of the
    band at once, as one take, into the song named beside it ("Into"); while it records, the same button stops
    it and says which take this is. The song's name opens the list of songs, and "New song...".
*/
class RecordBandControl final : public Component,
                                public SettableTooltipClient
{
public:
    explicit RecordBandControl (Engine& e)  : engine (e)
    {
        setComponentID ("recordBand");
        setWantsKeyboardFocus (false);
        refresh();
    }

    static constexpr int intoWidth = 30, songWidth = 150, pressWidth = 126, width = intoWidth + songWidth + 6 + pressWidth;

    Rectangle<int> songArea() const    { return getLocalBounds().withTrimmedLeft (intoWidth).withWidth (songWidth).withSizeKeepingCentre (songWidth, ui::controlHeight); }
    Rectangle<int> pressArea() const   { return getLocalBounds().removeFromRight (pressWidth).withSizeKeepingCentre (pressWidth, ui::largeHeight); }

    /** Call when the Studio says something changed, and a few times a second while recording. */
    void refresh()
    {
        auto& studio = engine.studio();
        const auto recording = studio.isRecording();
        String now;

        if (recording)
        {
            const auto take = studio.isRecordingBand() ? studio.recordingTakeName() : String();
            now = studio.isCountingIn() ? String ("Count-in") : take.isNotEmpty() ? "Recording " + take.toLowerCase() : String ("Recording");
            now << "|" << (studio.currentSong().isNotEmpty() ? studio.currentSong() : String ("Untitled"));
        }
        else
        {
            now = "idle|" + studio.currentSong();
        }

        if (recording != wasRecording)
        {
            // It has just started or stopped. For a second after that, presses are ignored: a second press that
            // was meant as part of the first (a double tap, a bouncing pad) must not stop what it started.
            wasRecording = recording;
            changedAt = Time::getMillisecondCounter();
        }

        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }

    bool typing() const   { return box != nullptr; }

    /** What the button does: starts a band take, or stops whatever is recording. One press does one thing:
        anything within a second of the recording having started or stopped is not a new press.
    */
    void press()
    {
        auto& studio = engine.studio();

        if (Time::getMillisecondCounter() - changedAt < 1000)
            return;

        changedAt = Time::getMillisecondCounter();

        if (studio.isRecording())
        {
            studio.stop();
        }
        else
        {
            studio.clearMessage();   // (a fresh try: if it can't start, the reason shows in the line along the bottom)
            studio.recordBand();
        }

        refresh();
    }

    void paint (Graphics& g) override
    {
        auto& studio = engine.studio();
        const auto recording = studio.isRecording();
        const auto over = isMouseOver (true);
        const auto first = shown.upToFirstOccurrenceOf ("|", false, false), second = shown.fromFirstOccurrenceOf ("|", false, false);
        const auto press = pressArea().toFloat().reduced (0.5f);
        const auto overPress = over && pressArea().contains (getMouseXYRelative());

        // "Into", and the song it records into, drawn as a menu
        drawCaption (g, "Into", getLocalBounds().withWidth (intoWidth - 4), Justification::centredRight);

        if (box == nullptr)
        {
            const auto song = songArea().toFloat().reduced (0.5f);
            const auto overSong = over && ! recording && songArea().contains (getMouseXYRelative());
            g.setColour (recording ? ui::bg3 : overSong ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (song, ui::corner);
            g.setColour (ui::lineCtl);
            g.drawRoundedRectangle (song, ui::corner, 1.0f);
            g.setColour (recording ? ui::textOff : ui::text1);
            g.setFont (ui::body());
            g.drawText (second.isNotEmpty() ? second : String ("Untitled"), songArea().withTrimmedLeft (6).withTrimmedRight (18), Justification::centredLeft, true);
            g.setColour (recording ? ui::textOff : ui::text3);
            Path arrow;
            const auto cx = song.getRight() - 9.0f, cy = song.getCentreY();
            arrow.addTriangle (cx - 3.0f, cy - 1.6f, cx + 3.0f, cy - 1.6f, cx, cy + 1.8f);
            g.fillPath (arrow);
        }

        // the button: a red dot while idle; filled red, and the stop button, while recording
        g.setColour (recording ? (overPress ? ui::rec.brighter (0.1f) : ui::rec) : overPress ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (press, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (press, ui::corner, 1.0f);

        const auto words = recording ? first : String ("Record take");
        const auto font = ui::font (12.0f, ui::Weight::medium);
        const auto wordsWidth = GlyphArrangement::getStringWidth (font, words);
        auto x = press.getCentreX() - (10.0f + 6.0f + wordsWidth) * 0.5f;
        const auto blinkOff = studio.isCountingIn() && (Time::getMillisecondCounter() / 250) % 2 == 1;   // the count-in blinks twice a second
        g.setColour (recording ? Colours::white.withAlpha (blinkOff ? 0.35f : 1.0f) : ui::rec);
        g.fillEllipse (x, press.getCentreY() - 5.0f, 10.0f, 10.0f);
        g.setColour (recording ? Colours::white : ui::text1);
        g.setFont (font);
        g.drawText (words, Rectangle<float> (x + 16.0f, press.getY(), wordsWidth + 2.0f, press.getHeight()), Justification::centredLeft, false);
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto onPress = pressArea().contains (e.getPosition());
        setTooltip (engine.studio().isRecording() ? (onPress ? "Stop recording (space bar)" : "The song being recorded into")
                    : onPress ? "Record every player of the band at once, as one take, from the start of the song (R)"
                              : "The song Record take records into: choose one, or start a new song");
        getProperties().set (ui::helpNameId, onPress ? (engine.studio().isRecording() ? "Stop" : "Record take") : "Into");
        setMouseCursor (onPress || songArea().contains (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }

    void mouseExit (const MouseEvent&) override   { repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.getNumberOfClicks() > 1)   // (the second click of a double-click is not a new press)
            return;

        if (pressArea().contains (e.getPosition()))
            press();
        else if (songArea().contains (e.getPosition()) && ! engine.studio().isRecording())
            showSongs();
    }

    /** Opens the field for a new song's name, where the song's name is shown. */
    void startNewSong()
    {
        box = std::make_unique<TextEditor>();
        addAndMakeVisible (*box);
        box->setFont (ui::body());
        box->setText (studio::suggestSongName (engine), false);
        box->setTooltip ("The new song's name: Return makes it, Escape or a click elsewhere doesn't");
        box->setBounds (songArea());
        box->selectAll();
        box->grabKeyboardFocus();

        const auto done = [this] (bool keep)
        {
            if (box == nullptr)
                return;

            const auto field = std::move (box);
            const auto name = field->getText().trim();

            if (keep && name.isNotEmpty())
                engine.studio().newSong (name);

            refresh();
            repaint();
        };

        box->onReturnKey = [done] { done (true); };
        box->onEscapeKey = [done] { done (false); };
        box->onFocusLost = [done] { done (false); };
        repaint();
    }

private:
    void showSongs()
    {
        auto& studio = engine.studio();
        const auto songs = studio.songTabs();
        PopupMenu menu;
        menu.addSectionHeader ("Record into");

        for (int i = 0; i < songs.size(); ++i)
            menu.addItem (i + 1, songs[i].isNotEmpty() ? songs[i] : String ("Untitled"), true, songs[i] == studio.currentSong());

        menu.addSeparator();
        menu.addItem (1000, "New song...");

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (songArea())),
                            [safe = SafePointer<RecordBandControl> (this), songs] (int result)
        {
            if (safe == nullptr)
                return;

            if (result == 1000)                       safe->startNewSong();
            else if (result > 0 && result <= songs.size())   safe->engine.studio().switchSong (songs[result - 1]);

            safe->refresh();
        });
    }

    Engine& engine;
    String shown;
    std::unique_ptr<TextEditor> box;
    bool wasRecording = false;
    uint32 changedAt = 0;
};

//==============================================================================
/*  THE MENU BAR. Every command has a row here: its name, the menu it is in, its key, and whether it only
    means something in the Studio. The keys are shown in the menus, which makes the menu bar the list of
    shortcuts. A command the Studio already does from the keyboard is done by handing the Studio that same
    key (so the menu and the key can never drift apart); the rest are done in MainComponent::perform.
*/
namespace
{
enum Commands : CommandID
{
    cmdNewSong = 0x2000, cmdRenameSong, cmdCloseSong, cmdExport, cmdShowSongFiles, cmdAddPlayer,
    cmdUndo, cmdRedo, cmdDuplicate, cmdDelete, cmdSelectAll, cmdSplit, cmdMuteClip, cmdSnap, cmdSplitTool,
    cmdStage, cmdMixer, cmdStudio, cmdSongMixer, cmdHelpLine, cmdZoomIn, cmdZoomOut, cmdZoomSel, cmdZoomFit, cmdTaller, cmdShorter, cmdFollow,
    cmdAudioTrack, cmdMidiTrack, cmdBus, cmdFolder, cmdMaster,
    cmdPlay, cmdRecord, cmdToStart, cmdPrevMarker, cmdNextMarker, cmdLoop, cmdPunch, cmdClick, cmdTap,
    cmdPrevScene, cmdNextScene, cmdUpdateScene, cmdSaveScene,
    cmdSettings, cmdAudioSettings, cmdPhones, cmdMidiMonitor, cmdHatPedal, cmdDrumNotes, cmdMinimise, cmdZoomWindow,
    firstOpenSong = 0x3000, firstCountIn = 0x3400, firstSavedPlayer = 0x3500
};

struct CommandRow
{
    CommandID id;
    const char* name;
    const char* menu;
    KeyPress key;
    bool studioOnly;        // only means something on the Studio tab: unavailable on the others
    bool sentAsKey;         // done by handing its key to the Studio's own keyboard handling
    const char* about;
};

const std::vector<CommandRow>& commandRows()
{
    const auto cmd = ModifierKeys::commandModifier, shift = ModifierKeys::shiftModifier;
    static const std::vector<CommandRow> rows
    {
        { cmdNewSong,       "New song",                 "File", KeyPress ('n', cmd, 0),           false, false, "A fresh song, in a tab of its own" },
        { cmdRenameSong,    "Rename song...",           "File", {},                               false, false, "Give the open song another name" },
        { cmdCloseSong,     "Put song away",            "File", KeyPress ('w', cmd, 0),           false, false, "Take the open song's tab away. The song is kept, and opens again from Open song" },
        { cmdExport,        "Export...",                "File", KeyPress ('e', cmd, 0),           true,  true,  "Export the mix, or every track, as audio files" },
        { cmdShowSongFiles, "Show song files in Finder", "File", {},                              false, false, "The folder the open song's recordings are kept in" },
        { cmdAddPlayer,     "Add player...",            "File", KeyPress ('n', cmd | shift, 0),   false, false, "Add a drummer, guitarist, bassist, keyboard player or singer" },

        { cmdUndo,          "Undo",                     "Edit", KeyPress ('z', cmd, 0),           true,  true,  "Take back the last change to the song" },
        { cmdRedo,          "Redo",                     "Edit", KeyPress ('z', cmd | shift, 0),   true,  true,  "Put back what Undo took away" },
        { cmdDuplicate,     "Duplicate",                "Edit", KeyPress ('d', cmd, 0),           true,  true,  "A copy of the selected clips, straight after them" },
        { cmdDelete,        "Delete",                   "Edit", KeyPress (KeyPress::backspaceKey), true, true,  "Delete the selected clips" },
        { cmdSelectAll,     "Select all",               "Edit", KeyPress ('a', cmd, 0),           true,  true,  "Select every clip" },
        { cmdSplit,         "Split at playhead",        "Edit", KeyPress ('t', cmd, 0),           true,  true,  "Cut the selected clips where the playhead is" },
        { cmdMuteClip,      "Mute clip",                "Edit", KeyPress ('m'),                   true,  true,  "Silence the selected clips, or let them sound again" },
        { cmdSplitTool,     "Split tool",               "Edit", KeyPress ('t'),                   true,  true,  "Click a clip to cut it there" },
        { cmdSnap,          "Snap",                     "Edit", KeyPress ('n'),                   true,  true,  "Moves and cuts snap to the grid" },

        { cmdStage,         "Stage",                    "View", KeyPress ('1', cmd, 0),           false, false, "The room: who is playing what" },
        { cmdMixer,         "Mixer",                    "View", KeyPress ('2', cmd, 0),           false, false, "The main mix, and each player's own mix" },
        { cmdStudio,        "Studio",                   "View", KeyPress ('3', cmd, 0),           false, false, "The song: its tracks, takes and timeline" },
        { cmdSongMixer,     "Song mixer",               "View", KeyPress ('x'),                   true,  true,  "A channel strip for every track of the song" },
        { cmdHelpLine,      "Hover help",               "View", KeyPress ('?'),                   false, false, "The line along the bottom that says what is under the pointer" },
        { cmdZoomIn,        "Zoom in",                  "View", KeyPress ('=', cmd, 0),           true,  true,  "" },
        { cmdZoomOut,       "Zoom out",                 "View", KeyPress ('-', cmd, 0),           true,  true,  "" },
        { cmdZoomSel,       "Zoom to selection",        "View", KeyPress ('z'),                   true,  true,  "" },
        { cmdZoomFit,       "Zoom to fit",              "View", KeyPress ('z', shift, 0),         true,  true,  "" },
        { cmdTaller,        "Taller tracks",            "View", {},                               true,  false, "" },
        { cmdShorter,       "Shorter tracks",           "View", {},                               true,  false, "" },
        { cmdFollow,        "Follow playhead",          "View", KeyPress ('f'),                   true,  true,  "The view turns the page as the playhead reaches its edge" },

        { cmdAudioTrack,    "New audio track",          "Track", {},                              true,  false, "" },
        { cmdMidiTrack,     "New MIDI track",           "Track", {},                              true,  false, "" },
        { cmdBus,           "New bus",                  "Track", {},                              true,  false, "A track that other tracks play into, or send to" },
        { cmdFolder,        "New folder",               "Track", {},                              true,  false, "" },
        { cmdMaster,        "Add song master",          "Track", {},                              true,  false, "The last track of the song: everything passes through it" },

        { cmdPlay,          "Play / Stop",              "Transport", KeyPress (KeyPress::spaceKey), false, false, "Play or stop the song; stops a recording" },
        { cmdRecord,        "Record take",              "Transport", KeyPress ('r'),              false, false, "Stage and Mixer: record the whole band as one take. Studio: record the armed tracks" },
        { cmdToStart,       "Go to start",              "Transport", KeyPress (KeyPress::returnKey), true, true, "" },
        { cmdPrevMarker,    "Previous marker",          "Transport", KeyPress (','),              true,  true,  "" },
        { cmdNextMarker,    "Next marker",              "Transport", KeyPress ('.'),              true,  true,  "" },
        { cmdLoop,          "Loop",                     "Transport", KeyPress ('l'),              true,  true,  "Play the loop range round and round" },
        { cmdPunch,         "Punch in/out",             "Transport", {},                          true,  false, "Record only inside the punch range" },
        { cmdClick,         "Click",                    "Transport", KeyPress ('k'),              false, false, "A click on every beat while the song plays" },
        { cmdTap,           "Tap tempo",                "Transport", {},                          false, false, "Choose this a few times in time to set the band's tempo" },
        { cmdPrevScene,     "Previous scene",           "Transport", KeyPress (KeyPress::pageUpKey), false, false, "" },
        { cmdNextScene,     "Next scene",               "Transport", KeyPress (KeyPress::pageDownKey), false, false, "" },
        { cmdUpdateScene,   "Update scene",             "Transport", KeyPress ('s', cmd, 0),      false, false, "Keep the band as it is now in the current scene" },
        { cmdSaveScene,     "Save as new scene",        "Transport", KeyPress ('s', cmd | shift, 0), false, false, "Save the band as it is now as a new scene" },

        { cmdMinimise,      "Minimise",                 "Window", KeyPress ('m', cmd, 0),         false, false, "" },
        { cmdZoomWindow,    "Zoom",                     "Window", {},                             false, false, "" },
        { cmdPhones,        "Room and phones...",       "Window", KeyPress ('p', cmd | shift, 0), false, false, "How phones join this room" },
        { cmdMidiMonitor,   "MIDI monitor...",          "Window", {},                             false, false, "Everything arriving from the connected MIDI devices" },
        { cmdHatPedal,      "Hi-hat pedal...",          "Window", {},                             false, false, "What the kit's hi-hat pedal sends" },
        { cmdDrumNotes,     "Drum notes...",            "Window", {},                             false, false, "Which note each pad of the kit plays, with Learn" },

        { cmdSettings,      "Settings...",              "App", KeyPress (',', cmd, 0),            false, false, "" },
        { cmdAudioSettings, "Audio settings...",        "App", {},                                false, false, "" },
    };

    return rows;
}

const CommandRow* commandRow (CommandID id)
{
    for (auto& row : commandRows())
        if (row.id == id)
            return &row;

    return nullptr;
}
}

//==============================================================================
MainComponent::MainComponent()
{
    addAndMakeVisible (masterControls);
    addAndMakeVisible (setlist);
    addChildComponent (mixer);

    engine.studio().addChangeListener (this);
    recordBand = std::make_unique<RecordBandControl> (engine);
    addAndMakeVisible (*recordBand);

    for (auto* tab : { &stageTab, &mixerTab, &studioTab })
    {
        addAndMakeVisible (tab);
        ui::setStyle (*tab, "tab");
        tab->setWantsKeyboardFocus (false);
    }

    stageTab.setTooltip ("The room: who is playing what, and through which plugin (Cmd-1)");
    mixerTab.setTooltip ("The main mix, and each player's own mix (Cmd-2)");
    studioTab.setTooltip ("The song: its tracks, takes and timeline (Cmd-3)");
    stageTab.onClick = [this] { showMixer (false); };
    mixerTab.onClick = [this] { showMixer (true); };
    studioTab.onClick = [this] { showStudio(); };

    // THE SHELL STRIP holds only what is global: the tabs, the recording state with Stop, the audio engine's
    // health, the output master and the settings gear. Everything that belongs to a tab is in that tab's toolbar.
    for (auto* c : std::initializer_list<Component*> { &recordingState, &engineStatus, &settingsButton, &helpLine })
        addAndMakeVisible (c);

    addChildComponent (stopButton);
    stopButton.setTooltip ("Stop the recording (space bar)");
    stopButton.onClick = [this]
    {
        if (engine.studio().isRecording())   engine.studio().stop();
        else                                 engine.stopRecording();   // (a recording straight to WAV files)

        studioChanged();
    };
    recordingState.setTooltip ("What is being recorded, into which song, and for how long");
    ui::setHelp (recordingState, "Recording");
    ui::setHelp (engineStatus, "Audio engine");
    engineStatus.onClick = [this] { showAudioSettings(); };
    ui::setStyle (settingsButton, "gear");
    settingsButton.setTooltip ("Audio interface, phones, recording options, plugin scan and the MIDI monitor (Cmd-comma)");
    settingsButton.onClick = [this] { showSettingsMenu(); };

    // THE STAGE AND MIXER TOOLBAR: Add player, the setlist's scenes, the band's click and tempo, and Record take.
    ui::setStyle (transportButton, "transport");
    transportButton.getProperties().set ("unit", "bpm");
    ui::setStyle (clickButton, "pill");

    for (auto* c : std::initializer_list<Component*> { &transportButton, &clickButton, &addButton })
        addAndMakeVisible (c);

    transportButton.setTooltip ("The band's tempo. Click for tap tempo, the time signature and recording straight to WAV files");
    transportButton.onClick = [this] { showTransport(); };
    clickButton.setTooltip ("A click on every beat while the song plays (K)");
    clickButton.onClick = [this] { engine.setClick (clickButton.getToggleState()); };
    addButton.setTooltip ("Add a drummer, guitarist, bassist, keyboard player or singer, or bring back a saved player");
    addButton.onClick = [this] { showAddMenu(); };

    setWantsKeyboardFocus (true);
    addAndMakeVisible (room);
    addAndMakeVisible (strip);
    showMixer (false);

    // The hover-help line: shown unless it was hidden from the View menu (which is remembered).
    helpShown = ! engine.dataFolder().getChildFile ("hide-help").existsAsFile();
    setHelpShown (helpShown);

    // The menu bar, and the commands behind it.
    commands.registerAllCommandsForTarget (this);
    commands.setFirstCommandTarget (this);
    setApplicationCommandManagerToWatch (&commands);

   #if JUCE_MAC
    {
        PopupMenu appItems;
        appItems.addCommandItem (&commands, cmdSettings);
        appItems.addCommandItem (&commands, cmdAudioSettings);
        MenuBarModel::setMacMainMenu (this, &appItems);
    }
   #endif

    // Developer aid, only in a test copy: the Studio's test driver (StudioTest.cpp) lives in the Studio tab, so open it.
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {}).isNotEmpty())
        MessageManager::callAsync ([safe = SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->showStudio(); });

    room.onSelectionChanged = [this] { strip.refresh(); resized(); };
    room.onContextMenu = [this] (int id, Component* target) { showPluginMenu (id, target, true); };
    room.onActivate = [this] (int id, Component* target)
    {
        if (auto* m = engine.find (id))
        {
            if (m->processor() != nullptr)
                engine.openEditor (*m);
            else if (! m->loading)
                showPluginMenu (id, target, false);
        }
    };

    engine.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30);
    setSize (1440, 900);
}

MainComponent::~MainComponent()
{
   #if JUCE_MAC
    MenuBarModel::setMacMainMenu (nullptr);
   #endif

    setApplicationCommandManagerToWatch (nullptr);
    studioView.reset();   // (it listens to the engine, so it goes first)
    engine.studio().removeChangeListener (this);
    engine.removeChangeListener (this);
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (ui::bg1);

    // the shell strip
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), ui::shellHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, ui::shellHeight - 1, getWidth(), 1);
    g.fillRect (studioTab.getRight(), 0, 1, ui::shellHeight - 1);   // (each tab draws the line at its left; this closes the last)

    // the logo mark alone keeps its colour: a room with its door, seen from above, and the "live" light in it
    {
        const auto box = Rectangle<float> (9.0f, (float) (ui::shellHeight - 1) * 0.5f - 10.0f, 20.0f, 20.0f);
        const auto scale = box.getWidth() / 180.0f;   // (the mark is drawn on a 180 square)
        const auto fit = AffineTransform::scale (scale).translated (box.getX(), box.getY());

        Path room;
        room.startNewSubPath (74.0f, 150.0f);
        room.lineTo (48.0f, 150.0f);   room.quadraticTo (30.0f, 150.0f, 30.0f, 132.0f);
        room.lineTo (30.0f, 48.0f);    room.quadraticTo (30.0f, 30.0f, 48.0f, 30.0f);
        room.lineTo (132.0f, 30.0f);   room.quadraticTo (150.0f, 30.0f, 150.0f, 48.0f);
        room.lineTo (150.0f, 132.0f);  room.quadraticTo (150.0f, 150.0f, 132.0f, 150.0f);
        room.lineTo (106.0f, 150.0f);
        g.setColour (ui::text1);
        room.applyTransform (fit);
        g.strokePath (room, PathStrokeType (14.0f * scale, PathStrokeType::curved, PathStrokeType::rounded));

        const Colour live (0xffe5533d);
        g.setColour (live);
        g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre ({ 90.0f, 88.0f }).transformedBy (fit));

        for (const auto side : { -1.0f, 1.0f })
        {
            Path wave;   // an arc either side of the light
            wave.addCentredArc (90.0f, 88.0f, 27.0f, 27.0f, 0.0f, side * MathConstants<float>::pi * 0.25f, side * MathConstants<float>::pi * 0.75f, true);
            wave.applyTransform (fit);
            g.strokePath (wave, PathStrokeType (8.0f * scale, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }

    // the lines that divide the shell strip's groups
    g.setColour (ui::lineDark);

    for (const auto x : { engineStatus.getX() - 7, masterControls.getX() - 7, settingsButton.getX() - 7 })
        g.fillRect (x, 0, 1, ui::shellHeight - 1);

    if (toolbarArea.isEmpty())   // the Studio has its own song tabs and transport bar in place of this toolbar
        return;

    // the Stage and Mixer toolbar
    g.setColour (ui::bg3);
    g.fillRect (toolbarArea);
    g.setColour (ui::lineDark);
    g.fillRect (toolbarArea.withTop (toolbarArea.getBottom() - 1));

    for (const auto x : { setlist.getX() - 1, clickButton.getX() - 7, recordBand->getX() - 1 })
        g.fillRect (x, toolbarArea.getY(), 1, toolbarArea.getHeight() - 1);
}

void MainComponent::paintOverChildren (Graphics&) {}

void MainComponent::resized()
{
    auto area = getLocalBounds();

    // the shell strip: logo, tabs, then from the right the gear, the output master, the engine's health and the recording state
    auto shell = area.removeFromTop (ui::shellHeight).withTrimmedBottom (1);
    shell.removeFromLeft (38);
    stageTab.setBounds (shell.removeFromLeft (62));
    mixerTab.setBounds (shell.removeFromLeft (62));
    studioTab.setBounds (shell.removeFromLeft (64));
    shell.removeFromLeft (14);
    shell.removeFromRight (8);
    settingsButton.setBounds (shell.removeFromRight (ui::controlHeight).withSizeKeepingCentre (ui::controlHeight, ui::controlHeight));
    shell.removeFromRight (13);
    masterControls.setBounds (shell.removeFromRight (MasterControls::width));
    shell.removeFromRight (13);
    const auto statusWidth = jmin (engineStatus.idealWidth(), 380, jmax (120, shell.getWidth() - 300));   // (a long name is cut short, never the recording clock)
    engineStatus.setBounds (shell.removeFromRight (statusWidth).withSizeKeepingCentre (statusWidth, ui::controlHeight));
    shell.removeFromRight (13);

    if (stopButton.isVisible())
    {
        stopButton.setBounds (shell.removeFromRight (52).withSizeKeepingCentre (52, ui::controlHeight));
        shell.removeFromRight (4);
    }

    const auto stateWidth = jmin (recordingState.idealWidth(), shell.getWidth());
    recordingState.setBounds (shell.removeFromRight (stateWidth).withSizeKeepingCentre (stateWidth, ui::controlHeight));

    // the hover-help line along the bottom
    if (helpLine.isVisible())
        helpLine.setBounds (area.removeFromBottom (ui::helpHeight));

    if (studioView != nullptr)
        studioView->setBounds (area);   // the Studio takes everything between the shell strip and the help line

    // the Stage and Mixer toolbar
    toolbarArea = studioShown ? Rectangle<int>() : area.removeFromTop (ui::toolbarHeight);
    auto bar = toolbarArea.withTrimmedBottom (1).reduced (8, 0);
    const auto inBar = [&bar] (int width, int height = ui::controlHeight) { return bar.removeFromLeft (width).withSizeKeepingCentre (width, height); };
    addButton.setBounds (inBar (78));
    bar.removeFromLeft (7);
    recordBand->setBounds (bar.removeFromRight (RecordBandControl::width));
    bar.removeFromRight (7);
    transportButton.setBounds (bar.removeFromRight (78).withSizeKeepingCentre (78, ui::controlHeight));
    bar.removeFromRight (4);
    clickButton.setBounds (bar.removeFromRight (44).withSizeKeepingCentre (44, ui::controlHeight));
    bar.removeFromRight (7);
    setlist.setBounds (bar.withTop (toolbarArea.getY()).withBottom (toolbarArea.getBottom()));

    mixer.setBounds (area);
    strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    room.setBounds (area);
}

void MainComponent::startNewSongInTopBar()
{
    if (studioShown)   // (the toolbar with the song's name is not showing: the Studio's own tabs take the name)
        studioTab_().songs.startNewSong();
    else
        recordBand->startNewSong();
}

studio::StudioView& MainComponent::studioTab_()
{
    if (studioView == nullptr)
    {
        // made the first time it is wanted (see MainComponent.h)
        studioView = std::make_unique<studio::StudioView> (engine);
        addChildComponent (*studioView);
        studioView->onStatus = [this] (const String& left, const String& right)
        {
            studioIdle = left;
            studioSaved = right;
            updateHelpLine();
        };
        studioView->drawOwnStatus = ! helpLine.isVisible();
        resized();
    }

    return *studioView;
}

//==============================================================================
void MainComponent::updateShell()
{
    // RECORDING STATE: what is recording, into which song and for how long, with Stop beside it; a dim light otherwise.
    auto& recorder = engine.studio();
    const auto recording = recorder.isRecording() || engine.isRecording();

    if (recorder.isRecording())
    {
        const auto seconds = (int64) ((double) recorder.position() / recorder.project().sampleRate());
        const auto counting = recorder.isCountingIn();
        const auto blinkOff = counting && (Time::getMillisecondCounter() / 250) % 2 == 1;   // the count-in blinks twice a second
        recordingState.set (blinkOff ? ui::recDim : ui::rec,
                            recorder.isRecordingBand() ? recorder.recordingTakeName() : String ("Armed tracks"),
                            recorder.currentSong().isNotEmpty() ? recorder.currentSong() : String ("Untitled"),
                            counting ? String ("Count-in") : String (seconds / 60).paddedLeft ('0', 2) + ":" + String (seconds % 60).paddedLeft ('0', 2));
    }
    else if (engine.isRecording())   // (straight to WAV files, from the click and tempo panel)
    {
        const auto seconds = (int) engine.recordingSeconds();
        recordingState.set (ui::rec, "WAV files", {}, String (seconds / 60).paddedLeft ('0', 2) + ":" + String (seconds % 60).paddedLeft ('0', 2));
    }
    else
    {
        recordingState.set (ui::textOff, {}, "Not recording", {}, ui::text3);
    }

    stopButton.setVisible (recording);

    // ENGINE STATUS, judged: green when all is well, orange for something to look at (the Mac's own speakers,
    // a long round trip), red when there is no device to play through. A click opens Audio settings.
    auto light = ui::ok;
    auto colour = ui::text2;
    String text, tip;

    if (auto* device = engine.deviceManager.getCurrentAudioDevice())
    {
        const auto sr = device->getCurrentSampleRate();
        const auto latencyMs = sr > 0 ? 1000.0 * (device->getCurrentBufferSizeSamples() + device->getInputLatencyInSamples() + device->getOutputLatencyInSamples()) / sr : 0.0;
        const auto name = device->getName();
        const auto builtIn = name.containsIgnoreCase ("MacBook") || name.containsIgnoreCase ("Built-in") || name.containsIgnoreCase ("Speakers")
                              || name.containsIgnoreCase ("iMac") || name.containsIgnoreCase ("Mac mini") || name.containsIgnoreCase ("Mac Studio");
        const auto dot = String::fromUTF8 (" \xc2\xb7 ");
        const auto khz = sr / 1000.0;
        text = name + dot + (std::abs (khz - std::round (khz)) < 0.01 ? String (roundToInt (khz)) : String (khz, 1)) + " kHz" + dot + String (latencyMs, 1) + " ms";
        tip = "The audio device, its sample rate and the round trip from input to output (" + String (device->getCurrentBufferSizeSamples()) + " samples a block). Click for Audio settings.";

        if (builtIn)
        {
            light = ui::warn;
            tip = "Sound is going through the Mac's own speakers or microphone, not an audio interface. Click to choose the interface in Audio settings.";
        }
        else if (latencyMs > 20.0)
        {
            light = ui::warn;
            tip = "The round trip from input to output is long (" + String (latencyMs, 1) + " ms), so players hear themselves late. Click for Audio settings and choose a smaller buffer.";
        }

        if (light == ui::warn)
            colour = ui::warn;
    }
    else
    {
        light = ui::bad;
        colour = ui::text1;
        text = engine.deviceSummary();
        tip = "There is no audio device to play through. Click for Audio settings.";
    }

    engineStatus.set (light, {}, text, {}, colour);
    engineStatus.setTooltip (tip);

    // (the read-outs are as wide as their words: when those change, the strip is laid out again)
    String widths;
    widths << engineStatus.idealWidth() << " " << recordingState.idealWidth() << " " << (int) recording;

    if (widths != shellWidths)
    {
        shellWidths = widths;
        resized();
        repaint (0, 0, getWidth(), ui::shellHeight);
    }
}

void MainComponent::updateHelpLine()
{
    // The right-hand end of the help line: the Studio's message if it has one (a recording that stopped and why,
    // a save that failed; a click puts it away), else a passing notice (a plugin scan, where a recording went),
    // and on the Studio tab whether the song is saved.
    if (studioMessage.isNotEmpty())
    {
        helpLine.onDismiss = [this] { engine.studio().clearMessage(); studioChanged(); };
        helpLine.setMessage (studioMessage, ui::warn, studioShown ? studioSaved : String());
    }
    else
    {
        helpLine.onDismiss = nullptr;
        helpLine.setMessage (statusText, ui::text3, studioShown ? studioSaved : String());
    }

    helpLine.setIdleText (studioShown ? studioIdle : String());

    // A message must be seen even with the help line hidden: the line comes back while there is one.
    const auto wanted = helpShown || studioMessage.isNotEmpty();

    if (wanted != helpLine.isVisible())
    {
        helpLine.setVisible (wanted);

        if (studioView != nullptr)
            studioView->drawOwnStatus = ! wanted;

        // floating tips are only for when the help line is not there to say the same thing
        if (wanted)   tooltips.reset();
        else          tooltips = std::make_unique<TooltipWindow> (this, 700);

        resized();
        repaint();
    }
}

void MainComponent::setHelpShown (bool shouldShow)
{
    helpShown = shouldShow;
    const auto flag = engine.dataFolder().getChildFile ("hide-help");

    if (shouldShow)                    flag.deleteFile();
    else if (! flag.existsAsFile())    flag.create();

    if (! shouldShow && tooltips == nullptr && ! helpLine.isVisible())
        tooltips = std::make_unique<TooltipWindow> (this, 700);

    updateHelpLine();
    commands.commandStatusChanged();
}

void MainComponent::studioChanged()
{
    auto& recorder = engine.studio();
    const auto message = recorder.message();
    const auto state = recorder.isCountingIn() ? 2 : recorder.isRecording() ? 1 : 0;

    recordBand->refresh();
    updateShell();

    if (message != studioMessage || state != studioState)
    {
        studioMessage = message;
        studioState = state;
        updateHelpLine();
        resized();
        repaint();
    }

    // The menus are rebuilt only when something they show has changed: what Undo would take back, what can be done now.
    String now;
    now << state << "|" << (int) studioShown << (int) mixerShown << "|" << recorder.currentSong() << "|" << recorder.songTabs().size()
        << "|" << (recorder.canUndo() ? recorder.project().undo.getUndoDescription() : String()) << "|" << (int) recorder.canRedo()
        << "|" << recorder.countInBars() << (int) engine.transport.clickOn.load() << engine.currentScene << engine.scenes.size();

    if (now != menuState)
    {
        menuState = now;
        commands.commandStatusChanged();
        menuItemsChanged();
    }
}

void MainComponent::changeListenerCallback (ChangeBroadcaster* source)
{
    if (source == &engine.studio())   // (the Studio says something on every edit: only its message and recording state matter here)
    {
        studioChanged();
        return;
    }

    studioChanged();
    room.sync();
    setlist.refresh();
    mixer.refresh();
    updateTransportButton();
    strip.refresh();
    resized();
    const auto showNotice = engine.notice.isNotEmpty() && Time::getMillisecondCounterHiRes() < engine.noticeUntil;
    statusText = engine.isScanning() ? engine.scanStatus : showNotice ? engine.notice : String();
    updateHelpLine();
}

void MainComponent::togglePlay()
{
    auto& song = engine.studio();

    if (studioShown && studioView != nullptr)        studioView->bar.togglePlay();   // (from where the playhead is)
    else if (song.isRecording())                     song.stop();
    else                                             engine.setPlaying (! (song.isPlaying() || engine.transport.playing.load()));
}

void MainComponent::recordTake()
{
    if (engine.studio().isRecording())               engine.studio().stop();
    else if (studioShown && studioView != nullptr)   studioView->bar.toggleRecord();   // the armed tracks
    else                                             recordBand->press();              // the whole band, as one take
}

bool MainComponent::keyPressed (const KeyPress& key)
{
    // While a name is being typed anywhere in the window, no key is a shortcut: what the text field did not use is dropped.
    if (dynamic_cast<TextEditor*> (getCurrentlyFocusedComponent()) != nullptr || recordBand->typing())
        return false;

    // The Studio has its own keys (space plays its timeline from where the playhead is); what it has no use
    // for falls through to the keys every tab shares.
    if (studioShown && studioView != nullptr && studioView->keyPressed (key))
        return true;

    if (key.getTextCharacter() == '?')   { setHelpShown (! helpShown); return true; }

    if (! studioShown)
    {
        // Step through the setlist from the keyboard.
        if (key == KeyPress::rightKey)   { engine.stepScene (1);  return true; }
        if (key == KeyPress::leftKey)    { engine.stepScene (-1); return true; }
    }

    // Everything else is a command of the menu bar, found by its key: space plays and stops the song on every
    // tab, K is the click, Cmd-1, 2 and 3 are the tabs.
    if (const auto id = commands.getKeyMappings()->findCommandForKeyPress (key); id != 0)
        if (auto* row = commandRow (id); row != nullptr && ! (row->studioOnly && row->sentAsKey))   // (the Studio has already had its own keys)
            return commands.invokeDirectly (id, false);

    return false;
}

void MainComponent::timerCallback()
{
    if (ticks % 5 == 0)   // (the count-in ends without a change message, and the recording clock runs)
        studioChanged();

    engine.updateMeters();

    if (ticks % 6 == 0)   // a few times a second is plenty for following a plugin's amp choice
        engine.followPluginAmps();
    room.refreshMeters();
    masterControls.refresh();

    if (mixerShown)
        mixer.tick();

    if (engine.studio().isCountingIn() && ticks % 4 == 0)   // (the count-in's light blinks)
        recordBand->repaint();

    if (engine.notice.isNotEmpty() && Time::getMillisecondCounterHiRes() >= engine.noticeUntil)   // a notice has run its course
    {
        engine.notice.clear();
        statusText = engine.isScanning() ? engine.scanStatus : String();
        updateHelpLine();
    }

    if (++ticks % 90 == 0)   // autosave a few seconds after any change
        engine.saveIfDirty();
}

void MainComponent::tabChanged()
{
    const auto bar = ! studioShown;

    for (auto* c : std::initializer_list<Component*> { &setlist, &transportButton, &clickButton, &addButton, recordBand.get() })
        c->setVisible (bar);

    stageTab.setToggleState (! mixerShown && ! studioShown, dontSendNotification);
    mixerTab.setToggleState (mixerShown, dontSendNotification);
    studioTab.setToggleState (studioShown, dontSendNotification);
    resized();
    studioChanged();
    updateHelpLine();
    repaint();
}

void MainComponent::showMixer (bool show, int mixOwnerId)
{
    mixerShown = show;
    studioShown = false;

    if (studioView != nullptr)
        studioView->setVisible (false);

    mixer.setVisible (show);
    room.setVisible (! show);
    strip.setVisible (! show);

    if (show)
        mixer.selectMix (mixOwnerId);

    if (recordBand != nullptr)
        tabChanged();

    if (isShowing())
        grabKeyboardFocus();
}

void MainComponent::showStudio()
{
    mixerShown = false;
    studioShown = true;

    for (auto* c : std::initializer_list<Component*> { &mixer, &room, &strip })
        c->setVisible (false);

    auto& view = studioTab_();
    tabChanged();
    view.setVisible (true);
    view.toFront (true);
}

//==============================================================================
// THE MENU BAR
StringArray MainComponent::getMenuBarNames()
{
    return { "File", "Edit", "View", "Track", "Transport", "Window", "Help" };
}

void MainComponent::getAllCommands (Array<CommandID>& all)
{
    for (auto& row : commandRows())
        all.add (row.id);
}

void MainComponent::getCommandInfo (CommandID id, ApplicationCommandInfo& info)
{
    auto* row = commandRow (id);

    if (row == nullptr)
        return;

    auto& song = engine.studio();
    const auto recording = song.isRecording();
    String name (row->name);
    auto active = ! row->studioOnly || studioShown;   // a Studio command keeps its name on the other tabs, and is unavailable there
    auto ticked = false;

    switch (id)
    {
        case cmdUndo:           active = active && song.canUndo(); if (song.canUndo()) name = "Undo " + song.project().undo.getUndoDescription(); break;
        case cmdRedo:           active = active && song.canRedo(); break;
        case cmdNewSong:
        case cmdRenameSong:     active = ! recording; break;
        case cmdCloseSong:      active = ! recording && song.songTabs().size() > 1; break;
        case cmdShowSongFiles:  active = song.project().folder() != File(); break;
        case cmdStage:          ticked = ! mixerShown && ! studioShown; break;
        case cmdMixer:          ticked = mixerShown; break;
        case cmdStudio:         ticked = studioShown; break;
        case cmdHelpLine:       ticked = helpShown; break;
        case cmdSongMixer:      ticked = studioShown && studioView != nullptr && studioView->mixer.isVisible(); break;
        case cmdClick:          ticked = engine.transport.clickOn.load(); break;
        case cmdRecord:         name = recording ? "Stop recording" : "Record take"; break;
        case cmdMaster:         active = active && ! song.project().masterTrack().isValid(); break;
        case cmdAudioTrack:
        case cmdMidiTrack:
        case cmdBus:
        case cmdFolder:         active = active && ! recording; break;
        case cmdPrevScene:      active = engine.currentScene > 0; break;
        case cmdNextScene:      active = ! engine.scenes.isEmpty() && engine.currentScene < engine.scenes.size() - 1; break;
        case cmdUpdateScene:    active = isPositiveAndBelow (engine.currentScene, engine.scenes.size()); break;
        case cmdDrumNotes:
        {
            active = false;

            for (auto* m : engine.members)
                active = active || (m->processor() != nullptr && isSuperior (*m));

            break;
        }
        default: break;
    }

    info.setInfo (name, row->about, row->menu, 0);
    info.setActive (active);
    info.setTicked (ticked);

    if (row->key.isValid())
        info.addDefaultKeypress (row->key.getKeyCode(), row->key.getModifiers());
}

PopupMenu MainComponent::getMenuForIndex (int, const String& name)
{
    PopupMenu menu;
    const auto add = [this, &menu] (std::initializer_list<CommandID> ids)
    {
        for (const auto id : ids)
        {
            if (id == 0)   menu.addSeparator();
            else           menu.addCommandItem (&commands, id);
        }
    };

    auto& song = engine.studio();

    if (name == "File")
    {
        add ({ cmdNewSong });

        // every song: the ones with a tab first (the open one ticked), then the ones put away
        PopupMenu songs;
        auto names = song.songTabs();
        const auto tabs = names.size();

        for (const auto& other : studio::Project::namesIn (song.projectsFolder()))
            if (! names.contains (other))
                names.add (other);

        for (int i = 0; i < names.size(); ++i)
        {
            if (i == tabs && tabs > 0)
                songs.addSeparator();

            songs.addItem (firstOpenSong + i, names[i].isNotEmpty() ? names[i] : String ("Untitled"), ! song.isRecording(), names[i] == song.currentSong());
        }

        menu.addSubMenu ("Open song", songs);
        add ({ cmdCloseSong, cmdRenameSong, 0, cmdExport, cmdShowSongFiles, 0, cmdAddPlayer });

        if (const auto saved = engine.savedMembers(); ! saved.isEmpty())
        {
            PopupMenu players;

            for (int i = 0; i < saved.size(); ++i)
                players.addItem (firstSavedPlayer + i, saved.getReference (i).name
                                                          + (saved.getReference (i).summary.isNotEmpty() ? "  (" + saved.getReference (i).summary + ")" : String()));

            menu.addSubMenu ("Saved players", players);
        }
    }
    else if (name == "Edit")
    {
        add ({ cmdUndo, cmdRedo, 0, cmdDuplicate, cmdDelete, cmdSelectAll, 0, cmdSplit, cmdMuteClip, 0, cmdSplitTool, cmdSnap });
    }
    else if (name == "View")
    {
        add ({ cmdStage, cmdMixer, cmdStudio, 0, cmdSongMixer, cmdHelpLine, 0, cmdZoomIn, cmdZoomOut, cmdZoomSel, cmdZoomFit, cmdTaller, cmdShorter, 0, cmdFollow });
    }
    else if (name == "Track")
    {
        add ({ cmdAudioTrack, cmdMidiTrack, cmdBus, cmdFolder, cmdMaster });
    }
    else if (name == "Transport")
    {
        add ({ cmdPlay, cmdRecord, 0, cmdToStart, cmdPrevMarker, cmdNextMarker, 0, cmdLoop, cmdPunch, cmdClick });

        PopupMenu countIn;

        for (int bars = 0; bars <= 4; ++bars)
            countIn.addItem (firstCountIn + bars, bars == 0 ? String ("None") : String (bars) + (bars == 1 ? " bar" : " bars"), true, bars == song.countInBars());

        menu.addSubMenu ("Count-in", countIn);
        add ({ cmdTap, 0, cmdPrevScene, cmdNextScene, cmdUpdateScene, cmdSaveScene });
    }
    else if (name == "Window")
    {
        add ({ cmdMinimise, cmdZoomWindow, 0, cmdPhones, cmdMidiMonitor, cmdHatPedal, cmdDrumNotes });
    }
    else if (name == "Help")
    {
        add ({ cmdHelpLine });
    }

    return menu;
}

void MainComponent::menuItemSelected (int itemId, int)
{
    // (the items that are not commands: the lists inside the submenus)
    auto& song = engine.studio();

    if (itemId >= firstSavedPlayer)
    {
        const auto saved = engine.savedMembers();

        if (isPositiveAndBelow (itemId - firstSavedPlayer, saved.size()))
            if (auto* m = engine.addSavedMember (saved.getReference (itemId - firstSavedPlayer).uid))
                room.select (m->id);
    }
    else if (itemId >= firstCountIn)
    {
        song.setCountInBars (itemId - firstCountIn);

        if (studioView != nullptr)
            studioView->bar.refresh();

        menuState.clear();
    }
    else if (itemId >= firstOpenSong)
    {
        auto names = song.songTabs();

        for (const auto& other : studio::Project::namesIn (song.projectsFolder()))
            if (! names.contains (other))
                names.add (other);

        if (isPositiveAndBelow (itemId - firstOpenSong, names.size()))
            song.switchSong (names[itemId - firstOpenSong]);
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    const auto id = info.commandID;
    auto* row = commandRow (id);

    if (row == nullptr)
        return false;

    if (row->studioOnly && ! studioShown)
        return true;

    if (row->sentAsKey)   // what the Studio does from the keyboard, it does the same from the menu
    {
        studioTab_().keyPressed (row->key);
        return true;
    }

    auto& song = engine.studio();

    switch (id)
    {
        case cmdNewSong:        startNewSongInTopBar(); break;
        case cmdRenameSong:     showStudio(); studioTab_().songs.startRename(); break;
        case cmdCloseSong:      song.closeSongTab (song.currentSong()); break;
        case cmdShowSongFiles:  song.project().folder().revealToUser(); break;
        case cmdAddPlayer:      if (studioShown) showMixer (false); showAddMenu(); break;

        case cmdStage:          showMixer (false); break;
        case cmdMixer:          showMixer (true); break;
        case cmdStudio:         showStudio(); break;
        case cmdHelpLine:       setHelpShown (! helpShown); break;
        case cmdTaller:         studioTab_().arrange.setHeightScale (studioTab_().arrange.heightScale * 1.25); break;
        case cmdShorter:        studioTab_().arrange.setHeightScale (studioTab_().arrange.heightScale / 1.25); break;

        case cmdAudioTrack:     studioTab_().addTrack ("audio"); break;
        case cmdMidiTrack:      studioTab_().addTrack ("midi"); break;
        case cmdBus:            studioTab_().addTrack ("bus"); break;
        case cmdFolder:         studioTab_().addTrack ("folder"); break;
        case cmdMaster:         studioTab_().addTrack ("master"); break;

        case cmdPlay:           togglePlay(); break;
        case cmdRecord:         recordTake(); break;
        case cmdPunch:          studioTab_().bar.togglePunch(); break;
        case cmdClick:          engine.setClick (! engine.transport.clickOn.load()); if (studioView != nullptr) studioView->bar.refresh(); break;
        case cmdTap:            engine.tapTempo(); break;
        case cmdPrevScene:      engine.stepScene (-1); break;
        case cmdNextScene:      engine.stepScene (1); break;
        case cmdUpdateScene:    if (isPositiveAndBelow (engine.currentScene, engine.scenes.size())) engine.updateScene (engine.currentScene); break;
        case cmdSaveScene:      if (studioShown) showMixer (false); setlist.saveNew(); break;

        case cmdSettings:       showSettingsMenu(); break;
        case cmdAudioSettings:  showAudioSettings(); break;
        case cmdPhones:         showPhones(); break;
        case cmdMidiMonitor:    showMidi(); break;
        case cmdHatPedal:       showHatPedal(); break;
        case cmdDrumNotes:
        {
            for (auto* m : engine.members)
                if (m->processor() != nullptr && isSuperior (*m))
                    return showDrumNotes (m->id), true;

            break;
        }
        case cmdMinimise:       if (auto* peer = getPeer()) peer->setMinimised (true); break;
        case cmdZoomWindow:     if (auto* window = dynamic_cast<ResizableWindow*> (getTopLevelComponent())) window->setFullScreen (! window->isFullScreen()); break;
        default:                return false;
    }

    menuState.clear();   // (whatever it changed, the menus are brought up to date at the next look)
    return true;
}

//==============================================================================
void MainComponent::showTransport()
{
    CallOutBox::launchAsynchronously (std::make_unique<TransportControls> (engine),
                                      getLocalArea (&transportButton, transportButton.getLocalBounds()), this);
}

void MainComponent::showPhones()
{
    CallOutBox::launchAsynchronously (std::make_unique<RemotePanel> (remote), getLocalArea (&settingsButton, settingsButton.getLocalBounds()), this);
}

void MainComponent::showMidi (Component* from)
{
    auto* target = from != nullptr ? from : static_cast<Component*> (&settingsButton);
    CallOutBox::launchAsynchronously (std::make_unique<MidiMonitor> (engine), getLocalArea (target, target->getLocalBounds()), this);
}

void MainComponent::showHatPedal()
{
    // A window of its own, kept open beside the band while you play (as Drum Notes is).
    if (hatWindow != nullptr)
        delete hatWindow.getComponent();

    DialogWindow::LaunchOptions options;
    options.content.setOwned (new HatPedalPanel (engine));
    options.dialogTitle = "Hi-hat pedal";
    options.dialogBackgroundColour = ui::bg2;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.componentToCentreAround = this;
    hatWindow = options.launchAsync();

    if (hatWindow != nullptr)
        hatWindow->setResizeLimits (640, 380, 1800, 1200);
}

Component* MainComponent::hatPedal() const
{
    return hatWindow != nullptr ? hatWindow->getContentComponent() : nullptr;
}

void MainComponent::showDrumNotes (int memberId)
{
    // One window, kept open beside the band while you play: hitting the kit doesn't close it as a pop-up would.
    if (drumWindow != nullptr)
        delete drumWindow.getComponent();

    DialogWindow::LaunchOptions options;
    options.content.setOwned (new DrumNotesPanel (engine, memberId));
    options.dialogTitle = "Drum notes";
    options.dialogBackgroundColour = ui::bg2;
    options.escapeKeyTriggersCloseButton = false;   // Esc stops listening instead
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.componentToCentreAround = this;
    drumWindow = options.launchAsync();

    if (drumWindow != nullptr)
        drumWindow->setResizeLimits (720, 420, 1600, 1200);
}

Component* MainComponent::drumNotes() const
{
    return drumWindow != nullptr ? drumWindow->getContentComponent() : nullptr;
}

void MainComponent::pinPanel (const String& name)
{
    // For developer screenshots only: the same panel in the same place, but not modal, so it stays open
    // while another app is in front.
    pinnedBox.reset();
    auto* button = name == "transport" ? &transportButton : &settingsButton;

    if (name == "transport")     pinnedPanel = std::make_unique<TransportControls> (engine);
    else if (name == "phones")   pinnedPanel = std::make_unique<RemotePanel> (remote);
    else                         pinnedPanel = std::make_unique<MidiMonitor> (engine);

    pinnedBox = std::make_unique<CallOutBox> (*pinnedPanel, getLocalArea (button, button->getLocalBounds()), this);
}

void MainComponent::updateTransportButton()
{
    // the band's tempo and click, in the toolbar
    transportButton.setButtonText (String (roundToInt (engine.transport.bpm.load())));
    clickButton.setToggleState (engine.transport.clickOn.load(), dontSendNotification);
}

void MainComponent::showAddMenu()
{
    PopupMenu menu;
    menu.addSectionHeader ("Add to the band");

    // Someone who has been in the room before comes back as they were; anyone else is made new, by what they play.
    const auto saved = engine.savedMembers();
    enum { firstSaved = 1000, firstForget = 2000 };

    if (! saved.isEmpty())
    {
        menu.addSectionHeader ("Saved players");

        for (int i = 0; i < saved.size(); ++i)
            menu.addItem (firstSaved + i, saved.getReference (i).name
                                              + (saved.getReference (i).summary.isNotEmpty() ? "  (" + saved.getReference (i).summary + ")" : String()));

        menu.addSeparator();
        menu.addSectionHeader ("New player");
    }

    // A guitarist is asked which kind, since that is a real difference; which guitar is pictured in the room
    // is not asked, only chosen so that two don't look alike.
    for (auto type : allInstrumentTypes())
        if (type == InstrumentType::guitar)
        {
            menu.addItem ((int) type + 1, "Guitar (electric)");
            menu.addItem (acousticChoice, "Guitar (acoustic)");
        }
        else
        {
            menu.addItem ((int) type + 1, instrumentLabel (type));
        }

    if (! saved.isEmpty())
    {
        PopupMenu forget;

        for (int i = 0; i < saved.size(); ++i)
            forget.addItem (firstForget + i, saved.getReference (i).name);

        menu.addSeparator();
        menu.addSubMenu ("Forget a saved player", forget);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (addButton), [this, saved] (int result)
    {
        if (result >= firstForget)
        {
            if (isPositiveAndBelow (result - firstForget, saved.size()))
                engine.forgetSavedMember (saved.getReference (result - firstForget).uid);
        }
        else if (result >= firstSaved)
        {
            if (isPositiveAndBelow (result - firstSaved, saved.size()))
                if (auto* m = engine.addSavedMember (saved.getReference (result - firstSaved).uid))
                    room.select (m->id);
        }
        else if (result == acousticChoice)   room.select (engine.addMember (InstrumentType::guitar, true).id);
        else if (result > 0)                 room.select (engine.addMember ((InstrumentType) (result - 1)).id);
    });
}

void MainComponent::showPluginMenu (int memberId, Component* target, bool includeMemberActions)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    auto madeFor = 0;
    const auto choices = engine.pluginChoices (m->type, &madeFor);
    PopupMenu menu;
    menu.addSectionHeader ("Plugin for " + m->name);

    for (int i = 0; i < choices.size(); ++i)
    {
        if (i == madeFor)   // with the advanced option on: the plugins not made for this instrument
            menu.addSectionHeader ("Other plugins");

        menu.addItem (firstPlugin + i, choices[i].name, true,
                      m->plugin && m->plugin->createIdentifierString() == choices[i].createIdentifierString());
    }

    if (choices.isEmpty())
        menu.addItem (-1, engine.isScanning() ? "Scanning for plugins..." : "No plugins for " + instrumentLabel (m->type).toLowerCase() + " yet", false);

    menu.addItem (noPlugin, "No plugin", m->plugin.has_value());
    menu.addSeparator();
    menu.addItem (rescan, "Rescan plugins", ! engine.isScanning());

    if (includeMemberActions)
    {
        menu.addSeparator();
        menu.addItem (openPlugin, "Open plugin window", m->processor() != nullptr);

        if (m->processor() != nullptr && isSuperior (*m))
            menu.addItem (drumNotesItem, "Drum notes and Learn...");

        if (m->type != InstrumentType::vocals)
            menu.addItem (toggleMic, engine.micOf (memberId) != nullptr ? "Remove microphone" : "Add microphone");

        if (m->ownerId == 0)
            menu.addItem (saveMember, (engine.isSaved (*m) ? "Save " + m->name + " again (replaces the saved copy)" : "Save " + m->name));

        menu.addItem (removeMember, "Remove " + m->name);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [this, memberId, choices] (int result)
    {
        auto* member = engine.find (memberId);

        if (member == nullptr || result <= 0)
            return;

        if (result == noPlugin)            engine.clearPlugin (*member);
        else if (result == rescan)         engine.startScan();
        else if (result == openPlugin)     engine.openEditor (*member);
        else if (result == drumNotesItem)  showDrumNotes (memberId);
        else if (result == removeMember)   engine.removeMember (memberId);
        else if (result == saveMember)     engine.saveMember (memberId);
        else if (result == toggleMic)
        {
            if (auto* mic = engine.micOf (memberId))
                engine.removeMember (mic->id);
            else
                engine.attach (*member, InstrumentType::vocals);
        }
        else if (isPositiveAndBelow (result - firstPlugin, choices.size()))
            engine.assignPlugin (*member, choices[result - firstPlugin]);
    });
}

void MainComponent::showSettingsMenu()
{
    // The things that are set up once, or only looked at when something is wrong, kept out of the way of playing.
    enum { audio = 1, phones, stems, recordings, rescan, midi, anyPlugin, secondBase = 100 };

    PopupMenu menu;
    menu.addItem (audio, "Audio settings...");

    // A second audio device to listen to beside the interface: a drum module that sends its own sound over USB.
    PopupMenu secondMenu;
    const auto secondChoices = engine.secondInputChoices();
    secondMenu.addItem (secondBase, "None", true, engine.secondInputWanted.isEmpty());

    if (engine.secondInputWanted.isNotEmpty() && ! secondChoices.contains (engine.secondInputWanted))
        secondMenu.addItem (-1, engine.secondInputWanted + " (not connected)", false, true);

    for (int i = 0; i < secondChoices.size(); ++i)
        secondMenu.addItem (secondBase + 1 + i, secondChoices[i], true, secondChoices[i] == engine.secondInputWanted);

    menu.addSubMenu ("Second audio input", secondMenu);
    menu.addItem (phones, "Room and phones...");
    menu.addSeparator();
    menu.addSectionHeader ("Recording");
    menu.addItem (stems, "Also record a separate file for each player", ! engine.isRecording(), engine.recordStems);
    menu.addItem (recordings, "Show recordings in Finder");
    menu.addSeparator();
    menu.addSectionHeader ("Advanced");
    menu.addItem (anyPlugin, "Allow any plugin on guitars, basses and vocals", true, engine.anyPlugin);
    menu.addSeparator();
    menu.addSectionHeader ("Troubleshooting");
    menu.addItem (rescan, "Rescan plugins", ! engine.isScanning());
    menu.addItem (midi, "MIDI monitor...");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (settingsButton), [this, secondChoices] (int result)
    {
        if (result == secondBase)      engine.setSecondInput ({});
        else if (result > secondBase)  engine.setSecondInput (secondChoices[result - secondBase - 1]);
        else if (result == audio)      showAudioSettings();
        else if (result == phones)     showPhones();
        else if (result == midi)       showMidi();
        else if (result == rescan)     engine.startScan();
        else if (result == anyPlugin)  engine.setAnyPlugin (! engine.anyPlugin);
        else if (result == stems)
        {
            engine.recordStems = ! engine.recordStems;
            engine.touch();
        }
        else if (result == recordings)
        {
            engine.recordingsFolder().createDirectory();
            engine.recordingsFolder().revealToUser();
        }
    });
}

void MainComponent::showAudioSettings()
{
    // (while this window is open, the device picked in it is the band's: the engine stops looking for the old one)
    struct Chooser final : AudioDeviceSelectorComponent
    {
        explicit Chooser (Engine& e) : AudioDeviceSelectorComponent (e.deviceManager, 0, 256, 0, 256, true, false, false, false), engine (e) { engine.choosingDevice = true; }
        ~Chooser() override   { engine.doneChoosingDevice(); }
        Engine& engine;
    };

    auto* selector = new Chooser (engine);
    selector->setSize (520, 480);

    DialogWindow::LaunchOptions options;
    options.content.setOwned (selector);
    options.dialogTitle = "Audio settings";
    options.dialogBackgroundColour = ui::bg2;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}
