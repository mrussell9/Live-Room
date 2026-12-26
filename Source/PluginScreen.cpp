#include "PluginScreen.h"
#include "Engine.h"
#include "MainComponent.h"   // (takesFromPlugin: which keys a plugin hands on, read from the command table)

// See PluginScreen.h. Message thread only.

namespace
{
const Colour ground { 0xff1a1a1a };   // ui::bg1 (MainComponent.h): the plain ground of a player's screen
constexpr double settleMs = 180.0;    // a place that has not changed for this long has stopped changing
constexpr double paintFirstMs = 30.0; // what we paint (the header, the picture) is seen before a plugin's view is made

double nowMs()   { return Time::getMillisecondCounterHiRes(); }

// (a view that has not drawn yet comes back as one flat colour)
bool flat (const Image& image)
{
    if (! image.isValid())
        return true;

    const auto reference = image.getPixelAt (image.getWidth() / 2, image.getHeight() / 2);

    for (int i = 1; i < 20; ++i)
        for (int j = 1; j < 20; ++j)
            if (image.getPixelAt (image.getWidth() * i / 20, image.getHeight() * j / 20) != reference)
                return false;

    return true;
}

var rectVar (Rectangle<int> r)
{
    auto* o = new DynamicObject();
    o->setProperty ("x", r.getX()); o->setProperty ("y", r.getY()); o->setProperty ("w", r.getWidth()); o->setProperty ("h", r.getHeight());
    return var (o);
}

/*  Of the keys a plugin had no use for, the ones Live Room acts on (S9) are marked on the main window's own command
    table, so that a changed shortcut cannot leave the two apart: Escape, Command shortcuts and the plain keys that
    run the band on every tab. Nothing else: not Delete or Backspace (they would offer to remove the player), not
    Return, M or the arrows. */
bool handedOn (const KeyPress& key)   { return MainComponent::takesFromPlugin (key); }
}

//==============================================================================
/*  The view of its own inside the main window that holds the editors and clips them. Opaque: the plain ground
    beside a plugin narrower than the area. */
struct PluginScreen::Host final : public Component
{
    explicit Host (PluginScreen& o) : owner (o)
    {
        setOpaque (true);
        setWantsKeyboardFocus (false);
    }

    void paint (Graphics& g) override                   { g.fillAll (ground); }
    /*  A key the plugin left unused. With Command or Control down it is not ours to end: AppKit offers such a key to
        the views first (the plugin had it) and to the menu bar last, where every Command shortcut of Live Room's is,
        and JUCE gives each peer one look at it. Taken here it would never reach the menu bar. Plain keys end here. */
    bool keyPressed (const KeyPress& key) override
    {
        if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown())
            return false;

        return owner.keyFromPlugin (key);
    }
    void mouseDown (const MouseEvent&) override         { owner.giveKeyboardBack (false); }   // the bare ground is Live Room's: a press there takes the keyboard back

    PluginScreen& owner;
};

//==============================================================================
std::unique_ptr<PluginPlace> makePluginScreen (Engine& engine)   { return std::make_unique<PluginScreen> (engine); }

/*  Every PluginScreen there is, message thread only: the Stage's, and since the Studio's effects panel a second one
    (studio::EffectsPanel makes its own through PluginPlace::make). PluginEditors has one callback; it is set while
    there is any screen and tells whichever of them holds that member's editor (the others answer that it is not
    theirs). Before this list the screen made last took the callback from the one made first. */
namespace { std::vector<PluginScreen*> screens; }
/*  The one whose plugin's view is in the window, if any. goLive makes it leave before another goes live, so the
    Stage's view and the Studio's are never in the window together whatever the tabs do. */
namespace { PluginScreen* liveOne = nullptr; }
namespace { bool handingOn = false; }
bool pluginScreenHandingOn()   { return handingOn; }
bool pluginScreenAnyHasKeyboard()   { return PluginScreen::anyHasKeyboard(); }

bool PluginScreen::anyHasKeyboard()
{
    for (auto* s : screens)
        if (auto* peer = s->host != nullptr ? s->host->getPeer() : nullptr; peer != nullptr && pluginScreenHasKeyboard (peer->getNativeHandle()))
            return true;

    return false;
}

PluginScreen::PluginScreen (Engine& e) : engine (e)
{
    screens.push_back (this);

    if (screens.size() == 1)
    {
        // one callback per place: a member's editor is the Stage's place's, an effect's the Studio's
        // (and an instrument's effect the Stage's effect place's: kind 0 a member, 1 the Studio's effect, 2 the chain's)
        const auto tell = [] (int id, int kind)
        {
            for (auto* s : std::vector<PluginScreen*> (screens))   // (a copy: a screen told may tell others)
                if (std::find (screens.begin(), screens.end(), s) != screens.end() && (s->effects ? (s->chain ? 2 : 1) : 0) == kind)
                    s->editorLeavingStage (id);
        };

        engine.editors.onLeavingStage  = [tell] (int id)   { tell (id, 0); };
        engine.editors.onLeavingStudio = [tell] (int id)   { tell (id, 1); };
        engine.editors.onLeavingChain  = [tell] (int id)   { tell (id, 2); };
    }

    setInterceptsMouseClicks (true, false);   // (a near miss of a knob, on the picture or beside it, does nothing and goes nowhere)
}

