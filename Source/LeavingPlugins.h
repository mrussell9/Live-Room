#pragma once
#include <JuceHeader.h>
#include <deque>
#include "PluginTrace.h"

/*  Plugins on their way out (docs/architecture.md section 6, "A plugin on its way out").

    A plugin that nothing uses any more (out of the graph or the Studio's snapshot, its editor already deleted by
    PluginEditors) is not destroyed where its last holder lets go. It is handed here and our hold on it is let go
    later, from a timer on the message thread: not before `graceMs` have passed AND the timer has come round
    `graceTicks` times since (so a message thread that was held up for the whole grace time, by the next plugin
    loading, does not use the wait up), and one plugin per tick. A tick counts only if it comes at least `minTickMs`
    after the one before and after the last destructor returned: JUCE's timers catch up after the thread was held,
    and two callbacks on each other's heels are not two turns of the run loop (seen: two plugins let go 9 ms apart).

    Why: a precaution; the cause is not known. Archetype Nolly X (1.0.2, VST3 and Audio Unit) has crashed in its own
    code, in a message it had posted to itself, just after its editor and several of its instances were deleted in
    quick succession (2026-12-16 and 2026-12-18; a null pointer to one of its own threads). We were deleting in the
    documented order, and what sets the crash off was not found: it stopped happening before this was written, so
    nothing shows that this cures it. If what the plugin found null is cleared when its editor closes, no wait can
    help. What this does give, whatever the plugin: no plugin is destroyed inside the callback that created it or in
    the same turn of the run loop as its editor, its own queued messages get turns of the run loop while it still
    exists, and no plugin's destructor can run inside a hold on a chain (docs/realtime-rules.md 3.9), because the
    timer needs a turn of the run loop and a hold is one unbroken stretch of the message thread.

    What it does not give:
    - "Nothing of ours on the stack" only while no nested run loop is running. The timer is stopped (Pause) while we
      make or delete a plugin's editor or window, the places where a plugin might run the loop under us; anything
      else of ours that ran a nested loop would let the timer through.
    - For a node of the graph, ours may not be the last hold. JUCE keeps the render sequence the audio thread last
      took, and only the audio thread swaps it out: with a device that ran and then stopped, a removed node stays
      held there until the device runs again or the app quits, and the plugins held that way are destroyed together
      later, inside JUCE. That is older than this file and not ours to change; the trace's "plugin going" line says
      how many holds were left.
    - close() destroys what is waiting back to back, with no turn of the run loop between: the app is quitting.

    The cost: a plugin's memory is held a few seconds longer (a large drum kit stays loaded that long after its
    player changes instrument, beside the new one).

    Message thread only. Engine's destructor calls close(); after it, anything handed over is destroyed at once.    */
class LeavingPlugins final : private juce::Timer
{
public:
    static constexpr int graceMs = 2000;   // a plugin is kept at least this long after it was handed over,
    static constexpr int graceTicks = 8;   // ...and for at least this many counted ticks of the timer. Eight, not fewer
                                           // (architect, 2026-12-18): JUCE's Mac queue delivers up to four of our messages
                                           // each time its run-loop source fires, and a message the plugin had waiting at
                                           // the hand-over is delivered by the pass after the hand-over's at the latest
    static constexpr int tickMs = 100;     // the timer; at most one plugin is let go per tick
    static constexpr int minTickMs = 50;   // a tick counts only this long after the one before, and after the last plugin went

    LeavingPlugins() = default;
    ~LeavingPlugins() override   { close(); }

    /** A plugin nothing holds any more. */
    void keep (std::unique_ptr<juce::AudioPluginInstance> plugin)
    {
        if (plugin != nullptr)
        {
            juce::AudioProcessor* const is = plugin.get();
            add (std::shared_ptr<void> (std::move (plugin)), is, nullptr);
        }
    }

