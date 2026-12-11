#include "PluginEmbedTrial.h"

#include <mach/mach.h>

// EMBED TRIAL: see PluginEmbedTrial.h. Message thread only.

namespace
{
double nowMs()   { return Time::getMillisecondCounterHiRes(); }

int64 footprintNow()
{
    task_vm_info_data_t info {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    return task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count) == KERN_SUCCESS ? (int64) info.phys_footprint : 0;
}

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

void writePng (const Image& image, const File& file)
{
    file.deleteFile();
    FileOutputStream out (file);

    if (out.openedOk() && image.isValid())
        PNGImageFormat().writeImageToStream (image, out);
}
}

bool PluginEmbedTrial::wanted()
{
    return SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty()
        && SystemStats::getEnvironmentVariable ("LIVEROOM_EMBED_TRIAL", {}).isNotEmpty();
}

PluginEmbedTrial::PluginEmbedTrial (Engine& e, Component& roomArea, Component& windowIn, std::function<int()> selectedId, std::function<void (int)> selectIn)
    : engine (e), room (roomArea), window (windowIn), selected (std::move (selectedId)), select (std::move (selectIn))
{
    setOpaque (true);
    addAndMakeVisible (body);
    addAndMakeVisible (ownWindow);
    addAndMakeVisible (back);

    back.onClick = [this]
    {
        if (follow)   select (0);
        else          show (0);
    };

    ownWindow.onClick = [this]
    {
        // one editor for each plugin. In its own window: "Show it here" closes that window, and the timer brings
        // the plugin back. Here: its own window is opened, and the owner of editors takes ours for it.
        if (auto* m = engine.find (shownId); m != nullptr && m->processor() != nullptr)
        {
            if (m->window != nullptr)   engine.editors.closeOwnWindow (*m);
            else                        engine.openEditor (*m);
        }
    };

    room.addChildComponent (this);
    room.addComponentListener (this);
    window.addKeyListener (this);
    startTimerHz (60);
}

PluginEmbedTrial::~PluginEmbedTrial()
{
    stopTimer();

    if (topLevel != nullptr)
        topLevel->removeKeyListener (&topKeys);

    window.removeKeyListener (this);
    room.removeComponentListener (this);

    while (! held.empty())
        forget (held.back().memberId, true);
}

//==============================================================================
void PluginEmbedTrial::Body::paint (Graphics& g)
{
    g.fillAll (Colour (0xff1a1a1a));

    if (picture.isValid())
        g.drawImage (picture, pictureAt.toFloat());

    if (message.isNotEmpty())
    {
        g.setColour (Colour (0xffb4b4b4));
        g.setFont (FontOptions (14.0f));
        g.drawText (message, getLocalBounds(), Justification::centred);
    }
}

void PluginEmbedTrial::paint (Graphics& g)
{
    auto bar = getLocalBounds().removeFromTop (headerHeight);
    g.setColour (Colour (0xff2a2a2a));
    g.fillRect (bar);
    g.setColour (Colour (0xff0c0c0c));
    g.fillRect (bar.removeFromBottom (1));

    auto* m = engine.find (shownId);

    if (m == nullptr)
        return;

    // the player, then the plugin; the Main mix level at the right, before the two buttons
    auto* owner = m->ownerId != 0 ? engine.find (m->ownerId) : m;
    auto text = bar.withTrimmedLeft (12).withTrimmedRight (getWidth() - ownWindow.getX() + 12);
    const auto level = "Main mix " + String (m->gainDb, 1) + " dB";

    g.setFont (FontOptions (13.0f));
    g.setColour (Colour (0xffb4b4b4));
    g.drawText (level, text.removeFromRight (130), Justification::centredRight);
    g.setFont (FontOptions (14.0f, Font::bold));
    g.setColour (Colour (0xffe8e8e8));
    const auto name = owner != nullptr ? owner->name : m->name;
    g.drawText (name, text.removeFromLeft (jmin (text.getWidth(), GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 14)), Justification::centredLeft);
    g.setFont (FontOptions (13.0f));
    g.setColour (Colour (0xffb4b4b4));
    g.drawText (m->plugin.has_value() ? m->plugin->name : String ("No plugin"), text, Justification::centredLeft);
}