PluginScreen::~PluginScreen()
{
    stopTimer();

    screens.erase (std::remove (screens.begin(), screens.end(), this), screens.end());

    if (screens.empty())
    {
        engine.editors.onLeavingStage = nullptr;
        engine.editors.onLeavingStudio = nullptr;
        engine.editors.onLeavingChain = nullptr;
    }

    closing = true;   // (the window may be going too: the keyboard is left to it)
    watch (false);

    if (live)
        leaveLive (false);

    while (! kept.empty())
    {
        const auto id = kept.back().memberId;
        forget (id);
        handBack (id);   // (its first size asked for again, deleted, Superior Drummer's changes kept)
    }

    if (liveOne == this)
        liveOne = nullptr;

    host.reset();
}

//==============================================================================
PluginScreen::Subject PluginScreen::subject (int id) const
{
    Subject s;

    if (effects)
    {
        // (only the one shown is known here: the Studio gives a plugin with its number, and takes it back)
        if (id != 0 && id == shownId && effectProcessor != nullptr)
        {
            s.there = true;
            s.processor = effectProcessor.get();
            s.elsewhere = effectProcessor->getActiveEditor() != nullptr && ! (chain ? engine.editors.inChain (id) : engine.editors.inStudio (id));
            s.pluginName = effectProcessor->getName();
        }
    }
    else if (auto* m = engine.find (id); m != nullptr && m->plugin)
    {
        s.there = true;
        s.processor = m->processor();
        s.elsewhere = m->window != nullptr;
        s.pluginName = m->plugin->name;
    }

    return s;
}

AudioProcessorEditor* PluginScreen::takeEditor (int id)
{
    if (effects)
        return id == shownId && effectProcessor != nullptr ? (chain ? engine.editors.takeForChain (id, effectProcessor) : engine.editors.takeForStudio (id, effectProcessor)) : nullptr;

    auto* m = engine.find (id);
    return m != nullptr ? engine.editors.takeForStage (*m) : nullptr;
}

void PluginScreen::handBack (int id)
{
    if (effects)   chain ? engine.editors.leaveChain (id) : engine.editors.leaveStudio (id);
    else           engine.editors.leaveStage (id);
}

PluginPlace::State PluginScreen::state() const
{
    const auto who = subject (shownId);

    if (! who.there)
        return State::nobody;

    if (who.processor != nullptr && who.processor == noEditorOf)
        return State::noEditor;

    for (auto& k : kept)
        if (k.memberId == shownId && k.editor != nullptr)
            return State::ready;

    return pictureFor (shownId) != nullptr ? State::ready : State::opening;
}

const PluginScreen::Picture* PluginScreen::pictureFor (int memberId) const
{
    // A picture is of one plugin. After a change of plugin, No plugin or a load that failed, the one kept under the
    // player's number is of something that is no longer there: it is not shown and does not make the place ready.
    const auto found = pictures.find (memberId);
    const auto* running = subject (memberId).processor;

    if (found == pictures.end() || running == nullptr || running != found->second.of)
        return nullptr;

    return &found->second;
}

void PluginScreen::dropStalePictures()
{
    for (auto p = pictures.begin(); p != pictures.end();)
        if (pictureFor (p->first) == nullptr)   p = pictures.erase (p);
        else                                    ++p;
}

Rectangle<int> PluginScreen::pluginBounds() const
{
    if (shownId == 0)
        return {};

    if (live)
        for (auto& k : kept)
            if (k.memberId == shownId && k.editor != nullptr)
                return k.editor->getBounds().getIntersection (getLocalBounds());

    if (const auto* picture = pictureFor (shownId))
        return fitted (getLocalBounds(), picture->size, picture->resizable).at.getIntersection (getLocalBounds());   // (a picture is of the part that was in sight: never scrolled)

    return {};
}

Point<int> PluginScreen::wantedSize() const
{
    // One that can be resized has been fitted to this place, so its size now says nothing about what it would
    // like: for it, the size it arrived with (what its own window opens at). The Studio's panel takes its height
    // from this, and would otherwise be given back the height it had.
    for (auto& k : kept)
        if (k.memberId == shownId && k.editor != nullptr)
            return k.resizable && k.arrived.x > 0 ? k.arrived : Point<int> (k.editor->getWidth(), k.editor->getHeight());

    return {};
}

bool PluginScreen::shownResizable() const
{
    for (auto& k : kept)
        if (k.memberId == shownId && k.editor != nullptr)
            return k.resizable;

    return true;   // (nothing shown yet: as one that fits)
}

int PluginScreen::ownScalePercent() const
{
    const auto size = wantedSize();

    if (! subject (shownId).pluginName.containsIgnoreCase ("Superior Drummer") || size.x <= 0)
        return 0;

    // (its View > Scale menu, and its two sizes at 100 %: read on 2026-12-10 from Superior Drummer 3.4.4)
    for (const auto percent : { 100, 90, 80, 70, 50, 125, 150, 200, 250 })
        for (const auto full : { Point<int> (1190, 805), Point<int> (1150, 734) })
            if (std::abs (size.x * 100 - full.x * percent) <= 200 && std::abs (size.y * 100 - full.y * percent) <= 200)
                return percent;

    return 0;
}

/*  THE ONE REPLACEABLE PART. A plugin that can be resized keeps its shape and takes the largest size that fits
    (the plugin itself has the last word: fitEditor asks it, and what it answers with is placed). One that cannot
    stands at its own size: centred where there is room, its top left in view where there is not. */
