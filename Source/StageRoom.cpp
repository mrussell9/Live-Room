#include "MainComponent.h"
#include "StageArt.h"
#include "Looks.h"
#include "Platform.h"

/*  THE PHOTOREAL ROOM's drawing and pointing: RoomComponent in art mode (MainComponent.h; Design/03-stage.md
    revision P, P1, P2, P4, P6, P13). The composite comes from stage::Art's thread; here it is drawn, then the floor
    patches, the outlines, the name tags and, while dragging, the lifted tag. Message thread only.
*/
using Frame = stage::Art::Frame;

namespace
{
const Frame* asFrame (const std::shared_ptr<const void>& p)   { return static_cast<const Frame*> (p.get()); }

constexpr float tagHeight = 18.0f, tagPad = 6.0f, tagStripe = 3.0f, tagDot = 6.0f;
constexpr float floatGap = 6.0f, tickLength = 4.0f;   // a floating tag: 6 pt above its gear, a 4 pt tick under it (P2)
constexpr float snapReach = 60.0f;                     // a drop finds the nearest place that takes the player within this (P6)
constexpr double fadeMs = 150.0, settleMs = 150.0, flashMs = 1000.0, newsMs = 1500.0;

Font tagFont()   { return ui::font (11.0f, ui::Weight::bold); }

String offerWords (stage::Kind k)   { return k == stage::Kind::drum ? "Add a drummer here" : "Add a player here"; }

String houseWords (const String& spotKind)
{
    if (spotKind == "kit")   return "kit";
    if (spotKind == "keys")  return "keyboard stand";
    if (spotKind == "amp")   return "amp";
    return "gear";
}

const String clickHint = "Click: their gear" + String::fromUTF8 (" \xc2\xb7 ") + "Double-click: their sound", dragHint = "Drag: move to another place", dot = String (" ") + String::fromUTF8 ("\xc2\xb7") + " ";
const String toArrow = String::fromUTF8 ("\xe2\x86\x92 "), swapArrow = String::fromUTF8 ("\xe2\x87\x84 ");
}

//==============================================================================
Rectangle<double> RoomComponent::currentCrop() const
{
    return stage::cropFor (art->catalogue(), getWidth(), getHeight());
}

Point<float> RoomComponent::masterToView (Point<float> m) const
{
    const auto crop = currentCrop();
    const auto k = (double) getWidth() / crop.getWidth();
    return { (float) ((m.x - crop.getX()) * k), (float) ((m.y - crop.getY()) * k) };
}

Rectangle<float> RoomComponent::masterToView (Rectangle<float> m) const
{
    const auto crop = currentCrop();
    const auto k = (float) ((double) getWidth() / crop.getWidth());
    return { (float) ((m.getX() - crop.getX()) * k), (float) ((m.getY() - crop.getY()) * k), m.getWidth() * k, m.getHeight() * k };
}

void RoomComponent::artLayout()
{
    if (art == nullptr || getWidth() <= 0 || getHeight() <= 0)
        return;

    auto wanted = stage::layout (art->catalogue(), engine);
    auto* display = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto scale = (float) ((display != nullptr ? display->scale : 1.0) * Component::getApproximateScaleFactorForComponent (this));
    const auto bandChanged = wanted != pieces;
    const auto sizeChanged = askedSize != getLocalBounds() || ! approximatelyEqual (askedScale, scale);
    pieces = std::move (wanted);

    if (sizeChanged && shownFrame != nullptr && askedScale > 0.0f)
    {
        // resizing: the last picture is stretched, and the sharp one is asked for once the size has settled (P1)
        askedSize = getLocalBounds();
        askedScale = scale;
        resizedAt = Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }
    else if (sizeChanged || bandChanged)
    {
        askedSize = getLocalBounds();
        askedScale = scale;
        resizedAt = 0.0;
        art->request (pieces, roundToInt (getWidth() * scale), roundToInt (getHeight() * scale), scale, currentCrop());
    }

    layoutTags();
    repaint();
}

void RoomComponent::artTimer()
{
    const auto now = Time::getMillisecondCounterHiRes();
    auto busy = false;

    if (resizedAt > 0.0)
    {
        if (now - resizedAt >= settleMs)
        {
            resizedAt = 0.0;
            art->request (pieces, roundToInt (askedSize.getWidth() * askedScale), roundToInt (askedSize.getHeight() * askedScale), askedScale, currentCrop());
        }
        else
        {
            busy = true;
        }
    }

    if (fadingFrame != nullptr)
    {
        if (now - fadeStarted >= fadeMs)
            fadingFrame.reset();
        else
            busy = true;

        repaint();
    }

    for (auto i = flashes.begin(); i != flashes.end();)
    {
        if (now - i->second >= flashMs)
        {
            i = flashes.erase (i);
            repaint();
        }
        else
        {
            busy = true;
            ++i;
        }
    }

    if (! news.empty())
    {
        // the outline begins when the picture on screen has the new gear in it (or after 4 s without one)
        const auto* f = asFrame (shownFrame);

        if (newsStarted <= 0.0 && ((f != nullptr && f->pieces == pieces && fadingFrame == nullptr) || now - newsAsked > 4000.0))
            newsStarted = now;

        if (newsStarted > 0.0 && now - newsStarted >= newsMs)
            news.clear();
        else
            busy = true;

        repaint();
    }

    if (! busy)
        stopTimer();
}

void RoomComponent::lookAway()
{
    news.clear();

    if (! std::exchange (away, true))
        leftWith = pieces;
}

void RoomComponent::lookAgain()
{
    if (! std::exchange (away, false) || art == nullptr)
        return;

    for (auto& p : pieces)
        if (! p.house && p.memberId != 0 && std::find (leftWith.begin(), leftWith.end(), p) == leftWith.end())
            news.push_back (p);

    newsStarted = 0.0;
    newsAsked = Time::getMillisecondCounterHiRes();

    if (! news.empty())
        startTimerHz (30);
}

void RoomComponent::flashTag (int ownerId)
{
    if (art == nullptr || systemReducesMotion())
        return;

    flashes[ownerId] = Time::getMillisecondCounterHiRes();
    startTimerHz (30);
    repaint();
}

void RoomComponent::lightPlaces (const StringArray& places, const String& chosen, const String& label)
{
    if (litPlaces == places && litChosen == chosen && litLabel == label)
        return;

    litPlaces = places;
    litChosen = chosen;
    litLabel = label;
    repaint();
}

void RoomComponent::lightMenuPlace (int ownerId, const String& place)
{
    if (menuOwner == ownerId && menuPlace == place)
        return;

    menuOwner = ownerId;
    menuPlace = place;
    repaint();
}