void PluginEmbedTrial::resized()
{
    auto area = getLocalBounds();
    auto bar = area.removeFromTop (headerHeight).reduced (8, 6);
    back.setBounds (bar.removeFromRight (120));
    bar.removeFromRight (6);
    ownWindow.setBounds (bar.removeFromRight (160));
    layoutBody();
    fit();
}

void PluginEmbedTrial::moved()               { layoutBody(); }
void PluginEmbedTrial::visibilityChanged()   { if (ownView) body.setVisible (isVisible()); }

void PluginEmbedTrial::layoutBody()
{
    const auto area = getLocalBounds().withTrimmedTop (headerHeight);

    // as a view of its own the area is placed in the window; it is clipped to the room, as a child component would be
    if (ownView)   body.setBounds (window.getLocalArea (this, area).getIntersection (window.getLocalArea (&room, room.getLocalBounds())));
    else           body.setBounds (area);
}

/*  The area under the header as a view of its own inside the window (JUCE: a component on the desktop with the
    window's view as its parent, the way a plugin's editor sits in a host). The plugin's view then lies inside
    that view and is clipped by it. Editors are let go of first: they are made again in the new place. */
void PluginEmbedTrial::setOwnView (bool on)
{
    if (on == ownView)
        return;

    const auto was = shownId;
    show (0);

    while (! held.empty())
        forget (held.back().memberId, true);

    ownView = on;

    if (on)
    {
        removeChildComponent (&body);
        body.setOpaque (true);
        body.addToDesktop (0, windowView());
    }
    else
    {
        body.removeFromDesktop();
        addAndMakeVisible (body);
    }

    layoutBody();
    body.setVisible (! on || isVisible());
    show (was);
}

/*  The plugin drawn smaller (or larger) than it is. JUCE is left out of it (a transform on the editor is undone by
    JUCE's VST3 window, which takes it for the display's scale and sizes the plugin's view up again): the plugin's
    view is given a smaller frame and told to draw its natural size into it, each time JUCE has placed it. The
    plugin is asked nothing and told nothing. The editor component keeps its natural size underneath. */
void PluginEmbedTrial::setZoom (float z)
{
    zoom = z;
    place();
}

Rectangle<int> PluginEmbedTrial::seenAt (AudioProcessorEditor& e) const
{
    const auto at = ownView ? e.getBounds().translated (body.getX(), body.getY()) : window.getLocalArea (&body, e.getBounds());
    return at.withSize (roundToInt ((float) e.getWidth() * zoom), roundToInt ((float) e.getHeight() * zoom));
}

void PluginEmbedTrial::componentMovedOrResized (Component& c, bool, bool wasResized)
{
    if (&c == &room)
    {
        if (isVisible() && ! sliding && ! heldAt)
            setBounds (room.getLocalBounds());
    }
    else if (wasResized && ! fitting)   // (a plugin that changed its own size: kept in the middle)
    {
        place();
    }
}

bool PluginEmbedTrial::TopKeys::keyPressed (const KeyPress& key, Component* from)
{
    if (from != owner.topLevel.getComponent() || Component::getCurrentlyFocusedComponent() != nullptr)
        return false;

    owner.keysAtTop.add (key.getTextDescription());
    return owner.forward && owner.window.keyPressed (key);
}

bool PluginEmbedTrial::keyPressed (const KeyPress& key, Component*)
{
    keysSeen.add (key.getTextDescription());   // (only noted: the window goes on to use it)
    return false;
}

//==============================================================================
PluginEmbedTrial::Held* PluginEmbedTrial::heldFor (int memberId)
{
    for (auto& h : held)
        if (h.memberId == memberId)
            return &h;

    return nullptr;
}