PluginScreen::Fitted PluginScreen::fitted (Rectangle<int> area, Point<int> size, bool resizable, Point<int> scroll)
{
    Fitted f;

    if (area.isEmpty() || size.x <= 0 || size.y <= 0)
        return f;

    auto w = size.x, h = size.y;

    if (resizable)
    {
        const auto by = jmin ((float) area.getWidth() / (float) w, (float) area.getHeight() / (float) h);
        w = roundToInt ((float) w * by);
        h = roundToInt ((float) h * by);
    }

    f.at = { area.getX() + jmax (0, (area.getWidth() - w) / 2), area.getY() + jmax (0, (area.getHeight() - h) / 2), w, h };
    f.whole = w <= area.getWidth() && h <= area.getHeight();

    // larger than the area: moved up and left by what was asked, never further than its far edges
    f.at.translate (-jlimit (0, jmax (0, w - area.getWidth()), scroll.x), -jlimit (0, jmax (0, h - area.getHeight()), scroll.y));
    return f;
}

//==============================================================================
void PluginScreen::setMember (int id)
{
    jassert (! effects);   // (a place is the Stage's or the Studio's, not both)

    if (id != shownId && ! effects)
        show (id);
}

/*  The Studio's place. Another effect, the same one with another plugin, or nobody: the editor of the one before
    is handed back before this returns, whatever comes next, because the Studio may delete that plugin as soon as
    it does (Studio::onEffectGoing, a song closing, its own window about to open). Its picture goes too: a place
    for effects keeps the picture of the one it shows and no other. */
void PluginScreen::setEffect (std::shared_ptr<AudioProcessor> p, const String& key)
{
    JUCE_ASSERT_MESSAGE_THREAD
    jassert (shownId == 0 || effects);
    effects = true;

    if (key.startsWith ("chain "))   // an instrument's effect, on the Stage (Engine's numbers): the chain's kind of key
        chain = true;

    const auto id = p != nullptr ? key.getTrailingIntValue() : 0;
    jassert (p == nullptr || id != 0);

    if (id == shownId && p == effectProcessor)
        return;

    const auto was = shownId;

    if (was != 0)
    {
        if (live)
            leaveLive (false);   // (no picture: its plugin may be on its way out, and the picture would be dropped below)

        forget (was);
        handBack (was);
        pictures.clear();
        scrollAsked = {};
    }

    shownId = 0;            // (nobody for a moment, so that show() sees a change even when the number is the same)
    effectProcessor = id != 0 ? p : nullptr;   // (the one before is let go here, after its editor was handed back above)
    noEditorOf = nullptr;

    if (id != 0)
    {
        show (id);
    }
    else
    {
        settling = false;
        stopTimer();
        repaint();
        update();
    }
}

void PluginScreen::show (int id)
{
    const auto was = shownId;

    if (live)
        leaveLive (true);

    if (auto* k = keptFor (was); k != nullptr && k->editor != nullptr)
    {
        k->editor->removeComponentListener (this);
        k->editor->setVisible (false);

        // what was changed in Superior Drummer while it stood here is kept now, as when its own window closes:
        // a kept editor may not be deleted for a long time
        if (auto* m = effects ? nullptr : engine.find (was); m != nullptr && m->processor() != nullptr)
            engine.syncDrumSettings (*m);
    }

    // the picture of a plugin that is not shown is kept at half its pixels: enough for a slide of a quarter of a second
    if (const auto found = pictures.find (was); found != pictures.end())
        if (auto& p = found->second; p.image.isValid() && p.image.getWidth() > p.size.x && p.size.x > 0)
            p.image = p.image.rescaled (p.size.x, p.size.y, Graphics::mediumResamplingQuality);

    shownId = id;
    settling = false;
    notBefore = nowMs() + paintFirstMs;

    if (id != 0)   startTimerHz (20);
    else           stopTimer();

    repaint();
    update();
}

void PluginScreen::setAtRest (bool now)
{
    if (atRest == now)
        return;

    atRest = now;
    update();
}

void PluginScreen::cover (const String& reason)
{
    if (covers.contains (reason))
        return;

    covers.add (reason);
    update();   // (the picture is taken and painted and the view hidden in this same call)
}

void PluginScreen::uncover (const String& reason)
{
    if (const auto i = covers.indexOf (reason); i >= 0)
    {
        covers.remove (i);
        update();
    }
}

//==============================================================================
void PluginScreen::update()
{
    if (updating)   // (onChange, called below, may hide or show this component, which comes round to here)
    {
        again = true;
        return;
    }

    const ScopedValueSetter<bool> guard (updating, true);

    do
    {
        again = false;
        const auto who = subject (shownId);

        if (noEditorOf != nullptr && who.processor != noEditorOf)
            noEditorOf = nullptr;   // (another plugin, or another player: asked afresh)

        const auto can = who.processor != nullptr && ! who.elsewhere && who.processor != noEditorOf;
        const auto want = can && atRest && covers.isEmpty() && isShowing() && ! getLocalBounds().isEmpty();

        if (! want)
            yielded = false;   // (it waits for the other place only as long as it goes on wanting)

        if (want && ! live)
        {
            if (nowMs() >= notBefore && ! (yielded && liveOne != nullptr && liveOne != this))
                goLive (shownId);
        }
        else if (! want && live)
        {
            leaveLive (true);
        }

        changed();
    }
    while (again);
}

bool PluginScreen::ensureHost()
{
    auto* peer = getPeer();

    if (peer == nullptr)
        return false;

    if (host != nullptr && hostParent == peer->getNativeHandle())
        return true;

    // (a first time, or the window is another one: the editors kept in the old view go with it)
    while (! kept.empty())
    {
        const auto id = kept.back().memberId;
        forget (id);
        handBack (id);
        ++letGo;
    }

    host = std::make_unique<Host> (*this);
    hostParent = peer->getNativeHandle();
    host->setVisible (false);
    host->addToDesktop (0, hostParent);
    return true;
}