//==============================================================================
void RoomComponent::layoutTags()
{
    tags.clear();

    if (art == nullptr)
        return;

    const auto& cat = art->catalogue();
    const auto crop = currentCrop();
    const auto k = (float) ((double) getWidth() / crop.getWidth());
    const auto grow = jmax (1.0f, (float) cat.safe.getWidth() * k / 816.0f);   // tags may widen as the room grows (P2: limits are for the smallest room)

    for (auto* m : engine.members)
    {
        if (m->ownerId != 0 || m->station.isEmpty())
            continue;

        auto* place = cat.place (m->station);

        if (place == nullptr)
            continue;

        const auto hasDot = warningOf != nullptr && ! warningOf (m->id).isTransparent();
        const auto textW = (float) GlyphArrangement::getStringWidthInt (tagFont(), m->name);
        const auto w = jmin (place->tagWidthPt * grow, tagStripe + tagPad + textW + (hasDot ? 4.0f + tagDot : 0.0f) + tagPad);
        auto anchor = masterToView (place->tagAnchor);
        Rectangle<float> box;

        // A tag never stands on empty floor below its player's gear (QA's six players, 2026-12-11): a front place's anchor
        // is set for a singer's microphone, far forward, and a guitarist's stand, amp and board stand further back. Then
        // it goes up to the bottom of what is drawn there, as at every other place.
        if (! place->tagFloats)
        {
            auto lowest = -1;

            for (auto& p : pieces)   // (what is asked to be drawn: the tag is laid out before the picture comes)
                if (p.ownerId == m->id && ! p.house && ! p.spot.endsWith (".lead"))
                    if (auto* l = cat.layer (p.spot, p.item))
                        lowest = jmax (lowest, l->box.getBottom());

            if (lowest > 0 && place->tagAnchor.y > (float) lowest + 20.0f * cat.masterPerPt)
                anchor = masterToView (Point<float> (place->tagAnchor.x, (float) lowest));
        }

        if (place->tagFloats)   // its bottom stands 6 pt above the gear's top, whatever the room's size (the anchor is for the smallest room)
        {
            const auto gearTop = masterToView (Point<float> (place->tagAnchor.x, place->tagAnchor.y + (floatGap + tickLength) * cat.masterPerPt)).y;
            box = { anchor.x - w * 0.5f, gearTop - floatGap - tickLength - tagHeight, w, tagHeight };
        }
        else
        {
            box = Rectangle<float> (w, tagHeight).withCentre (anchor);
        }

        tags.push_back ({ m->id, m->station, box, place->tagFloats, m->name });
    }

    // nearest place last (drawn over, and found first): by how far down the picture its tag stands
    std::stable_sort (tags.begin(), tags.end(), [&cat] (const Tag& a, const Tag& b)
    {
        return cat.place (a.place)->tagAnchor.y < cat.place (b.place)->tagAnchor.y;
    });

    layoutPlaceElements();
}

//==============================================================================
RoomComponent::Hit RoomComponent::hitAt (Point<float> p) const
{
    Hit hit;

    if (art == nullptr)
        return hit;

    for (auto t = tags.rbegin(); t != tags.rend(); ++t)
        if (t->box.contains (p))
        {
            hit.ownerId = t->ownerId;
            hit.tag = true;

            if (auto* o = engine.find (t->ownerId))
                if (auto* live = engine.activeInstrument (*o))
                    hit.memberId = live->id;

            if (hit.memberId == 0)
                hit.memberId = t->ownerId;

            return hit;
        }

    const auto crop = currentCrop();
    const auto k = (double) getWidth() / crop.getWidth();
    const Point<double> mp (crop.getX() + p.x / k, crop.getY() + p.y / k);

    if (auto* f = asFrame (shownFrame))
        for (int i = (int) f->pieces.size(); --i >= 0;)
        {
            const auto& piece = f->pieces[(size_t) i];
            auto* mask = art->hitMask (piece.spot, piece.item);

            if (mask == nullptr || ! mask->hits (mp, 127))
                continue;

            if (piece.ownerId != 0)   // a player's gear, or the room's own gear at their place: them
            {
                if (engine.find (piece.ownerId) == nullptr)
                    continue;

                hit.ownerId = piece.ownerId;
                hit.memberId = piece.memberId != 0 && engine.find (piece.memberId) != nullptr ? piece.memberId : piece.ownerId;
                hit.piece = i;
                return hit;
            }

            if (piece.station != "v" && engine.playerAt (piece.station) == nullptr)   // the room's own gear at a free place: the place
            {
                hit.freePlace = piece.station;
                hit.piece = i;
                return hit;
            }
        }

    for (auto& place : art->catalogue().places)
        if (engine.playerAt (place.id) == nullptr)
            if (auto* mask = art->floorMask (place.id); mask != nullptr && mask->hits (mp, 64))
            {
                hit.freePlace = place.id;
                return hit;
            }

    return hit;
}

bool RoomComponent::acceptsDrop (int ownerId, const String& place, int* swapWith) const
{
    auto* o = engine.find (ownerId);

    if (o == nullptr || place.isEmpty())
        return false;

    Member* other = nullptr;
    const auto ok = engine.canSetStation (*o, place, &other) == stage::Move::ok;

    if (swapWith != nullptr)
        *swapWith = ok && other != nullptr ? other->id : 0;

    return ok;
}