AudioProcessorEditor* PluginEmbedTrial::make (Member& m)
{
    auto* p = m.processor();

    if (p == nullptr)
        return nullptr;

    Held h;
    h.memberId = m.id;
    h.footprintBefore = footprintNow();
    const auto started = nowMs();
    auto* editor = engine.editors.takeForStage (m);   // (the one owner of editors: nothing while the plugin's own window is open)

    if (editor == nullptr)
        return nullptr;

    h.createMs = nowMs() - started;
    h.natural = editor->getLocalBounds();
    h.resizable = editor->isResizable();
    h.editor = editor;
    body.addChildComponent (editor);
    editor->addComponentListener (this);
    held.push_back (h);
    return editor;
}

void PluginEmbedTrial::forget (int memberId, bool deleteIt)
{
    for (size_t i = 0; i < held.size(); ++i)
        if (held[i].memberId == memberId)
        {
            auto editor = held[i].editor;
            held.erase (held.begin() + (std::ptrdiff_t) i);

            if (editor != nullptr)
            {
                editor->removeComponentListener (this);

                // (the owner asks the plugin for the size it arrived with, then deletes it: PluginEditors::leaveStage)
                if (deleteIt)
                {
                    const ScopedValueSetter<bool> guard (fitting, true);
                    engine.editors.leaveStage (memberId);
                }
            }

            return;
        }
}

void PluginEmbedTrial::pluginGoing (int memberId)
{
    forget (memberId, false);   // (PluginEditors::onLeavingStage: the owner deletes the editor itself, right after this)

    if (noEditorId == memberId)
        noEditorId = 0;

    if (memberId == shownId)
    {
        inOwnWindow = false;   // (said again by the timer if it is the plugin's own window that took the editor)
        body.message = "The plugin is loading";
        body.repaint();
    }
}

int PluginEmbedTrial::pluginMemberFor (int id) const
{
    auto* m = engine.find (id);

    if (m == nullptr)
        return 0;

    if (m->processor() != nullptr || m->loading)
        return id;

    for (auto* a : engine.attachmentsOf (m->ownerId != 0 ? m->ownerId : id))
        if (a->processor() != nullptr && ! a->standby)
            return a->id;

    return id;   // (shown with "No plugin here")
}

void* PluginEmbedTrial::windowView() const
{
    auto* peer = window.getPeer();
    return peer != nullptr ? peer->getNativeHandle() : nullptr;
}

void* PluginEmbedTrial::editorView (AudioProcessorEditor& editor) const
{
    for (auto* child : editor.getChildren())
        if (auto* native = dynamic_cast<NSViewComponent*> (child))
            return native->getView();

    return nullptr;
}

//==============================================================================
void PluginEmbedTrial::show (int memberId)
{
    if (memberId == shownId && (isVisible() || memberId == 0))
        return;

    hideShown();
    shownId = memberId;
    inOwnWindow = false;
    heldAt = false;
    zoomed = false;   // (the next editor's view is left alone unless it is drawn smaller itself)
    sliding = pendingEditor = waitingForPicture = madeNew = false;
    body.message = {};
    body.picture = {};
    createMs = layoutMs = freeMs = pictureMs = 0.0;

    if (memberId == 0)
    {
        setVisible (false);
        return;
    }

    shownAt = nowMs();
    setBounds (room.getLocalBounds());
    setVisible (true);
    toFront (false);

    if (slide == Slide::picture)
    {
        // the panel slides with the plugin's last picture in it; the plugin itself is made and shown when it has arrived
        if (auto found = pictures.find (memberId); found != pictures.end())
        {
            body.picture = found->second.first;
            body.pictureAt = found->second.second;
        }

        pendingEditor = true;
    }
    else
    {
        bring();
    }

    if (slide != Slide::off)
    {
        sliding = true;
        slideStart = lastStep = nowMs();
        stepIntervals.clear();
        stepCosts.clear();
        setTopLeftPosition (getWidth(), 0);
    }

    repaint();
}

