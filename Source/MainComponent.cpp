#include "MainComponent.h"
#include "DrumNotesPanel.h"
#include "PluginParameters.h"
#include "Art.h"
#include "Studio/StudioView.h"

namespace
{
enum MenuIds { noPlugin = 1, rescan, openPlugin, removeMember, toggleMic, saveMember, drumNotesItem, firstPlugin = 100 };

const Colour meterAmber { 0xffe8c33d };

/** A column or group heading: small capitals in the dim colour. */
void drawCaption (Graphics& g, const String& text, Rectangle<int> area, Justification justification = Justification::centredLeft)
{
    g.setColour (ui::dimText);
    g.setFont (ui::caption());
    g.drawText (text.toUpperCase(), area, justification);
}

/** How far up a meter a level reaches: nothing at -54 dB, full at `top` dB. */
float meterPosition (float gain, float top = 0.0f)
{
    return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (gain, -60.0f) + 54.0f) / (54.0f + top));
}

/** A level meter: green, with its top stretch amber and its last sliver red (or red all over while `clipping`).
    Plain rectangles only, since a dozen of these repaint thirty times a second.
*/
void drawMeter (Graphics& g, Rectangle<float> bar, float level, bool vertical, bool clipping = false)
{
    g.setColour (ui::well);
    g.fillRect (bar);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.drawRect (bar.expanded (1.0f), 1.0f);

    auto zone = [&] (float from, float to, Colour colour)
    {
        to = jmin (to, level);

        if (to <= from)
            return;

        g.setColour (clipping ? ui::red : colour);
        g.fillRect (vertical ? bar.withTop (bar.getBottom() - bar.getHeight() * to).withBottom (bar.getBottom() - bar.getHeight() * from)
                             : bar.withLeft (bar.getX() + bar.getWidth() * from).withRight (bar.getX() + bar.getWidth() * to));
    };

    zone (0.0f, 0.85f, ui::green);
    zone (0.85f, 0.97f, meterAmber);
    zone (0.97f, 1.0f, ui::red);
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

    // Each member's gear stands together on a patch of floor: a faint shadow normally, and ringed in amber
    // when they are selected. The ring has a dark edge under it, because amber alone is lost on the wooden floor.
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
            g.setColour (ui::accent);
            g.drawRoundedRectangle (mat.area, 10.0f, 2.0f);
        }
    }

    if (engine.members.isEmpty())
    {
        // On a dark card of its own: light text straight on the bright room would be hard to read.
        const auto card = Rectangle<float> (520.0f, 78.0f).withCentre ({ (float) getWidth() * 0.5f, (float) getHeight() * 0.66f });
        g.setColour (ui::background.withAlpha (0.88f));
        g.fillRoundedRectangle (card, 10.0f);

        auto lines = card.toNearestInt().reduced (16, 14);
        g.setColour (ui::text);
        g.setFont (ui::title());
        g.drawText ("The stage is empty", lines.removeFromTop (24), Justification::centred);
        g.setColour (ui::dimText.brighter (0.3f));
        g.setFont (ui::body());
        g.drawText ("Use Add Member to bring in a drummer, guitarist or anyone else in the band.", lines, Justification::centred);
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
    auto subtitleColour = Colour (0xffa9adb7);   // a little lighter than the usual dim text, to hold up over the bright room

    if (m->loading)                         subtitle = "Loading " + m->plugin->name + "...";
    else if (m->loadError.isNotEmpty())   { subtitle = "Couldn't load " + m->plugin->name; subtitleColour = Colour (0xffff8a7d); }
    else if (m->plugin)                     subtitle = m->plugin->name + (m->muted ? String::fromUTF8 ("  \xc2\xb7  muted") : String());
    else                                  { subtitle = "Double-click to choose a plugin"; subtitleColour = ui::accent; }

    const auto nameFont = ui::heading();
    const auto subFont = ui::small();
    const auto area = c.plateArea + c.getPosition().toFloat();
    const auto textWidth = jmax (GlyphArrangement::getStringWidth (nameFont, owner->name), GlyphArrangement::getStringWidth (subFont, subtitle));
    const auto plate = area.withSizeKeepingCentre (jmin (area.getWidth(), std::ceil (textWidth) + 28.0f), 38.0f);

    g.setColour (ui::background.withAlpha (selected ? 0.94f : 0.82f));
    g.fillRoundedRectangle (plate, 8.0f);

    if (selected)
    {
        g.setColour (ui::accent);
        g.drawRoundedRectangle (plate.reduced (0.75f), 7.5f, 1.5f);
    }

    auto textArea = plate.reduced (10.0f, 0.0f).withTrimmedTop (4.0f);
    g.setColour (selected ? ui::accent.brighter (0.15f) : ui::text);
    g.setFont (nameFont);
    g.drawText (owner->name, textArea.removeFromTop (15.0f), Justification::centred, true);
    g.setColour (subtitleColour);
    g.setFont (subFont);
    g.drawText (subtitle, textArea.removeFromTop (13.0f), Justification::centred, true);

    // Output level along the bottom of the plate
    const auto level = meterPosition (m->level);
    c.lastPaintedLevel = m->level;
    const auto meter = Rectangle<float> (plate.getX() + 12.0f, plate.getBottom() - 5.0f, plate.getWidth() - 24.0f, 2.0f);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.fillRect (meter);

    if (level > 0.0f)
    {
        g.setColour (level > 0.94f ? ui::red : ui::green);
        g.fillRect (meter.withWidth (meter.getWidth() * level));
    }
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
    volume.setTextBoxStyle (Slider::TextBoxRight, false, 60, 24);
    volume.setTooltip ("Volume. Double-click to return to 0 dB; click the number to type one.");
    volume.onValueChange = [this]
    {
        if (auto* m = target())
            engine.setGainDb (*m, (float) volume.getValue());
    };

    ui::setStyle (openButton, "ghost");
    ui::setStyle (muteButton, "mute");
    muteButton.setTooltip ("Silence this in every mix");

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

    name.setFont (isMain ? ui::font (13.0f, ui::Weight::bold) : ui::strong());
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
        name.setColour (Label::textColourId, ui::text.withAlpha (0.8f));
    }

    ui::setStyle (activeButton, "live");
    activeButton.setTooltip ("Live is the instrument being played now. Click to switch this one on or off.");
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
    addButton.setTooltip ("Give this member a microphone or another instrument");
    addButton.onClick = [this] { showAddMenu(); };

    // Removing is rarely wanted, so both kinds are quiet outlines; removing the whole member is the red one.
    ui::setStyle (addButton, "ghost");
    ui::setStyle (removeButton, isMain ? "danger" : "ghost");
    removeButton.setTooltip (isMain ? "Remove this member and everything they play. Save them first if you want them back later."
                                    : "Remove this from the member");
    removeButton.onClick = [this] { engine.removeMember (memberId); };

    // Saving is asked for, never automatic: it keeps the member as they are now, to add back another time.
    addChildComponent (saveButton);
    saveButton.setVisible (isMain);
    ui::setStyle (saveButton, "ghost");
    saveButton.setTooltip ("Save this member as they are now, with their instruments, plugins and settings. Saved members can be added back from Add Member.");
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
    menu.addItem (1, "MIDI Monitor...");

    if (m->type == InstrumentType::drums)
        menu.addItem (2, "Hi-hat Pedal...");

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
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRect (16, 0, getWidth() - 32, 1);
    }

    for (auto& [text, area] : captions)
        drawCaption (g, text, area);
}

