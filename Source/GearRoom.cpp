#include <set>
#include "GearRoom.h"
#include "PlayerNeeds.h"
#include "StageArt.h"
#include "Looks.h"

namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");

/** A spot's box in the safe frame, as fractions of it: where its gear is drawn while there is no picture. Far first. */
struct Spot { const char* id; float x, y, w, h; };
const Spot spots[] { { "eq.stand2", 0.72f, 0.28f, 0.11f, 0.44f }, { "eq.stand3", 0.85f, 0.28f, 0.11f, 0.44f }, { "eq.amp", 0.48f, 0.36f, 0.21f, 0.42f },
                     { "eq.kit", 0.27f, 0.30f, 0.46f, 0.56f }, { "eq.keys", 0.29f, 0.44f, 0.42f, 0.40f }, { "eq.mic2", 0.10f, 0.20f, 0.07f, 0.62f },
                     { "eq.stand", 0.32f, 0.24f, 0.13f, 0.64f }, { "eq.mic", 0.45f, 0.16f, 0.10f, 0.72f } };
}

GearRoom::GearRoom (Engine& e)  : engine (e)
{
    setTitle ("The equipment room");
    setWantsKeyboardFocus (false);

    if (const auto dir = stage::artFolder (stage::Room::equipment); dir != File())
    {
        String error;

        if (auto catalogue = stage::Catalogue::read (dir, error, stage::Room::equipment))
        {
            art = std::make_unique<stage::Art> (std::move (catalogue));
            art->background = ui::bg0;
            art->onReady = [this] { ready(); };
        }
        else
        {
            Logger::writeToLog ("equipment room art: " + error);   // (the plain blocks)
        }
    }
}

//==============================================================================
// THE PICTURE
Rectangle<double> GearRoom::crop() const   { return stage::cropFor (art->catalogue(), getWidth(), getHeight()); }

void GearRoom::ask()
{
    if (art == nullptr || ! isVisible() || getWidth() <= 0 || getHeight() <= 0)   // (one room's pictures at a time: never while the live room shows)
        return;

    auto* m = engine.find (shownId);
    auto wanted = m != nullptr ? stage::layoutEquipment (art->catalogue(), engine, m->ownerId != 0 ? m->ownerId : m->id, shownId) : std::vector<stage::Piece>();
    auto* display = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto scale = (float) ((display != nullptr ? display->scale : 1.0) * Component::getApproximateScaleFactorForComponent (this));

    if (shown != nullptr && wanted == asked && askedSize == getLocalBounds() && approximatelyEqual (askedScale, scale))
        return;

    asked = std::move (wanted);
    askedSize = getLocalBounds();
    askedScale = scale;
    resizedAt = 0.0;
    art->request (asked, roundToInt ((float) getWidth() * scale), roundToInt ((float) getHeight() * scale), scale, crop());
}

void GearRoom::ready()
{
    auto latest = art->latest();

    if (latest == nullptr || latest == shown)
        return;

    const auto now = Time::getMillisecondCounterHiRes();

    // another piece in the same picture fades in over the old one (T4); a new size does not
    if (shown != nullptr && shown->crop == latest->crop && shown->picture.getBounds() == latest->picture.getBounds() && ! systemReducesMotion())
    {
        fading = shown;
        fadeStarted = now;
        startTimerHz (60);
    }

    shown = latest;

    for (auto& [spot, since] : lit)
        if (since <= 0.0)
            since = now;

    repaint();
}

void GearRoom::timerCallback()
{
    const auto now = Time::getMillisecondCounterHiRes();

    if (fading != nullptr)
    {
        if (now - fadeStarted >= fadeMs)
            fading.reset();

        repaint();
    }

    if (resizedAt > 0.0 && now - resizedAt >= settleMs)
    {
        resizedAt = 0.0;
        ask();
    }

    if (fading == nullptr && resizedAt <= 0.0)
        stopTimer();
}

void GearRoom::resized()
{
    if (art == nullptr)
        return;

    if (shown == nullptr)
        return ask();

    resizedAt = Time::getMillisecondCounterHiRes();   // (the last picture is stretched until the size has settled)
    startTimerHz (60);
}

void GearRoom::visibilityChanged()
{
    if (isVisible())
        ask();
}

const stage::Art::Outline* GearRoom::outlineOf (const String& spot) const
{
    if (shown != nullptr)
        for (size_t i = 0; i < shown->pieces.size() && i < shown->outlines.size(); ++i)
            if (shown->pieces[i].spot == spot)
                return &shown->outlines[i];

    return nullptr;
}

