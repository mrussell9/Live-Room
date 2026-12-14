#include "PluginPlace.h"
#include "PluginScreen.h"
#include "Engine.h"
#include "MainComponent.h"

namespace
{
/** Stands in for the plugin's own view until that is written, and keeps the calls it was given for Tests/stage_screen.py. */
class Placeholder final : public PluginPlace
{
public:
    explicit Placeholder (Engine& e) : engine (e)   { setInterceptsMouseClicks (false, false); }

    bool canShowPlugins() const override   { return SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty(); }

    void setMember (int id) override
    {
        if (std::exchange (member, id) != id)
        {
            note ("member " + String (id));
            changed();
        }
    }

    bool canShowEffects() const override   { return canShowPlugins(); }

    void setEffect (std::shared_ptr<AudioProcessor> p, const String& key) override
    {
        if (std::exchange (effectKey, key) != key)
        {
            effectName = p != nullptr ? p->getName() : String();
            note (key.isEmpty() ? "no effect" : key);
            changed();
        }
    }

    Point<int> wantedSize() const override   { return wanted; }
    Point<int> mostScroll() const override   { return fixed && effectKey.isNotEmpty() ? Point<int> (jmax (0, wanted.x - getWidth()), jmax (0, wanted.y - getHeight())) : Point<int>(); }
    Point<int> scrolled() const override     { const auto most = mostScroll(); return { jlimit (0, most.x, scroll.x), jlimit (0, most.y, scroll.y) }; }

    void setScroll (Point<int> to) override
    {
        const auto before = scrolled();
        scroll = to;
        scroll = scrolled();

        if (scroll != before)
            changed();
    }

    void resized() override                  { changed(); }

    String test (const StringArray& w) override
    {
        if (w[0] != "wants")
            return "wants <width> <height> [fixed]\n";

        wanted = { w[1].getIntValue(), w[2].getIntValue() };   // (as if the plugin asked for this size; fixed: and takes no other)
        fixed = w[3] == "fixed";
        changed();
        return {};
    }

    void setAtRest (bool now) override
    {
        if (std::exchange (atRest, now) != now)
        {
            note (now ? "rest" : "slide");
            changed();
        }
    }

    void cover (const String& reason) override     { covers.addIfNotAlreadyThere (reason); note ("cover " + reason); changed(); }   // (a set, as the real place's)

    void uncover (const String& reason) override
    {
        if (const auto i = covers.indexOf (reason); i >= 0)
        {
            covers.remove (i);
            note ("uncover " + reason);
            changed();
        }
    }

    State state() const override                   { return somebody() ? State::ready : State::nobody; }
    bool pluginIsLive() const override             { return somebody() && atRest && covers.isEmpty(); }
    Rectangle<int> pluginBounds() const override   { return somebody() ? getLocalBounds().reduced (24) : Rectangle<int>(); }
    float scale() const override                   { return 1.0f; }
    bool wholeFits() const override                { return true; }

    void paint (Graphics& g) override
    {
        auto* m = engine.find (member);

        const auto name = effectKey.isNotEmpty() ? effectName : m != nullptr && m->plugin ? m->plugin->name : String();

        if (name.isEmpty())
            return;

        auto r = pluginBounds();
        g.setColour (ui::lineSoft);
        g.drawRect (r, 1);
        r = r.withSizeKeepingCentre (r.getWidth() - 16, 44);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (name, r.removeFromTop (22), Justification::centred, true);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("Placeholder in a test copy: the plugin's own view goes here", r, Justification::centred, true);
    }

    var describe() const override
    {
        auto* o = new DynamicObject();
        o->setProperty ("placeholder", true);
        o->setProperty ("member", member);
        o->setProperty ("effect", effectKey);
        o->setProperty ("effectName", effectName);
        o->setProperty ("atRest", atRest);
        o->setProperty ("live", pluginIsLive());
        o->setProperty ("covers", covers.joinIntoString (","));
        o->setProperty ("scrolled", String (scrolled().x) + " " + String (scrolled().y));
        o->setProperty ("calls", calls.joinIntoString ("; "));
        return var (o);
    }

private:
    bool somebody() const   { return member != 0 || effectKey.isNotEmpty(); }

    void note (const String& call)
    {
        calls.add (call);

        if (calls.size() > 40)
            calls.remove (0);
    }

    void changed()
    {
        repaint();

        if (onChange != nullptr)
            onChange();
    }

    Engine& engine;
    int member = 0;
    bool atRest = false;
    String effectKey, effectName;
    Point<int> wanted;
    Point<int> scroll;
    bool fixed = false;
    StringArray covers, calls;
};
}

std::unique_ptr<PluginPlace> PluginPlace::make (Engine& engine)
{
    // (a test copy may ask for the placeholder, which keeps the calls it is given: Tests/stage_screen.py)
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_PLUGIN_PLACEHOLDER", {}).isNotEmpty())
        return std::make_unique<Placeholder> (engine);

    return makePluginScreen (engine);
}