void RoomComponent::pointAt (Point<float> p)
{
    const auto hit = hitAt (p);
    const auto adding = canAdd == nullptr || canAdd();
    const auto freePlace = adding ? hit.freePlace : String();
    String name, text;

    if (hit.ownerId != 0)
    {
        auto* o = engine.find (hit.ownerId);
        auto* m = engine.find (hit.memberId);
        const auto place = o != nullptr ? Engine::placeName (o->station) : String();
        const auto* piece = hit.piece >= 0 && asFrame (shownFrame) != nullptr ? &asFrame (shownFrame)->pieces[(size_t) hit.piece] : nullptr;
        const auto* spot = piece != nullptr ? art->catalogue().spot (piece->spot) : nullptr;

        if (o == nullptr)
        {
        }
        else if (hit.tag)
        {
            name = o->name + ".";
            text = "Stands at " + place + "." + dot + clickHint + dot + dragHint;
        }
        else if (piece != nullptr && piece->house)
        {
            name = o->name + "'s place, " + place + ".";
            text = "The room's own " + houseWords (spot != nullptr ? spot->kind : String()) + "." + dot + clickHint;
        }
        else if (spot != nullptr && spot->kind == "amp" && m != nullptr)
        {
            name = o->name + "'s amp.";   // (the help line sets name and words apart: the name is a sentence of its own)
            text = "For their " + engine.instrumentName (*m).toLowerCase() + (m->standby ? ", on standby." : ", the live one.") + dot + clickHint + dot + dragHint;
        }
        else if (piece != nullptr && piece->group.isNotEmpty() && m != nullptr && looks::rigOf (*m).boardIsPicture)   // (the board, or any of its loose pedals)
        {
            name = o->name + "'s pedals (just a picture).";   // (Design/03-stage.md V11: part of the player, as any of their gear)
            text = "Stands at " + place + "." + dot + clickHint + dot + dragHint;
        }
        else if (m != nullptr)
        {
            name = o->name + "'s " + engine.instrumentName (*m) + ".";
            text = "Stands at " + place + "." + dot + clickHint + dot + dragHint;
        }
    }
    else if (hit.freePlace.isNotEmpty())
    {
        auto* place = art->catalogue().place (hit.freePlace);
        name = (place != nullptr ? place->name : hit.freePlace) + ".";
        text = adding ? (place != nullptr && place->kind == stage::Kind::drum ? "Free: a place for a drummer." + dot + "Click: add a drummer here"
                                                                                  : "Free. Anyone but a drummer can stand here." + dot + "Click: add a player here")
                      : String ("Not while recording: press Stop first.");
    }
    else
    {
        name = "The room.";
        text = selectedId != 0 ? "Click: deselect" : "Click a player: their gear. Double-click: their sound.";
    }

    if (hoverOwner != hit.ownerId && onPoint != nullptr)
        onPoint (hit.ownerId);

    const auto changed = hoverOwner != hit.ownerId || hoverMember != hit.memberId || hoverPiece != hit.piece || hoverFree != freePlace;
    hoverOwner = hit.ownerId;
    hoverMember = hit.memberId;
    hoverPiece = hit.piece;
    hoverFree = freePlace;
    hoverId = hit.ownerId;
    ui::setHelp (*this, name, text);
    setMouseCursor (hit.ownerId != 0 || freePlace.isNotEmpty() ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    if (changed)
        repaint();
}

//==============================================================================
void RoomComponent::artMouseDown (const MouseEvent& e)
{
    const auto hit = hitAt (e.position);
    downOwner = hit.ownerId;
    downMember = hit.memberId;
    downFree = (canAdd == nullptr || canAdd()) ? hit.freePlace : String();
    dragOwner = 0;
    dragStarted = false;

    if (e.mods.isPopupMenu())
    {
        if (hit.ownerId != 0 && onContextMenu != nullptr)
            onContextMenu (hit.memberId, this);

        downOwner = 0;
        return;
    }

    if (hit.ownerId != 0)
        dragOwner = hit.ownerId;
}

void RoomComponent::artMouseDrag (const MouseEvent& e)
{
    if (dragOwner == 0 || (! dragStarted && e.getDistanceFromDragStart() < 4))
        return;

    // (nothing is selected as the drag starts, nor on the drop: only a plain click opens Gear; owner, 2026-12-11)
    dragStarted = true;

    dragTo (e.position);
}

void RoomComponent::artMouseUp (const MouseEvent& e)
{
    if (dragging())
    {
        const auto owner = dragOwner;
        const auto target = dragTarget;
        dragOwner = 0;
        dragStarted = false;
        dragTarget = {};
        dragSwap = 0;
        repaint();

        if (target.isNotEmpty() && onMoveTo != nullptr)
            onMoveTo (owner, target);

        // (a drag only moves: nothing is selected and Gear does not open, the owner's word of 2026-12-11; a click
        //  without movement is the way to Gear)
        pointAt (e.position);
        return;
    }

    dragOwner = 0;

    if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() >= 4)
        return;

    if (downOwner != 0)
        pick (downMember);
    else if (downFree.isNotEmpty() && onOffer != nullptr)
        onOffer (downFree);
    else
        pick (0);
}

void RoomComponent::mouseDoubleClick (const MouseEvent& e)
{
    if (art == nullptr || e.mods.isPopupMenu())
        return;

    const auto hit = hitAt (e.position);

    if (hit.ownerId != 0 && ! hit.tag && onActivate != nullptr)
        if (auto* m = engine.find (hit.memberId); m != nullptr && m->type != InstrumentType::vocals)
            onActivate (hit.memberId, this);
}

void RoomComponent::cancelDrag()
{
    dragOwner = 0;
    dragStarted = false;
    dragTarget = {};
    dragSwap = 0;
    repaint();
}

void RoomComponent::dragTo (Point<float> p)
{
    dragAt = p;
    String target;

    // the place whose patch is under the pointer; failing that, the nearest that takes them, within 60 pt of its tag
    const auto crop = currentCrop();
    const auto k = (double) getWidth() / crop.getWidth();
    const Point<double> mp (crop.getX() + p.x / k, crop.getY() + p.y / k);
    String under;

    // over their own gear: back where they stand, nothing targeted (a drop there leaves them; nearer floor patches
    // behind a mic stand do not count)
    auto onOwn = false;

    if (auto* f = asFrame (shownFrame))
        for (auto& piece : f->pieces)
            if (piece.ownerId == dragOwner && ! piece.house)
                if (auto* mask = art->hitMask (piece.spot, piece.item); mask != nullptr && mask->hits (mp, 127))
                    onOwn = true;

    for (auto& place : art->catalogue().places)
        if (auto* mask = art->floorMask (place.id); ! onOwn && mask != nullptr && mask->hits (mp, 64))
            under = place.id;

    // no patch there (or none in this catalogue): the place whose gear is under the pointer, nearest first
    if (under.isEmpty() && ! onOwn)
        if (auto* f = asFrame (shownFrame))
            for (int i = (int) f->pieces.size(); --i >= 0 && under.isEmpty();)
                if (auto* mask = art->hitMask (f->pieces[(size_t) i].spot, f->pieces[(size_t) i].item); mask != nullptr && mask->hits (mp, 127))
                    if (art->catalogue().place (f->pieces[(size_t) i].station) != nullptr)
                        under = f->pieces[(size_t) i].station;

    if (acceptsDrop (dragOwner, under))
    {
        target = under;
    }
    else if (! onOwn)
    {
        auto best = snapReach;

        for (auto& place : art->catalogue().places)
            if (acceptsDrop (dragOwner, place.id))
                if (const auto d = masterToView (place.tagAnchor).getDistanceFrom (p); d < best)
                {
                    best = d;
                    target = place.id;
                }
    }

    dragTarget = target;
    acceptsDrop (dragOwner, target, &dragSwap);
    auto* o = engine.find (dragOwner);
    String text = "Drop on a lit place.";

    if (target.isNotEmpty())
    {
        auto* other = engine.find (dragSwap);
        text += dot + (other != nullptr ? swapArrow + "Swap with " + other->name : toArrow + Engine::placeName (target));
    }
    else if (under.isNotEmpty() && refusalOf != nullptr && o != nullptr && o->station != under)
    {
        text += dot + refusalOf (dragOwner, under);
    }

    ui::setHelp (*this, o != nullptr ? "Move " + o->name + "." : String(), text + dot + "Escape: cancel");
    repaint();
}