void PluginEmbedTrial::bring()
{
    pendingEditor = false;
    auto* m = engine.find (shownId);

    if (m == nullptr || m->processor() == nullptr)
    {
        body.message = m != nullptr && m->loading ? "The plugin is loading" : "No plugin here";
        body.repaint();
        return;
    }

    if (m->window != nullptr)   // one editor for each plugin, and its own window wins until it is closed
    {
        inOwnWindow = true;
        body.message = "Open in its own window. Close that window to have it here again.";
        body.repaint();
        return;
    }

    const auto started = nowMs();
    auto* h = heldFor (shownId);

    if (h == nullptr || h->editor == nullptr)
    {
        forget (shownId, false);
        madeNew = make (*m) != nullptr;
        h = heldFor (shownId);
    }

    createMs = nowMs() - started;

    if (h == nullptr || h->editor == nullptr)
    {
        noEditorId = shownId;
        body.message = "This plugin has no window of its own";
        body.repaint();
        return;
    }

    const auto placed = nowMs();
    body.message = {};
    h->editor->setVisible (true);
    fit();
    layoutMs = nowMs() - placed;
    waitingForPicture = true;

    MessageManager::callAsync ([safe = SafePointer<PluginEmbedTrial> (this), at = shownAt]
    {
        if (safe != nullptr && approximatelyEqual (safe->shownAt, at))
            safe->freeMs = nowMs() - at;   // the message thread free again: the first moment a click would be heard
    });
}

void PluginEmbedTrial::hideShown()
{
    if (auto* h = heldFor (shownId); h != nullptr && h->editor != nullptr && h->editor->getParentComponent() == &body)
    {
        if (slide == Slide::picture && h->editor->isVisible())
            if (auto image = captureNativeView (editorView (*h->editor)); ! flat (image))
                pictures[shownId] = { image, h->editor->getBounds() };

        if (keep)   h->editor->setVisible (false);
        else        forget (shownId, true);

        // the plugin's view had the keyboard and is gone (or hidden): without this nothing of Live Room's has it,
        // and Escape and the Stage's keys do nothing until something of Live Room's is clicked
        if (refocus)
            window.grabKeyboardFocus();
    }
}

void PluginEmbedTrial::fit()
{
    auto* h = heldFor (shownId);

    if (h == nullptr || h->editor == nullptr || fitting || h->editor->getParentComponent() != &body)
        return;

    {
        const ScopedValueSetter<bool> guard (fitting, true);

        // a plugin that can be resized is asked for the whole area; what it answers with is what it gets
        // (JUCE asks the plugin's checkSizeConstraint, then tells it onSize: the host's side of VST3 resizing)
        if (h->resizable && fitToArea && ! body.getLocalBounds().isEmpty())
            h->editor->setSize (body.getWidth(), body.getHeight());
    }

    if (zoomToFit && ! h->resizable && h->editor->getWidth() > 0 && h->editor->getHeight() > 0)
        zoom = jmin (1.0f, (float) body.getWidth() / (float) h->editor->getWidth(), (float) body.getHeight() / (float) h->editor->getHeight());
    else if (h->resizable)
        zoom = 1.0f;

    place();
}

void PluginEmbedTrial::place()
{
    auto* h = heldFor (shownId);

    if (h == nullptr || h->editor == nullptr || h->editor->getParentComponent() != &body)
        return;

    auto& e = *h->editor;
    const auto w = (float) e.getWidth() * zoom, tall = (float) e.getHeight() * zoom;
    e.setTopLeftPosition (roundToInt (jmax (0.0f, ((float) body.getWidth() - w) * 0.5f)), roundToInt (jmax (0.0f, ((float) body.getHeight() - tall) * 0.5f)));

    if (! approximatelyEqual (zoom, 1.0f) || zoomed)
    {
        embedTrialZoom (editorView (e), e.getWidth(), e.getHeight(), zoom);
        zoomed = ! approximatelyEqual (zoom, 1.0f);
    }
}