void RigRow::resized()
{
    // Every row uses the same columns, so a member's instruments line up under one another.
    captions.clear();
    auto area = getLocalBounds().reduced (16, 0);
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
    place (removeButton,        {},           fromRight (66, 6));
    place (addButton,           {},           fromRight (58, 6));
    place (saveButton,          {},           fromRight (52, 14));
    place (channel.muteButton,  {},           fromRight (54, 14));

    place (activeButton,        {},           fromLeft (46, 10));
    place (name,                "Member",     fromLeft (112, 10));
    place (instrumentName,      "Instrument", fromLeft (124));

    if (ampColumn)
        place (ampBox,          "Amp",        fromLeft (100, 14));

    place (channel.pluginBox,   "Plugin",     fromLeft (180, 6));
    place (channel.openButton,  {},           fromLeft (86, 14));
    place (channel.inputBox,    "Input",      fromLeft (ampColumn ? 118 : 140, midiColumn ? 6 : 14));

    if (midiColumn)
        place (midiButton,      {},           fromLeft (92, 14));

    place (channel.volume,      "Volume",     area);
}

//==============================================================================
MemberStrip::MemberStrip (Engine& e, RoomComponent& r)  : engine (e), room (r) {}

int MemberStrip::idealHeight() const
{
    return 18 + RigRow::mainHeight + RigRow::extraHeight * jmax (0, rows.size() - 1);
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
    g.fillAll (ui::panel);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, 0, getWidth(), 1);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.fillRect (0, 1, getWidth(), 1);

    if (rows.isEmpty())
    {
        g.setColour (ui::dimText);
        g.setFont (ui::body());
        g.drawText (engine.members.isEmpty() ? "Add a band member to get started."
                                             : "Click a band member to choose their plugin, input and volume. Drag them to rearrange the room.",
                    getLocalBounds(), Justification::centred);
    }
}

void MemberStrip::resized()
{
    auto area = getLocalBounds().withTrimmedTop (8);

    for (auto* row : rows)
        row->setBounds (area.removeFromTop (row->isMain ? RigRow::mainHeight : RigRow::extraHeight));
}

//==============================================================================
TransportControls::TransportControls (Engine& e)  : engine (e)
{
    for (auto* c : std::initializer_list<Component*> { &playButton, &recordButton, &tapButton, &tempo, &signature, &clickButton })
        addAndMakeVisible (c);

    recordButton.setTooltip ("Record the band to WAV files. Right-click for options and to find your recordings.");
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

    playButton.setTooltip ("Start or stop the click and anything following the tempo (space bar)");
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

    clickButton.setTooltip ("Play a click on every beat while playing");
    clickButton.onClick = [this] { engine.setClick (clickButton.getToggleState()); };

    ui::setStyle (playButton, "play");
    ui::setStyle (recordButton, "record");
    ui::setStyle (tapButton, "ghost");
    ui::setStyle (clickButton, "pill");
    tempo.setColour (Slider::textBoxBackgroundColourId, ui::well);
    tempo.setColour (Slider::textBoxOutlineColourId, ui::line);

    setSize (336, 150);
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
    playButton.setColour (TextButton::buttonColourId, playing ? Colour (0xff2f6b46) : ui::control);
    playButton.getProperties().set ("active", playing);       // the look-and-feel draws a stop square instead of a play triangle

    const auto recording = engine.isRecording();
    recordButton.setColour (TextButton::buttonColourId, recording ? ui::red.darker (0.12f) : ui::control);
    recordButton.getProperties().set ("active", recording);

    if (! recording)
        recordButton.setButtonText ("Record");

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
    menu.addItem (1, "Also record a separate file for each member", ! engine.isRecording(), engine.recordStems);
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

    // One light per beat; the first beat of the bar is amber, the rest green.
    shownBeat = engine.transport.beatInBar.load();
    const auto beats = engine.transport.beatsPerBar.load();
    const auto size = jmin (9.0f, (float) lightsArea.getWidth() / (float) beats - 4.0f);

    for (int i = 0; i < beats; ++i)
    {
        const auto dot = Rectangle<float> (size, size).withCentre ({ (float) lightsArea.getX() + ((float) i + 0.5f) * (float) lightsArea.getWidth() / (float) beats,
                                                                     (float) lightsArea.getCentreY() });
        g.setColour (i == shownBeat ? (i == 0 ? ui::accent : ui::green) : ui::line.brighter (0.1f));
        g.fillEllipse (dot);
    }
}