//==============================================================================
void RoomComponent::artPaint (Graphics& g)
{
    g.fillAll (ui::bg0);
    const auto crop = currentCrop();
    const auto k = (double) getWidth() / crop.getWidth();
    const auto& cat = art->catalogue();

    const auto destOf = [&] (const Frame& f)
    {
        return Rectangle<double> ((f.crop.getX() - crop.getX()) * k, (f.crop.getY() - crop.getY()) * k, f.crop.getWidth() * k, f.crop.getHeight() * k).toFloat();
    };

    // a rectangle in a frame's picture pixels, in the room's points
    const auto pictureToView = [&] (const Frame& f, Rectangle<int> r)
    {
        const auto dest = destOf (f);
        const auto px = dest.getWidth() / (float) f.picture.getWidth(), py = dest.getHeight() / (float) f.picture.getHeight();
        return Rectangle<float> (dest.getX() + (float) r.getX() * px, dest.getY() + (float) r.getY() * py, (float) r.getWidth() * px, (float) r.getHeight() * py);
    };

    auto* f = asFrame (shownFrame);

    if (f == nullptr)
        return;   // (until the first composite: the window's grey, never a wrong picture)

    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);

    if (auto* old = asFrame (fadingFrame))
    {
        g.drawImage (old->picture, destOf (*old));
        g.setOpacity ((float) jlimit (0.0, 1.0, (Time::getMillisecondCounterHiRes() - fadeStarted) / fadeMs));
    }

    g.drawImage (f->picture, destOf (*f));
    g.setOpacity (1.0f);

    // where the master's margin runs out, the picture fades into the window's grey over 64 pt (P1)
    {
        const auto plate = masterToView (cat.master.toFloat());
        const auto b = getLocalBounds().toFloat();
        const auto edge = [&] (Rectangle<float> band, Point<float> from, Point<float> to)
        {
            g.setGradientFill (ColourGradient (ui::bg0, from, ui::bg0.withAlpha (0.0f), to, false));
            g.fillRect (band);
        };

        if (plate.getX() > 0.5f)              edge (b.withWidth (plate.getX() + 64.0f), { plate.getX(), 0 }, { plate.getX() + 64.0f, 0 });
        if (plate.getRight() < b.getRight() - 0.5f)  edge (b.withLeft (plate.getRight() - 64.0f), { plate.getRight(), 0 }, { plate.getRight() - 64.0f, 0 });
        if (plate.getY() > 0.5f)              edge (b.withHeight (plate.getY() + 64.0f), { 0, plate.getY() }, { 0, plate.getY() + 64.0f });
        if (plate.getBottom() < b.getBottom() - 0.5f) edge (b.withTop (plate.getBottom() - 64.0f), { 0, plate.getBottom() }, { 0, plate.getBottom() - 64.0f });

        g.setColour (ui::bg0);
        g.fillRect (b.withRight (plate.getX()));
        g.fillRect (b.withLeft (plate.getRight()));
        g.fillRect (b.withBottom (plate.getY()));
        g.fillRect (b.withTop (plate.getBottom()));
    }

    // the floor patches: a free place under the pointer; the places a drag, Stands at or the Add player sheet would use (P4, P6)
    enum class Edge { none, thin, wide, dashed };
    const auto patch = [&] (const String& place, float light, Edge edge, Colour edgeColour)
    {
        const auto found = f->patches.find (place);

        if (found == f->patches.end())
            return;

        const auto& p = found->second;
        const auto area = pictureToView (*f, p.area);

        if (light > 0.0f)
        {
            g.setColour (Colours::white.withAlpha (light));
            g.drawImage (p.fill, area, RectanglePlacement::stretchToFit, true);
        }

        const auto& ring = edge == Edge::thin ? p.edge : edge == Edge::wide ? p.wide : edge == Edge::dashed ? p.dashed : Image();

        if (ring.isValid())
        {
            g.setColour (edgeColour);
            g.drawImage (ring, area, RectanglePlacement::stretchToFit, true);
        }
    };

    const auto rim = ui::text1.withAlpha (0.85f);
    auto* dragged = dragging() ? engine.find (dragOwner) : nullptr;
    auto* menuPlayer = menuOwner != 0 ? engine.find (menuOwner) : nullptr;
    int swapOutline = 0;

    if (dragged != nullptr)
    {
        for (auto& place : cat.places)
            if (place.id != dragTarget && acceptsDrop (dragOwner, place.id))
                patch (place.id, 0.14f, Edge::thin, rim);

        patch (dragged->station, 0.0f, Edge::dashed, ui::sel);

        if (dragTarget.isNotEmpty())
            patch (dragTarget, 0.26f, Edge::wide, ui::sel);

        swapOutline = dragSwap;
    }
    else if (menuPlayer != nullptr)
    {
        patch (menuPlayer->station, 0.0f, Edge::dashed, ui::sel);

        if (menuPlace.isNotEmpty() && acceptsDrop (menuOwner, menuPlace, &swapOutline))
            patch (menuPlace, 0.26f, Edge::wide, ui::sel);
    }
    else if (! litPlaces.isEmpty())
    {
        for (auto& place : litPlaces)
            if (place != litChosen)
                patch (place, 0.14f, Edge::thin, rim);

        patch (litChosen, 0.26f, Edge::wide, ui::sel);
    }
    else if (hoverFree.isNotEmpty())
    {
        patch (hoverFree, 0.18f, Edge::thin, rim);
    }

    // while dragging, the places that would take them, by their gear (M2: the full catalogue has no floor patches yet)
    const auto takes = dragTakes();

    // the outlines, from each piece's own shape, over nearer gear too (P1)
    for (size_t i = 0; i < f->pieces.size() && i < f->outlines.size(); ++i)
    {
        const auto& piece = f->pieces[i];
        const auto& o = f->outlines[i];
        const auto own = ! piece.house && piece.memberId != 0;
        const Image* ring = nullptr;
        Colour colour;

        if (dragged != nullptr && takes.contains (piece.station) && piece.ownerId != dragOwner)
        {
            // a place they could go: 1 pt; the one they would go to now: 2 pt, selection colour
            const auto target = piece.station == dragTarget;
            ring = target ? &o.thick : &o.thin;
            colour = target ? ui::sel : ui::text2;
        }
        else if (own && (piece.ownerId == selectedId || (dragged != nullptr && piece.ownerId == dragOwner)))
        {
            const auto chosen = dragged != nullptr ? downMember : selectedMemberId;   // (while dragging: the piece in hand)
            const auto instrument = chosen != 0 && piece.memberId == chosen;
            ring = instrument ? &o.thick : &o.thin;
            colour = ui::sel;   // (the player's other gear at 100%: at 50% it was lost on the wood, beginner-advocate 2026-12-09)
        }
        else if (own && piece.ownerId != 0 && (piece.ownerId == hoverOwner || piece.ownerId == swapOutline))
        {
            ring = &o.thin;
            colour = ui::text2;
        }
        else if (piece.house && piece.ownerId == 0 && piece.station == hoverFree && dragged == nullptr)
        {
            ring = &o.thin;
            colour = ui::text2;
        }

        if (dragged == nullptr && newsStarted > 0.0 && std::find (news.begin(), news.end(), piece) != news.end())
        {
            ring = &o.thick;
            colour = Colours::white.withAlpha ((float) jlimit (0.0, 1.0, 1.0 - (Time::getMillisecondCounterHiRes() - newsStarted) / newsMs));
        }

        if (ring != nullptr && ring->isValid())
        {
            g.setColour (colour);
            g.drawImage (*ring, pictureToView (*f, o.area), RectanglePlacement::stretchToFit, true);
        }
    }

    // the name tags, nearest last (P2)
    const auto now = Time::getMillisecondCounterHiRes();

    for (auto& t : tags)
    {
        const auto selected = t.ownerId == selectedId;
        const auto lit = t.ownerId == hoverOwner || flashes.count (t.ownerId) > 0;
        const auto ground = selected ? ui::bg5 : lit ? ui::bg4 : ui::bg2.withAlpha (0.9f);
        auto box = t.box;

        if (t.floats)   // the tick under its middle, pointing down to the gear
        {
            Path tick;
            const auto c = box.getCentreX();
            tick.addTriangle (c - 4.0f, box.getBottom() - 0.5f, c + 4.0f, box.getBottom() - 0.5f, c, box.getBottom() + tickLength);
            g.setColour (ground);
            g.fillPath (tick);
            g.setColour (selected ? ui::sel : ui::lineSoft);
            g.strokePath (tick, PathStrokeType (1.0f));
        }

        g.setColour (ground);
        g.fillRoundedRectangle (box, ui::corner);
        {
            Graphics::ScopedSaveState s (g);
            Path clip;
            clip.addRoundedRectangle (box, ui::corner);
            g.reduceClipRegion (clip);
            g.setColour (identityOf != nullptr ? identityOf (t.ownerId) : ui::text3);
            g.fillRect (box.withWidth (tagStripe));
        }

        g.setColour (selected ? ui::sel : ui::lineSoft);
        g.drawRoundedRectangle (box.reduced (0.5f), ui::corner, 1.0f);

        auto text = box.withTrimmedLeft (tagStripe + tagPad).withTrimmedRight (tagPad);
        const auto warn = warningOf != nullptr ? warningOf (t.ownerId) : Colours::transparentBlack;

        if (! warn.isTransparent())
        {
            g.setColour (warn);
            g.fillEllipse (Rectangle<float> (tagDot, tagDot).withCentre ({ text.getRight() - tagDot * 0.5f, text.getCentreY() }));
            text.removeFromRight (tagDot + 4.0f);
        }

        g.setColour (ui::text1);
        g.setFont (tagFont());
        g.drawText (t.text, text, Justification::centredLeft, true);
    }

    ignoreUnused (now);

    // the offer at a free place: a pill where its tag would be, "+ Add a ... here" (or the Add player sheet's player's name)
    const auto offer = [&] (const String& placeId, const String& words, bool withPlus = true)
    {
        auto* place = cat.place (placeId);

        if (place == nullptr || words.isEmpty())
            return;

        const auto font = ui::small();
        const auto w = 8.0f + (withPlus ? 10.0f + 6.0f : 0.0f) + (float) GlyphArrangement::getStringWidthInt (font, words) + 8.0f;
        const auto anchor = masterToView (place->tagAnchor);
        auto box = place->tagFloats ? Rectangle<float> (anchor.x - w * 0.5f, masterToView (Point<float> (place->tagAnchor.x, place->tagAnchor.y + (floatGap + tickLength) * cat.masterPerPt)).y - floatGap - tickLength - 20.0f, w, 20.0f)
                                    : Rectangle<float> (w, 20.0f).withCentre (anchor);
        box = box.constrainedWithin (getLocalBounds().toFloat().reduced (4.0f));
        g.setColour (ui::bg3.withAlpha (0.94f));
        g.fillRoundedRectangle (box, 10.0f);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (box.reduced (0.5f), 10.0f, 1.0f);
        auto r = box.withTrimmedLeft (8.0f);
        g.setColour (ui::text1);

        if (withPlus)
        {
            const auto plus = r.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 10.0f);
            g.fillRect (plus.withSizeKeepingCentre (10.0f, 1.5f));
            g.fillRect (plus.withSizeKeepingCentre (1.5f, 10.0f));
            r.removeFromLeft (6.0f);
        }

        g.setFont (font);
        g.drawText (words, r, Justification::centredLeft, false);
    };

    // while dragging, a free place with no gear of its own (a front mic) shows its name, so there is something to drop on
    // ("Front right", no plus: a move adds nobody; owner's answer, 2026-12-09). The targeted one gives way to the
    // drag's own label, "Vocalist -> Front right", which stands at the same point.
    for (auto& id : dragOffers())
        if (auto* place = cat.place (id); place != nullptr && id != dragTarget)
            offer (id, place->name, false);

    if (dragged == nullptr && menuPlayer == nullptr)
    {
        if (! litPlaces.isEmpty() && litChosen.isNotEmpty())
            offer (litChosen, litLabel);
        else if (hoverFree.isNotEmpty())
            if (auto* place = cat.place (hoverFree))
                offer (hoverFree, offerWords (place->kind));
    }

    // the keyboard's focus on an occupied place: a focus ring around its tag (P11; a free place shows its patch and offer)
    if (focusedPlace.isNotEmpty() && hasKeyboardFocus (false) && dragged == nullptr)
        for (auto& t : tags)
            if (t.place == focusedPlace)
            {
                g.setColour (ui::sel);
                g.drawRoundedRectangle (t.box.expanded (2.5f), ui::corner + 2.0f, 2.0f);
            }

    // while dragging: a copy of their tag follows the pointer, lifted, with the result added (P6)
    if (dragged != nullptr)
    {
        String words = dragged->name;

        if (dragTarget.isNotEmpty())
        {
            auto* other = engine.find (dragSwap);
            words += "  " + (other != nullptr ? swapArrow + "Swap with " + other->name : toArrow + Engine::placeName (dragTarget));
        }

        const auto w = tagStripe + tagPad + (float) GlyphArrangement::getStringWidthInt (tagFont(), words) + tagPad;
        const auto box = Rectangle<float> (w, tagHeight).withPosition (dragAt.x + 10.0f, dragAt.y + 12.0f);
        DropShadow (Colours::black.withAlpha (0.5f), 10, { 0, 3 }).drawForRectangle (g, box.getSmallestIntegerContainer());
        g.setColour (ui::bg4);
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (identityOf != nullptr ? identityOf (dragOwner) : ui::text3);
        g.fillRect (box.withWidth (tagStripe));
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (box.reduced (0.5f), ui::corner, 1.0f);
        g.setColour (ui::text1);
        g.setFont (tagFont());
        g.drawText (words, box.withTrimmedLeft (tagStripe + tagPad), Justification::centredLeft, false);
    }
}