Rectangle<int> PluginScreen::areaInWindow() const
{
    auto* peer = getPeer();
    return peer != nullptr ? peer->getComponent().getLocalArea (this, getLocalBounds()) : Rectangle<int>();
}

void PluginScreen::placeHost()
{
    if (host != nullptr)
    {
        hostAt = areaInWindow();
        host->setBounds (hostAt);
    }
}

bool PluginScreen::goLive (int id)
{
    if (! ensureHost())
        return false;

    // Never two in the window: the place that is live now leaves first, with its picture, and waits until this one
    // has left again (yielded). In the ordinary case it has left already, because its tab was hidden.
    if (auto* other = liveOne; other != nullptr && other != this)
    {
        other->yielded = true;
        ++other->madeToLeave;
        jassert (other->live);
        other->leaveLive (true);
        jassert (liveOne == nullptr);

        MessageManager::callAsync ([safe = SafePointer<PluginScreen> (other)]
        {
            if (safe != nullptr)
                safe->changed();
        });
    }

    const auto started = nowMs();
    auto* k = keptFor (id);

    if (k == nullptr || k->editor == nullptr)
    {
        forget (id);
        auto* editor = takeEditor (id);   // (made now: this is what takes a plugin a tenth of a second or more)

        if (editor == nullptr)
        {
            // a member's plugin with no editor is not asked again; an effect's always has one (a list of sliders at
            // the least), and gives none only while it stands somewhere else, which is asked again
            if (! effects)
                noEditorOf = subject (id).processor;

            return false;
        }

        Kept made_;
        made_.memberId = id;
        made_.editor = editor;
        made_.resizable = editor->isResizable();
        made_.arrived = { editor->getWidth(), editor->getHeight() };
        editor->setVisible (false);
        host->addChildComponent (editor);
        kept.push_back (made_);
        k = &kept.back();
        ++made;
        lastMakeMs = nowMs() - started;
    }
    else
    {
        lastMakeMs = 0.0;
    }

    for (auto& other : kept)
        if (other.memberId != id && other.editor != nullptr)
            other.editor->setVisible (false);

    k->lastShown = nowMs();
    placeHost();
    k->editor->addComponentListener (this);
    k->editor->setVisible (true);
    fitEditor (*k);
    host->setVisible (true);
    live = true;
    ++timesLive;
    liveOne = this;
    settling = false;
    lastShowMs = nowMs() - started;
    trimKept();
    repaint();
    return true;
}

void PluginScreen::leaveLive (bool picture)
{
    if (! live)
        return;

    if (picture)
        takePicture();

    if (! closing)
        giveKeyboardBack (true);   // before the plugin's view goes: otherwise nothing of Live Room's has the keyboard until something is clicked

    live = false;

    if (host != nullptr)
        host->setVisible (false);

    if (liveOne == this)
    {
        liveOne = nullptr;

        // a place that was made to leave for this one may come back
        for (auto* s : screens)
            if (s != this && s->yielded)
            {
                s->yielded = false;

                MessageManager::callAsync ([safe = SafePointer<PluginScreen> (s)]
                {
                    if (safe != nullptr)
                        safe->update();
                });
            }
    }

    repaint();
}

/*  The plugin as it is drawn now, kept for the moments its view is not in the window. */
void PluginScreen::takePicture()
{
    const auto* running = subject (shownId).processor;
    auto* k = keptFor (shownId);

    if (running == nullptr || k == nullptr || k->editor == nullptr || ! k->editor->isShowing())
    {
        lastPicture = "member " + String (shownId) + ": nothing showing (" + String (running != nullptr ? 1 : 0) + String (k != nullptr ? 1 : 0)
                        + String (k != nullptr && k->editor != nullptr ? 1 : 0) + String (k != nullptr && k->editor != nullptr && k->editor->isShowing() ? 1 : 0) + ")";
        return;
    }

    auto* hostPeer = host != nullptr ? host->getPeer() : nullptr;

    if (hostPeer == nullptr)
    {
        lastPicture = "member " + String (shownId) + ": no view";
        return;
    }

    const auto started = nowMs();
    const auto seenPart = k->editor->getBounds().getIntersection (host->getLocalBounds());
    const auto asleep = pluginScreenDisplayAsleep();   // (said in the tests' log: nothing is drawn then)
    const auto image = pluginScreenPicture (hostPeer->getNativeHandle(), seenPart.getX(), seenPart.getY(), seenPart.getWidth(), seenPart.getHeight());
    lastPictureMs = nowMs() - started;

    lastPicture = "member " + String (shownId) + ": " + String (image.getWidth()) + "x" + String (image.getHeight()) + " of " + seenPart.toString()
                    + (flat (image) ? " blank" : " taken") + (asleep ? " (display asleep)" : "");
    pictureLog.add (lastPicture);   // (for the tests: the last few)

    while (pictureLog.size() > 12)
        pictureLog.remove (0);

    if (flat (image))
        return;   // (not drawn yet: an older picture, or none, is better than a blank one)

    Picture p;
    p.image = image;
    p.size = { k->editor->getWidth(), k->editor->getHeight() };
    p.resizable = k->resizable;
    p.taken = nowMs();

    // only the part of it that was in view is in the picture: a plugin larger than the area is kept as it was seen
    if (const auto seen = k->editor->getBounds().getIntersection (host->getLocalBounds()); seen != k->editor->getBounds())
    {
        p.size = { seen.getWidth(), seen.getHeight() };
        p.resizable = false;
    }

    p.of = running;
    pictures[shownId] = p;
    trimPictures();
}