//==============================================================================
void PluginEmbedTrial::timerCallback()
{
    ++ticks;

    if (topLevel == nullptr && window.getTopLevelComponent() != &window)
    {
        topLevel = window.getTopLevelComponent();
        topLevel->addKeyListener (&topKeys);
    }

    if (const auto text = String (inOwnWindow ? "Show it here" : "Open in its own window"); ownWindow.getButtonText() != text)
        ownWindow.setButtonText (text);

    if (sliding)
    {
        const auto now = nowMs();
        stepIntervals.add (now - lastStep);
        lastStep = now;
        const auto p = jlimit (0.0, 1.0, (now - slideStart) / 220.0);
        const auto eased = 1.0 - std::pow (1.0 - p, 3.0);
        setTopLeftPosition (roundToInt ((1.0 - eased) * getWidth()), 0);
        stepCosts.add (nowMs() - now);

        if (p >= 1.0)
        {
            sliding = false;

            if (pendingEditor)
            {
                bring();
                body.picture = {};
                body.repaint();
            }
        }
    }

    if (follow && ticks % 2 == 0)
        if (const auto id = selected(); id != followed)
        {
            followed = id;
            show (pluginMemberFor (id));
        }

    // an editor that is gone, or that the plugin's own window has taken for itself
    for (size_t i = held.size(); i-- > 0;)
    {
        const auto id = held[i].memberId;

        if (held[i].editor == nullptr)
        {
            held.erase (held.begin() + (std::ptrdiff_t) i);
        }
        else if (held[i].editor->getParentComponent() != &body)
        {
            forget (id, false);

            if (id == shownId)
            {
                inOwnWindow = true;
                body.message = "Open in its own window. Close that window to have it here again.";
                body.repaint();
            }
        }
    }

    if (shownId != 0 && isVisible() && ! sliding && ! pendingEditor && heldFor (shownId) == nullptr)
    {
        auto* m = engine.find (shownId);

        if (m == nullptr)
        {
            show (0);
        }
        else if (m->window != nullptr)
        {
            if (! inOwnWindow)
            {
                inOwnWindow = true;
                body.message = "Open in its own window. Close that window to have it here again.";
                body.repaint();
            }
        }
        else if (m->processor() != nullptr && m->processor()->getActiveEditor() == nullptr && noEditorId != shownId)
        {
            inOwnWindow = false;   // (its own window was closed, or the plugin has loaded: it comes back here)
            shownAt = nowMs();
            bring();
        }
    }

    // a plugin drawn smaller: its view loses that when the plugin places itself again a moment after it appears
    if (! approximatelyEqual (zoom, 1.0f) && ! sliding)
        if (auto* h = heldFor (shownId); h != nullptr && h->editor != nullptr && h->editor->getParentComponent() == &body && h->editor->isVisible())
            if (embedTrialZoom (editorView (*h->editor), h->editor->getWidth(), h->editor->getHeight(), zoom, &zoomFound) != 0)
                ++zoomFixes;

    if (waitingForPicture && ticks % 3 == 0)
    {
        auto* h = heldFor (shownId);

        if (h == nullptr || h->editor == nullptr || nowMs() - shownAt > 6000.0)
            waitingForPicture = false;
        else if (! flat (captureNativeView (editorView (*h->editor))))
        {
            pictureMs = nowMs() - shownAt;   // (within about 50 ms, and each look costs a few ms itself)
            waitingForPicture = false;
        }
    }

    if (isVisible() && ticks % 20 == 0)
        repaint (0, 0, getWidth(), headerHeight);   // (the Main mix level)
}