//==============================================================================
var RoomComponent::describe() const
{
    auto* o = new DynamicObject();

   #if JUCE_WINDOWS
    // (the copy's memory, with pictures or without: Windows' footprint and two more, docs/windows-port-plan.md 2.3.1
    //  point 5: the private commit and its peak, the graphics card's. Tests/stage_still.py reads them here)
    o->setProperty ("footprintMB", (double) stage::footprint() / 1048576.0);
    o->setProperty ("commitMB", (double) platform::privateCommit() / 1048576.0);
    o->setProperty ("peakCommitMB", (double) platform::peakPrivateCommit() / 1048576.0);
    o->setProperty ("cardMB", (double) platform::graphicsMemory() / 1048576.0);
   #endif

    if (art == nullptr)
        return var (o);

    const auto rect = [] (Rectangle<float> r)
    {
        auto* x = new DynamicObject();
        x->setProperty ("x", r.getX()); x->setProperty ("y", r.getY()); x->setProperty ("w", r.getWidth()); x->setProperty ("h", r.getHeight());
        return var (x);
    };

    const auto crop = currentCrop();
    const auto& cat = art->catalogue();
    o->setProperty ("crop", rect (crop.toFloat()));
    o->setProperty ("master", rect (cat.master.toFloat()));
    o->setProperty ("safeShown", rect (masterToView (cat.safe.toFloat())));
    o->setProperty ("busy", art->busy() || resizedAt > 0.0);
    o->setProperty ("footprintMB", (double) stage::footprint() / 1048576.0);

    if (auto* f = asFrame (shownFrame))
    {
        auto* fr = new DynamicObject();
        fr->setProperty ("w", f->picture.getWidth());
        fr->setProperty ("h", f->picture.getHeight());
        fr->setProperty ("scale", f->scale);
        fr->setProperty ("crop", rect (f->crop.toFloat()));
        fr->setProperty ("ms", f->ms);
        fr->setProperty ("baseMs", f->baseMs);
        fr->setProperty ("scaledMB", (double) f->scaledBytes / 1048576.0);
        fr->setProperty ("decoded", f->decoded);
        fr->setProperty ("cacheMB", (double) f->cacheBytes / 1048576.0);
        fr->setProperty ("baseMB", (double) f->baseBytes / 1048576.0);
        fr->setProperty ("pictureMB", (double) f->pictureBytes / 1048576.0);
        fr->setProperty ("outlineMB", (double) f->outlineBytes / 1048576.0);
        fr->setProperty ("maskMB", (double) f->maskBytes / 1048576.0);
        fr->setProperty ("missing", f->missing);
        fr->setProperty ("current", f->crop == crop && f->pieces == pieces);
        o->setProperty ("frame", var (fr));
    }

    Array<var> list;

    for (auto& p : pieces)
    {
        auto* x = new DynamicObject();
        x->setProperty ("spot", p.spot);
        x->setProperty ("item", p.item);
        x->setProperty ("place", p.station);
        x->setProperty ("owner", p.ownerId);
        x->setProperty ("member", p.memberId);
        x->setProperty ("house", p.house);

        if (p.group.isNotEmpty())   // (a board and its loose pedals, and a pedal's paint: docs/room-pedals-plan.md section 8)
            x->setProperty ("group", p.group);

        if (! p.paint.isTransparent())
            x->setProperty ("paint", "#" + p.paint.toDisplayString (false));

        x->setProperty ("news", newsStarted > 0.0 && std::find (news.begin(), news.end(), p) != news.end());

        if (p.wanted.isNotEmpty())
            x->setProperty ("wanted", p.wanted);

        if (auto* info = cat.layer (p.spot, p.item))
            x->setProperty ("rect", rect (masterToView (info->box.toFloat())));

        list.add (var (x));
    }

    o->setProperty ("pieces", list);
    Array<var> tagList;

    for (auto& t : tags)
    {
        auto* x = new DynamicObject();
        x->setProperty ("owner", t.ownerId);
        x->setProperty ("place", t.place);
        x->setProperty ("text", t.text);
        x->setProperty ("floats", t.floats);
        x->setProperty ("rect", rect (t.box));
        x->setProperty ("flash", flashes.count (t.ownerId) > 0);
        tagList.add (var (x));
    }

    o->setProperty ("tags", tagList);
    Array<var> places;

    for (auto& p : cat.places)
    {
        auto* x = new DynamicObject();
        x->setProperty ("id", p.id);
        x->setProperty ("name", p.name);
        x->setProperty ("free", engine.playerAt (p.id) == nullptr);
        x->setProperty ("tagAnchor", rect (Rectangle<float> (0, 0, 0, 0).withPosition (masterToView (p.tagAnchor))));
        x->setProperty ("floor", rect (masterToView (p.floorBox.toFloat())));
        places.add (var (x));
    }

    o->setProperty ("places", places);
    o->setProperty ("hoverOwner", hoverOwner);
    o->setProperty ("hoverMember", hoverMember);
    o->setProperty ("hoverFree", hoverFree);
    o->setProperty ("focusedPlace", focusedPlace);
    o->setProperty ("hasFocus", hasKeyboardFocus (false));
    {
        // what VoiceOver is given (P11): the room's group, and its elements in order, with their words
        Array<var> elements;

        for (auto* e : placeElements)
            if (auto* h = e->getAccessibilityHandler())
            {
                auto* x = new DynamicObject();
                x->setProperty ("place", e->getComponentID());
                x->setProperty ("role", h->getRole() == AccessibilityRole::button ? "button" : "other");
                x->setProperty ("title", h->getTitle());
                x->setProperty ("help", h->getHelp());
                x->setProperty ("press", h->getActions().contains (AccessibilityActionType::press));
                x->setProperty ("menu", h->getActions().contains (AccessibilityActionType::showMenu));
                x->setProperty ("parent", h->getParent() != nullptr ? h->getParent()->getTitle() : String());
                elements.add (var (x));
            }

        o->setProperty ("voiceOver", elements);
        auto* own = const_cast<RoomComponent*> (this)->getAccessibilityHandler();
        o->setProperty ("voiceOverGroup", own != nullptr && own->getRole() == AccessibilityRole::group ? own->getTitle() : String());
    }
    o->setProperty ("selected", selectedId);
    o->setProperty ("selectedMember", selectedMemberId);
    o->setProperty ("lit", litPlaces);
    o->setProperty ("litChosen", litChosen);
    o->setProperty ("litLabel", litLabel);
    o->setProperty ("menuOwner", menuOwner);
    o->setProperty ("menuPlace", menuPlace);
    o->setProperty ("dragging", dragging());
    o->setProperty ("dragTarget", dragTarget);
    o->setProperty ("dragSwap", dragSwap);
    o->setProperty ("dragTakes", dragTakes());
    o->setProperty ("dragOffers", dragOffers());
    o->setProperty ("helpName", getProperties()[ui::helpNameId].toString());
    o->setProperty ("help", getProperties()[ui::helpTextId].toString());
    return var (o);
}

