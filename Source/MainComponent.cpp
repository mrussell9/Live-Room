#include "MainComponent.h"
#include "Art.h"
#include "SongTone.h"

namespace
{
enum MenuIds { noPlugin = 1, rescan, openPlugin, removeMember, toggleMic, saveMember, firstPlugin = 100 };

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
            engine.setInput (*m, inputBox.getSelectedId() - 2);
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

    const auto inputs = engine.inputChannelNames();
    inputBox.clear (dontSendNotification);
    inputBox.addItem ("No input", 1);

    for (int i = 0; i < inputs.size(); ++i)
        inputBox.addItem (inputs[i], i + 2);

    if (m->isInstrumentPlugin())
    {
        inputBox.setSelectedId (0, dontSendNotification);
        inputBox.setTextWhenNothingSelected ("MIDI (all devices)");
        inputBox.setEnabled (false);
    }
    else
    {
        inputBox.setTextWhenNothingSelected ("Input " + String (m->inputChannel + 1) + " (unavailable)");
        inputBox.setSelectedId (m->inputChannel < inputs.size() ? m->inputChannel + 2 : 0, dontSendNotification);
        inputBox.setEnabled (true);
    }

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

void RigRow::showAddMenu()
{
    auto* m = member();

    if (m == nullptr)
        return;

    PopupMenu menu;
    menu.addSectionHeader ("Add to " + m->name);
    menu.addItem (100, "Microphone", m->type != InstrumentType::vocals && engine.micOf (memberId) == nullptr);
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
        name.setText (isMic ? "Microphone" : instrumentLabel (m->type), dontSendNotification);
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
    ampBox.setVisible (! isMic || isMain);

    if (canHaveAmp)
    {
        ampBox.addItemList (ampNames, 1);
        ampBox.setSelectedId (m->followsToneKing() ? (m->amp == noAmp ? 5 : jlimit (0, 3, m->toneKingColour) + 1)
                              : (m->amp == noAmp ? 2 : 1), dontSendNotification);
        ampBox.setTooltip ({});
    }

    channel.refresh();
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
    place (ampBox,              "Amp",        fromLeft (100, 14));
    place (channel.pluginBox,   "Plugin",     fromLeft (180, 6));
    place (channel.openButton,  {},           fromLeft (86, 14));
    place (channel.inputBox,    "Input",      fromLeft (118, 14));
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

    // A long name ("Song - Artist") is cut short with an ellipsis rather than making a chip too wide to show at all.
    int idealWidth() const   { return jlimit (64, 230, roundToInt (GlyphArrangement::getStringWidth (ui::strong(), text)) + 44); }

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
// "Dial in a song": reading the dialer's status, and the tuning sentence.

namespace songui
{
namespace
{
/** A string out of the status: empty unless it really is one, on one line, and never absurdly long. */
String textIn (const var& object, const char* key, int longest)
{
    const auto& v = object[key];

    if (! v.isString())
        return {};

    auto words = StringArray::fromTokens (v.toString().substring (0, longest * 2), " \t\r\n", "");
    words.removeEmptyStrings();
    const auto text = words.joinIntoString (" ");
    return text.length() > longest ? text.substring (0, longest - 1).trimEnd() + String::fromUTF8 ("\xe2\x80\xa6") : text;
}

/** A whole number out of the status, or 0 if it isn't a sensible one. */
int numberIn (const var& object, const char* key, int lowest, int highest)
{
    const auto& v = object[key];

    if (! (v.isInt() || v.isInt64() || v.isDouble()))
        return 0;

    const auto value = (double) v;
    return std::isfinite (value) && value >= (double) lowest && value <= (double) highest ? roundToInt (value) : 0;
}

/** A tuning's name as it reads in the middle of a sentence: "Drop C" becomes "drop C", but a name that opens
    with a note ("E flat standard", "DADGAD") is left alone.
*/
String midSentence (const String& name)
{
    const auto firstWord = name.upToFirstOccurrenceOf (" ", false, false);
    const auto isWord = firstWord.length() > 2 && CharacterFunctions::isLowerCase (firstWord[1]);
    return isWord ? name.substring (0, 1).toLowerCase() + name.substring (1) : name;
}
}

TuningNote tuningNote (const String& recordIn, const String& tuneToIn, int transpose, int capo, const String& otherIn, bool retune)
{
    const auto record = recordIn.trim(), tuneTo = tuneToIn.trim();
    const auto other = otherIn.trim().trimCharactersAtEnd (".");
    const auto dropD = tuneTo.equalsIgnoreCase ("Drop D");
    const auto standard = tuneTo.isEmpty() || tuneTo.equalsIgnoreCase ("Standard") || tuneTo.equalsIgnoreCase ("Standard tuning")
                            || tuneTo.equalsIgnoreCase ("E standard");

    if (capo < 1 || capo > 24)   // not a fret
        capo = 0;

    // "shifting you down 2 semitones"
    String shift;

    if (transpose != 0)
    {
        const auto semitones = std::abs (transpose);
        shift << "shifting you " << (transpose < 0 ? "down " : "up ")
              << (semitones == 12 ? String ("an octave") : String (semitones) + (semitones == 1 ? " semitone" : " semitones"));
    }

    StringArray sentences;

    if (other.isNotEmpty())
    {
        // A tuning of its own (open G, DADGAD...): the player is simply told. Nothing should be shifted then,
        // but if the plugin has been all the same, say so rather than hide it.
        sentences.add ("This song is in " + other + ".");
        sentences.add (shift.isEmpty() ? String ("Retune to play it as recorded; nothing is being shifted for you.")
                                       : "Retune to play it as recorded. The plugin is also " + shift + ".");

        if (capo > 0)
            sentences.add ("Put a capo on fret " + String (capo) + ".");
    }
    else
    {
        if (dropD)                        sentences.add ("Tune to drop D.");
        else if (! standard)              sentences.add ("Tune to " + midSentence (tuneTo) + ".");
        else if (shift.isNotEmpty())      sentences.add ("Stay in standard tuning.");

        if (capo > 0)
            sentences.add ("Put a capo on fret " + String (capo) + ".");

        if (shift.isNotEmpty())
        {
            // Name the tuning they will sound in, when the record's is known and isn't simply the one they are in.
            // (Not with a capo on: the name describes the open strings.)
            const auto named = capo == 0 && record.isNotEmpty() && ! record.equalsIgnoreCase (tuneTo)
                                && ! (standard && record.equalsIgnoreCase ("Standard"));
            auto sentence = "The plugin is " + shift;

            if (named)
                sentence << (standard ? " (" + record + ")" : ", so you'll sound in " + midSentence (record));

            sentences.add (sentence + ".");
        }
    }

    if (sentences.isEmpty() && retune)   // told to retune, but not how: better a vague prompt than none
    {
        if (record.isNotEmpty() && ! record.equalsIgnoreCase ("Standard"))
            sentences.add ("The record is in " + midSentence (record) + ".");

        sentences.add ("Check your tuning before you play.");
    }

    if (sentences.isEmpty())
        return { "Standard tuning", false };

    return { sentences.joinIntoString (" "), true };
}

String Status::sceneName() const
{
    return artist.isNotEmpty() ? title + String::fromUTF8 (" \xe2\x80\x93 ") + artist : title;
}

Status readStatus (const var& from)
{
    Status s;
    const auto state = textIn (from, "state", 20);
    s.state = state == "working" ? Status::State::working : state == "done" ? Status::State::done
            : state == "failed" ? Status::State::failed : Status::State::idle;
    s.song = textIn (from, "song", 160);
    s.stage = textIn (from, "stage", 160);
    s.error = textIn (from, "error", 600);
    s.canUndo = from["canUndo"].isBool() && (bool) from["canUndo"];
    s.title = s.song;

    if (s.state == Status::State::working && s.stage.isEmpty())   s.stage = "Working on it...";
    if (s.state == Status::State::failed && s.error.isEmpty())    s.error = "Something went wrong, and nothing was changed.";

    const auto& result = from["result"];

    if (s.state != Status::State::done || ! result.isObject())
        return s;

    if (const auto title = textIn (result, "song", 160); title.isNotEmpty())
        s.title = title;

    if (s.title.isEmpty())
        s.title = "Untitled song";

    s.artist = textIn (result, "artist", 120);
    s.confidence = textIn (result, "confidence", 20).toLowerCase();
    s.summary = textIn (result, "summary", 600);
    s.signature = JSON::toString (result, true);

    if (const auto* rigs = result["rigs"].getArray())
    {
        for (const auto& rig : *rigs)
        {
            if (! rig.isObject() || s.rigs.size() >= 12)
                continue;

            Status::Rig r;
            const auto player = textIn (rig, "player", 60), label = textIn (rig, "label", 60), instrument = textIn (rig, "instrument", 30);

            // "Anna" and "Guitar"; or, for something nobody is named for, just what it is
            r.who = player.isNotEmpty() ? player : label.isNotEmpty() ? label : instrument.isNotEmpty() ? instrument : String ("Instrument");
            r.what = label.isNotEmpty() && label != r.who ? label : instrument != r.who ? instrument : String();
            r.plugin = textIn (rig, "plugin", 80);
            r.preset = textIn (rig, "preset", 120);
            r.why = textIn (rig, "why", 500);

            if (const auto* changes = rig["changes"].getArray())
                for (const auto& change : *changes)
                    if (change.isString() && change.toString().trim().isNotEmpty() && r.changes.size() < 80)
                        r.changes.add (change.toString().trim().substring (0, 140).replaceCharacters ("\r\n\t", "   "));

            if (const auto& tuning = rig["tuning"]; tuning.isObject())
            {
                r.hasTuning = true;
                r.tuning = tuningNote (textIn (tuning, "record", 60), textIn (tuning, "tuneTo", 60),
                                       numberIn (tuning, "transpose", -24, 24), numberIn (tuning, "capo", 0, 24),
                                       textIn (tuning, "other", 120), tuning["retune"].isBool() && (bool) tuning["retune"]);

                // When the adviser isn't sure of the tuning, that is said right beside the instruction.
                if (tuning["unsure"].isBool() && (bool) tuning["unsure"])
                    r.tuning.text << (r.tuning.text.endsWithChar ('.') ? " " : ". ")
                                  << "This tuning is a best guess: check it against the record.";
            }

            s.rigs.add (r);
        }
    }

    return s;
}
}

namespace
{
/** Text wrapped to a width, for measuring and then drawing. */
TextLayout wrappedText (const String& text, const Font& font, Colour colour, int width)
{
    AttributedString s;
    s.setJustification (Justification::topLeft);
    s.setWordWrap (AttributedString::byWord);
    s.setLineSpacing (2.0f);
    s.append (text, font, colour);
    TextLayout layout;
    layout.createLayout (s, (float) jmax (40, width));
    return layout;
}
}

//==============================================================================
SongBox::SongBox()
{
    addAndMakeVisible (field);
    addChildComponent (cancelButton);
    addChildComponent (resultButton);

    field.setFont (ui::body());
    field.setJustification (Justification::centredLeft);
    field.setIndents (10, 0);
    field.setInputRestrictions (120);
    field.setSelectAllWhenFocused (true);
    field.setTextToShowWhenEmpty ("Dial in a song...", ui::dimText);
    field.setTooltip (String ("Type a song and press Return. Live Room works out how the guitar, bass and drums sound on the record, "
                              "sets every plugin to match, and tells each player how to tune. (")
                        + KeyPress ('d', ModifierKeys::commandModifier, 0).getTextDescriptionWithIcons() + ")");

    field.onReturnKey = [this]
    {
        const auto typed = field.getText().trim();

        if (typed.isEmpty() || state == songui::Status::State::working)
            return;

        field.clear();
        leaveField();

        if (onStart)
            onStart (typed);
    };

    field.onEscapeKey = [this] { field.clear(); leaveField(); };

    ui::setStyle (cancelButton, "ghost");
    cancelButton.setTooltip ("Stop working on this song. Nothing has been changed yet.");
    cancelButton.onClick = [this] { if (onCancel) onCancel(); };

    ui::setStyle (resultButton, "ghost");
    resultButton.onClick = [this] { if (onToggleResult) onToggleResult(); };
}

void SongBox::leaveField()
{
    // Hand the keyboard back to the window, so the space bar and arrow keys do their usual jobs again.
    if (auto* parent = getParentComponent())
        parent->grabKeyboardFocus();
}

void SongBox::focusField()
{
    if (field.isVisible())
        field.grabKeyboardFocus();
}

void SongBox::setStatus (const songui::Status& s)
{
    using State = songui::Status::State;
    const auto working = s.state == State::working;

    if (working && ! isTimerRunning())   startTimerHz (20);   // the light on the read-out breathes while it works
    if (! working)                       stopTimer();

    if (working && field.hasKeyboardFocus (true))
        leaveField();

    state = s.state;
    stage = s.stage;
    song = s.song;

    field.setVisible (! working);
    cancelButton.setVisible (working);
    resultButton.setVisible (s.state == State::done || s.state == State::failed);
    resultButton.setTooltip (s.state == State::failed ? "Show what went wrong with " + s.song.quoted()
                                                      : "Show or hide the tuning and what was set for " + s.title.quoted());
    resized();
    repaint();
}

void SongBox::resized()
{
    // a hairline and a margin on the left, the window's edge margin on the right
    auto area = Rectangle<int> (13, (getHeight() - ui::controlHeight) / 2, getWidth() - 29, ui::controlHeight);

    if (cancelButton.isVisible())
    {
        cancelButton.setBounds (area.removeFromRight (64));
        area.removeFromRight (ui::gap);
    }

    if (resultButton.isVisible())
    {
        resultButton.setBounds (area.removeFromRight (64));
        area.removeFromRight (ui::gap);
    }

    field.setBounds (area);
    readout = area;
}

void SongBox::paint (Graphics& g)
{
    // the same strip as the setlist beside it, with a hairline between the two
    g.fillAll (ui::panel);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    g.setColour (ui::line);
    g.fillRect (0, 9, 1, getHeight() - 19);

    if (state != songui::Status::State::working)
        return;

    // The read-out: sunk like a display, a light that breathes, and what is being done right now.
    const auto area = readout.toFloat().reduced (0.5f);
    g.setColour (ui::well);
    g.fillRoundedRectangle (area, ui::corner);
    g.setColour (ui::accent.withAlpha (0.55f));
    g.drawRoundedRectangle (area, ui::corner, 1.0f);

    const auto phase = (float) std::fmod (Time::getMillisecondCounterHiRes() / 1400.0, 1.0);
    const auto glow = 0.5f + 0.5f * std::sin (phase * MathConstants<float>::twoPi);
    g.setColour (ui::accent.withAlpha (0.35f + 0.65f * glow));
    g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ area.getX() + 14.0f, area.getCentreY() }));

    g.setColour (ui::text);
    g.setFont (ui::body());
    g.drawText (stage, readout.withTrimmedLeft (26).withTrimmedRight (8), Justification::centredLeft, true);
}

