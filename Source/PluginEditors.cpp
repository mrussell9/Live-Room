#include "PluginEditors.h"
#include "Engine.h"

namespace
{
struct OwnWindow final : public DocumentWindow
{
    OwnWindow (const String& title, AudioProcessor& p, std::function<void()> onCloseIn)
        : DocumentWindow (title, Colour (0xff1a1a1a), DocumentWindow::closeButton | DocumentWindow::minimiseButton),
          onClose (std::move (onCloseIn))
    {
        setUsingNativeTitleBar (true);

        // (the caller has made sure the plugin has no editor anywhere else. hasEditor is not asked first: for a
        //  VST3 JUCE answers it by making a second view of the plugin and throwing it away)
        AudioProcessorEditor* editor = p.createEditorAndMakeActive();

        if (editor == nullptr)
            editor = new GenericAudioProcessorEditor (p);   // a plugin with no window of its own: its parameters as sliders

        setContentOwned (editor, true);
        setResizable (editor->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    ~OwnWindow() override   { clearContentComponent(); }

    void closeButtonPressed() override
    {
        auto f = onClose;   // the callback deletes this window
        f();
    }

    std::function<void()> onClose;
};
}

//==============================================================================
PluginEditors::PluginEditors (Engine& e) : engine (e) {}

PluginEditors::~PluginEditors()
{
    jassert (editors.empty());   // (Engine's destructor calls releaseAll while the members are still there)
}

PluginEditors::Place PluginEditors::placeOf (const Member& m) const
{
    return m.window != nullptr ? Place::ownWindow
         : onStage (m.id)      ? Place::stage
                               : Place::none;
}

bool PluginEditors::onStage (int memberId) const
{
    const auto found = editors.find ({ false, memberId });
    return found != editors.end() && found->second.editor != nullptr;
}

bool PluginEditors::inStudio (int effectId) const
{
    const auto found = editors.find ({ true, effectId });
    return found != editors.end() && found->second.editor != nullptr;
}

//==============================================================================
void PluginEditors::openOwnWindow (Member& m)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (m.window != nullptr)
    {
        m.window->toFront (true);
        return;
    }

    auto* p = m.processor();

    if (p == nullptr)
        return;

    letGo ({ false, m.id }, true, true);   // one editor: the Stage's goes, and the window gets a new one

    if (p->getActiveEditor() != nullptr)
    {
        jassertfalse;   // an editor nobody asked this class for: a window now would be a list of sliders
        return;
    }

    const auto id = m.id;
    const AudioProcessorGraph::Node::Ptr holding = m.pluginNode;   // (the plugin lives until this function ends, whatever happens meanwhile)
    auto window = std::make_unique<OwnWindow> (m.name + " - " + p->getName(), *p,
                                               [this, id]
                                               {
                                                   if (auto* member = engine.find (id))
                                                       closeOwnWindow (*member);
                                               });

    // A plugin that runs the event loop while it makes its editor lets a phone's command take the plugin, or the
    // player, away underneath (none known to do it). Then `m` may be gone. The window and its editor are deleted
    // here, while `holding` still keeps the plugin alive (an editor's destructor asks its plugin); the plugin goes
    // when this function ends, on the message thread (architect's review of 0efcfd0).
    if (auto* now = engine.find (id); now != &m || now->processor() != p)
    {
        window.reset();
        return;
    }

    m.window = std::move (window);

    engine.sendChangeMessage();
}

bool PluginEditors::closeOwnWindow (Member& m)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (m.window == nullptr)
        return false;

    m.window.reset();
    engine.syncDrumSettings (m);   // (what was changed in Superior Drummer's own window)
    engine.sendChangeMessage();
    return true;
}

//==============================================================================
AudioProcessorEditor* PluginEditors::takeForStage (Member& m)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (m.window != nullptr)   // its own window wins until it is closed
        return nullptr;

    const Key key { false, m.id };

    if (key == going)          // its editor is being deleted now, and its plugin may be next
        return nullptr;

    auto* p = m.processor();

    if (p == nullptr)
        return nullptr;

    if (auto* already = held (key, *p))
        return already;

    if (p->getActiveEditor() != nullptr)
    {
        jassertfalse;   // an editor nobody asked this class for
        return nullptr;
    }

    const auto id = m.id;
    const AudioProcessorGraph::Node::Ptr holding = m.pluginNode;   // (as in openOwnWindow: the plugin lives until this function ends)
    auto* editor = p->createEditorAndMakeActive();

    if (editor == nullptr)
        return nullptr;

    // the plugin or the player taken away while the editor was being made: the editor is deleted first, its plugin after
    if (auto* now = engine.find (id); now != &m || now->processor() != p)
    {
        delete editor;
        return nullptr;
    }

    return keep (key, *p, editor);
}

void PluginEditors::leaveStage (int memberId)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo ({ false, memberId }, false, true);
}

//==============================================================================
AudioProcessorEditor* PluginEditors::takeForStudio (int effectId, const std::shared_ptr<AudioProcessor>& plugin)
{
    JUCE_ASSERT_MESSAGE_THREAD
    const Key key { true, effectId };

    if (plugin == nullptr || key == going || key == making)
        return nullptr;

    const auto holding = plugin;   // (the plugin lives until this function ends, and after it for as long as the entry does)
    auto& p = *holding;

    if (auto* already = held (key, p))
        return already;

    // An effect has one editor like any plugin. With its own window open (the Studio's EffectWindow) the place is
    // given nothing and says so; that is no fault, so no assert (architect, 2026-12-11).
    if (p.getActiveEditor() != nullptr)
        return nullptr;

    // A plugin that runs the event loop while it makes its editor lets the effect be removed underneath (none is
    // known to do it). `holding` keeps the plugin alive across the call, as the member's node does on the Stage;
    // if the effect was released meanwhile (the Studio always releases before it lets a plugin go), the editor is
    // deleted here, first, and the plugin goes when this function ends, on the message thread.
    const ScopedValueSetter<Key> now (making, key);
    const ScopedValueSetter<bool> flag (releasedWhileMaking, false);
    auto* editor = p.createEditorAndMakeActive();

    if (editor == nullptr)
        editor = new GenericAudioProcessorEditor (p);   // a plugin with no window of its own: its parameters as sliders

    if (releasedWhileMaking)
    {
        delete editor;
        return nullptr;
    }

    return keep (key, p, editor, holding);
}