String RoomComponent::artTest (const StringArray& w)
{
    if (art == nullptr)
        return "no art: this copy has no catalogue that fits its places";

    // room point <x> <y>: as if the pointer rested there (room coordinates)
    if (w[1] == "point" && w.size() >= 4)
    {
        pointAt ({ w[2].getFloatValue(), w[3].getFloatValue() });
        return {};
    }

    // room cache <MB>: the decoded-layer budget (to measure what it costs)
    if (w[1] == "cache" && w.size() >= 3)
    {
        art->cacheLimit = (int64) (w[2].getDoubleValue() * 1048576.0);
        return {};
    }

    // room key <description>: a key as the room gets it with the keyboard focus on it (Tab, shift + Tab, return, space).
    // (The focus is not grabbed: a test copy's window is not the key window, and asking for it there only loses the place.)
    if (w[1] == "key")
    {
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 2));
        return key.isValid() && keyPressed (key) ? String() : "key not taken by the room: " + w.joinIntoString (" ", 2);
    }

    // room items <file>: every item id the room can ask the catalogue for, one a line
    if (w[1] == "items" && w.size() >= 3)
    {
        File (w[2]).replaceWithText (stage::everyItemAsked().joinIntoString ("\n"));
        return {};
    }

    // room again: the same band composited once more (memory: does the footprint climb over repeated composites?)
    if (w[1] == "again")
    {
        art->request (pieces, roundToInt (getWidth() * askedScale), roundToInt (getHeight() * askedScale), askedScale, currentCrop());
        return {};
    }

    // room rest: this room lets go of all but its last frame, as when the other room is asked or after 10 s (the next
    // composite is then a first picture with nothing kept: its time is a room's coming back from rest)
    if (w[1] == "rest")
    {
        art->rest();
        return {};
    }

    // room picture <file.png>: the composite in view, pixel for pixel (to hold one build's picture against another's)
    if (w[1] == "picture" && w.size() >= 3)
    {
        auto* f = asFrame (shownFrame);

        if (f == nullptr)
            return "room picture: no composite yet";

        const File file (w.joinIntoString (" ", 2));
        file.deleteFile();
        FileOutputStream out (file);
        return out.openedOk() && PNGImageFormat().writeImageToStream (f->picture, out) ? String() : "room picture: could not write " + file.getFullPathName();
    }

    // room paint <n> <file.json>: the same band composited once more, the time of the first paint that draws it (its
    // picture loaded for drawing: on Windows, onto the graphics card), then, once its fade is over, n repaints of the room
    // as it stands, one at each of the screen's frames; the figures are written to the file when the last is done
    if (w[1] == "paint" && w.size() >= 4)
    {
        paintTimes = {};
        paintTimes.wanted = jmax (1, w[2].getIntValue());
        paintTimes.out = File (w.joinIntoString (" ", 3));
        paintTimes.out.deleteFile();
        paintTimes.shown = shownFrame.get();
        art->request (pieces, roundToInt (getWidth() * askedScale), roundToInt (getHeight() * askedScale), askedScale, currentCrop());
        return {};
    }

    return "room: point <x> <y> | cache <MB> | key <key> | items <file> | again | rest | picture <file.png> | paint <n> <file.json>";
}