void TransportControls::resized()
{
    auto area = getLocalBounds().reduced (14, 12);
    const auto rowHeight = ui::controlHeight, gap = 10;

    auto top = area.removeFromTop (34);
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

    int idealWidth() const   { return jmax (64, roundToInt (GlyphArrangement::getStringWidth (ui::strong(), text)) + 44); }

    void paint (Graphics& g) override
    {
        // The scene that is live is the one thing in this bar filled with amber, so it can be found at a glance.
        const auto current = bar.engine.currentScene == index;
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (current ? ui::accent.brighter (isMouseOver() ? 0.1f : 0.0f) : ui::control.brighter (isMouseOver() ? 0.12f : 0.0f));
        g.fillRoundedRectangle (area, ui::corner);

        if (! current)
        {
            g.setColour (Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
        }

        g.setFont (ui::font (10.5f, ui::Weight::bold));
        g.setColour (current ? ui::onAccent.withAlpha (0.7f) : ui::dimText);
        g.drawText (String (index + 1), 9, 0, 18, getHeight(), Justification::centredLeft);
        g.setFont (ui::strong());
        g.setColour (current ? ui::onAccent : ui::text);
        g.drawText (text, getLocalBounds().withTrimmedLeft (28).withTrimmedRight (10), Justification::centredLeft, true);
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

    saveButton.setTooltip ("Save the band as it is now as a new scene");
    saveButton.onClick = [this] { startRename (engine.addScene()); };
    previousButton.setTooltip ("Previous scene (left arrow key)");
    previousButton.onClick = [this] { engine.stepScene (-1); };
    nextButton.setTooltip ("Next scene (right arrow key)");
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
    g.fillAll (ui::panel);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    drawCaption (g, "Setlist", { 0, 0, captionWidth, getHeight() - 1 });

    if (chips.isEmpty())
    {
        g.setColour (ui::dimText.withAlpha (0.8f));
        g.setFont (ui::body());
        g.drawText ("No scenes yet. Set the band up for a song, then press Save Scene.",
                    getLocalBounds().withTrimmedLeft (captionWidth).withRight (saveButton.getX() - 12), Justification::centredLeft, true);
    }
}

void SetlistBar::resized()
{
    auto area = getLocalBounds().withTrimmedRight (16).withSizeKeepingCentre (getWidth() - 16, ui::controlHeight).withX (0);
    nextButton.setBounds (area.removeFromRight (30));
    area.removeFromRight (4);
    previousButton.setBounds (area.removeFromRight (30));
    area.removeFromRight (ui::gap);
    saveButton.setBounds (area.removeFromRight (96));
    area.removeFromRight (12);
    area.removeFromLeft (captionWidth);

    for (auto* chip : chips)
    {
        const auto w = chip->idealWidth();
        chip->setVisible (area.getWidth() >= w);
        chip->setBounds (area.removeFromLeft (w));
        area.removeFromLeft (6);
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
    renameEditor->setIndents (8, 0);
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
    fader.setTextBoxStyle (Slider::TextBoxBelow, false, 60, 22);
    fader.setTextValueSuffix (" dB");
    fader.setColour (Slider::textBoxBackgroundColourId, ui::well);
    fader.setColour (Slider::textBoxOutlineColourId, ui::line);
    fader.setTooltip ("Double-click to return to 0 dB; click the number to type one");
    ui::setStyle (mute, "mute");
    mute.setTooltip ("Silence this in every mix");
}

void FaderStrip::setLevel (float db)
{
    if (! fader.isMouseButtonDown())
        fader.setValue (db, dontSendNotification);
}

void FaderStrip::tick()
{
    if (readLevel != nullptr && ! approximatelyEqual (readLevel(), shownLevel))
        repaint (meterArea);
}

void FaderStrip::paint (Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (3.0f, 0.0f);
    g.setColour (ui::card);
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (isMaster ? ui::accent.withAlpha (0.55f) : Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (ui::text.withAlpha (dimmed ? 0.5f : 1.0f));
    g.setFont (ui::heading());
    g.drawText (title, 8, 10, getWidth() - 16, 16, Justification::centred, true);
    g.setColour (ui::dimText.withAlpha (dimmed ? 0.7f : 1.0f));
    g.setFont (ui::small());
    g.drawText (subtitle, 8, 26, getWidth() - 16, 14, Justification::centred, true);

    if (status.isNotEmpty())   // why a strip is greyed: its instrument is muted, or not the one being played
    {
        const auto tag = Rectangle<float> (GlyphArrangement::getStringWidth (ui::caption(), status.toUpperCase()) + 14.0f, 15.0f)
                             .withCentre ({ (float) getWidth() * 0.5f, 50.5f });
        g.setColour ((status == "Muted" ? ui::red : ui::dimText).withAlpha (0.2f));
        g.fillRoundedRectangle (tag, 7.5f);
        g.setColour (status == "Muted" ? Colour (0xffee857d) : ui::dimText.brighter (0.25f));
        g.setFont (ui::caption());
        g.drawText (status.toUpperCase(), tag, Justification::centred);
    }

    // The scale beside the fader. The labels are dropped when the strips are squeezed narrow.
    const auto cx = (float) fader.getBounds().getCentreX();
    const auto labelled = getWidth() >= 88;
    g.setFont (ui::font (8.0f, ui::Weight::medium));

    for (auto db : { 12, 6, 0, -6, -12, -24, -36, -48, -60 })
    {
        const auto y = (float) fader.getY() + fader.getPositionOfValue ((double) db);
        g.setColour (db == 0 ? ui::text.withAlpha (0.75f) : ui::dimText.withAlpha (0.55f));
        g.fillRect (Rectangle<float> (cx - 21.0f, y - 0.5f, db == 0 ? 6.0f : 4.0f, 1.0f));

        if (labelled)
        {
            g.setColour (db == 0 ? ui::text.withAlpha (0.85f) : ui::dimText.withAlpha (0.9f));
            g.drawText (db > 0 ? "+" + String (db) : String (std::abs (db)), Rectangle<float> (cx - 44.0f, y - 6.0f, 20.0f, 12.0f), Justification::centredRight, false);
        }
    }

    // level meter beside the fader: -54 dB at the bottom, 0 dB at the top
    shownLevel = readLevel != nullptr ? readLevel() : 0.0f;
    drawMeter (g, meterArea.toFloat(), meterPosition (shownLevel), true);
}

void FaderStrip::resized()
{
    auto area = getLocalBounds().reduced (8, 0);
    area.removeFromTop (62);
    area.removeFromBottom (10);

    if (mute.isVisible())
    {
        mute.setBounds (area.removeFromBottom (26).withSizeKeepingCentre (60, 26));
        area.removeFromBottom (8);
    }

    // The fader in the middle, its scale on its left and the meter on its right.
    const auto centre = area.getCentreX();
    fader.setBounds (area.withWidth (60).withCentre ({ centre, area.getCentreY() }));
    meterArea = Rectangle<int> (centre + 19, area.getY() + 8, 6, area.getHeight() - 22 - 16);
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

    outputBox.setTooltip ("Which pair of outputs on your audio interface this mix plays from");
    outputBox.onChange = [this]
    {
        const auto code = outputBox.getSelectedId() - 2;   // menu ids are output codes + 2, so "Off" (-1) is id 1

        if (auto* owner = mixOwner())
            engine.setMixOutput (*owner, code);
        else
            engine.setMainOutput (code);
    };

    clickBox.setTooltip ("Whether this musician hears the click");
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
    masterStrip.title = owner != nullptr ? owner->name : "Main";
    masterStrip.subtitle = "Mix level";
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
    g.fillAll (ui::background);
    auto* owner = mixOwner();

    // the list of mixes, on a panel of its own down the left
    g.setColour (ui::panel);
    g.fillRect (0, 0, listWidth, getHeight());
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRect (listWidth - 1, 0, 1, getHeight());
    drawCaption (g, "Mixes", { 16, 14, listWidth - 32, 16 });

    // which mix this is, and what it is for
    const auto left = listWidth + 16;
    auto header = Rectangle<int> (left, 12, getWidth() - left - 14, 44);
    g.setColour (ui::text);
    g.setFont (ui::title());
    g.drawText (owner != nullptr ? owner->name + "'s mix" : "Main mix", header.withHeight (22), Justification::centredLeft);
    g.setColour (ui::dimText);
    g.setFont (ui::body());
    const String purpose = owner != nullptr ? "What " + owner->name + " hears. Changes here affect nobody else's mix."
                                            : "What goes to the main outputs and into recordings.";
    g.drawText (purpose, header.withTrimmedTop (23), Justification::centredLeft);

    // Anything the band should know about this mix is a notice at the right of the heading: tinted, so it is
    // seen, but not a line of red text floating over the faders.
    const auto output = owner != nullptr ? owner->mixOutput : engine.mainOutput;
    const auto sharers = engine.sharersOf (selectedMix);
    String notice;

    if (output < 0)                   notice = "This mix is off. Choose its output on the right to hear it.";
    else if (! sharers.isEmpty())     notice = "Shares its output with " + sharers.joinIntoString (", ") + ": whoever listens there hears both mixes added together.";

    if (notice.isNotEmpty())
    {
        const auto tint = output < 0 ? ui::accent : ui::red;
        const auto room = header.getWidth() - roundToInt (GlyphArrangement::getStringWidth (ui::body(), purpose)) - 24;
        const auto width = jmin (room, roundToInt (GlyphArrangement::getStringWidth (ui::body(), notice)) + 38);

        if (width > 120)
        {
            const auto box = header.removeFromRight (width).withSizeKeepingCentre (width, 28).toFloat();
            g.setColour (tint.withAlpha (0.13f));
            g.fillRoundedRectangle (box, ui::corner);
            g.setColour (tint.withAlpha (0.45f));
            g.drawRoundedRectangle (box.reduced (0.5f), ui::corner, 1.0f);
            g.setColour (tint);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ box.getX() + 14.0f, box.getCentreY() }));
            g.setColour (ui::text);
            g.drawText (notice, box.withTrimmedLeft (26.0f).withTrimmedRight (10.0f), Justification::centredLeft, true);
        }
    }

    if (strips.isEmpty())
    {
        g.setColour (ui::dimText);
        g.setFont (ui::body());
        g.drawText ("Add band members on the Stage tab and they will appear here.", getLocalBounds().withTrimmedLeft (listWidth), Justification::centred);
    }

    drawCaption (g, "Output", outputBox.getBounds().translated (1, -19).withHeight (16));
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    auto list = area.removeFromLeft (listWidth).reduced (10, 0);
    list.removeFromTop (38);

    for (auto* b : mixButtons)
    {
        b->setBounds (list.removeFromTop (30));
        list.removeFromTop (2);
    }

    area.removeFromTop (68);
    area = area.reduced (13, 0);
    area.removeFromBottom (14);

    // the mix's own strip sits at the right, with its output choice and click underneath
    auto right = area.removeFromRight (122);
    area.removeFromRight (14);

    if (mixOwner() != nullptr)   // only a member's mix can carry the click; the main mix has no such switch
    {
        clickBox.setBounds (right.removeFromBottom (22).reduced (4, 0));
        right.removeFromBottom (ui::gap);
    }

    outputBox.setBounds (right.removeFromBottom (ui::controlHeight).reduced (3, 0));
    right.removeFromBottom (32);   // the "Output" caption
    masterStrip.setBounds (right);

    const auto width = strips.isEmpty() ? 96 : jlimit (72, 112, area.getWidth() / strips.size());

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
    const Colour alone { 0xff4f9df0 }, withHit { 0xffe8873d }, hit { 0xff5fbf77 };
}

HatPedalPanel::HatPedalPanel (Engine& e)  : engine (e)
{
    for (auto* c : std::initializer_list<Component*> { &verdict, &hint, &pauseButton, &clearButton, &copyButton })
        addAndMakeVisible (c);

    verdict.setFont (ui::font (13.0f, ui::Weight::medium));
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
    g.fillAll (ui::panel);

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
        g.setColour (ui::well);
        g.fillRoundedRectangle (track, 5.0f);
        g.setColour (ui::line);
        g.drawRoundedRectangle (track, 5.0f, 1.0f);
        g.setFont (ui::caption());
        g.setColour (ui::dimText);
        g.drawText ("OPEN", Rectangle<float> (track.getRight() + 8.0f, trackTop - 4.0f, 44.0f, 12.0f), Justification::centredLeft);
        g.drawText ("CLOSED", Rectangle<float> (track.getRight() + 8.0f, trackBottom - 8.0f, 44.0f, 12.0f), Justification::centredLeft);

        if (last >= 0)
        {
            const auto y = yOf (last);
            g.setColour (ui::accent.withAlpha (0.25f));
            g.fillRoundedRectangle (track.withTop (y), 5.0f);
            g.setColour (ui::text);
            g.fillRoundedRectangle (track.getX() - 3.0f, y - 2.0f, track.getWidth() + 6.0f, 4.0f, 2.0f);
            g.setFont (ui::font (15.0f, ui::Weight::bold));
            g.drawText (String (last), Rectangle<float> (track.getRight() + 8.0f, jlimit (trackTop + 12.0f, trackBottom - 28.0f, y - 9.0f), 40.0f, 18.0f), Justification::centredLeft);
        }
    }

    // the picture: the last twenty seconds, newest at the right
    const auto plot = plotArea.toFloat();
    g.setColour (ui::well);
    g.fillRoundedRectangle (plot, 6.0f);
    g.setColour (ui::line);
    g.drawRoundedRectangle (plot, 6.0f, 1.0f);

    const auto left = plot.getX() + 30.0f, right = plot.getRight() - 8.0f;
    const auto xOf = [=, this] (double at) { return right - (float) ((shownUntil - at) / span) * (right - left); };

    g.setFont (ui::small());

    for (const auto value : { 0, 32, 64, 96, 127 })
    {
        g.setColour (Colours::white.withAlpha (0.06f));
        g.fillRect (left, yOf (value), right - left, 1.0f);
        g.setColour (ui::dimText);
        g.drawText (String (value), Rectangle<float> (plot.getX(), yOf (value) - 7.0f, 26.0f, 14.0f), Justification::centredRight);
    }

    for (int seconds = 5; seconds < (int) span; seconds += 5)
    {
        const auto x = xOf (shownUntil - seconds);
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRect (x, trackTop, 1.0f, plot.getBottom() - trackTop - 4.0f);
        g.setColour (ui::dimText.withAlpha (0.7f));
        g.drawText (String (seconds) + " s ago", Rectangle<float> (x + 4.0f, plot.getY() + 2.0f, 60.0f, 12.0f), Justification::centredLeft);
    }

    const auto laneTop = plot.getBottom() - (float) hitLane;
    g.setColour (Colours::white.withAlpha (0.06f));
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
        g.setColour (Colours::white.withAlpha (0.16f));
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
                g.setFont (ui::font (9.5f));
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

    g.setColour (ui::dimText.brighter (0.2f));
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
        g.setColour (Colours::white);
        g.fillRoundedRectangle (box.toFloat(), 8.0f);
        g.setImageResamplingQuality (Graphics::lowResamplingQuality);
        g.drawImage (code, box.reduced (10).toFloat());
    }

    // the address, for anyone who would rather type it
    const auto pill = lower.removeFromTop (30).toFloat().reduced (14.0f, 1.0f);
    g.setColour (ui::well);
    g.fillRoundedRectangle (pill, ui::corner);
    g.setColour (ui::accent);
    g.setFont (ui::font (12.5f, ui::Weight::medium));
    g.drawText (address, pill, Justification::centred);
}