void PluginScreen::fitEditor (Kept& k)
{
    if (k.editor == nullptr || fitting || host == nullptr)
        return;

    const auto area = host->getLocalBounds();

    {
        const ScopedValueSetter<bool> guard (fitting, true);

        // a plugin that can be resized is asked for the whole area; what it answers with is what it gets
        // (JUCE asks the plugin's checkSizeConstraint, then tells it onSize: the host's side of VST3 resizing)
        if (k.resizable && ! area.isEmpty())
            k.editor->setSize (area.getWidth(), area.getHeight());

        const auto f = fitted (area, { k.editor->getWidth(), k.editor->getHeight() }, false, scrollAsked);
        k.editor->setTopLeftPosition (f.at.getPosition());
        whole = f.whole;
        shownScale = f.scale;
    }
}

//==============================================================================
PluginScreen::Kept* PluginScreen::keptFor (int memberId)
{
    for (auto& k : kept)
        if (k.memberId == memberId)
            return &k;

    return nullptr;
}

/*  Out of our care, not deleted: PluginEditors does that. The editor stays where it is, a hidden child of the
    host, until PluginEditors deletes it (which takes it out). It must not be taken out of the window here: a
    Neural DSP plugin takes the size its view had when it left a window as the size to remember, the size
    PluginEditors asks for just before deleting (the one it arrived with) no longer reaches it, and the fitted
    size ends up in the settings file every host shares (seen 2026-12-10, and put right). */
void PluginScreen::forget (int memberId)
{
    for (size_t i = 0; i < kept.size(); ++i)
        if (kept[i].memberId == memberId)
        {
            if (auto editor = kept[i].editor; editor != nullptr)
            {
                editor->removeComponentListener (this);
                editor->setVisible (false);
            }

            kept.erase (kept.begin() + (std::ptrdiff_t) i);
            return;
        }
}

void PluginScreen::trimKept()
{
    while ((int) kept.size() > mostEditors())
    {
        auto oldest = kept.end();

        for (auto k = kept.begin(); k != kept.end(); ++k)
            if (k->memberId != shownId && (oldest == kept.end() || k->lastShown < oldest->lastShown))
                oldest = k;

        if (oldest == kept.end())
            return;

        const auto id = oldest->memberId;
        forget (id);
        handBack (id);
        ++letGo;
    }
}

//==============================================================================
void PluginScreen::setScroll (Point<int> to)
{
    const auto before = scrolled();
    scrollAsked = { jmax (0, to.x), jmax (0, to.y) };

    if (auto* k = keptFor (shownId); k != nullptr && k->editor != nullptr)
        fitEditor (*k);

    if (scrolled() != before)
        changed();
}

Point<int> PluginScreen::mostScroll() const
{
    for (auto& k : kept)
        if (k.memberId == shownId && k.editor != nullptr && host != nullptr)
            return { jmax (0, k.editor->getWidth() - host->getWidth()), jmax (0, k.editor->getHeight() - host->getHeight()) };

    return {};
}

Point<int> PluginScreen::scrolled() const
{
    for (auto& k : kept)
        if (k.memberId == shownId && k.editor != nullptr && host != nullptr)
            return { jmax (0, -k.editor->getX()), jmax (0, -k.editor->getY()) };

    return {};
}

void PluginScreen::trimPictures()
{
    while ((int) pictures.size() > picturesKept)
    {
        auto oldest = pictures.end();

        for (auto p = pictures.begin(); p != pictures.end(); ++p)
            if (p->first != shownId && (oldest == pictures.end() || p->second.taken < oldest->second.taken))
                oldest = p;

        if (oldest == pictures.end())
            return;

        pictures.erase (oldest);
    }
}

/*  PluginEditors: this editor is about to be deleted, and not by us: its own window is being opened, or the
    plugin or the player is going. */
void PluginScreen::editorLeavingStage (int memberId)
{
    if (keptFor (memberId) == nullptr)
        return;

    if (memberId == shownId && live)
        leaveLive (true);   // (its last picture stands until the screen says what is shown next)

    forget (memberId);
    ++letGo;

    // (told once the editor is gone and the engine has settled: the screen may ask the engine about it from inside
    // onChange. A picture of a player who has gone, or of a plugin that has, goes now.)
    MessageManager::callAsync ([safe = SafePointer<PluginScreen> (this)]
    {
        if (safe != nullptr)
        {
            safe->dropStalePictures();
            safe->changed();
        }
    });
}

void PluginScreen::componentMovedOrResized (Component& c, bool, bool wasResized)
{
    if (auto* k = keptFor (shownId); k != nullptr && k->editor == &c)
    {
        // a plugin that made itself another size: fitted to the space again and centred
        if (wasResized && ! fitting)
        {
            fitEditor (*k);
            changed();
        }
    }
    else if (live && host != nullptr && hostAt != areaInWindow())
    {
        placeChanged();   // (a parent moved, taking this component with it)
    }
}

void PluginScreen::componentVisibilityChanged (Component&)   { update(); }   // (a parent hidden or shown: another tab, the screen itself)

/*  Every parent is listened to: hiding one, or moving one, tells this component nothing by itself, and the
    plugin's view would stay in the window over whatever is shown next. */
void PluginScreen::watch (bool on)
{
    for (auto& c : watched)
        if (c != nullptr)
            c->removeComponentListener (this);

    watched.clear();

    if (on)
        for (auto* c = getParentComponent(); c != nullptr; c = c->getParentComponent())
        {
            c->addComponentListener (this);
            watched.add (c);
        }
}

