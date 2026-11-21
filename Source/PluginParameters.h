#pragma once

#include "Engine.h"

/** What Live Room shows of a plugin's parameters, wherever it shows them: on the phone (Remote.cpp) and
    in the catalogue the song adviser is given (SongTone.cpp).
*/

/*  The parameters of a plugin worth showing to a person, each with the group the plugin files it under. */
struct ShownParameter { AudioProcessorParameter* parameter; String group; };

inline void collectParameters (const AudioProcessorParameterGroup& group, const String& path, Array<ShownParameter>& into)
{
    for (auto* node : group)
    {
        if (auto* sub = node->getGroup())
        {
            collectParameters (*sub, path.isEmpty() ? sub->getName() : path + " / " + sub->getName(), into);
        }
        else if (auto* p = node->getParameter())
        {
            const auto name = p->getName (80);

            // Plugins built with JUCE list two thousand "MIDI CC" parameters that are of no use to a person.
            if (name.isEmpty() || name.startsWith ("MIDI CC") || ! p->isAutomatable())
                continue;

            into.add ({ p, path });
        }
    }
}

inline Array<ShownParameter> shownParameters (AudioProcessor& processor)
{
    Array<ShownParameter> list;
    collectParameters (processor.getParameterTree(), {}, list);
    return list;
}

inline bool isSuperior (const Member& m)   { return m.plugin && m.plugin->name.containsIgnoreCase ("Superior Drummer"); }