void RoomComponent::paintTimed (double startedMs)
{
    const auto took = Time::getMillisecondCounterHiRes() - startedMs;
    auto& t = paintTimes;

    if (t.firstMs < 0.0)
    {
        if (shownFrame.get() != t.shown && shownFrame != nullptr)   // (the new frame's first paint)
        {
            t.firstMs = took;
            t.fadeInFirst = fadingFrame != nullptr;
        }

        return;   // (the new frame is not here yet: the paints before it are not counted)
    }

    if (fadingFrame != nullptr)
        return;   // (still fading in: two pictures a paint; the timer repaints until it is over)

    t.ms.push_back (took);

    if ((int) t.ms.size() < t.wanted)
    {
        MessageManager::callAsync ([safe = Component::SafePointer<RoomComponent> (this)] { if (safe != nullptr) safe->repaint(); });
        return;
    }

    auto sorted = t.ms;
    std::sort (sorted.begin(), sorted.end());
    auto* o = new DynamicObject();
    o->setProperty ("firstMs", t.firstMs);
    o->setProperty ("firstWhileFading", t.fadeInFirst);
    o->setProperty ("paints", (int) sorted.size());
    o->setProperty ("middleMs", sorted[sorted.size() / 2]);
    o->setProperty ("worstMs", sorted.back());
    o->setProperty ("bestMs", sorted.front());

    if (auto* f = static_cast<const stage::Art::Frame*> (shownFrame.get()))
    {
        o->setProperty ("w", f->picture.getWidth());
        o->setProperty ("h", f->picture.getHeight());
    }

    o->setProperty ("roomW", getWidth());
    o->setProperty ("roomH", getHeight());
    t.out.replaceWithText (JSON::toString (var (o)));
    t.wanted = 0;
}

Point<float> RoomComponent::standPoint (int ownerId) const
{
    if (art != nullptr)
    {
        for (auto& t : tags)
            if (t.ownerId == ownerId)
                return t.box.getCentre();

        if (auto* o = engine.find (ownerId))
            if (auto* place = art->catalogue().place (o->station))
                return masterToView (place->tagAnchor);

        return { 1.0e6f, 0.0f };
    }

    // the plain room: the order the players were added
    for (int i = 0; i < engine.members.size(); ++i)
        if (engine.members[i]->id == ownerId)
            return { (float) i, 0.0f };

    return { 1.0e6f, 0.0f };
}

Point<int> RoomComponent::bareFloor() const
{
    // from the front of the room back, the middle out: the first point nothing claims
    for (int y = getHeight() - 6; y > getHeight() / 3; y -= 7)
        for (int i = 0; i < getWidth() / 9; ++i)
        {
            const auto x = getWidth() / 2 + (i % 2 == 0 ? 1 : -1) * (i / 2) * 9;
            const auto hit = hitAt ({ (float) x, (float) y });

            if (hit.ownerId == 0 && hit.freePlace.isEmpty() && hit.piece < 0)
                return { x, y };
        }

    return { -1, -1 };
}

//==============================================================================
/*  KEYBOARD AND VOICEOVER (Design/03-stage.md P11). Tab and Shift Tab step through the places in strip order, free ones
    included; past the last (or before the first) the focus moves on to the band strip (or back to the toolbar) as usual.
    An occupied place gets the hover outline and a focus ring on its tag; a free place shows its patch and offer. Return or
    Space selects the player there, or opens Add player for the free place. VoiceOver sees the room as a group "Room" with
    one element per place, in the same order.
*/
StringArray RoomComponent::placesInOrder() const
{
    if (art == nullptr)
        return {};

    struct At { String id; Point<float> p; };
    std::vector<At> all;

    for (auto& place : art->catalogue().places)
    {
        auto p = masterToView (place.tagAnchor);

        for (auto& t : tags)   // (an occupied place: where its tag is, as the strip orders players)
            if (t.place == place.id)
                p = t.box.getCentre();

        all.push_back ({ place.id, p });
    }

    std::stable_sort (all.begin(), all.end(), [] (const At& a, const At& b)
    {
        return std::abs (a.p.x - b.p.x) > 0.5f ? a.p.x < b.p.x : a.p.y > b.p.y;
    });

    StringArray out;

    for (auto& a : all)
        out.add (a.id);

    return out;
}

String RoomComponent::placeDescription (const String& placeId) const
{
    auto* place = stage::plan().find (placeId);   // (the live room's tags and elements say the same words: StageRoomView)

    if (place == nullptr)
        return {};

    if (auto* o = engine.playerAt (placeId))
    {
        // "Yash, Front left. Electric guitar, live. Acoustic guitar, standby. Vocals. Warning: no input chosen."
        String said = o->name + ", " + place->name + ".";

        auto all = engine.instrumentsOf (*o);   // (instruments, then the microphones: "Vocals, live.", a mic is always live)

        if (o->type == InstrumentType::vocals)
            all.add (const_cast<Member*> (o));

        for (auto* m : engine.attachmentsOf (o->id))
            if (m->type == InstrumentType::vocals)
                all.add (m);

        for (auto* m : all)
            said << " " << engine.instrumentName (*m) << (m->standby && m->type != InstrumentType::vocals ? String (", standby") : String (", live")) << ".";

        if (const auto warning = warningTextOf != nullptr ? warningTextOf (o->id) : String(); warning.isNotEmpty())
            said << " Warning: " << warning << ".";

        return said;
    }

    // "Front right, free. Anyone but a drummer can stand here. Add a player here." (beginner-advocate S4)
    const String who = place->isRiser() ? "A place for a drummer." : "Anyone but a drummer can stand here.";
    const String add = place->isRiser() ? " Add a drummer here." : " Add a player here.";
    return place->name + ", free. " + who + ((canAdd == nullptr || canAdd()) ? add : String (" Not while recording."));
}

