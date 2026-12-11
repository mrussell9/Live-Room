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
    jassert (stage.empty());   // (Engine's destructor calls releaseAll while the members are still there)
}

PluginEditors::Place PluginEditors::placeOf (const Member& m) const
{
    return m.window != nullptr ? Place::ownWindow
         : onStage (m.id)      ? Place::stage
                               : Place::none;
}

bool PluginEditors::onStage (int memberId) const
{
    const auto found = stage.find (memberId);
    return found != stage.end() && found->second.editor != nullptr;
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

    letGo (m.id, true, true);   // one editor: the Stage's goes, and the window gets a new one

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

    if (m.id == goingId)       // its editor is being deleted now, and its plugin may be next
        return nullptr;

    auto* p = m.processor();

    if (p == nullptr)
        return nullptr;

    if (const auto found = stage.find (m.id); found != stage.end())
    {
        if (found->second.editor != nullptr)
            return found->second.editor;

        stage.erase (found);   // (deleted behind our back: JUCE's pointer is null with it)
    }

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

    OnStage s;
    s.editor = editor;
    s.arrived = editor->getLocalBounds();
    s.resizable = editor->isResizable();
    stage[m.id] = s;
    return editor;
}

void PluginEditors::leaveStage (int memberId)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo (memberId, false, true);
}

void PluginEditors::letGo (int memberId, bool tellStage, bool sync)
{
    const auto found = stage.find (memberId);

    if (found == stage.end())
        return;

    const auto held = found->second;
    stage.erase (found);   // (first: whatever is called below finds it gone, and cannot come round again)

    if (held.editor == nullptr)
        return;

    const ScopedValueSetter<int> going (goingId, memberId);   // (takeForStage gives nothing for this member until its editor is gone)

    if (tellStage && onLeavingStage != nullptr)
        onLeavingStage (memberId);

    if (held.editor != nullptr)
    {
        if (giveSizeBack && held.resizable && held.editor->getLocalBounds() != held.arrived)
            held.editor->setSize (held.arrived.getWidth(), held.arrived.getHeight());

        delete held.editor.getComponent();
    }

    if (sync)
        if (auto* m = engine.find (memberId); m != nullptr && m->processor() != nullptr)
            engine.syncDrumSettings (*m);   // (what was changed in Superior Drummer while it stood on the Stage)
}

//==============================================================================
void PluginEditors::release (Member& m)
{
    JUCE_ASSERT_MESSAGE_THREAD
    letGo (m.id, true, false);
    m.window.reset();
}

void PluginEditors::releaseAll()
{
    JUCE_ASSERT_MESSAGE_THREAD

    while (! stage.empty())
        letGo (stage.begin()->first, true, false);

    for (auto* m : engine.members)
        m->window.reset();
}

//==============================================================================
Component* PluginEditors::shownComponent (const Member& m) const
{
    if (m.window != nullptr)
        return m.window->getContentComponent();

    if (const auto found = stage.find (m.id); found != stage.end() && found->second.editor != nullptr && found->second.editor->isShowing())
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
