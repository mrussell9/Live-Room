#include "GearRoom.h"
#include "PlayerNeeds.h"
#include "StageArt.h"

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
}

std::vector<GearRoom::Piece> GearRoom::pieces() const
{
    std::vector<Piece> out;
    auto* m = engine.find (shownId);

    if (m == nullptr)
        return out;

    const auto ownerId = m->ownerId != 0 ? m->ownerId : m->id;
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
        // the amp its plugin has; a plain one for a plugin we have no picture of, and for none; none where none is wanted.
        // An acoustic's follows its plugin, and without one it has none (T3's third rule)
        if (const auto amp = stage::ampItemFor (*m); m->amp != noAmp && (amp.isNotEmpty() || ! m->isAcoustic()))
        {
            out.push_back ({ "eq.amp", amp.isNotEmpty() ? amp : m->type == InstrumentType::bass ? String ("plain_bass") : String ("plain_guitar"), m->id, true });
        }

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
    repaint();
}

void GearRoom::refresh()
{
    const auto now = pieces();

    if (now == front)
        return;

    // the old amp stays until the new one plays (T4)
    if (auto* m = engine.find (shownId); m != nullptr && m->loading)
        return;

    for (auto& p : now)
        if (std::find (front.begin(), front.end(), p) == front.end())
            lit[p.spot] = Time::getMillisecondCounterHiRes();

    front = now;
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
        i = now - i->second > litMs ? lit.erase (i) : std::next (i);

    repaint();
}

Rectangle<float> GearRoom::areaOf (const String& id) const
{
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

void GearRoom::pointAt (int piece)
{
    auto* m = engine.find (shownId);

    if (pointed == piece || m == nullptr)
        return;

    pointed = piece;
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
        const auto amp = p.spot == "eq.amp";

        ui::setHelp (*this, name + (amp ? " amp." : "."), ! presses ? "Choose how it looks on the right."
                                                         : ! p.opens ? "Click: show its gear"
                                                         : c != nullptr && c->plugin ? "Click: open " + c->plugin->name
                                                         : String ("Click the ") + (amp ? "amp" : p.spot == "eq.kit" ? "kit" : p.spot == "eq.keys" ? "keyboard" : "microphone") + " to choose a plugin.");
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
    else if (c->plugin)             { if (onOpenPlugin != nullptr) onOpenPlugin (p.memberId); }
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
        e->setProperty ("lit", lit.count (p.spot) > 0);
        list.add (var (e));
    }

    o->setProperty ("pieces", list);
    o->setProperty ("help", getProperties()[ui::helpTextId]);
    o->setProperty ("plain", true);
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

    if (w[0] == "point")   pointAt (found);
    else                   click (found);

    return {};
}