//==============================================================================
/** A small cross in the panel's corner. */
struct SongPanel::CloseButton final : public Button
{
    CloseButton()  : Button ("Close") {}

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);

        if (over || down)
        {
            g.setColour (ui::text.withAlpha (down ? 0.16f : 0.08f));
            g.fillRoundedRectangle (area, ui::corner);
        }

        const auto arm = 4.5f;
        const auto c = area.getCentre();
        g.setColour (over ? ui::text : ui::dimText);
        g.drawLine (c.x - arm, c.y - arm, c.x + arm, c.y + arm, 1.6f);
        g.drawLine (c.x - arm, c.y + arm, c.x + arm, c.y - arm, 1.6f);
    }
};

//==============================================================================
/** The part of the panel that scrolls. One routine both measures and draws it, so the two can't disagree:
    called without a Graphics it only works out the height (and where the clickable lines are).
*/
struct SongPanel::Content final : public Component
{
    explicit Content (SongPanel& p)  : panel (p) {}

    static constexpr int pad = 18;

    int layout (Graphics* g, int fullWidth)
    {
        using State = songui::Status::State;
        const auto& s = panel.status;
        const auto left = pad, inner = fullWidth - pad * 2;
        auto y = 0;
        toggles.clear();

        // A paragraph of wrapped text at the running position.
        const auto paragraph = [&] (const String& text, const Font& font, Colour colour, int x, int w, int gapAfter)
        {
            const auto lines = wrappedText (text, font, colour, w);
            const auto h = roundToInt (std::ceil (lines.getHeight()));

            if (g != nullptr)
                lines.draw (*g, Rectangle<float> ((float) x, (float) y, (float) w, (float) h + 2.0f));

            y += h + gapAfter;
        };

        if (s.state == State::working)
        {
            y += 14;
            paragraph (s.stage, ui::body(), ui::text, left, inner, 6);
            paragraph ("This usually takes under a minute. Carry on playing: nothing changes until it is ready.",
                       ui::small(), ui::dimText, left, inner, 16);
            return y;
        }

        if (s.state == State::failed)
        {
            y += 14;
            paragraph (s.error, ui::body(), ui::text, left, inner, 16);
            return y;
        }

        if (s.state != State::done)
            return 0;

        y += 14;

        // 1. What players must do before the first note. Nothing else in the panel is filled with amber.
        Array<int> toRetune;

        for (int i = 0; i < s.rigs.size(); ++i)
            if (s.rigs.getReference (i).hasTuning && s.rigs.getReference (i).tuning.action)
                toRetune.add (i);

        if (! toRetune.isEmpty())
        {
            const auto boxX = left, boxW = inner, textX = left + 15, textW = inner - 27;

            const auto contents = [&] (Graphics* gg)
            {
                const auto startY = y;
                auto* const outer = std::exchange (g, gg);
                y += 11;

                if (g != nullptr)
                {
                    g->setColour (ui::accent);
                    g->setFont (ui::caption());
                    g->drawText ("BEFORE YOU PLAY", textX, y, textW, 12, Justification::centredLeft);
                }

                y += 12 + 9;

                for (int n = 0; n < toRetune.size(); ++n)
                {
                    const auto& rig = s.rigs.getReference (toRetune[n]);

                    if (g != nullptr)
                    {
                        g->setColour (ui::text);
                        g->setFont (ui::heading());
                        g->drawText (rig.who + (rig.what.isNotEmpty() ? String::fromUTF8 ("  \xc2\xb7  ") + rig.what : String()),
                                     textX, y, textW, 16, Justification::centredLeft, true);
                    }

                    y += 16 + 3;
                    paragraph (rig.tuning.text, ui::font (12.5f), ui::text, textX, textW, n == toRetune.size() - 1 ? 12 : 11);
                }

                g = outer;
                const auto height = y - startY;
                y = startY;
                return height;
            };

            const auto boxH = contents (nullptr);

            if (g != nullptr)
            {
                const Rectangle<float> box ((float) boxX, (float) y, (float) boxW, (float) boxH);
                g->setColour (ui::accent.withAlpha (0.11f));
                g->fillRoundedRectangle (box, ui::corner);
                g->setColour (ui::accent.withAlpha (0.45f));
                g->drawRoundedRectangle (box.reduced (0.5f), ui::corner, 1.0f);
                g->setColour (ui::accent);
                g->fillRoundedRectangle (box.getX() + 6.0f, box.getY() + 11.0f, 3.0f, 12.0f, 1.5f);
                contents (g);
            }

            y += boxH + 14;
        }

        // 2. The sound of the record, and how sure of it the adviser was (said only when it wasn't).
        if (s.summary.isNotEmpty())
            paragraph (s.summary, ui::body(), ui::text.withAlpha (0.9f), left, inner, 8);

        if (s.confidence == "medium" || s.confidence == "low")
        {
            const auto low = s.confidence == "low";

            if (g != nullptr)
            {
                g->setColour (low ? ui::accent : ui::dimText);
                g->drawEllipse ((float) left + 1.0f, (float) y + 4.0f, 6.0f, 6.0f, 1.3f);
            }

            paragraph (low ? "Not sure about this one. Treat it as a starting point and trust your ears."
                           : "Fairly sure about this one, but not certain.",
                       ui::small(), ui::dimText.brighter (0.15f), left + 14, inner - 14, 8);
        }

        y += 6;

        // 3. Each instrument: whose it is, the preset it was given and why, and (folded away) every setting changed.
        for (int i = 0; i < s.rigs.size(); ++i)
        {
            const auto& rig = s.rigs.getReference (i);

            if (g != nullptr)
            {
                g->setColour (ui::line);
                g->fillRect (left, y, inner, 1);
            }

            y += 13;

            if (g != nullptr)
            {
                const auto whoWidth = jmin (inner * 2 / 3, roundToInt (std::ceil (GlyphArrangement::getStringWidth (ui::heading(), rig.who))) + 2);
                g->setColour (ui::text);
                g->setFont (ui::heading());
                g->drawText (rig.who, left, y, whoWidth, 16, Justification::centredLeft, true);
                g->setColour (ui::dimText);
                g->setFont (ui::small());
                g->drawText (rig.what, left + whoWidth + 8, y + 1, inner - whoWidth - 8, 16, Justification::centredLeft, true);
            }

            y += 16 + 7;

            if (rig.preset.isNotEmpty())
            {
                if (g != nullptr)
                    drawCaption (*g, "Preset", { left, y + 1, 50, 16 });

                const auto x = left + 52;
                const auto lineY = y;
                paragraph (rig.preset, ui::strong(), ui::text, x, inner - 52, 0);
                y = jmax (y, lineY + 16) + 2;

                if (rig.plugin.isNotEmpty())
                {
                    if (g != nullptr)
                    {
                        g->setColour (ui::dimText);
                        g->setFont (ui::small());
                        g->drawText ("in " + rig.plugin, x, y, inner - 52, 14, Justification::centredLeft, true);
                    }

                    y += 14;
                }

                y += 7;
            }

            if (rig.why.isNotEmpty())
                paragraph (rig.why, ui::body(), ui::text.withAlpha (0.82f), left, inner, 7);

            if (rig.hasTuning)
            {
                if (g != nullptr)
                {
                    g->setColour (rig.tuning.action ? ui::accent : ui::dimText);
                    g->setFont (ui::small());
                    g->drawText (rig.tuning.action ? String ("Tuning: see Before You Play, above") : rig.tuning.text,
                                 left, y, inner, 14, Justification::centredLeft, true);
                }

                y += 14 + 7;
            }

            if (rig.changes.isEmpty())
            {
                if (rig.preset.isEmpty())
                {
                    if (g != nullptr)
                    {
                        g->setColour (ui::dimText);
                        g->setFont (ui::small());
                        g->drawText ("No settings were changed", left, y, inner, 14, Justification::centredLeft, true);
                    }

                    y += 14 + 7;
                }
            }
            else
            {
                // a line to click, with an arrowhead that points down once the list is open
                const auto open = expanded.contains (i);
                const auto label = String (rig.changes.size()) + (rig.changes.size() == 1 ? " setting changed" : " settings changed");
                const Rectangle<int> line (left, y - 3, roundToInt (GlyphArrangement::getStringWidth (ui::small(), label)) + 26, 22);
                toggles.add ({ line, i });

                if (g != nullptr)
                {
                    const auto over = hovered == i;
                    const Point<float> c ((float) left + 5.0f, (float) line.getCentreY());
                    Path arrow;

                    if (open)   { arrow.startNewSubPath (c.x - 4.0f, c.y - 2.0f); arrow.lineTo (c.x, c.y + 2.0f); arrow.lineTo (c.x + 4.0f, c.y - 2.0f); }
                    else        { arrow.startNewSubPath (c.x - 2.0f, c.y - 4.0f); arrow.lineTo (c.x + 2.0f, c.y); arrow.lineTo (c.x - 2.0f, c.y + 4.0f); }

                    g->setColour (over ? ui::text : ui::dimText.brighter (0.25f));
                    g->strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
                    g->setFont (ui::small());
                    g->drawText (label, line.withTrimmedLeft (16), Justification::centredLeft);
                }

                y += 16 + 5;

                if (open)
                {
                    for (const auto& change : rig.changes)
                    {
                        if (g != nullptr)
                        {
                            g->setColour (ui::text.withAlpha (0.72f));
                            g->setFont (ui::small());
                            g->drawText (change, left + 16, y, inner - 16, 16, Justification::centredLeft, true);
                        }

                        y += 16;
                    }

                    y += 6;
                }
            }

            y += 5;
        }

        if (s.rigs.isEmpty())
            paragraph ("No guitar, bass or drum plugin was changed.", ui::small(), ui::dimText, left, inner, 12);

        return y + 2;
    }

