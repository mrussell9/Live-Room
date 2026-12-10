#pragma once

#include <JuceHeader.h>

/*  The pedals inside a player's amp plugin, read and set from the Stage (docs/stage-photoreal-plan.md 9.5,
    Design/03-stage.md R6 to R9, docs/plugin-pedals.md sections 8 and 9). The calls are Engine's (Engine.h, "The
    pedals inside a player's plugin"); their code is in PluginPedals.cpp.

    Everything here is for the message thread only. A control is named by its plugin parameter's name, as
    controls.json has it ("Overdrive 1 Drive"). Parameters are found by name once for each plugin instance and
    dropped when it goes (Engine::clearPlugin); nothing listens to a parameter, values are read when asked for.
*/

/** One control as the plugin has it now. */
struct ControlValue
{
    bool known = false;          // false: no plugin behind it (none, loading, could not be loaded) or it has no such parameter.
                                 // Nothing else here means anything then: never show it as "off" or as a value
    float value = 0.0f;          // 0..1, the plugin's own
    String text;                 // in the plugin's own words: "50 %", "-12.0 dB", "1/8D", "On"
    String parameter;            // the parameter that was read. Not the one asked for while the control does its second job
    bool second = false;         // doing its second job: a delay's Time knob setting the note while Sync is not free;
                                 // one of the bass preamp's tone controls setting the EQ for distortion off
    bool idle = false;           // does nothing as the plugin is set now (Tone King's Time R while Stereo mode reads Single):
                                 // it reads, but beginControl refuses it
    int steps = 0;               // 0: turns smoothly. Otherwise how many positions it has (2, 3, 21), at k / (steps - 1)
    float defaultValue = 0.0f;   // the plugin's own default for this parameter (not what its Default preset holds)
    String defaultText;          // ...in its words
};

/** One pedal's lamp: its own switch, and the switch over its whole row. */
struct PedalLamp
{
    enum class Row { none, before, after, pedal };   // which switch stands over it: none; the pedals before the amp (or preamp);
                                                     // those after the amp (or cab); its own pedal's (the bass preamp's
                                                     // Distortion, under the preamp's bypass)

    String parameter;            // the pedal's own switch ("Overdrive 1 Active")
    String rowParameter;         // the switch over its row ("Pre FX Section Active"); empty for none
    Row row = Row::none;
    bool known = false;          // false: nothing to read (see ControlValue::known). Draw the lamp dark, say nothing
    bool on = false;             // the pedal's own switch
    bool rowOn = true;           // its row's (true when it has none)

    bool lit() const             { return known && on && rowOn; }
    bool notHeard() const        { return known && on && ! rowOn; }   // "On, not heard": on, but its whole row is off
};