//==============================================================================
/*  The place changed (Player settings opened, the window is being resized). A plugin is not asked for a new size
    at every step: its picture stands in, and it is fitted once when the place has stopped changing. */
void PluginScreen::placeChanged()
{
    if (live)
    {
        leaveLive (true);
        settling = true;
    }

    if (settling)
        notBefore = jmax (notBefore, nowMs() + settleMs);

    repaint();
}

void PluginScreen::resized()                 { placeChanged(); changed(); }
void PluginScreen::moved()                   { placeChanged(); }
void PluginScreen::visibilityChanged()       { update(); }
void PluginScreen::parentHierarchyChanged()  { watch (true); update(); }

void PluginScreen::timerCallback()
{
    ++ticks;

    // (moved with a parent, which tells nobody: the view of its own must be where this component is)
    if (live && host != nullptr && hostAt != areaInWindow())
        placeChanged();

    // Something of Live Room's where the plugin is, which nobody covered it for: the net under PlayerScreen's own
    // calls. Looked for a few times a second, and only while the plugin's view is in the window or the net has it out.
    if (ticks % 4 == 0 && (live || covers.contains ("net")))
    {
        if (const auto over = somethingOver(); over && live)
        {
            ++netCovers;
            cover ("net");
        }
        else if (! over && covers.contains ("net"))
        {
            uncover ("net");
        }
    }

    update();
}

/*  Whether a press at the plugin's place would go to something of Live Room's other than this component: a sheet,
    a question, a panel. Asked of Live Room's own components, which the plugin's view is not one of.
    Only a net, and it sees only components that take clicks. The rule stays that whoever draws over the plugin's
    place covers it first (cover, uncover): a notice or a drag picture, which take no clicks, is not seen here. */
bool PluginScreen::somethingOver() const
{
    auto* peer = getPeer();
    const auto at = pluginBounds();

    if (peer == nullptr || at.isEmpty() || ! isShowing())
        return false;

    auto& top = peer->getComponent();

    for (const auto f : { Point<float> (0.5f, 0.5f), Point<float> (0.2f, 0.2f), Point<float> (0.8f, 0.2f), Point<float> (0.2f, 0.8f), Point<float> (0.8f, 0.8f) })
    {
        const auto mine = Point<int> (at.getX() + roundToInt (f.x * (float) at.getWidth()), at.getY() + roundToInt (f.y * (float) at.getHeight()));

        if (auto* c = top.getComponentAt (top.getLocalPoint (this, mine)); c != nullptr && c != this && ! c->isParentOf (this))
            return true;
    }

    return false;
}

//==============================================================================
Component* PluginScreen::windowContents() const
{
    auto* top = getTopLevelComponent();

    if (auto* window = dynamic_cast<ResizableWindow*> (top))
        if (auto* content = window->getContentComponent())
            return content;

    return top;
}

/*  The keyboard to Live Room's own view and its contents. onlyIfInside: only when the plugin's view (or
    something in it, a text field being typed into) has it now; otherwise it is left where it is, which may be
    another window. */
void PluginScreen::giveKeyboardBack (bool onlyIfInside)
{
    auto* hostPeer = host != nullptr ? host->getPeer() : nullptr;
    auto* mainPeer = getPeer();   // (asked now: the pointer kept from ensureHost is only as fresh as the last time the host was placed)

    if (hostPeer == nullptr || mainPeer == nullptr || mainPeer == hostPeer)
        return;

    if (onlyIfInside && ! pluginScreenHasKeyboard (hostPeer->getNativeHandle()))
        return;

    pluginScreenKeyboardTo (mainPeer->getNativeHandle());

    if (auto* contents = windowContents(); contents != nullptr && contents != this && contents->isShowing())
        if (Component::getCurrentlyFocusedComponent() == nullptr)
            contents->grabKeyboardFocus();
}

bool PluginScreen::keyFromPlugin (const KeyPress& key)
{
    auto& list = handedOn (key) ? keysHandedOn : keysDropped;
    list.add (key.getTextDescription());

    if (list.size() > 40)
        list.remove (0);

    // Whatever comes of it, the key ends here. Left unused it would go on up the window's own views to the main
    // window, whose menu-bar keys would act on a key that was meant to be dropped, or on one a second time.
    if (handedOn (key))
        if (auto* contents = windowContents(); contents != nullptr && contents != this)
        {
            const ScopedValueSetter<bool> now (handingOn, true);   // (the main window takes no key while a plugin has the keyboard, but this one)
            contents->keyPressed (key);
        }

    return true;
}

//==============================================================================
void PluginScreen::changed()
{
    Told now;
    now.state = state();
    now.live = live;
    now.whole = whole;
    now.scale = shownScale;
    now.bounds = pluginBounds();

    if (now == told)
        return;

    told = now;
    repaint();

    if (onChange != nullptr)
        onChange();
}

void PluginScreen::paint (Graphics& g)
{
    // Only the picture, and only while the plugin's own view is not in the window. The ground is the screen's, and
    // shows through beside the picture and where there is none yet.
    if (live || shownId == 0)
        return;

    if (const auto* picture = pictureFor (shownId); picture != nullptr && picture->image.isValid())
    {
        const auto at = fitted (getLocalBounds(), picture->size, picture->resizable).at;
        g.reduceClipRegion (getLocalBounds());
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (picture->image, at.toFloat());
    }
}

