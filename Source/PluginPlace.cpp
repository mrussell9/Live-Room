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

    void setAtRest (bool now) override
    {
        if (std::exchange (atRest, now) != now)
        {
            note (now ? "rest" : "slide");
            changed();
        }
    }

    void cover (const String& reason) override     { covers.add (reason); note ("cover " + reason); changed(); }

    void uncover (const String& reason) override
    {
        if (const auto i = covers.indexOf (reason); i >= 0)
        {
            covers.remove (i);
            note ("uncover " + reason);
            changed();
        }
    }

    State state() const override                   { return member != 0 ? State::ready : State::nobody; }
    bool pluginIsLive() const override             { return member != 0 && atRest && covers.isEmpty(); }
    Rectangle<int> pluginBounds() const override   { return member != 0 ? getLocalBounds().reduced (24) : Rectangle<int>(); }
    float scale() const override                   { return 1.0f; }
    bool wholeFits() const override                { return true; }

    void paint (Graphics& g) override
    {
        auto* m = engine.find (member);

        if (m == nullptr || ! m->plugin)
            return;

        auto r = pluginBounds();
        g.setColour (ui::lineSoft);
        g.drawRect (r, 1);
        r = r.withSizeKeepingCentre (r.getWidth() - 16, 44);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (m->plugin->name, r.removeFromTop (22), Justification::centred, true);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("Placeholder in a test copy: the plugin's own view goes here", r, Justification::centred, true);
    }

    var describe() const override
    {
        auto* o = new DynamicObject();
        o->setProperty ("placeholder", true);
        o->setProperty ("member", member);
        o->setProperty ("atRest", atRest);
        o->setProperty ("live", pluginIsLive());
        o->setProperty ("covers", covers.joinIntoString (","));
        o->setProperty ("calls", calls.joinIntoString ("; "));
        return var (o);
    }

private:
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
