#pragma once
#include <JuceHeader.h>
#include <iostream>

/*  When plugins and their editors come and go, as lines on stderr (a test copy's app.log), for the day a plugin
    crashes in its own code and the crash report shows nothing of ours (docs/architecture.md, "A plugin on its way
    out"). Only with LIVEROOM_TRACE_PLUGINS set; never called from the audio thread.

        TRACE <ms> M|x <what>        M: on the message thread, x: on another                                        */
inline bool pluginTraceOn()
{
    static const bool on = juce::SystemStats::getEnvironmentVariable ("LIVEROOM_TRACE_PLUGINS", {}).isNotEmpty();
    return on;
}

/** `text` is a function returning the line, called only when the trace is on. */
template <typename Text>
void pluginTrace (Text&& text)
{
    if (pluginTraceOn())
        std::cerr << "TRACE " << juce::String (juce::Time::getMillisecondCounterHiRes(), 1)
                  << (juce::MessageManager::existsAndIsCurrentThread() ? " M " : " x ") << juce::String (text()) << std::endl;
}

inline juce::String tracePtr (const void* p)   { return "0x" + juce::String::toHexString ((juce::pointer_sized_int) p); }