//==============================================================================
var PluginScreen::describe() const
{
    auto* o = new DynamicObject();
    const auto s = state();
    o->setProperty ("member", shownId);
    o->setProperty ("effects", effects);
    o->setProperty ("chain", chain);
    o->setProperty ("effect", effects && shownId != 0 ? "effect " + String (shownId) : String());   // (as the Studio names it)
    o->setProperty ("scrolled", String (scrolled().x) + " " + String (scrolled().y));
    o->setProperty ("mostScroll", String (mostScroll().x) + " " + String (mostScroll().y));
    o->setProperty ("yielded", yielded);
    o->setProperty ("madeToLeave", madeToLeave);   // (how often the other place went live and made this one leave first)
    o->setProperty ("timesLive", timesLive);
    o->setProperty ("screens", (int) screens.size());

    {
        // every place's host view as the window has it: at most one may be visible (the architect's rule), and the
        // place that is live is the one whose it is
        int hosts = 0, visible = 0, liveNow = 0;

        for (auto* s : screens)
        {
            hosts += s->host != nullptr ? 1 : 0;
            visible += s->host != nullptr && s->host->isVisible() ? 1 : 0;
            liveNow += s->live ? 1 : 0;
        }

        o->setProperty ("hostViews", hosts);
        o->setProperty ("hostViewsVisible", visible);
        o->setProperty ("placesLive", liveNow);
        o->setProperty ("isLiveOne", liveOne == this);
        o->setProperty ("windowChildViews", getPeer() != nullptr ? pluginScreenTestChildViews (getPeer()->getNativeHandle()) : String ("no window"));
    }

    o->setProperty ("state", s == State::nobody ? "nobody" : s == State::opening ? "opening" : s == State::ready ? "ready" : "noEditor");
    o->setProperty ("live", live);
    o->setProperty ("atRest", atRest);
    o->setProperty ("showing", isShowing());
    o->setProperty ("settling", settling);
    o->setProperty ("covers", covers.joinIntoString (","));
    o->setProperty ("bounds", rectVar (pluginBounds()));
    o->setProperty ("area", rectVar (getLocalBounds()));
    o->setProperty ("inWindow", rectVar (areaInWindow()));
    o->setProperty ("wholeFits", whole);
    o->setProperty ("scale", shownScale);
    o->setProperty ("wanted", String (wantedSize().x) + "x" + String (wantedSize().y));
    o->setProperty ("ownScalePercent", ownScalePercent());
    o->setProperty ("hostShowing", host != nullptr && host->isVisible());
    o->setProperty ("host", host != nullptr ? rectVar (host->getBounds()) : var());
    o->setProperty ("hasKeyboard", host != nullptr && host->getPeer() != nullptr && pluginScreenHasKeyboard (host->getPeer()->getNativeHandle()));
    o->setProperty ("keyboard", hostParent != nullptr ? pluginScreenTestResponder (hostParent, host != nullptr && host->getPeer() != nullptr ? host->getPeer()->getNativeHandle() : nullptr) : String ("no window"));
    o->setProperty ("focused", Component::getCurrentlyFocusedComponent() != nullptr ? String (typeid (*Component::getCurrentlyFocusedComponent()).name()) : String());

    if (auto* peer = getPeer())
        o->setProperty ("window", rectVar (peer->getComponent().getLocalBounds()));

    Array<var> editors;

    for (auto& k : kept)
    {
        auto* e = new DynamicObject();
        e->setProperty ("member", k.memberId);
        e->setProperty ("alive", k.editor != nullptr);
        e->setProperty ("visible", k.editor != nullptr && k.editor->isVisible());
        e->setProperty ("resizable", k.resizable);
        e->setProperty ("at", k.editor != nullptr ? rectVar (k.editor->getBounds()) : var());
        editors.add (var (e));
    }

    o->setProperty ("kept", editors);
    Array<var> pics;

    for (auto& [id, p] : pictures)
    {
        auto* e = new DynamicObject();
        e->setProperty ("member", id);
        e->setProperty ("pixels", String (p.image.getWidth()) + "x" + String (p.image.getHeight()));
        e->setProperty ("points", String (p.size.x) + "x" + String (p.size.y));
        e->setProperty ("blank", flat (p.image));
        pics.add (var (e));
    }

    o->setProperty ("pictures", pics);
    o->setProperty ("pictureLog", pictureLog.joinIntoString ("; "));
    o->setProperty ("lastPicture", lastPicture);
    o->setProperty ("made", made);
    o->setProperty ("letGo", letGo);
    o->setProperty ("netCovers", netCovers);
    o->setProperty ("makeMs", lastMakeMs);
    o->setProperty ("showMs", lastShowMs);
    o->setProperty ("pictureMs", lastPictureMs);
    o->setProperty ("keysHandedOn", keysHandedOn.joinIntoString (","));
    o->setProperty ("keysDropped", keysDropped.joinIntoString (","));
    return var (o);
}

