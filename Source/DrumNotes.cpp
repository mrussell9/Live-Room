#include "DrumNotes.h"
#include "PluginParameters.h"
#include "SuperiorState.h"

namespace drumnotes
{
String noteName (int note)
{
    return String (note) + String (CharPointer_UTF8 (" \xc2\xb7 ")) + MidiMessage::getMidiNoteName (note, true, true, 3);
}

Result setNotes (Engine& engine, Member& m, int box, const String& pad, const Array<int>& notes, bool takeFromOthers, bool testRefuse)
{
    Result result;

    if (m.processor() == nullptr || ! isSuperior (m))
    {
        result.ok = false;
        result.message = "This member isn't playing Superior Drummer.";
        return result;
    }

    auto& processor = *m.processor();

    // The plugin's whole state exactly as it hands it over now: what goes back if the change doesn't hold.
    MemoryBlock stateBefore;
    processor.getStateInformation (stateBefore);
    const auto before = superior::read (processor);
    String problem, changed;

    if (before.isEmpty())   problem = "Live Room could not read Superior Drummer's settings.";
    else                    changed = superior::withNotes (before, box, pad, notes, takeFromOthers, problem);

    if (problem.isEmpty() && changed.isNotEmpty() && changed != before)
    {
        const auto started = Time::getMillisecondCounterHiRes();
        const auto written = superior::write (processor, changed);
        auto held = written && superior::sameMapping (superior::read (processor), changed);
        result.millis = roundToInt (Time::getMillisecondCounterHiRes() - started);

        // developer aid, only in a test copy: behave as if the plugin had not held the change
        if (testRefuse && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
            held = false;

        if (held)
        {
            result.changed = true;
            engine.touch();               // plugin settings are part of the saved band
            engine.refreshVelocity (m);   // the notes have moved: the member's velocity curves follow them
        }
        else
        {
            // Once, and with the very bytes it gave: no editing of whatever it holds now, and no trying again.
            processor.setStateInformation (stateBefore.getData(), (int) stateBefore.getSize());
            problem = superior::sameMapping (superior::read (processor), before)
                        ? "Superior Drummer did not keep that change, so the drums are as they were."
                        : "Superior Drummer did not keep that change and could not be put back as it was. Check the plugin on the computer.";
        }
    }

    result.ok = problem.isEmpty();
    result.message = problem;
    return result;
}

Result learn (Engine& engine, Member& m, int box, const String& pad, int note, bool choke, const Array<int>* keep)
{
    Result result;

    if (m.processor() == nullptr || ! isSuperior (m) || ! isPositiveAndBelow (note, 128))
    {
        result.ok = false;
        result.message = "Nothing to learn into.";
        return result;
    }

    const auto text = superior::read (*m.processor());
    const auto kit = superior::describe (text);
    const auto maps = superior::mapping (text);
    const superior::Articulation* target = nullptr;
    String targetPiece, ownerName;
    auto ownerInSamePiece = false;

    const auto pieceLabel = [&kit] (int b)
    {
        for (const auto& p : kit.pieces)
            if (p.box == b)
                return p.label;

        return String();
    };

    for (const auto& map : maps)
        for (const auto& a : map.pads)
        {
            if (map.box == box && a.pad == pad)
            {
                target = &a;
                targetPiece = pieceLabel (map.box);
            }
            else if (a.notes.contains (note) && ownerName.isEmpty())
            {
                ownerName = pieceLabel (map.box) + ": " + a.label;
                ownerInSamePiece = map.box == box;
            }
        }

    if (target == nullptr)
    {
        result.ok = false;
        result.message = "That drum is no longer in the kit.";
        return result;
    }

    if (target->isControl())
    {
        result.ok = false;
        result.message = target->label + " follows a pedal or sensor, not a note.";
        return result;
    }

    const auto here = targetPiece + ": " + target->label;
    auto notes = keep != nullptr ? *keep : target->notes;

    if (choke && (target->notes.contains (note) || ownerInSamePiece) && keep == nullptr)
    {
        result.message = "Choke heard on note " + noteName (note) + ". That note already plays " + targetPiece
                       + ", so grabbing the cymbal stops it. Nothing needed changing.";
        return result;
    }

    if (notes.contains (note) && target->notes.contains (note) && keep == nullptr)
    {
        result.message = "Note " + noteName (note) + " already plays " + here + ".";
        return result;
    }

    notes.addIfNotAlreadyThere (note);
    result = setNotes (engine, m, box, pad, notes, true);

    if (result.ok)
        result.message = (choke ? "Choke heard on note " + noteName (note) + ". It now plays " : "Note " + noteName (note) + " now plays ") + here
                       + (ownerName.isNotEmpty() ? " (it played " + ownerName + " before)." : ".");

    return result;
}
}