    void paint (Graphics& g) override   { layout (&g, getWidth()); }

    int toggleAt (Point<int> p) const
    {
        for (auto& t : toggles)
            if (t.first.contains (p))
                return t.second;

        return -1;
    }

    void mouseMove (const MouseEvent& e) override
    {
        if (const auto now = toggleAt (e.getPosition()); now != hovered)
        {
            hovered = now;
            setMouseCursor (now >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseExit (const MouseEvent&) override
    {
        if (std::exchange (hovered, -1) != -1)
            repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (const auto rig = toggleAt (e.getPosition()); rig >= 0 && ! e.mods.isPopupMenu())
        {
            if (expanded.contains (rig))   expanded.removeFirstMatchingValue (rig);
            else                           expanded.add (rig);

            if (auto* parent = panel.getParentComponent())   // the panel grows or shrinks to fit
                parent->resized();

            panel.resized();
            repaint();
        }
    }

    SongPanel& panel;
    Array<int> expanded;                                // the instruments whose list of changes is open
    Array<std::pair<Rectangle<int>, int>> toggles;      // where each "settings changed" line is, and whose it is
    int hovered = -1;
};

//==============================================================================
SongPanel::SongPanel()
{
    content = std::make_unique<Content> (*this);
    closeButton = std::make_unique<CloseButton>();

    addAndMakeVisible (viewport);
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);

    addAndMakeVisible (*closeButton);
    closeButton->setTooltip ("Close (Esc). The Result button by the song box brings this back.");
    closeButton->onClick = [this] { if (onClose) onClose(); };

    for (auto* b : { &saveButton, &undoButton, &retryButton, &cancelButton })
        addChildComponent (b);

    ui::setStyle (saveButton, "primary");
    ui::setStyle (retryButton, "primary");
    ui::setStyle (undoButton, "ghost");
    ui::setStyle (cancelButton, "ghost");

    undoButton.setTooltip ("Return every plugin to how it was before this song was dialled in");
    cancelButton.setTooltip ("Stop working on this song. Nothing has been changed yet.");
    saveButton.onClick = [this]   { if (onSaveScene) onSaveScene(); };
    undoButton.onClick = [this]   { if (onUndo) onUndo(); };
    retryButton.onClick = [this]  { if (onRetry) onRetry(); };
    cancelButton.onClick = [this] { if (onCancel) onCancel(); };

    updateButtons();
}

SongPanel::~SongPanel() = default;

bool SongPanel::hitTest (int x, int y)   { return cardArea().contains (x, y); }   // its shadow lets clicks through to the room

void SongPanel::setStatus (const songui::Status& s)
{
    if (s.signature != status.signature || s.state != status.state)   // a different result: start from the top, lists folded
    {
        content->expanded.clear();
        viewport.setViewPosition (0, 0);
    }

    status = s;
    updateButtons();
    resized();
    repaint();
    content->repaint();
}

void SongPanel::showAllChanges()
{
    for (int i = 0; i < status.rigs.size(); ++i)
        content->expanded.addIfNotAlreadyThere (i);

    resized();
}

void SongPanel::setSceneSaved (bool saved)
{
    sceneSaved = saved;
    updateButtons();
}

void SongPanel::updateButtons()
{
    using State = songui::Status::State;
    saveButton.setVisible (status.state == State::done);
    saveButton.setEnabled (! sceneSaved);
    saveButton.setButtonText (sceneSaved ? "Saved as Scene" : "Save as Scene");
    saveButton.setTooltip (sceneSaved ? "This is in the setlist as " + status.sceneName().quoted()
                                      : "Add the band as it is now to the setlist as " + status.sceneName().quoted()
                                          + ", so next time it is one click");
    retryButton.setVisible (status.state == State::failed && status.song.isNotEmpty());
    cancelButton.setVisible (status.state == State::working);
    undoButton.setVisible (status.state != State::working && status.canUndo);
    resized();
}

int SongPanel::headerHeight() const
{
    // a caption, the title on one line or two, and the artist if there is one
    const auto titleLines = wrappedText (status.title, ui::title(), ui::text, cardArea().getWidth() - 18 - 44).getNumLines();
    return 16 + 12 + 5 + (titleLines > 1 ? 40 : 20)
            + (status.state == songui::Status::State::done && status.artist.isNotEmpty() ? 18 : 0) + 8;
}

int SongPanel::idealHeight (int available)
{
    const auto footer = 1 + 12 + ui::controlHeight + 14;
    const auto wanted = headerHeight() + content->layout (nullptr, cardArea().getWidth()) + footer + margin * 2;
    return jmax (headerHeight() + 60 + footer + margin * 2, jmin (available, wanted));
}

void SongPanel::resized()
{
    auto card = cardArea();
    closeButton->setBounds (card.getRight() - 12 - 24, card.getY() + 12, 24, 24);

    auto footer = card.removeFromBottom (12 + ui::controlHeight + 14).withTrimmedTop (12).withTrimmedBottom (14).reduced (Content::pad, 0);

    for (auto* b : { &saveButton, &retryButton, &cancelButton, &undoButton })
        if (b->isVisible())
        {
            b->setBounds (footer.removeFromLeft (b == &saveButton ? 124 : b == &undoButton ? 98 : b == &retryButton ? 92 : 76));
            footer.removeFromLeft (ui::gap);
        }

    card.removeFromBottom (1);
    card.removeFromTop (headerHeight());
    viewport.setBounds (card);
    content->setSize (card.getWidth(), jmax (1, content->layout (nullptr, card.getWidth())));
}

void SongPanel::paint (Graphics& g)
{
    using State = songui::Status::State;
    const auto card = cardArea();

    // a raised card with a soft shadow, so it reads as lying over the room rather than being part of it
    DropShadow (Colours::black.withAlpha (0.55f), 14, { 0, 4 }).drawForRectangle (g, card.reduced (2));
    g.setColour (ui::card);
    g.fillRoundedRectangle (card.toFloat(), 8.0f);
    g.setColour (Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (card.toFloat().reduced (0.5f), 8.0f, 1.0f);

    // the header: what this is, the song, and who it is by
    auto header = card.withHeight (headerHeight()).withTrimmedLeft (Content::pad).withTrimmedRight (44).withTrimmedTop (16);
    const auto failed = status.state == State::failed;
    g.setColour (failed ? ui::red.brighter (0.25f) : status.state == State::done ? ui::green : ui::accent);
    g.setFont (ui::caption());
    g.drawText (failed ? "COULDN'T DIAL IN" : status.state == State::working ? "DIALLING IN" : "DIALLED IN",
                header.removeFromTop (12), Justification::centredLeft);
    header.removeFromTop (5);

    const auto twoLines = wrappedText (status.title, ui::title(), ui::text, header.getWidth()).getNumLines() > 1;
    g.setColour (ui::text);
    g.setFont (ui::title());
    g.drawFittedText (status.title, header.removeFromTop (twoLines ? 40 : 20), Justification::centredLeft, 2, 1.0f);

    if (status.state == State::done && status.artist.isNotEmpty())
    {
        g.setColour (ui::dimText.brighter (0.2f));
        g.setFont (ui::body());
        g.drawText (status.artist, header.removeFromTop (18), Justification::centredLeft, true);
    }

    // hairlines above and below the part that scrolls
    g.setColour (ui::line);
    g.fillRect (card.getX() + 1, viewport.getY() - 1, card.getWidth() - 2, 1);
    g.fillRect (card.getX() + 1, viewport.getBottom(), card.getWidth() - 2, 1);
}

//==============================================================================
MainComponent::MainComponent()
{
    addAndMakeVisible (masterControls);
    addAndMakeVisible (setlist);
    addAndMakeVisible (songBox);
    addChildComponent (mixer);

    for (auto* tab : { &stageTab, &mixerTab })
        addAndMakeVisible (tab);

    stageTab.onClick = [this] { showMixer (false); };
    mixerTab.onClick = [this] { showMixer (true); };
    showMixer (false);

    // The top bar reads left to right as: where you are (the two tabs), the one main action (amber),
    // then the quieter set-up buttons, the audio device's read-out, and the master volume.
    ui::setStyle (stageTab, "tab");
    ui::setStyle (mixerTab, "tab");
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

    // "Dial in a song". The box starts it; the panel shows what came of it. Both simply follow the dialer's
    // status, so a song started from a phone looks exactly the same here as one typed into the box.
    addChildComponent (songPanel);
    songBox.onStart = [this] (const String& song) { engine.dialer().start (song); };
    songBox.onCancel = [this] { engine.dialer().cancel(); };
    songBox.onToggleResult = [this] { showSongPanel (! songPanel.isVisible()); };
    songPanel.onClose = [this] { showSongPanel (false); };
    songPanel.onCancel = [this] { engine.dialer().cancel(); };
    songPanel.onUndo = [this] { engine.dialer().undo(); };
    songPanel.onRetry = [this] { engine.dialer().start (songStatus.song); };
    songPanel.onSaveScene = [this]
    {
        if (songStatus.state != songui::Status::State::done || savedSongSignature == songStatus.signature)
            return;

        engine.renameScene (engine.addScene(), songStatus.sceneName());
        savedSongSignature = songStatus.signature;
        songPanel.setSceneSaved (true);
    };
    engine.dialer().onChange = [this] { songStatusChanged(); };
    songStatusChanged();

    engine.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30);
    setSize (1280, 800);
}

MainComponent::~MainComponent()
{
    engine.dialer().onChange = nullptr;
    engine.removeChangeListener (this);
}

void MainComponent::songStatusChanged()
{
    using State = songui::Status::State;
    const auto before = songStatus.state;
    const auto beforeSignature = songStatus.signature;
    songStatus = songui::readStatus (engine.dialer().status());

    if (songStatus.signature != savedSongSignature)   // a different result may be saved as a scene of its own
        savedSongSignature.clear();

    songBox.setStatus (songStatus);
    songPanel.setStatus (songStatus);
    songPanel.setSceneSaved (savedSongSignature.isNotEmpty());

    // The panel opens by itself when there is something new to read (a result, with its tuning, or a failure),
    // goes away when there is nothing to show, and is otherwise left as the band had it.
    const auto fresh = songStatus.state != before || songStatus.signature != beforeSignature;

    // Developer aid, for screenshots (nothing can click while one is taken): LIVEROOM_SONG_SHOW=changes opens
    // every list of changed settings as a result arrives, and LIVEROOM_SONG_SHOW=saved presses Save as Scene.
    if (const auto aid = SystemStats::getEnvironmentVariable ("LIVEROOM_SONG_SHOW", {}); aid.isNotEmpty() && songStatus.state == State::done)
    {
        if (aid.contains ("changes"))   songPanel.showAllChanges();
        if (aid.contains ("saved"))     songPanel.onSaveScene();
    }

    if (songStatus.state == State::idle)
        showSongPanel (false);
    else if (fresh && (songStatus.state == State::done || songStatus.state == State::failed))
        showSongPanel (true);
    else
        layoutSongPanel();
}

void MainComponent::showSongPanel (bool show)
{
    songPanel.setVisible (show && songStatus.state != songui::Status::State::idle);
    songPanel.toFront (false);
    layoutSongPanel();
}

void MainComponent::layoutSongPanel()
{
    // Hung from the bar the song box is in, against the window's right edge, and never taller than the room.
    const auto top = topBarHeight + SetlistBar::height - 8;
    const auto w = SongPanel::width + SongPanel::margin * 2;
    songPanel.setBounds (getWidth() - w + 4, top, w, 100);
    songPanel.setBounds (getWidth() - w + 4, top, w, songPanel.idealHeight (getHeight() - top + 4));
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (ui::background);
    g.setColour (ui::card);
    g.fillRect (0, 0, getWidth(), topBarHeight);
    g.setColour (ui::accent);
    g.fillRoundedRectangle (16.0f, (float) topBarHeight * 0.5f - 7.0f, 3.0f, 14.0f, 1.5f);
    g.setColour (ui::text);
    g.setFont (ui::font (12.5f, ui::Weight::bold).withExtraKerningFactor (0.16f));
    g.drawText ("LIVE ROOM", 27, 0, 110, topBarHeight, Justification::centredLeft);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (0, topBarHeight - 1, getWidth(), 1);

    // the two tabs share one sunk slot, like a switch
    const auto slot = stageTab.getBounds().getUnion (mixerTab.getBounds()).toFloat();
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

    // the strip the Transport button sits on, matching the setlist bar beside it
    g.setColour (ui::panel);
    g.fillRect (0, topBarHeight, setlist.getX(), SetlistBar::height);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, topBarHeight + SetlistBar::height - 1, setlist.getX(), 1);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (topBarHeight).withSizeKeepingCentre (getWidth() - 32, ui::controlHeight);
    top.removeFromLeft (114);                                  // the app's name
    stageTab.setBounds (top.removeFromLeft (66).expanded (0, 2));
    mixerTab.setBounds (top.removeFromLeft (66).expanded (0, 2));
    top.removeFromLeft (20);
    addButton.setBounds (top.removeFromLeft (106));
    top.removeFromLeft (ui::gap);
    top.removeFromLeft (16);
    settingsButton.setBounds (top.removeFromRight (ui::controlHeight));   // the gear, in the far corner
    top.removeFromRight (12);
    masterControls.setBounds (top.removeFromRight (300).expanded (0, 4));
    top.removeFromRight (26);                                  // a hairline divides the read-out from the master volume
    statusArea = top.expanded (0, 4);

    auto bar = area.removeFromTop (SetlistBar::height);
    transportButton.setBounds (bar.removeFromLeft (214).withTrimmedLeft (16).withTrimmedRight (8).withSizeKeepingCentre (190, ui::controlHeight));
    songBox.setBounds (bar.removeFromRight (SongBox::width));
    setlist.setBounds (bar);
    mixer.setBounds (area);
    strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    room.setBounds (area);
    layoutSongPanel();
}

void MainComponent::setStatus (const String& text)
{
    if (statusText != text)
    {
        statusText = text;
        repaint (statusArea);
    }
}

void MainComponent::changeListenerCallback (ChangeBroadcaster*)
{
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
    if (key == KeyPress::spaceKey)   { engine.setPlaying (! engine.transport.playing.load()); return true; }

    // "Dial in a song": Cmd-D goes to the box, Esc puts the result panel away.
    if (key == KeyPress ('d', ModifierKeys::commandModifier, 0))        { songBox.focusField(); return true; }
    if (key == KeyPress::escapeKey && songPanel.isVisible())            { showSongPanel (false); return true; }

    // Step through the setlist from the keyboard.
    if (key == KeyPress::rightKey || key == KeyPress::pageDownKey)   { engine.stepScene (1);  return true; }
    if (key == KeyPress::leftKey  || key == KeyPress::pageUpKey)     { engine.stepScene (-1); return true; }

    return false;
}

void MainComponent::timerCallback()
{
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
    mixer.setVisible (show);
    room.setVisible (! show);
    strip.setVisible (! show);

    for (auto* tab : { &stageTab, &mixerTab })
        tab->setToggleState ((tab == &mixerTab) == show, dontSendNotification);   // drawn as the raised half of the switch

    if (show)
        mixer.selectMix (mixOwnerId);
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

void MainComponent::showMidi()
{
    CallOutBox::launchAsynchronously (std::make_unique<MidiMonitor> (engine), getLocalArea (&settingsButton, settingsButton.getLocalBounds()), this);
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
    enum { audio = 1, phones, stems, recordings, rescan, midi, anyPlugin };

    PopupMenu menu;
    menu.addItem (audio, "Audio Settings...");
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

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (settingsButton), [this] (int result)
    {
        if (result == audio)           showAudioSettings();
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
    auto* selector = new AudioDeviceSelectorComponent (engine.deviceManager, 0, 256, 0, 256, true, false, false, false);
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