String PluginScreen::test (const StringArray& w)
{
    const auto verb = w[0];

    if (verb == "member")           setMember (w[1].getIntValue());
    else if (verb == "rest")        setAtRest (w[1] == "on");
    else if (verb == "cover")       cover (w[1]);
    else if (verb == "uncover")     uncover (w[1]);
    else if (verb == "clearkeys")   { keysHandedOn.clear(); keysDropped.clear(); }
    else if (verb == "scroll")      setScroll ({ w[1].getIntValue(), w[2].getIntValue() });
    else if (verb == "golive")      // put in the window whether it should be or not (its tab hidden): what the other place then does is the test
    {
        if (shownId == 0 || ! goLive (shownId))
            return "plugin screen: could not go live\n";
    }
    else if (verb == "activate")    pluginScreenTestActivate (hostParent);
    else if (verb == "keyboard")    // keyboard [x y]: into the plugin at that point of the area (fractions; the middle of the plugin if none)
    {
        const auto at = pluginBounds().toFloat();
        const auto x = w.size() > 2 ? w[1].getFloatValue() : at.getCentreX() / (float) jmax (1, getWidth());
        const auto y = w.size() > 2 ? w[2].getFloatValue() : at.getCentreY() / (float) jmax (1, getHeight());

        if (! (live && host != nullptr && host->getPeer() != nullptr && pluginScreenTestKeyboardInto (host->getPeer()->getNativeHandle(), x, y)))
            return "plugin screen: nothing at " + String (x, 2) + " " + String (y, 2) + " takes the keyboard (live " + String ((int) live) + "): "
                     + (host != nullptr && host->getPeer() != nullptr ? pluginScreenTestViews (host->getPeer()->getNativeHandle()) : String ("no view")) + "\n";
    }
    else if (verb == "key")
    {
        struct Key { const char* name; int code; juce_wchar character; };
        static const Key keys[] = { { "space", 49, ' ' }, { "escape", 53, 27 }, { "return", 36, '\r' }, { "backspace", 51, 127 }, { "delete", 117, 0xF728 },
                                    { "up", 126, 0xF700 }, { "down", 125, 0xF701 }, { "left", 123, 0xF702 }, { "right", 124, 0xF703 },
                                    { "pageup", 116, 0xF72C }, { "pagedown", 121, 0xF72D },
                                    { "r", 15, 'r' }, { "k", 40, 'k' }, { "m", 46, 'm' }, { "a", 0, 'a' }, { "z", 6, 'z' }, { "1", 18, '1' }, { "2", 19, '2' } };

        for (const auto& k : keys)
            if (w[1] == k.name)
            {
                pluginScreenTestKey (hostParent, k.code, String::charToString (k.character), w[2] == "cmd");
                return {};
            }

        return "plugin screen: no such key: " + w[1] + "\n";
    }
    else if (verb == "pictry")      // the picture asked for now, both ways, and whether each came back blank (nothing is kept)
    {
        auto* m = effects ? nullptr : engine.find (shownId);   // (the old way pictures a member's editor: not for an effect)
        auto* k = keptFor (shownId);

        if (! live || m == nullptr || k == nullptr || k->editor == nullptr || host == nullptr || host->getPeer() == nullptr)
            return "pictry: not live\n";

        const auto part = k->editor->getBounds().getIntersection (host->getLocalBounds());
        auto* view = host->getPeer()->getNativeHandle();
        const int reads = 1;
        double tookMs = 0.0;
        auto mine = [&]   { const auto t = nowMs(); auto i = pluginScreenPicture (view, part.getX(), part.getY(), part.getWidth(), part.getHeight()); tookMs = nowMs() - t; return i; };
        const auto wholeFirst = w[1] == "wholefirst";
        auto old = [&]   { const auto t = nowMs(); const auto i = engine.editors.picture (*m); return String (flat (i) ? "blank" : "taken") + " " + String (roundToInt (nowMs() - t)) + "ms"; };
        Image first;
        auto fresh = [&]
        {
            const auto i = mine();

            if (! first.isValid())
                first = i;

            return String (flat (i) ? "blank" : "taken") + " read " + String (reads) + " " + String (roundToInt (tookMs)) + "ms";
        };

        String said ("pictry: ");

        if (wholeFirst)
            said << "the old way first " << old() << ", ";

        said << "new " << fresh();
        said << ", new again " << fresh();
        said << ", the old way " << old();
        said << ", new after it " << fresh();

        if (w.size() > 2 && w[2].isNotEmpty())
        {
            File file (w[2]);
            file.deleteFile();

            if (FileOutputStream out (file); out.openedOk() && first.isValid())
                PNGImageFormat().writeImageToStream (first, out);
        }

        return said + (pluginScreenDisplayAsleep() ? " (display asleep)" : "") + "\n";
    }
    else if (verb == "state")       File (w[1]).replaceWithText (JSON::toString (describe()));
    else if (verb == "windowshot")   // the whole window as the system draws it, the plugin's own view included
    {
        const auto image = captureNativeView (hostParent != nullptr ? hostParent : (getPeer() != nullptr ? getPeer()->getNativeHandle() : nullptr));
        File file (w[1]);
        file.deleteFile();

        if (FileOutputStream out (file); out.openedOk() && image.isValid())
            PNGImageFormat().writeImageToStream (image, out);
    }
    else if (verb == "shot")
    {
        // what stands in the area now: the plugin's own view as the system draws it, or what this component paints
        Image image;

        if (auto* k = keptFor (shownId); live && k != nullptr && k->editor != nullptr && host != nullptr && host->getPeer() != nullptr)
        {
            const auto part = k->editor->getBounds().getIntersection (host->getLocalBounds());
            image = pluginScreenPicture (host->getPeer()->getNativeHandle(), part.getX(), part.getY(), part.getWidth(), part.getHeight());
        }
        else
        {
            image = createComponentSnapshot (getLocalBounds(), true, 2.0f);
        }

        File file (w[1]);
        file.deleteFile();

        if (FileOutputStream out (file); out.openedOk() && image.isValid())
            PNGImageFormat().writeImageToStream (image, out);
    }
    else
    {
        return "plugin screen: no such word: " + w.joinIntoString (" ") + "\n";
    }

    return {};
}