void PluginEditors::leaveStudio (int effectId)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo ({ true, effectId }, false, false);
}

void PluginEditors::releaseEffect (int effectId)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo ({ true, effectId }, true, false);
}

//==============================================================================
AudioProcessorEditor* PluginEditors::held (Key key, const AudioProcessor& p)
{
    const auto found = editors.find (key);

    if (found == editors.end())
        return nullptr;

    if (found->second.editor != nullptr && found->second.of == &p)
        return found->second.editor;

    if (found->second.editor == nullptr)
    {
        editors.erase (found);   // (deleted behind our back: JUCE's pointer is null with it)
        return nullptr;
    }

    // Another plugin under the same number, and the editor of the one before still here: whoever changed the
    // plugin did not release it first (Engine::clearPlugin and Studio::onEffectGoing both do). It goes now.
    jassertfalse;
    letGo (key, true, false);
    return nullptr;
}

AudioProcessorEditor* PluginEditors::keep (Key key, AudioProcessor& p, AudioProcessorEditor* editor, std::shared_ptr<AudioProcessor> alive)
{
    Held h;
    h.editor = editor;
    h.of = &p;
    h.alive = std::move (alive);
    h.arrived = editor->getLocalBounds();
    h.resizable = editor->isResizable();
    editors[key] = h;
    return editor;
}

void PluginEditors::letGo (Key key, bool tellPlace, bool sync)
{
    if (key == making)
        releasedWhileMaking = true;   // (asked to go while takeForStudio is still making it: that call deletes it)

    const auto found = editors.find (key);

    if (found == editors.end())
        return;

    // (a copy: with it an effect's plugin is kept alive to the end of this function, past the deleting of its editor)
    const auto h = found->second;
    editors.erase (found);   // (first: whatever is called below finds it gone, and cannot come round again)

    if (h.editor == nullptr)
        return;

    const ScopedValueSetter<Key> now (going, key);   // (nothing is given for this key until its editor is gone)

    // the place that holds it is told, and only that one: an editor has one holder
    if (tellPlace)
        if (auto& tell = key.effect ? onLeavingStudio : onLeavingStage; tell != nullptr)
            tell (key.id);

    if (h.editor != nullptr)
    {
        if (giveSizeBack && h.resizable && h.editor->getLocalBounds() != h.arrived)
            h.editor->setSize (h.arrived.getWidth(), h.arrived.getHeight());

        delete h.editor.getComponent();
    }

    if (sync && ! key.effect)   // (Superior Drummer's editor-side settings: a member's plugin only)
        if (auto* m = engine.find (key.id); m != nullptr && m->processor() != nullptr)
            engine.syncDrumSettings (*m);   // (what was changed in Superior Drummer while it stood on the Stage)
}

//==============================================================================
void PluginEditors::release (Member& m)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo ({ false, m.id }, true, false);
    m.window.reset();
}

void PluginEditors::releaseAll()
{
    JUCE_ASSERT_MESSAGE_THREAD

    while (! editors.empty())
        letGo (editors.begin()->first, true, false);

    for (auto* m : engine.members)
        m->window.reset();
}

//==============================================================================
Component* PluginEditors::shownComponent (const Member& m) const
{
    if (m.window != nullptr)
        return m.window->getContentComponent();

    if (const auto found = editors.find ({ false, m.id }); found != editors.end() && found->second.editor != nullptr && found->second.editor->isShowing())
        return found->second.editor.getComponent();

    return nullptr;
}

bool PluginEditors::showing (const Member& m) const
{
    auto* c = shownComponent (m);
    return c != nullptr && c->getPeer() != nullptr;
}

Image PluginEditors::picture (const Member& m) const
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto* c = shownComponent (m);
    auto* peer = c != nullptr ? c->getPeer() : nullptr;

    if (peer == nullptr)
        return {};

    auto image = captureNativeView (peer->getNativeHandle());

    if (! image.isValid())
        return {};

    // only the editor: without the rest of the window it stands in
    auto& top = peer->getComponent();
    const auto scale = (float) image.getWidth() / (float) jmax (1, top.getWidth());
    const auto area = (top.getLocalArea (c, c->getLocalBounds()).toFloat() * scale).toNearestInt().getIntersection (image.getBounds());

    if (area.isEmpty())
        return {};

    return area == image.getBounds() ? image : image.getClippedImage (area);
}

bool PluginEditors::press (const Member& m, float xFraction, float yFraction) const
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto* c = shownComponent (m);
    auto* peer = c != nullptr ? c->getPeer() : nullptr;

    if (peer == nullptr)
        return false;

    auto& top = peer->getComponent();
    const auto area = top.getLocalArea (c, c->getLocalBounds()).toFloat();

    if (area.isEmpty() || top.getWidth() <= 0 || top.getHeight() <= 0)
        return false;

    clickNativeView (peer->getNativeHandle(),
                     (area.getX() + xFraction * area.getWidth()) / (float) top.getWidth(),
                     (area.getY() + yFraction * area.getHeight()) / (float) top.getHeight());
    return true;
}