void GearRoom::paintPicture (Graphics& g)
{
    g.fillAll (ui::bg0);

    if (shown == nullptr)
        return;

    const auto c = crop();
    const auto k = (double) getWidth() / c.getWidth();
    const auto destOf = [&] (const Frame& f) { return Rectangle<double> ((f.crop.getX() - c.getX()) * k, (f.crop.getY() - c.getY()) * k, f.crop.getWidth() * k, f.crop.getHeight() * k).toFloat(); };
    const auto now = Time::getMillisecondCounterHiRes();
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);

    if (fading != nullptr)
    {
        g.drawImage (fading->picture, destOf (*fading));
        g.setOpacity ((float) jlimit (0.0, 1.0, (now - fadeStarted) / fadeMs));
    }

    const auto dest = destOf (*shown);
    g.drawImage (shown->picture, dest);
    g.setOpacity (1.0f);

    const auto ring = [&] (const String& spot, bool thick, Colour colour)
    {
        if (auto* o = outlineOf (spot))
        {
            const auto px = dest.getWidth() / (float) shown->picture.getWidth(), py = dest.getHeight() / (float) shown->picture.getHeight();
            g.setColour (colour);
            g.drawImage (thick ? o->thick : o->thin, { dest.getX() + (float) o->area.getX() * px, dest.getY() + (float) o->area.getY() * py, (float) o->area.getWidth() * px, (float) o->area.getHeight() * py },
                         RectanglePlacement::stretchToFit, true);
        }
    };

    for (auto& spot : chosenSpots())
        ring (spot, true, ui::text1.withAlpha (0.85f));

    for (auto& spot : ringed())   // (a rig's pedals lit together: each its own outline)
        ring (spot, false, ui::text2);

    if (const auto note = notDrawn(); note.isNotEmpty())
    {
        auto r = getLocalBounds().reduced (14).removeFromBottom (26);
        g.setFont (ui::body());
        r = r.withWidth (jmin (r.getWidth(), GlyphArrangement::getStringWidthInt (g.getCurrentFont(), note) + 20));
        g.setColour (ui::bg0.withAlpha (0.8f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (ui::text2);
        g.drawText (note, r.reduced (10, 0), Justification::centredLeft, true);
    }

    for (auto& [spot, since] : lit)
        if (since > 0.0)
            ring (spot, true, Colours::white.withAlpha ((float) jlimit (0.0, 1.0, 1.0 - (now - since) / litMs)));
}

StringArray GearRoom::chosenSpots() const
{
    // the chosen instrument: outlined, where it is seen (the owner's word of 2026-12-11), when the player has more than one;
    // in the three places and in a catalogue of the one place "eq" alike (the coordinator's word of 2026-12-11)
    StringArray out;

    if (art == nullptr)
        return out;

    const auto more = std::any_of (front.begin(), front.end(), [this] (const Piece& p) { return p.memberId != shownId; });

    if (more)
        for (auto& p : front)
            if (p.memberId == shownId && outlineOf (p.spot) != nullptr)
                out.add (p.spot);

    return out;
}

bool GearRoom::placed() const
{
    return art != nullptr && art->catalogue().spot ("eq2.stand") != nullptr;
}

String GearRoom::notDrawn() const
{
    // the room has three places: a fourth instrument (and their microphone, with three) is not drawn, and is said (the coordinator's YES of 2026-12-11)
    auto* m = engine.find (shownId);

    if (! placed() || m == nullptr)
        return {};

    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;

    if (o == nullptr)
        return {};

    auto list = engine.instrumentsOf (*o);

    if (auto* mic = o->type == InstrumentType::vocals ? o : engine.micOf (o->id))
        list.add (mic);

    StringArray names;

    for (auto* c : list)
        if (std::none_of (front.begin(), front.end(), [c] (const Piece& p) { return p.memberId == c->id; }))
            names.add (engine.instrumentName (*c));

    return names.isEmpty() ? String() : "Not shown in the equipment room: " + names.joinIntoString (", ") + ". Choose it on the right.";
}

std::vector<GearRoom::Piece> GearRoom::pieces() const
{
    std::vector<Piece> out;
    auto* m = engine.find (shownId);

    if (m == nullptr)
        return out;

    const auto ownerId = m->ownerId != 0 ? m->ownerId : m->id;

    if (art != nullptr)
    {
        for (auto& p : stage::layoutEquipment (art->catalogue(), engine, ownerId, shownId))
            if (p.memberId != 0)   // (the leads are nothing to point at)
            {
                auto* c = engine.find (p.memberId);
                const auto picture = c != nullptr && p.group.isNotEmpty() && looks::rigOf (*c).boardIsPicture;   // (the board, or its pedals)
                out.push_back ({ p.spot, p.item, p.memberId, p.memberId == shownId && ! p.spot.endsWith (".stand"), picture, p.group });
            }

        return out;
    }

    const auto stringed = [] (const Member& c) { return c.type == InstrumentType::guitar || c.type == InstrumentType::bass; };
    auto others = 0;

    for (auto* c : engine.members)
        if (c != m && (c->id == ownerId || c->ownerId == ownerId))
        {
            if (stringed (*c) && others < 2)
                out.push_back ({ others++ == 0 ? "eq.stand2" : "eq.stand3", stage::itemFor (*c), c->id, false });
            else if (c->type == InstrumentType::vocals && ! c->source && m->type != InstrumentType::vocals)
                out.push_back ({ "eq.mic2", stage::itemFor (*c), c->id, false });
        }

    if (stringed (*m))
    {
        // the amp its rig has (looks::rigOf: any plugin, its first picture, which names the block); a plain one, to be
        // clicked for a plugin, for an electric or a bass on Direct; none where none is wanted (No amp, an acoustic on Direct)
        if (const auto rig = looks::rigOf (*m); ! rig.amp.isEmpty())
            out.push_back ({ "eq.amp", rig.amp[0], m->id, true });
        else if (! m->plugin && m->amp != noAmp && ! m->isAcoustic())
            out.push_back ({ "eq.amp", m->type == InstrumentType::bass ? String ("plain_bass") : String ("plain_guitar"), m->id, true });

        out.push_back ({ "eq.stand", stage::itemFor (*m), m->id, false });
    }
    else
    {
        out.push_back ({ m->type == InstrumentType::drums ? "eq.kit" : m->type == InstrumentType::keys ? "eq.keys" : "eq.mic", stage::itemFor (*m), m->id, true });
    }

    return out;
}

void GearRoom::show (int instrumentId)
{
    if (shownId == instrumentId)
        return refresh();

    shownId = instrumentId;
    front = pieces();
    lit.clear();         // (another player's gear, or another of theirs: nothing of it is a change)
    pointed = -2;
    ask();
    repaint();
}

void GearRoom::refresh()
{
    const auto now = pieces();

    if (now == front)
        return ask();   // (the same pieces; one may have gone to standby or come back, which only fades it)

    // the old amp stays until the new one plays (T4)
    if (auto* m = engine.find (shownId); m != nullptr && m->loading)
        return;

    for (auto& p : now)
        if (std::find (front.begin(), front.end(), p) == front.end())
            lit[p.spot] = art != nullptr ? 0.0 : Time::getMillisecondCounterHiRes();

    front = now;
    ask();
    repaint();
}

void GearRoom::tick()
{
    if (! isVisible())
        return;

    refresh();

    if (lit.empty())
        return;

    const auto now = Time::getMillisecondCounterHiRes();

    for (auto i = lit.begin(); i != lit.end();)
        i = i->second > 0.0 && now - i->second > litMs ? lit.erase (i) : std::next (i);

    repaint();
}

Rectangle<float> GearRoom::areaOf (const String& id) const
{
    if (art != nullptr)
    {
        if (shown != nullptr)
            for (auto& p : shown->pieces)
                if (auto* layer = p.spot == id ? art->catalogue().layer (p.spot, p.item) : nullptr)
                {
                    const auto c = crop();
                    const auto k = (double) getWidth() / c.getWidth();
                    const auto r = layer->box.toDouble();
                    return Rectangle<double> ((r.getX() - c.getX()) * k, (r.getY() - c.getY()) * k, r.getWidth() * k, r.getHeight() * k).toFloat();
                }

        return {};
    }

    // the safe frame, 2700 x 1500, whole and as large as it can be, centred
    const auto b = getLocalBounds().toFloat();
    const auto w = jmin (b.getWidth(), b.getHeight() * 1.8f);
    const auto safe = b.withSizeKeepingCentre (w, w / 1.8f);

    for (auto& s : spots)
        if (id == s.id)
            return { safe.getX() + s.x * safe.getWidth(), safe.getY() + s.y * safe.getHeight(), s.w * safe.getWidth(), s.h * safe.getHeight() };

    return {};
}

int GearRoom::at (Point<float> p) const
{
    if (art != nullptr)
    {
        if (shown == nullptr)
            return -1;

        const auto c = crop();
        const auto k = (double) getWidth() / c.getWidth();
        const Point<double> mp (c.getX() + p.x / k, c.getY() + p.y / k);

        for (int i = (int) shown->pieces.size(); --i >= 0;)   // (the nearest first, by its own shape)
        {
            const auto& piece = shown->pieces[(size_t) i];

            if (auto* mask = piece.memberId != 0 ? art->hitMask (piece.spot, piece.item) : nullptr; mask != nullptr && mask->hits (mp, 127))
                for (int n = 0; n < (int) front.size(); ++n)
                    if (front[(size_t) n].spot == piece.spot)
                        return n;
        }

        return -1;
    }

    auto found = -1, nearest = -1;

    for (int i = 0; i < (int) front.size(); ++i)
        if (areaOf (front[(size_t) i].spot).contains (p))
            for (int s = 0; s < (int) std::size (spots); ++s)
                if (front[(size_t) i].spot == spots[s].id && s > nearest)
                {
                    nearest = s;
                    found = i;
                }

    return found;
}

StringArray GearRoom::ringed() const
{
    if (! isPositiveAndBelow (pointed, (int) front.size()))
        return {};

    const auto& p = front[(size_t) pointed];
    StringArray out;

    if (p.picture)   // (a picture-only board takes no outline of its own: its amp does, because a click here is a click on it)
    {
        for (auto& other : front)
            if (other.memberId == p.memberId && other.spot.endsWith (".amp"))
                out.add (other.spot);

        return out;
    }

    if (p.group.isNotEmpty())   // (a rig's pedals are one thing: pointing at any of them outlines them all; the chain has none)
    {
        for (auto& other : front)
            if (other.group == p.group && other.memberId == p.memberId)
                out.add (other.spot);

        return out;
    }

    out.add (p.spot);
    return out;
}

void GearRoom::pointAt (int piece)
{
    auto* m = engine.find (shownId);

    if (pointed == piece || m == nullptr)
        return;

    pointed = piece;
    lastRing = ringed().joinIntoString (", ");
    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;
    const auto presses = piece >= 0 && (front[(size_t) piece].opens || front[(size_t) piece].memberId != shownId);
    setMouseCursor (presses ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    if (piece < 0)
    {
        ui::setHelp (*this, "The equipment room.", "Just scenery. Choose " + (o != nullptr ? o->name : String ("the player")) + "'s gear on the right.");
    }
    else
    {
        const auto& p = front[(size_t) piece];
        auto* c = engine.find (p.memberId);
        const auto name = c != nullptr ? needs::possessive (engine, *c) : String();
        const auto amp = p.spot.endsWith (".amp"), board = p.group.isNotEmpty();   // (board: the board, or any of its loose pedals)
        const auto plugin = c != nullptr && c->plugin ? c->plugin->name : String();
        const auto real = board && ! p.picture && c != nullptr && looks::rigOf (*c).boardKind == "real";   // (the built-in amp's own pedals)

        // (Design/03-stage.md V11: a picture-only board says it is one; the amp says where its picture is changed)
        ui::setHelp (*this, name + (amp ? " amp." : p.picture ? " pedals (just a picture)." : board ? " pedals." : "."),
                     ! presses ? "Choose how it looks on the right."
                     : ! p.opens ? (c != nullptr && c->standby && p.memberId != shownId ? "On standby. Click: make it live and choose it" : "Click: choose it")
                     : p.picture ? "Your real pedals are inside " + plugin + "." + dot + "Click: open " + plugin
                     : real ? "The pedals on their board." + dot + "Click: open the Pedals page"
                     : plugin.isNotEmpty() ? "Click: open " + plugin + (amp ? dot + "Change its picture: Amp picture, on the right" : String())
                     : String ("Click the ") + (amp ? "amp" : p.spot.endsWith (".kit") ? "kit" : p.spot.endsWith (".keys") ? "keyboard" : "microphone") + " to choose a plugin.");
    }

    repaint();
}

void GearRoom::click (int piece)
{
    if (piece < 0)
        return;

    const auto p = front[(size_t) piece];
    auto* c = engine.find (p.memberId);

    if (c == nullptr)
        return;

    if (p.memberId != shownId)      { if (onInstrument != nullptr) onInstrument (p.memberId); }
    else if (! p.opens)             return;
    else if (c->plugin)
    {
        // the pedals open the plugin on its pedals page, the amp on its amp page, where the plugin has them (plugin-host's
        // Engine::showPluginPage, the owner's word of 2026-12-11); otherwise, and during a take, on whatever page it shows
        // (a picture-only board does what a click on the amp does, and never asks for a pedals page: V11)
        if (p.group.isNotEmpty() && ! p.picture)         engine.showPluginPage (*c, PluginPage::pedals);   // (the board, or any of its pedals)
        else if (p.spot.endsWith (".amp"))               engine.showPluginPage (*c, PluginPage::amp);

        if (onOpenPlugin != nullptr) onOpenPlugin (p.memberId);
    }
    else if (onChoosePlugin != nullptr) onChoosePlugin (p.memberId);
}

void GearRoom::mouseMove (const MouseEvent& e)   { pointAt (at (e.position)); }

void GearRoom::mouseExit (const MouseEvent&)
{
    pointed = -2;
    repaint();
}

void GearRoom::mouseUp (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu() && e.getDistanceFromDragStart() < 6)
        click (at (e.position));
}

void GearRoom::paint (Graphics& g)
{
    if (art != nullptr)
        return paintPicture (g);

    const auto b = getLocalBounds();
    const auto horizon = b.getY() + roundToInt ((float) b.getHeight() * 0.58f);
    g.fillAll (Colour (0xff17120e));
    g.setColour (Colour (0xff241a12));
    g.fillRect (b.withTop (horizon));

    const auto now = Time::getMillisecondCounterHiRes();

    for (auto& s : spots)
        for (int i = 0; i < (int) front.size(); ++i)
        {
            const auto& p = front[(size_t) i];

            if (p.spot != s.id)
                continue;

            const auto box = areaOf (p.spot);
            auto* c = engine.find (p.memberId);
            g.setColour (ui::bg3);
            g.fillRoundedRectangle (box, 6.0f);
            g.setColour (pointed == i ? ui::text2 : ui::tick);
            g.drawRoundedRectangle (box.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (ui::text1);
            g.setFont (ui::strong());
            const auto name = c == nullptr ? String() : p.spot == "eq.amp" ? (c->plugin ? c->plugin->name : String ("No plugin")) : engine.instrumentName (*c);
            g.drawFittedText (name, box.reduced (5.0f).toNearestInt(), Justification::centred, 5, 0.9f);

            if (const auto l = lit.find (p.spot); l != lit.end())
            {
                g.setColour (Colours::white.withAlpha ((float) jlimit (0.0, 1.0, 1.0 - (now - l->second) / litMs)));
                g.drawRoundedRectangle (box.expanded (3.0f), 8.0f, 2.0f);
            }
        }
}

var GearRoom::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("shown", shownId);
    Array<var> list;

    for (auto& p : front)
    {
        auto* e = new DynamicObject();
        e->setProperty ("spot", p.spot);
        e->setProperty ("item", p.item);
        e->setProperty ("member", p.memberId);
        e->setProperty ("opens", p.opens);
        e->setProperty ("picture", p.picture);
        e->setProperty ("group", p.group);
        e->setProperty ("lit", lit.count (p.spot) > 0);
        list.add (var (e));
    }

    o->setProperty ("pieces", list);
    o->setProperty ("help", getProperties()[ui::helpTextId]);
    o->setProperty ("helpName", getProperties()[ui::helpNameId]);
    o->setProperty ("plain", art == nullptr);
    o->setProperty ("notDrawn", notDrawn());

    if (art != nullptr)
    {
        StringArray drawn;

        if (shown != nullptr)
            for (auto& p : shown->pieces)
                drawn.add (p.spot + " " + p.item + (p.faded ? " faded" : ""));

        o->setProperty ("drawn", drawn.joinIntoString (", "));
        o->setProperty ("outlined", chosenSpots().joinIntoString (", "));
        o->setProperty ("pointedRing", lastRing);
        o->setProperty ("missing", shown != nullptr ? shown->missing.joinIntoString (", ") : String());
        o->setProperty ("busy", art->busy() || resizedAt > 0.0 || fading != nullptr);
    }

    return var (o);
}

String GearRoom::test (const StringArray& w)
{
    auto found = -1;

    for (int i = 0; i < (int) front.size(); ++i)
        if (front[(size_t) i].spot == w[1])
            found = i;

    if (found < 0 && w[1] != "background")
        return "nothing stands at " + w[1] + "\n";

    if (art != nullptr && found >= 0)   // with pictures, a place where a person's pointer would really be on it
    {
        const auto box = areaOf (w[1]);
        auto reached = false;

        for (int i = 0; i < 40 * 40 && ! reached; ++i)
            reached = at ({ box.getX() + box.getWidth() * ((float) (i % 40) + 0.5f) / 40.0f, box.getY() + box.getHeight() * ((float) (i / 40) + 0.5f) / 40.0f }) == found;

        if (! reached)
            return "nothing of " + w[1] + " can be pointed at\n";
    }

    if (w[0] == "point")   pointAt (found);
    else                   click (found);

    return {};
}