//==============================================================================
var PluginEmbedTrial::state()
{
    auto* root = new DynamicObject();
    auto* m = engine.find (shownId);
    root->setProperty ("shown", shownId);
    root->setProperty ("visible", isVisible());
    root->setProperty ("follow", follow);
    root->setProperty ("keep", keep);
    root->setProperty ("fit", fitToArea);
    root->setProperty ("slide", slide == Slide::off ? "off" : slide == Slide::live ? "live" : "picture");
    root->setProperty ("sliding", sliding);
    root->setProperty ("inOwnWindow", inOwnWindow);
    root->setProperty ("windowOpen", m != nullptr && m->window != nullptr);
    root->setProperty ("message", body.message);
    root->setProperty ("plugin", m != nullptr && m->plugin.has_value() ? m->plugin->name : String());
    root->setProperty ("room", rectVar (window.getLocalArea (&room, room.getLocalBounds())));
    root->setProperty ("panel", rectVar (window.getLocalArea (this, getLocalBounds())));
    root->setProperty ("area", ownView ? rectVar (body.getBounds()) : rectVar (window.getLocalArea (&body, body.getLocalBounds())));
    root->setProperty ("windowSize", rectVar (window.getLocalBounds()));
    root->setProperty ("footprintMB", (double) footprintNow() / 1048576.0);
    root->setProperty ("ownView", ownView);
    root->setProperty ("zoom", zoom);
    root->setProperty ("zoomToFit", zoomToFit);
    root->setProperty ("zoomFixes", zoomFixes);
    root->setProperty ("zoomFound", zoomFound);
    root->setProperty ("giveSizeBack", giveSizeBack);
    root->setProperty ("screenAccess", embedTrialScreenAccess());

    Array<var> ids;

    for (auto& h : held)
        ids.add (h.memberId);

    root->setProperty ("held", ids);

    if (auto* h = heldFor (shownId); h != nullptr && h->editor != nullptr)
    {
        auto& e = *h->editor;
        auto* o = new DynamicObject();
        o->setProperty ("at", rectVar (seenAt (e)));
        o->setProperty ("size", rectVar (e.getLocalBounds()));
        o->setProperty ("natural", rectVar (h->natural));
        o->setProperty ("resizable", h->resizable);
        o->setProperty ("resizableNow", e.isResizable());
        o->setProperty ("createMs", h->createMs);
        o->setProperty ("footprintBeforeMB", (double) h->footprintBefore / 1048576.0);
        o->setProperty ("spills", ! window.getLocalArea (&room, room.getLocalBounds()).contains (seenAt (e)));
        o->setProperty ("showing", e.isShowing());

        for (auto* child : e.getChildren())
            if (dynamic_cast<NSViewComponent*> (child) != nullptr)
                o->setProperty ("inner", rectVar (child->getBounds()));

        root->setProperty ("editor", var (o));
        root->setProperty ("keyboard", embedTrialResponder (windowView(), editorView (e)));
    }
    else
    {
        root->setProperty ("keyboard", embedTrialResponder (windowView(), nullptr));
    }

    auto* focused = Component::getCurrentlyFocusedComponent();
    root->setProperty ("focus", focused == nullptr ? String ("nothing")
                                 : (heldFor (shownId) != nullptr && heldFor (shownId)->editor != nullptr
                                    && (focused == heldFor (shownId)->editor.getComponent() || heldFor (shownId)->editor->isParentOf (focused)) ? String ("the plugin's editor")
                                                                                                                                             : String (typeid (*focused).name())));

    auto* last = new DynamicObject();
    last->setProperty ("madeNew", madeNew);
    last->setProperty ("createMs", createMs);
    last->setProperty ("layoutMs", layoutMs);
    last->setProperty ("freeMs", freeMs);
    last->setProperty ("pictureMs", pictureMs);
    last->setProperty ("waitingForPicture", waitingForPicture);
    root->setProperty ("last", var (last));

    auto* s = new DynamicObject();
    Array<var> gaps, costs;

    for (auto v : stepIntervals)   gaps.add (v);
    for (auto v : stepCosts)       costs.add (v);

    s->setProperty ("intervalsMs", gaps);
    s->setProperty ("costsMs", costs);
    root->setProperty ("slideSteps", var (s));

    Array<var> keys;

    for (auto& k : keysSeen)
        keys.add (k);

    root->setProperty ("keysSeen", keys);

    Array<var> top;

    for (auto& k : keysAtTop)
        top.add (k);

    root->setProperty ("keysAtTop", top);
    root->setProperty ("forward", forward);
    root->setProperty ("refocus", refocus);
    return var (root);
}