//==============================================================================
MasterControls::MasterControls (Engine& e)  : engine (e)
{
    addAndMakeVisible (volume);
    volume.setRange (-60.0, 6.0, 0.1);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setTextBoxStyle (Slider::TextBoxRight, false, textBoxWidth, 22);
    volume.setTooltip ("Master volume for the whole band. The bar under it is the output level; "
                       "LIMIT lights when the limiter is holding the output down.");
    volume.onValueChange = [this] { engine.setMasterDb ((float) volume.getValue()); };
}

void MasterControls::resized()
{
    auto area = getLocalBounds();
    area.removeFromLeft (captionWidth);
    lightArea = area.removeFromRight (44).withSizeKeepingCentre (44, 18);
    area.removeFromRight (ui::gap);
    volume.setBounds (area);

    // The output meter runs directly under the slider's track, the same length, so the two read as one control.
    const auto inset = volume.getLookAndFeel().getSliderThumbRadius (volume) - 2;
    meterArea = { volume.getX() + inset, getHeight() / 2 + 10, volume.getWidth() - textBoxWidth - inset * 2, 3 };
}

void MasterControls::refresh()
{
    if (! volume.isMouseButtonDown() && ! approximatelyEqual ((float) volume.getValue(), engine.masterDb))
        volume.setValue (engine.masterDb, dontSendNotification);

    if (! approximatelyEqual (shownLevel, engine.masterLevel) || ! approximatelyEqual (shownLimit, engine.limiterDb))
    {
        repaint (meterArea.expanded (1));
        repaint (lightArea);
    }
}