void RoomComponent::activatePlace (const String& placeId)
{
    if (auto* o = engine.playerAt (placeId))
        pick (o->id);
    else if ((canAdd == nullptr || canAdd()) && onOffer != nullptr)
        onOffer (placeId);
}

void RoomComponent::focusPlace (const String& placeId)
{
    focusedPlace = placeId;
    auto* o = placeId.isNotEmpty() ? engine.playerAt (placeId) : nullptr;
    const auto owner = o != nullptr ? o->id : 0;

    if (hoverOwner != owner && onPoint != nullptr)
        onPoint (owner);

    hoverOwner = hoverId = owner;
    hoverMember = 0;
    hoverPiece = -1;
    hoverFree = o == nullptr && (canAdd == nullptr || canAdd()) ? placeId : String();
    ui::setHelp (*this, placeId.isNotEmpty() ? placeDescription (placeId) : String(), placeId.isEmpty() ? String()
                 : o != nullptr ? String ("Return: select ") + o->name : String ("Return: add a player here"));

    for (auto* e : placeElements)
        if (e->getComponentID() == placeId)
            if (auto* h = e->getAccessibilityHandler())
                h->grabFocus();

    repaint();
}

bool RoomComponent::keyPressed (const KeyPress& key)
{
    if (art == nullptr)
        return false;

    const auto order = placesInOrder();

    if (key.getKeyCode() == KeyPress::tabKey && ! order.isEmpty())
    {
        const auto back = key.getModifiers().isShiftDown();
        const auto at = order.indexOf (focusedPlace);
        const auto next = focusedPlace.isEmpty() ? (back ? order.size() - 1 : 0) : at + (back ? -1 : 1);

        if (! isPositiveAndBelow (next, order.size()))
        {
            focusPlace ({});
            return false;   // (past either end: the focus moves on, as Tab does)
        }

        focusPlace (order[next]);
        return true;
    }

    if ((key == KeyPress::returnKey || key == KeyPress::spaceKey) && focusedPlace.isNotEmpty())
    {
        activatePlace (focusedPlace);
        return true;
    }

    return false;
}

void RoomComponent::focusGained (FocusChangeType cause)
{
    // arriving by Tab: on the first place at once (P11: the room's Tab steps are its places)
    if (cause == focusChangedByTabKey && focusedPlace.isEmpty() && art != nullptr)
        if (const auto order = placesInOrder(); ! order.isEmpty())
            focusPlace (order[0]);
}

void RoomComponent::focusLost (FocusChangeType)
{
    if (focusedPlace.isNotEmpty())
    {
        focusedPlace = {};
        hoverFree = {};
        repaint();
    }
}

namespace
{
/** One place, for VoiceOver: no pixels, no mouse; its words and actions are the room's. */
struct PlaceElement final : public Component
{
    PlaceElement (RoomComponent& r, const String& id)  : room (r)
    {
        setComponentID (id);
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (false);
    }

    std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override
    {
        auto actions = AccessibilityActions().addAction (AccessibilityActionType::press, [this] { room.activatePlace (getComponentID()); });
        auto* o = room.engine.playerAt (getComponentID());

        if (o != nullptr)
        {
            const auto id = o->id;
            actions.addAction (AccessibilityActionType::showMenu, [this, id]
            {
                if (room.onMove != nullptr)
                    room.onMove (id, localAreaToGlobal (getLocalBounds()));
            });
        }

        struct Handler final : public AccessibilityHandler
        {
            Handler (PlaceElement& e, AccessibilityActions a)  : AccessibilityHandler (e, AccessibilityRole::button, std::move (a)), element (e) {}
            String getTitle() const override        { return element.room.placeDescription (element.getComponentID()); }
            String getHelp() const override
            {
                return element.room.engine.playerAt (element.getComponentID()) != nullptr
                         ? String ("Press: select. Show menu: Move (Stands at)") : String ("Press: add player");
            }
            PlaceElement& element;
        };

        return std::make_unique<Handler> (*this, std::move (actions));
    }

    RoomComponent& room;
};
}

void RoomComponent::layoutPlaceElements()
{
    if (art == nullptr)
        return;

    const auto order = placesInOrder();
    auto same = placeElements.size() == order.size();

    for (int i = 0; same && i < order.size(); ++i)
        same = placeElements[i]->getComponentID() == order[i];

    if (! same)
    {
        placeElements.clear();

        for (auto& id : order)
            addAndMakeVisible (placeElements.add (new PlaceElement (*this, id)));
    }

    // each over its tag (an occupied place) or its floor patch (a free one), so VoiceOver's cursor shows where it is
    for (auto* e : placeElements)
    {
        auto area = Rectangle<float>();

        for (auto& t : tags)
            if (t.place == e->getComponentID())
                area = t.box;

        if (area.isEmpty())
            if (auto* place = art->catalogue().place (e->getComponentID()))
                area = masterToView (place->floorBox.toFloat());

        e->setBounds (area.getSmallestIntegerContainer());

        if (auto* h = e->getAccessibilityHandler())
            h->notifyAccessibilityEvent (AccessibilityEvent::titleChanged);
    }
}

std::unique_ptr<AccessibilityHandler> RoomComponent::createAccessibilityHandler()
{
    if (art == nullptr)
        return Component::createAccessibilityHandler();

    struct Handler final : public AccessibilityHandler
    {
        explicit Handler (RoomComponent& r)  : AccessibilityHandler (r, AccessibilityRole::group) {}
        String getTitle() const override   { return "Room"; }
        String getHelp() const override    { return "Every place in the room, in the band strip's order. Tab moves through them"; }
    };

    return std::make_unique<Handler> (*this);
}

std::optional<Point<float>> RoomComponent::placePoint (const String& placeId) const
{
    if (art != nullptr)
        if (auto* place = art->catalogue().place (placeId))
            return masterToView (place->tagAnchor);

    return std::nullopt;
}

StringArray RoomComponent::dragTakes() const
{
    StringArray out;
    auto* dragged = art != nullptr && dragging() ? engine.find (dragOwner) : nullptr;

    if (dragged != nullptr)
        for (auto& place : art->catalogue().places)
            if (place.id != dragged->station && acceptsDrop (dragOwner, place.id))
                out.add (place.id);

    return out;
}

StringArray RoomComponent::dragOffers() const
{
    StringArray out;
    auto* f = asFrame (shownFrame);

    if (f != nullptr)
        for (auto& id : dragTakes())
            if (engine.playerAt (id) == nullptr
                 && std::none_of (f->pieces.begin(), f->pieces.end(), [&id] (const stage::Piece& p) { return p.station == id; }))
                out.add (id);

    return out;
}