    /** A hold on a node already taken out of the graph: the plugin lives at least until this hold is let go. */
    void keep (juce::AudioProcessorGraph::Node::Ptr node)
    {
        if (node != nullptr)
        {
            auto* const is = node->getProcessor();
            auto* const counted = node.get();
            add (std::make_shared<juce::AudioProcessorGraph::Node::Ptr> (std::move (node)), is, counted);
        }
    }

    /** Everything waiting is destroyed now, back to back, and from now on nothing waits. */
    void close()
    {
        JUCE_ASSERT_MESSAGE_THREAD
        closed = true;
        stopTimer();

        while (! waiting.empty())
            letGoOfFirst();
    }

    int numWaiting() const   { return (int) waiting.size(); }

    /** While one of these exists, nothing waiting is let go: taken round our own calls into a plugin that may run
        the run loop (an editor or its window made or deleted), so that no other plugin is destroyed under them. */
    struct Pause final
    {
        Pause()    { JUCE_ASSERT_MESSAGE_THREAD ++paused; }
        ~Pause()   { --paused; }
        JUCE_DECLARE_NON_COPYABLE (Pause)
    };

private:
    struct Waiting
    {
        std::shared_ptr<void> thing;
        const void* plugin = nullptr;                              // (for the trace only: never used as a plugin)
        juce::AudioProcessorGraph::Node* node = nullptr;           // (the node `thing` holds, if it is one: for its count of holds)
        juce::uint32 since = 0;
        int tick = 0;                                              // the tick count when it was handed over
    };

    void add (std::shared_ptr<void> thing, juce::AudioProcessor* plugin, juce::AudioProcessorGraph::Node* node)
    {
        JUCE_ASSERT_MESSAGE_THREAD
        pluginTrace ([&] { return "plugin leaving " + tracePtr (plugin) + " " + (plugin != nullptr ? plugin->getName() : juce::String()); });

        if (closed)
        {
            // (the engine is going: here and now, on the message thread)
            pluginTrace ([&] { return "plugin going " + tracePtr (plugin) + " (closing)"; });
            thing.reset();
            pluginTrace ([] { return "plugin gone"; });
            return;
        }

        waiting.push_back ({ std::move (thing), plugin, node, juce::Time::getMillisecondCounter(), ticks });

        if (! isTimerRunning())
            startTimer (tickMs);
    }

    void letGoOfFirst()
    {
        auto first = std::move (waiting.front());
        waiting.pop_front();   // (out of the list first: a plugin's destructor may run the run loop, and with it us)
        pluginTrace ([&] { return "plugin going " + tracePtr (first.plugin) + " after " + juce::String (ticks - first.tick) + " ticks"
                                    + (first.node != nullptr ? ", " + juce::String (first.node->getReferenceCount() - 1) + " other holds" : juce::String())
                                    + (closed ? " (closing)" : ""); });
        first.thing.reset();
        pluginTrace ([] { return "plugin gone"; });
    }

    void timerCallback() override
    {
        if (paused > 0)
            return;   // (inside one of our calls into a plugin, or inside the destructor of the one before: not now)

        if (juce::Time::getMillisecondCounter() - lastTick < (juce::uint32) minTickMs)
            return;   // (on the heels of the last one, or of a plugin's going: not a turn of its own)

        lastTick = juce::Time::getMillisecondCounter();
        ++ticks;

        if (waiting.empty())
        {
            stopTimer();
            return;
        }

        const auto& first = waiting.front();

        if (juce::Time::getMillisecondCounter() - first.since < (juce::uint32) graceMs || ticks - first.tick < graceTicks)
            return;

        const Pause pause;
        letGoOfFirst();
        lastTick = juce::Time::getMillisecondCounter();   // (the next tick is counted from the destructor's end)
    }

    std::deque<Waiting> waiting;
    int ticks = 0;
    juce::uint32 lastTick = 0;
    bool closed = false;
    static inline int paused = 0;   // (message thread only)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeavingPlugins)
};