/*  What the plugin answers when it is asked for other sizes, each asked the way fit() asks. The size it had is
    asked for again at the end. */
var PluginEmbedTrial::probe()
{
    Array<var> rows;
    auto* h = heldFor (shownId);

    if (h == nullptr || h->editor == nullptr)
        return rows;

    auto& e = *h->editor;
    const auto before = e.getBounds();
    const ScopedValueSetter<bool> guard (fitting, true);

    static constexpr int asked[][2] = { { 1, 1 }, { 400, 300 }, { 640, 400 }, { 860, 406 }, { 940, 506 }, { 1140, 646 }, { 1620, 826 }, { 2260, 1186 },
                                        { 3200, 2000 }, { 1140, 300 }, { 500, 1186 }, { 1141, 646 }, { 1150, 646 }, { 1200, 646 }, { 1140, 700 } };

    for (auto& size : asked)
    {
        e.setSize (size[0], size[1]);
        auto* o = new DynamicObject();
        o->setProperty ("askedW", size[0]); o->setProperty ("askedH", size[1]);
        o->setProperty ("gotW", e.getWidth()); o->setProperty ("gotH", e.getHeight());

        for (auto* child : e.getChildren())
            if (dynamic_cast<NSViewComponent*> (child) != nullptr)
            {
                o->setProperty ("innerW", child->getWidth());
                o->setProperty ("innerH", child->getHeight());
            }

        rows.add (var (o));
    }

    e.setSize (before.getWidth(), before.getHeight());
    e.setTopLeftPosition (before.getPosition());
    return rows;
}