void MasterControls::paint (Graphics& g)
{
    drawCaption (g, "Master", { 0, 0, captionWidth, getHeight() });

    // Output meter (-54 dB up to the limiter's ceiling), with a light that shows when the limiter steps in.
    shownLevel = engine.masterLevel;
    shownLimit = engine.limiterDb;
    const auto limiting = shownLimit > 0.3f;
    drawMeter (g, meterArea.toFloat(), meterPosition (shownLevel, -1.0f), false, limiting);

    const auto light = lightArea.toFloat().reduced (0.5f);
    g.setColour (limiting ? ui::red : ui::well);
    g.fillRoundedRectangle (light, 4.0f);

    if (! limiting)
    {
        g.setColour (ui::line);
        g.drawRoundedRectangle (light, 4.0f, 1.0f);
    }

    g.setColour (limiting ? Colours::white : ui::dimText.withAlpha (0.75f));
    g.setFont (ui::caption());
    g.drawText ("LIMIT", lightArea, Justification::centred);
}

//==============================================================================
/** RECORD BAND, in the top bar on every tab. One press records every member of the band at once, as one take,
    into the song named beside it; while it records, the same control stops it, and shows how long it has been
    going and which take this is. The name beside it opens the list of songs, and "New song...".
    It is deliberately large: it has to be hit from a drum stool.
*/
class RecordBandControl final : public Component,
                                public SettableTooltipClient
{
public:
    explicit RecordBandControl (Engine& e)  : engine (e)
    {
        setComponentID ("recordBand");
        setWantsKeyboardFocus (false);
        setMouseCursor (MouseCursor::PointingHandCursor);
        refresh();
    }

    static constexpr int width = 244, pressWidth = 134;

    /** Call when the Studio says something changed, and a few times a second while recording (for the clock). */
    void refresh()
    {
        auto& studio = engine.studio();
        const auto recording = studio.isRecording();
        String now;

        if (recording)
        {
            const auto seconds = (int64) ((double) studio.position() / studio.project().sampleRate());
            const auto take = studio.isRecordingBand() ? studio.recordingTakeName() : String ("Armed tracks");
            now = studio.isCountingIn() ? String ("Count-in") : String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2);
            now << "|" << take << "|" << (studio.currentSong().isNotEmpty() ? studio.currentSong() : String ("Untitled"));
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

    void paint (Graphics& g) override
    {
        auto& studio = engine.studio();
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto over = isMouseOver (true);
        const auto first = shown.upToFirstOccurrenceOf ("|", false, false), second = shown.fromFirstOccurrenceOf ("|", false, false);

        if (studio.isRecording())
        {
            // recording: the whole control is the stop button, red, with the clock and what is being recorded
            g.setColour (ui::red.brighter (over ? 0.1f : 0.0f));
            g.fillRoundedRectangle (area, ui::corner + 1.0f);
            g.setColour (Colours::white);
            g.fillRoundedRectangle (14.0f, area.getCentreY() - 6.0f, 12.0f, 12.0f, 2.0f);
            // The time and the take are always shown in full; the song's name has what is left, and is cut short first.
            const auto take = second.upToFirstOccurrenceOf ("|", false, false), song = second.fromFirstOccurrenceOf ("|", false, false);
            const auto big = ui::font (15.0f, ui::Weight::bold), medium = ui::font (11.5f, ui::Weight::bold), small = ui::font (11.5f, ui::Weight::medium);
            auto x = 34;
            g.setFont (big);
            const auto timeWidth = roundToInt (GlyphArrangement::getStringWidth (big, first)) + 10;
            g.drawText (first, x, 0, timeWidth, getHeight(), Justification::centredLeft, false);
            x += timeWidth;
            g.setFont (medium);
            const auto takeWidth = roundToInt (GlyphArrangement::getStringWidth (medium, take)) + 12;
            g.drawText (take, x, 0, takeWidth, getHeight(), Justification::centredLeft, false);
            x += takeWidth;

            if (getWidth() - 8 - x > 30)
            {
                g.setColour (Colours::white.withAlpha (0.85f));
                g.setFont (small);
                g.drawText (song, x, 0, getWidth() - 8 - x, getHeight(), Justification::centredLeft, true);
            }

            return;
        }

        // idle: the press on the left, the song it will record into on the right
        const auto press = area.withWidth ((float) pressWidth);
        const auto song = area.withTrimmedLeft ((float) pressWidth + 4.0f);
        const auto overPress = over && getMouseXYRelative().x < pressWidth;
        g.setColour (overPress ? ui::red.withAlpha (0.22f) : ui::control);
        g.fillRoundedRectangle (press, ui::corner + 1.0f);
        g.setColour (ui::red.withAlpha (overPress ? 1.0f : 0.75f));
        g.drawRoundedRectangle (press, ui::corner + 1.0f, 1.5f);
        g.setColour (ui::red.brighter (0.15f));
        g.fillEllipse (press.getX() + 13.0f, press.getCentreY() - 6.5f, 13.0f, 13.0f);
        g.setColour (ui::text);
        g.setFont (ui::font (13.0f, ui::Weight::bold));
        g.drawText ("Record Band", press.withTrimmedLeft (33.0f), Justification::centredLeft, false);

        if (box == nullptr)
        {
            g.setColour (over && ! overPress ? Colours::white.withAlpha (0.07f) : Colours::transparentBlack);
            g.fillRoundedRectangle (song, ui::corner);
            g.setColour (ui::dimText);
            g.setFont (ui::caption());
            g.drawText ("INTO", song.withTrimmedLeft (8.0f).withHeight (15.0f).translated (0.0f, 3.0f), Justification::centredLeft, false);
            g.setColour (ui::text.withAlpha (0.92f));
            g.setFont (ui::strong());
            g.drawText (second.isNotEmpty() ? second : String ("Untitled"), song.withTrimmedLeft (8.0f).withTrimmedRight (18.0f).withTrimmedTop (14.0f), Justification::centredLeft, true);
            g.setColour (ui::dimText.brighter (0.3f));
            studio::icons::draw (g, studio::icons::chevron(), song.withLeft (song.getRight() - 18.0f), 11.0f);
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        setTooltip (engine.studio().isRecording() ? "Stop recording"
                    : e.x < pressWidth ? "Record every member of the band at once, as one take, from the start of the song"
                                       : "Which song Record Band records into: choose one, or start a new song");
        repaint();
    }

    void mouseExit (const MouseEvent&) override   { repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        auto& studio = engine.studio();

        // One press does one thing. The second click of a double-click, and anything within a second of the
        // recording having started or stopped, is not a new press.
        if (e.getNumberOfClicks() > 1 || Time::getMillisecondCounter() - changedAt < 1000)
            return;

        changedAt = Time::getMillisecondCounter();

        if (studio.isRecording())
        {
            studio.stop();
        }
        else if (e.x < pressWidth)
        {
            studio.clearMessage();   // (a fresh try: if it can't start, the reason shows in the strip under the bar)
            studio.recordBand();
        }
        else
        {
            showSongs();
        }

        refresh();
    }

    /** Opens the field for a new song's name, where the song's name is shown. */
    void startNewSong()
    {
        box = std::make_unique<TextEditor>();
        addAndMakeVisible (*box);
        box->setFont (ui::strong());
        box->setText (studio::suggestSongName (engine), false);
        box->setBounds (getLocalBounds().withTrimmedLeft (pressWidth + 4).reduced (0, 4));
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

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe = SafePointer<RecordBandControl> (this), songs] (int result)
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
MainComponent::MainComponent()
{
    addAndMakeVisible (masterControls);
    addAndMakeVisible (setlist);
    addChildComponent (mixer);

    addChildComponent (dismissNotice);
    ui::setStyle (dismissNotice, "ghost");
    dismissNotice.setTooltip ("Hide this message");
    dismissNotice.onClick = [this] { engine.studio().clearMessage(); studioChanged(); };
    engine.studio().addChangeListener (this);
    recordBand = std::make_unique<RecordBandControl> (engine);
    addAndMakeVisible (*recordBand);

    for (auto* tab : { &stageTab, &mixerTab, &studioTab })
        addAndMakeVisible (tab);

    stageTab.onClick = [this] { showMixer (false); };
    mixerTab.onClick = [this] { showMixer (true); };
    studioTab.onClick = [this] { showStudio(); };
    showMixer (false);

    // The top bar reads left to right as: where you are (the two tabs), the one main action (amber),
    // then the quieter set-up buttons, the audio device's read-out, and the master volume.
    ui::setStyle (stageTab, "tab");
    ui::setStyle (mixerTab, "tab");
    ui::setStyle (studioTab, "tab");
    ui::setStyle (addButton, "primary");
    ui::setStyle (settingsButton, "gear");   // drawn as a gear, in the far corner
    ui::setStyle (transportButton, "transport");

    addAndMakeVisible (transportButton);
    transportButton.setTooltip ("Play, record, tempo and click (space bar plays and stops)");
    transportButton.onClick = [this] { showTransport(); };
    setWantsKeyboardFocus (true);
    addAndMakeVisible (room);
    addAndMakeVisible (strip);
    addAndMakeVisible (addButton);
    addAndMakeVisible (settingsButton);

    // Developer aid, only in a test copy: the Studio's test driver (StudioTest.cpp) lives in the Studio tab, so open it.
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {}).isNotEmpty())
        MessageManager::callAsync ([safe = SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->showStudio(); });

    addButton.setTooltip ("Add a drummer, guitarist, bassist, keyboard player or singer");
    addButton.onClick = [this] { showAddMenu(); };
    settingsButton.setTooltip ("Audio interface, phones, recording options, plugin scan and the MIDI monitor");
    settingsButton.onClick = [this] { showSettingsMenu(); };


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
    setSize (1280, 800);
}

MainComponent::~MainComponent()
{
    studioView.reset();   // (it listens to the engine, so it goes first)
    engine.studio().removeChangeListener (this);
    engine.removeChangeListener (this);
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (ui::background);
    g.setColour (ui::card);
    g.fillRect (0, 0, getWidth(), topBarHeight);
    // the logo: a room with its door, seen from above, and the "live" light in it
    {
        const auto box = Rectangle<float> (11.0f, (float) topBarHeight * 0.5f - 14.0f, 28.0f, 28.0f);
        const auto scale = box.getWidth() / 180.0f;   // (the mark is drawn on a 180 square)
        const auto fit = AffineTransform::scale (scale).translated (box.getX(), box.getY());

        Path room;
        room.startNewSubPath (74.0f, 150.0f);
        room.lineTo (48.0f, 150.0f);   room.quadraticTo (30.0f, 150.0f, 30.0f, 132.0f);
        room.lineTo (30.0f, 48.0f);    room.quadraticTo (30.0f, 30.0f, 48.0f, 30.0f);
        room.lineTo (132.0f, 30.0f);   room.quadraticTo (150.0f, 30.0f, 150.0f, 48.0f);
        room.lineTo (150.0f, 132.0f);  room.quadraticTo (150.0f, 150.0f, 132.0f, 150.0f);
        room.lineTo (106.0f, 150.0f);
        g.setColour (ui::text);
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

    g.setColour (ui::text);
    g.setFont (ui::font (12.5f, ui::Weight::bold).withExtraKerningFactor (0.16f));
    g.drawText ("LIVE ROOM", 44, 0, 110, topBarHeight, Justification::centredLeft);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (0, topBarHeight - 1, getWidth(), 1);

    // the tabs share one sunk slot, like a switch
    const auto slot = stageTab.getBounds().getUnion (studioTab.getBounds()).toFloat();
    g.setColour (ui::well);
    g.fillRoundedRectangle (slot, ui::corner + 1.0f);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (slot.reduced (0.5f), ui::corner + 1.0f, 1.0f);

    // The audio device's read-out: its name, with the rate, buffer and latency smaller beneath. Anything else
    // (a notice, or the progress of a plugin scan) is a message, shown brighter, on up to two lines.
    const auto parts = StringArray::fromTokens (statusText, "|", {});

    if (parts.size() > 1)
    {
        StringArray details;

        for (int i = 1; i < parts.size(); ++i)
            details.add (parts[i].trim());

        // if the details don't all fit, the middle ones go first: nothing is shown cut off
        const auto dot = String::fromUTF8 ("  \xc2\xb7  ");

        while (details.size() > 1 && GlyphArrangement::getStringWidth (ui::small(), details.joinIntoString (dot)) > (float) statusArea.getWidth())
            details.remove (details.size() / 2);

        if (details.size() == 1 && GlyphArrangement::getStringWidth (ui::small(), details[0]) > (float) statusArea.getWidth())
            details.clear();

        g.setColour (ui::text.withAlpha (0.85f));
        g.setFont (ui::font (11.0f, ui::Weight::medium));
        g.drawText (parts[0].trim(), statusArea.withHeight (statusArea.getHeight() / 2).translated (0, 1), Justification::bottomRight, true);
        g.setColour (ui::dimText);
        g.setFont (ui::small());
        g.drawText (details.joinIntoString (String::fromUTF8 ("  \xc2\xb7  ")),
                    statusArea.withTrimmedTop (statusArea.getHeight() / 2).translated (0, 1), Justification::topRight, true);
    }
    else
    {
        g.setColour (ui::text.withAlpha (0.9f));
        g.setFont (ui::font (11.0f));
        g.drawFittedText (statusText, statusArea, Justification::centredRight, 2, 1.0f);
    }

    g.setColour (ui::line);
    g.fillRect (masterControls.getX() - 13, 14, 1, topBarHeight - 28);

    // What the Studio has to say (a recording that stopped and why, a save that failed), on whichever tab is showing.
    if (! noticeArea.isEmpty())
    {
        g.setColour (Colour (0xff3b2c14));
        g.fillRect (noticeArea);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (noticeArea.withTop (noticeArea.getBottom() - 1));
        auto row = noticeArea.reduced (16, 0).withTrimmedRight (90);
        g.setColour (ui::accent);
        studio::icons::draw (g, studio::icons::warning(), row.removeFromLeft (18).toFloat(), 15.0f);
        row.removeFromLeft (8);
        g.setColour (Colour (0xfff3dcae));
        g.setFont (ui::font (12.0f, ui::Weight::medium));
        g.drawFittedText (studioMessage, row, Justification::centredLeft, 2, 0.9f);
    }

    if (studioShown)   // the Studio has a transport bar of its own in place of this strip
        return;

    // the strip the Transport button sits on, matching the setlist bar beside it
    g.setColour (ui::panel);
    g.fillRect (0, setlist.getY(), setlist.getX(), SetlistBar::height);   // (under the Studio's message strip, when that is showing)
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, setlist.getY() + SetlistBar::height - 1, setlist.getX(), 1);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (topBarHeight).withSizeKeepingCentre (getWidth() - 32, ui::controlHeight);
    top.removeFromLeft (131);                                  // the logo and the app's name
    stageTab.setBounds (top.removeFromLeft (66).expanded (0, 2));
    mixerTab.setBounds (top.removeFromLeft (66).expanded (0, 2));
    studioTab.setBounds (top.removeFromLeft (66).expanded (0, 2));
    top.removeFromLeft (20);
    addButton.setBounds (top.removeFromLeft (106));
    top.removeFromLeft (14);
    recordBand->setBounds (top.removeFromLeft (RecordBandControl::width).withSizeKeepingCentre (RecordBandControl::width, 38));
    top.removeFromLeft (12);
    settingsButton.setBounds (top.removeFromRight (ui::controlHeight));   // the gear, in the far corner
    top.removeFromRight (12);
    masterControls.setBounds (top.removeFromRight (getWidth() >= 1400 ? 300 : 236).expanded (0, 4));   // (a shorter slider in a narrow window)
    top.removeFromRight (26);                                  // a hairline divides the read-out from the master volume
    statusArea = top.getWidth() >= 120 ? top.expanded (0, 4) : Rectangle<int>();   // (no room: the read-out is left out, never cut off)

    // the Studio's message, when it has one: a strip under the top bar on every tab, with a way to put it away
    noticeArea = studioMessage.isNotEmpty() ? area.removeFromTop (34) : Rectangle<int>();
    dismissNotice.setVisible (! noticeArea.isEmpty());
    dismissNotice.setBounds (noticeArea.withTrimmedRight (16).removeFromRight (78).withSizeKeepingCentre (78, 24));

    if (studioView != nullptr)
        studioView->setBounds (area);   // the Studio takes everything under the top bar

    auto bar = area.removeFromTop (SetlistBar::height);
    transportButton.setBounds (bar.removeFromLeft (214).withTrimmedLeft (16).withTrimmedRight (8).withSizeKeepingCentre (190, ui::controlHeight));
    setlist.setBounds (bar);
    mixer.setBounds (area);
    strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    room.setBounds (area);
}

void MainComponent::setStatus (const String& text)
{
    if (statusText != text)
    {
        statusText = text;
        repaint (statusArea);
    }
}

void MainComponent::startNewSongInTopBar()
{
    recordBand->startNewSong();
}

void MainComponent::studioChanged()
{
    auto& recorder = engine.studio();
    const auto message = recorder.message();
    const auto state = recorder.isCountingIn() ? 2 : recorder.isRecording() ? 1 : 0;

    recordBand->refresh();

    if (message != studioMessage || state != studioState)
    {
        studioMessage = message;
        studioState = state;
        resized();
        repaint();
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
    setStatus (engine.isScanning() ? engine.scanStatus : showNotice ? engine.notice : engine.deviceSummary());
}

bool MainComponent::keyPressed (const KeyPress& key)
{
    // While a name is being typed anywhere in the window, no key is a shortcut: what the text field did not use is dropped.
    if (dynamic_cast<TextEditor*> (getCurrentlyFocusedComponent()) != nullptr || recordBand->typing())
        return false;

    if (studioShown && studioView != nullptr)   // the Studio has its own keys (space plays its timeline from where the playhead is)
        return studioView->keyPressed (key);

    if (key == KeyPress::spaceKey)   { engine.setPlaying (! engine.transport.playing.load()); return true; }

    // Step through the setlist from the keyboard.
    if (key == KeyPress::rightKey || key == KeyPress::pageDownKey)   { engine.stepScene (1);  return true; }
    if (key == KeyPress::leftKey  || key == KeyPress::pageUpKey)     { engine.stepScene (-1); return true; }

    return false;
}

void MainComponent::timerCallback()
{
    if (ticks % 5 == 0)   // (the count-in ends without a change message)
        studioChanged();

    engine.updateMeters();

    if (ticks % 6 == 0)   // a few times a second is plenty for following a plugin's amp choice
        engine.followPluginAmps();
    room.refreshMeters();
    masterControls.refresh();

    if (mixerShown)
        mixer.tick();

    if (engine.isRecording())   // keep the recording clock on the button ticking
        updateTransportButton();

    if (engine.notice.isNotEmpty() && Time::getMillisecondCounterHiRes() >= engine.noticeUntil)   // a notice has run its course
    {
        engine.notice.clear();
        setStatus (engine.isScanning() ? engine.scanStatus : engine.deviceSummary());
    }

    if (++ticks % 90 == 0)   // autosave a few seconds after any change
        engine.saveIfDirty();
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
    setlist.setVisible (true);
    transportButton.setVisible (true);

    for (auto* tab : { &stageTab, &mixerTab })
        tab->setToggleState ((tab == &mixerTab) == show, dontSendNotification);   // drawn as the raised half of the switch

    studioTab.setToggleState (false, dontSendNotification);

    if (show)
        mixer.selectMix (mixOwnerId);

    repaint();
}

void MainComponent::showStudio()
{
    mixerShown = false;
    studioShown = true;

    for (auto* c : std::initializer_list<Component*> { &mixer, &room, &strip, &setlist, &transportButton })
        c->setVisible (false);

    for (auto* tab : { &stageTab, &mixerTab, &studioTab })
        tab->setToggleState (tab == &studioTab, dontSendNotification);

    if (studioView == nullptr)
    {
        // made the first time the tab is opened (see MainComponent.h)
        studioView = std::make_unique<studio::StudioView> (engine);
        addChildComponent (*studioView);
        resized();
    }

    studioView->setVisible (true);
    studioView->toFront (true);
    dismissNotice.toFront (false);
    repaint();
}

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
    options.dialogTitle = "Hi-hat Pedal";
    options.dialogBackgroundColour = ui::panel;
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
    options.dialogTitle = "Drum Notes";
    options.dialogBackgroundColour = ui::panel;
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
    // The button doubles as a status display: recording time while recording, otherwise the tempo. The
    // look-and-feel adds a light and a word for what the transport is doing (see the "transport" style).
    const auto tempo = String (roundToInt (engine.transport.bpm.load())) + " BPM";
    auto state = 0;

    if (engine.isRecording())
    {
        const auto seconds = (int) engine.recordingSeconds();
        transportButton.setButtonText (String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2));
        state = 2;
    }
    else
    {
        transportButton.setButtonText (tempo);
        state = engine.transport.playing.load() ? 1 : 0;
    }

    if ((int) transportButton.getProperties()["state"] != state)
    {
        transportButton.getProperties().set ("state", state);
        transportButton.repaint();
    }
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
        menu.addSectionHeader ("Saved members");

        for (int i = 0; i < saved.size(); ++i)
            menu.addItem (firstSaved + i, saved.getReference (i).name
                                              + (saved.getReference (i).summary.isNotEmpty() ? "  (" + saved.getReference (i).summary + ")" : String()));

        menu.addSeparator();
        menu.addSectionHeader ("New member");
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
        menu.addSubMenu ("Forget a saved member", forget);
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
            menu.addItem (drumNotesItem, "Drum Notes and Learn...");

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
    menu.addItem (audio, "Audio Settings...");

    // A second audio device to listen to beside the interface: a drum module that sends its own sound over USB.
    PopupMenu secondMenu;
    const auto secondChoices = engine.secondInputChoices();
    secondMenu.addItem (secondBase, "None", true, engine.secondInputWanted.isEmpty());

    if (engine.secondInputWanted.isNotEmpty() && ! secondChoices.contains (engine.secondInputWanted))
        secondMenu.addItem (-1, engine.secondInputWanted + " (not connected)", false, true);

    for (int i = 0; i < secondChoices.size(); ++i)
        secondMenu.addItem (secondBase + 1 + i, secondChoices[i], true, secondChoices[i] == engine.secondInputWanted);

    menu.addSubMenu ("Second Audio Input", secondMenu);
    menu.addItem (phones, "Room and Phones...");
    menu.addSeparator();
    menu.addSectionHeader ("Recording");
    menu.addItem (stems, "Also record a separate file for each member", ! engine.isRecording(), engine.recordStems);
    menu.addItem (recordings, "Show recordings in Finder");
    menu.addSeparator();
    menu.addSectionHeader ("Advanced");
    menu.addItem (anyPlugin, "Allow any plugin on guitars, basses and vocals", true, engine.anyPlugin);
    menu.addSeparator();
    menu.addSectionHeader ("Troubleshooting");
    menu.addItem (rescan, "Rescan Plugins", ! engine.isScanning());
    menu.addItem (midi, "MIDI Monitor...");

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
    options.dialogTitle = "Audio Settings";
    options.dialogBackgroundColour = ui::panel;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}