String PluginEmbedTrial::test (const StringArray& w)
{
    const auto verb = w[1];
    const auto on = w[2] == "on";
    auto* h = heldFor (shownId);
    auto* editor = h != nullptr ? h->editor.getComponent() : nullptr;

    // a point given as fractions of the plugin's own view, as fractions of the window's
    const auto inWindow = [this, editor] (float x, float y) -> Point<float>
    {
        if (editor == nullptr)
            return { x, y };

        const auto at = seenAt (*editor).toFloat();
        return { (at.getX() + x * at.getWidth()) / (float) window.getWidth(), (at.getY() + y * at.getHeight()) / (float) window.getHeight() };
    };

    const auto clicks = verb == "dblclick" ? 2 : 1;

    if (verb == "show")            { follow = false; show (w[2].getIntValue()); }
    else if (verb == "hide")       { follow = false; show (0); }
    else if (verb == "follow")     { follow = on; followed = -1; }
    else if (verb == "keep")       { keep = on; if (! keep) for (size_t i = held.size(); i-- > 0;) if (held[i].memberId != shownId) forget (held[i].memberId, true); }
    else if (verb == "fit")        { fitToArea = on; fit(); }
    else if (verb == "ownview")    setOwnView (on);
    else if (verb == "zoomfit")    { zoomToFit = on; if (! on) zoom = 1.0f; fit(); }
    else if (verb == "zoomfixes")  zoomFixes = 0;
    else if (verb == "zoom")       setZoom (w[2].getFloatValue());   // zoom <factor>: drawn at that scale by Live Room, the plugin not told
    else if (verb == "scale" && editor != nullptr)   // scale <factor>: the plugin asked to scale itself (VST3's content scale), then placed again
    {
        const ScopedValueSetter<bool> guard (fitting, true);
        editor->setScaleFactor (w[2].getFloatValue());
    }
    else if (verb == "slide")      slide = w[2] == "live" ? Slide::live : w[2] == "picture" ? Slide::picture : Slide::off;
    else if (verb == "state")      File (w[2]).replaceWithText (JSON::toString (state()));
    else if (verb == "probe")      File (w[2]).replaceWithText (JSON::toString (probe()));
    else if (verb == "windows")    File (w[2]).replaceWithText (embedTrialWindows());
    else if (verb == "winshot")    writePng (embedTrialWindowPicture (w[2].getIntValue()), File (w[3]));
    else if (verb == "activate")   embedTrialActivate (windowView());
    else if (verb == "clearkeys")  { keysSeen.clear(); keysAtTop.clear(); }
    else if (verb == "forward")    forward = on;
    else if (verb == "givesizeback") { giveSizeBack = on; engine.editors.giveSizeBack = on; }
    else if (verb == "ownwindow")  ownWindow.onClick();   // the header's button: "Open in its own window", or "Show it here"
    else if (verb == "refocus")    refocus = on;
    else if (verb == "focus")      window.grabKeyboardFocus();
    else if (verb == "size" && editor != nullptr)
    {
        {
            const ScopedValueSetter<bool> guard (fitting, true);
            editor->setSize (w[2].getIntValue(), w[3].getIntValue());
        }

        place();
    }
    else if (verb == "at")   // at <fraction>: the panel held part of the way through its slide (0: in place)
    {
        heldAt = w[2].getFloatValue() > 0.0f;
        setTopLeftPosition (roundToInt (w[2].getFloatValue() * (float) getWidth()), 0);
    }
    else if (verb == "shot")   // shot <file.png> [plugin]: the whole window as the system draws it, or only the plugin's view
    {
        auto* view = w[3] == "plugin" && editor != nullptr ? editorView (*editor) : windowView();
        writePng (captureNativeView (view), File (w[2]));
    }
    else if (verb == "click" || verb == "rightclick" || verb == "dblclick")   // click <x> <y>: in the plugin's view, as fractions of it | click window <x> <y>: of the window
    {
        // click popup <index> <x> <y>: in another window of the app (a plugin's menu), by its place in the windows list, as fractions of it
        if (w[2] == "popup")
        {
            if (auto* view = embedTrialWindowContent (w[3].getIntValue()))
                embedTrialDrag (view, w[4].getFloatValue(), w[5].getFloatValue(), w[4].getFloatValue(), w[5].getFloatValue(), verb == "rightclick", clicks);
            else
                return "embed click popup: no such window: " + w[3] + "\n";

            return {};
        }

        const auto whole = w[2] == "window";
        const auto at = whole ? Point<float> (w[3].getFloatValue(), w[4].getFloatValue()) : inWindow (w[2].getFloatValue(), w[3].getFloatValue());
        embedTrialDrag (windowView(), at.x, at.y, at.x, at.y, verb == "rightclick", clicks);
    }
    else if (verb == "drag")   // drag <x0> <y0> <x1> <y1>: in the plugin's view
    {
        const auto from = inWindow (w[2].getFloatValue(), w[3].getFloatValue()), to = inWindow (w[4].getFloatValue(), w[5].getFloatValue());
        embedTrialDrag (windowView(), from.x, from.y, to.x, to.y, false);
    }
    else if (verb == "key")   // key <space|escape|return|up|down|left|right|a letter> [cmd]: a key through the app's own event queue, as a pressed one arrives
    {
        struct Key { const char* name; int code; juce_wchar character; };
        static const Key keys[] = { { "space", 49, ' ' }, { "escape", 53, 27 }, { "return", 36, '\r' },
                                    { "up", 126, 0xF700 }, { "down", 125, 0xF701 }, { "left", 123, 0xF702 }, { "right", 124, 0xF703 },
                                    { "r", 15, 'r' }, { "k", 40, 'k' }, { "a", 0, 'a' }, { "z", 6, 'z' }, { "1", 18, '1' } };

        for (const auto& k : keys)
            if (w[2] == k.name)
            {
                embedTrialKey (windowView(), k.code, String::charToString (k.character), w[3] == "cmd");
                return {};
            }

        return "embed key: no such key: " + w[2] + "\n";
    }
    else
    {
        return "embed: no such word: " + w.joinIntoString (" ") + "\n";
    }

    return {};
}
