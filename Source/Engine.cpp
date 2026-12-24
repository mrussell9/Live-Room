#include "Engine.h"
#include "Studio/Studio.h"
#include "PluginParameters.h"
#include "SuperiorState.h"
#include "Presets.h"
#include "Amp.h"
#include "AmpPage.h"
#include "PlayerNeeds.h"
#include "TestEffect.h"
#include "Platform.h"

String instrumentLabel (InstrumentType t)
{
    switch (t)
    {
        case InstrumentType::drums:   return "Drums";
        case InstrumentType::guitar:  return "Guitar";
        case InstrumentType::bass:    return "Bass";
        case InstrumentType::keys:    return "Keys";
        case InstrumentType::vocals:  return "Vocals";
    }
    return {};
}

String defaultMemberName (InstrumentType t)
{
    switch (t)
    {
        case InstrumentType::drums:   return "Drummer";
        case InstrumentType::guitar:  return "Guitarist";
        case InstrumentType::bass:    return "Bassist";
        case InstrumentType::keys:    return "Keys";
        case InstrumentType::vocals:  return "Vocalist";
    }
    return {};
}

//==============================================================================
/*  What a kit of Superior Drummer's says about its hi-hat (see Member::HatNotes), from its settings text. The
    kit's own names decide: a pad called "... Trigger" is one of the two an electronic kit is meant to play
    (the pedal then chooses the sound); "Closed", "Open" and "Tight" pads are the sounds themselves, hit with
    the "Tip" or the "Edge"; the pedal's own sounds, the bell and the sequenced hits are left alone. An open
    pad doesn't say tip or edge in its name: its notes count as the tip (the bow), except 26, which is the
    note electronic kits send for the edge of an open hi-hat. With no text, `otherwise`.
*/
static Member::HatNotes hatNotesIn (const String& text, const Member::HatNotes& otherwise)
{
    if (text.isEmpty())
        return otherwise;

    Member::HatNotes found;
    const auto kit = superior::describe (text);

    for (const auto& map : superior::mapping (text))
    {
        auto isHat = false;

        for (const auto& piece : kit.pieces)
            isHat = isHat || (piece.box == map.box && ! piece.empty && piece.kind.containsIgnoreCase ("hat"));

        if (! isHat)
            continue;

        Array<int> opens;   // the numbers of its "Open 3" pads
        auto closed = false, tight = false;

        for (const auto& pad : map.pads)
        {
            const auto& name = pad.label;

            if (pad.isControl())
            {
                if (name.containsIgnoreCase ("Pedal") && ! pad.controllers.isEmpty())
                {
                    if (const auto number = pad.controllers[0].retainCharacters ("0123456789"); number.isNotEmpty() && number.getIntValue() < 120)
                        found.controller = number.getIntValue();

                    // The pedal's own "curve" in the settings has a point where each sound begins (measured: with
                    // points at 8, 30, 60, 90, 117 and 126 the trigger plays Open 5 up to 7, Open 4 from 8...).
                    for (int i = 1; i < pad.curve.size() - 1; ++i)
                        found.starts.add (jlimit (0, 128, (int) std::ceil (pad.curve[i].x * 127.0f - 0.01f)));
                }

                continue;
            }

            if (! name.containsIgnoreCase ("Pedal") && ! name.containsIgnoreCase ("Trigger"))
            {
                closed = closed || name.containsIgnoreCase ("Closed");
                tight = tight || name.containsIgnoreCase ("Tight");

                if (name.startsWithIgnoreCase ("Open ") && name.substring (5).containsOnly ("0123456789") && name.length() > 5)
                    opens.addIfNotAlreadyThere (name.substring (5).getIntValue());
            }

            const auto edge = name.containsIgnoreCase ("Edge");

            if (name.containsIgnoreCase ("Trigger"))
            {
                if (! pad.notes.isEmpty() && ! name.containsIgnoreCase ("Bell"))
                    (edge ? found.edgeTrigger : found.tipTrigger) = pad.notes[0];
            }
            else if (! name.containsIgnoreCase ("Pedal") && ! name.containsIgnoreCase ("Bell") && ! name.containsIgnoreCase ("Seq")
                     && (name.containsIgnoreCase ("Closed") || name.containsIgnoreCase ("Open") || name.containsIgnoreCase ("Tight")))
            {
                const auto says = edge || name.containsIgnoreCase ("Tip");

                for (const auto note : pad.notes)
                    if (isPositiveAndBelow (note, 128))
                        ((says ? edge : note == 26) ? found.edge : found.tip).addIfNotAlreadyThere (note);
            }
        }

        // What the sounds are called, from most open to tightest: the kit's own names if they come to as many
        // as the pedal's curve has stretches (Open 5 .. Open 1, Closed, Tight), or else just numbered.
        for (int i = 1; i < found.starts.size(); ++i)
            if (found.starts[i] < found.starts[i - 1])
                found.starts.clear();   // (not a curve this can read)

        if (! found.starts.isEmpty())
        {
            opens.sort();

            for (int i = opens.size(); --i >= 0;)   found.sounds.add ("Open " + String (opens[i]));
            if (closed)                             found.sounds.add ("Closed");
            if (tight)                              found.sounds.add ("Tight");

            if (found.sounds.size() != found.starts.size() + 1)
            {
                found.sounds.clear();

                for (int i = 0; i <= found.starts.size(); ++i)
                    found.sounds.add ("Sound " + String (i + 1));
            }
        }

        break;   // (the first hi-hat in the kit: the one the pedal works)
    }

    found.tip.sort();
    found.edge.sort();
    return found;
}

//==============================================================================
bool RecorderTap::start (const File& file, double sampleRate, TimeSliceThread& writerThread)
{
    stop();
    file.deleteFile();

    if (std::unique_ptr<OutputStream> stream { file.createOutputStream() })
    {
        WavAudioFormat wav;

        if (auto fileWriter = wav.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                                    .withNumChannels (2)
                                                                                    .withBitsPerSample (24)))
        {
            auto threaded = std::make_unique<AudioFormatWriter::ThreadedWriter> (fileWriter.release(), writerThread, 1 << 16);
            const SpinLock::ScopedLockType guard (lock);
            writer = std::move (threaded);
            return true;
        }
    }

    return false;
}

void RecorderTap::stop()
{
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> finished;

    {
        const SpinLock::ScopedLockType guard (lock);
        finished = std::move (writer);
    }

    finished.reset();   // writes out whatever is still buffered and closes the file
}

void RecorderTap::write (const AudioBuffer<float>& buffer)
{
    const SpinLock::ScopedTryLockType guard (lock);

    if (guard.isLocked() && writer != nullptr && buffer.getNumChannels() >= 2)
        writer->write (buffer.getArrayOfReadPointers(), buffer.getNumSamples());
}

//==============================================================================
void HatTrace::add (bool pedal, int channel, int note, int value, double at)
{
    const Event e { at >= 0.0 ? at : Time::getMillisecondCounterHiRes() * 0.001, pedal, channel, note, value };
    const ScopedLock guard (lock);
    events.push_back (e);

    if (events.size() > 24000)
        events.erase (events.begin(), events.begin() + 8000);

    ++count;
}

std::vector<HatTrace::Event> HatTrace::all() const
{
    const ScopedLock guard (lock);
    return events;
}

void HatTrace::clear()
{
    const ScopedLock guard (lock);
    events.clear();
    ++count;
}

bool HatTrace::withHit (const std::vector<Event>& events, size_t index)
{
    const auto at = events[index].at;

    for (auto i = index; i-- > 0 && at - events[i].at <= together;)
        if (! events[i].pedal)
            return true;

    for (auto i = index + 1; i < events.size() && events[i].at - at <= together; ++i)
        if (! events[i].pedal)
            return true;

    return false;
}

HatTrace::Summary HatTrace::summarise (const std::vector<Event>& events)
{
    Summary s;

    for (size_t i = 0; i < events.size(); ++i)
    {
        if (! events[i].pedal)
        {
            ++s.hits;
            continue;
        }

        ++s.pedal;
        ++(withHit (events, i) ? s.withHit : s.alone);
        s.lowest = s.lowest < 0 ? events[i].value : jmin (s.lowest, events[i].value);
        s.highest = jmax (s.highest, events[i].value);
    }

    return s;
}

String HatTrace::verdict (const Summary& s)
{
    if (s.pedal == 0)
        return "Nothing from the pedal yet. Move it slowly up and down a few times without hitting anything.";

    const auto counts = String (s.pedal) + " pedal message" + (s.pedal == 1 ? "" : "s") + ": " + String (s.alone) + " on their own, "
                      + String (s.withHit) + " with a hit. Lowest " + String (s.lowest) + ", highest " + String (s.highest) + ".";

    if (s.alone >= 5)
        return "The pedal streams: it reports its position while it moves, with no hit needed. " + counts;

    return "So far the pedal has only spoken alongside a hit. Move it slowly without hitting anything: if nothing blue appears, it does not stream. " + counts;
}

String HatTrace::asText (const std::vector<Event>& events)
{
    StringArray lines;
    lines.add ("seconds  what  channel  number  value  (pedal: controller number and position; hit: note and velocity)");
    const auto start = events.empty() ? 0.0 : events.front().at;

    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];
        lines.add (String (e.at - start, 4).paddedLeft (' ', 9) + "  " + (e.pedal ? (withHit (events, i) ? "pedal+hit" : "pedal    ") : "hit      ")
                   + "  " + String (e.channel).paddedLeft (' ', 2) + "  " + String (e.note).paddedLeft (' ', 3) + "  " + String (e.value).paddedLeft (' ', 3));
    }

    lines.add (verdict (summarise (events)));
    return lines.joinIntoString ("\n");
}

//==============================================================================
String MidiLog::describe (const MidiMessage& m)
{
    const auto channel = "ch " + String (m.getChannel()) + "  ";
    const auto note = [&m] { return String (m.getNoteNumber()) + " (" + MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 3) + ")"; };

    if (m.isNoteOn())            return channel + "Note on   " + note() + "  velocity " + String ((int) m.getVelocity());
    if (m.isNoteOff())           return channel + "Note off  " + note();
    if (m.isAftertouch())        return channel + "Poly aftertouch  " + note() + "  value " + String (m.getAfterTouchValue()) + "   <- cymbal choke";
    if (m.isChannelPressure())   return channel + "Channel pressure  value " + String (m.getChannelPressureValue());
    if (m.isController())        return channel + "Controller " + String (m.getControllerNumber()) + "  value " + String (m.getControllerValue());
    if (m.isProgramChange())     return channel + "Program change " + String (m.getProgramChangeNumber());
    if (m.isPitchWheel())        return channel + "Pitch bend " + String (m.getPitchWheelValue());
    if (m.isSysEx())             return "System exclusive, " + String (m.getSysExDataSize()) + " bytes";

    return "Other: " + String::toHexString (m.getRawData(), m.getRawDataSize());
}

void MidiLog::handleIncomingMidiMessage (MidiInput* source, const MidiMessage& m)
{
    if (m.isActiveSense() || m.isMidiClock())   // constant housekeeping messages would drown everything else
        return;

    const auto line = Time::getCurrentTime().formatted ("%H:%M:%S") + "." + String (Time::getCurrentTime().getMilliseconds()).paddedLeft ('0', 3)
                    + "   " + (source != nullptr ? source->getName() : String ("?")).substring (0, 22).paddedRight (' ', 22) + "  " + describe (m);

    const ScopedLock guard (lock);
    lines.add (line);

    if (lines.size() > 400)
        lines.removeRange (0, lines.size() - 400);

    ++count;
}

StringArray MidiLog::recent() const
{
    const ScopedLock guard (lock);
    return lines;
}

void MidiLog::clear()
{
    const ScopedLock guard (lock);
    lines.clear();
}

//==============================================================================
GainProcessor::GainProcessor()
    : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo())
                                       .withOutput ("Out", AudioChannelSet::stereo())
                                       .withOutput ("Send", AudioChannelSet::stereo()))
{
}

void GainProcessor::prepareToPlay (double sampleRate, int)
{
    smoothedL.reset (sampleRate, 0.03);
    smoothedL.setCurrentAndTargetValue (muted.load() ? 0.0f : gainL.load());
    smoothedR.reset (sampleRate, 0.03);
    smoothedR.setCurrentAndTargetValue (muted.load() ? 0.0f : gainR.load());
    gate.reset (sampleRate, 0.03);
    gate.setCurrentAndTargetValue (muted.load() ? 0.0f : 1.0f);
    playedSide.reset (sampleRate, 0.03);
    playedSide.setCurrentAndTargetValue (mainPlayedSide.load (std::memory_order_relaxed));
    chainGate.reset (sampleRate, holdSeconds);
    chainGate.setCurrentAndTargetValue (chainOpen.load (std::memory_order_acquire));

    if (chainGate.getCurrentValue() == 0.0f)   // (prepared while held: it starts at nothing, and says so)
        silentSerial.store (holdSerial.load (std::memory_order_acquire), std::memory_order_release);
}

void GainProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const auto n = buffer.getNumSamples();
    const auto isMuted = muted.load();

    // The chain's hold (Engine::holdChain): while the wiring before this stage is changed, what arrives is faded to
    // nothing, kept there, and faded in again. First of all, so that the take's tap, the players' mixes and the Main
    // mix hear one and the same fade. At rest at 1 (every stage nobody holds, always) no sample is touched; at rest at
    // 0 the two sides are cleared, whatever arrives (a bad number too). The hold's number is read before "open or
    // closed", and stored once the fade down has ended: see holdChainNow in Engine.h for why in that order.
    const auto hold = holdSerial.load (std::memory_order_acquire);
    const auto open = chainOpen.load (std::memory_order_acquire);
    chainGate.setTargetValue (open);

    if (chainGate.isSmoothing() || chainGate.getCurrentValue() != 1.0f)
    {
        const auto from = chainGate.getCurrentValue();
        const auto to = chainGate.skip (n);

        for (int ch = 0; ch < jmin (2, buffer.getNumChannels()); ++ch)
        {
            if (from == 0.0f && to == 0.0f)   buffer.clear (ch, 0, n);
            else                              buffer.applyGainRamp (ch, 0, n, from, to);
        }

        if (open == 0.0f && to == 0.0f && ! chainGate.isSmoothing())
            silentSerial.store (hold, std::memory_order_release);   // (every block after this one begins at nothing, until the hold is let go)
    }

    // The Studio records this member's sound here: after their plugin and their effects, before any volume.
    if (auto* sink = wetSink.load (std::memory_order_acquire))
        sink->push (buffer.getArrayOfReadPointers(), jmin (2, buffer.getNumChannels()), n);

    // The input meter of a member whose input pair comes straight here (setMetersInput): the samples as they arrive,
    // before the trim and the mute. Off for everyone else, whose input the feed meters before the plugin.
    if (metersInput.load (std::memory_order_relaxed))
    {
        auto in = 0.0f;

        for (int ch = 0; ch < jmin (2, buffer.getNumChannels()); ++ch)
            in = jmax (in, buffer.getMagnitude (ch, 0, n));

        if (in > inputPeak.load (std::memory_order_relaxed))
            inputPeak.store (in, std::memory_order_relaxed);
    }

    // A recorded track playing through this member's plugin has a volume and pan of its own.
    if (const auto wantL = trimL.load (std::memory_order_relaxed), wantR = trimR.load (std::memory_order_relaxed);
        (wantL != 1.0f || wantR != 1.0f || trimNowL != 1.0f || trimNowR != 1.0f) && buffer.getNumChannels() >= 2)
    {
        buffer.applyGainRamp (0, 0, n, trimNowL, wantL);
        buffer.applyGainRamp (1, 0, n, trimNowR, wantR);
        trimNowL = wantL;
        trimNowR = wantR;
    }

    // the monitor-mix feed: a copy taken before the volume and the pan, silenced only by mute
    gate.setTargetValue (isMuted ? 0.0f : 1.0f);
    const auto gateStart = gate.getCurrentValue();
    const auto gateEnd = gate.skip (n);

    if (buffer.getNumChannels() >= 4)
    {
        auto sent = 0.0f;   // its own meter: what the players' mixes are given, whatever the Main mix volume is

        for (int ch = 0; ch < 2; ++ch)
        {
            buffer.copyFromWithRamp (ch + 2, 0, buffer.getReadPointer (ch), n, gateStart, gateEnd);
            sent = jmax (sent, buffer.getMagnitude (ch + 2, 0, n));
        }

        if (sent > sendPeak.load (std::memory_order_relaxed))
            sendPeak.store (sent, std::memory_order_relaxed);
    }

    // A doubled amp in a Main mix that plays from one output (setMainPlayedSide): from here on the right side is
    // the left, the played take. The take's tap and the copy for the players' mixes, above, keep both sides. A gain
    // like the others, ramped over 30 ms and moved on every sample while it is not at rest at 0; at rest at 0 (every
    // channel that is not such an amp, always) nothing is run and no sample is touched.
    playedSide.setTargetValue (mainPlayedSide.load (std::memory_order_relaxed));

    if (playedSide.isSmoothing() || playedSide.getCurrentValue() != 0.0f)
    {
        if (buffer.getNumChannels() < 2)
        {
            playedSide.skip (n);
        }
        else if (playedSide.isSmoothing())
        {
            const auto* left = buffer.getReadPointer (0);
            auto* right = buffer.getWritePointer (1);

            for (int i = 0; i < n; ++i)
                right[i] += playedSide.getNextValue() * (left[i] - right[i]);
        }
        else   // (at rest at 1: the left's own samples, bit for bit)
        {
            FloatVectorOperations::copy (buffer.getWritePointer (1), buffer.getReadPointer (0), n);
        }
    }

    // the Main mix volume and pan: one gain for each side, each ramped (at the centre the two are the same)
    smoothedL.setTargetValue (isMuted ? 0.0f : gainL.load());
    smoothedR.setTargetValue (isMuted ? 0.0f : gainR.load());
    const float start[2] = { smoothedL.getCurrentValue(), smoothedR.getCurrentValue() };
    const float end[2] = { smoothedL.skip (n), smoothedR.skip (n) };

    auto pk = 0.0f;

    for (int ch = 0; ch < jmin (2, buffer.getNumChannels()); ++ch)
    {
        buffer.applyGainRamp (ch, 0, n, start[ch], end[ch]);
        pk = jmax (pk, buffer.getMagnitude (ch, 0, n));
    }

    if (pk > peak.load())
        peak.store (pk);

    tap.write (buffer);

    if (auto* sink = stemSink.load (std::memory_order_acquire))
        sink->push (buffer.getArrayOfReadPointers(), jmin (2, buffer.getNumChannels()), n);
}

//==============================================================================
void OutputTap::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const auto n = buffer.getNumSamples();
    const auto pairs = jmin ((int) mostPairs, buffer.getNumChannels() / 2);

    for (int pair = 0; pair < pairs; ++pair)
    {
        const float* both[2] = { buffer.getReadPointer (pair * 2), buffer.getReadPointer (pair * 2 + 1) };

        if (auto* sink = sinks[pair].load (std::memory_order_acquire))
            sink->push (both, 2, n);

        const auto level = jmax (buffer.getMagnitude (pair * 2, 0, n), buffer.getMagnitude (pair * 2 + 1, 0, n));

        if (level > loudest[pair].load (std::memory_order_relaxed))
            loudest[pair].store (level, std::memory_order_relaxed);
    }
}

int Member::outputPairs() const
{
    auto* p = processor();
    return p != nullptr && isInstrumentPlugin() ? jlimit (1, (int) OutputTap::mostPairs, p->getTotalNumOutputChannels() / 2) : 1;
}

String Member::outputName (int pair) const
{
    return "Out " + String (pair * 2 + 1) + "/" + String (pair * 2 + 2);
}

//==============================================================================
Optional<AudioPlayHead::PositionInfo> Transport::getPosition() const
{
    const auto position = beats.load();
    const auto perBar = (double) beatsPerBar.load();
    const auto count = samples.load();

    PositionInfo info;
    info.setBpm (bpm.load());
    info.setTimeSignature (TimeSignature { beatsPerBar.load(), 4 });
    info.setTimeInSamples (count);
    info.setTimeInSeconds ((double) count / sampleRate.load());
    info.setPpqPosition (position);
    info.setPpqPositionOfLastBarStart (std::floor (position / perBar) * perBar);
    info.setIsPlaying (drive.load() < 0 ? playing.load() : drive.load() == 1);   // not during a count-in
    info.setIsRecording (recording.load());
    info.setIsLooping (looping.load());

    if (looping.load())
    {
        const auto beatsPerSample = (double) bpm.load() / (60.0 * sampleRate.load());
        info.setLoopPoints (LoopPoints { (double) loopStart.load() * beatsPerSample, (double) loopEnd.load() * beatsPerSample });
    }
    return info;
}

//==============================================================================
MasterProcessor::MasterProcessor (Transport& t)
    : AudioProcessor (BusesProperties().withInput ("Main", AudioChannelSet::stereo())
                                       .withInput ("Sends", AudioChannelSet::discreteChannels (maxSlots * 2))
                                       .withOutput ("Main", AudioChannelSet::stereo())
                                       .withOutput ("Mixes", AudioChannelSet::discreteChannels (maxMixes * 2))),
      transport (t)
{
    mixEnvelope.fill (1.0f);

    for (auto& lowest : mixReductions)
        lowest.store (1.0f);
}

void MasterProcessor::setMix (int mix, bool active, float gain, bool click, bool mono)
{
    mixMono[(size_t) mix].store (mono);
    mixActive[(size_t) mix].store (active);
    mixGains[(size_t) mix].store (gain);
    mixClick[(size_t) mix].store (click);
}

void MasterProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    sends.setSize (maxSlots * 2, jmax (16, blockSize));
    clickSignal.assign ((size_t) jmax (16, blockSize), 0.0f);
    mixEnvelope.fill (1.0f);
    smoothed.reset (sampleRate, 0.03);
    smoothed.setCurrentAndTargetValue (gain.load());
    release = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.12));   // the limiter lets go over about 120 ms
    envelope = 1.0f;
    clickDecay = std::exp (-1.0f / (float) (sampleRate * 0.012));       // each click dies away in a few hundredths of a second
    clickLevel = 0.0f;
    clickLine.assign (1 << 15, 0.0f);
    clickLinePos = 0;
    transport.sampleRate.store (sampleRate);
}

void MasterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const auto n = buffer.getNumSamples();
    auto* left = buffer.getNumChannels() > 0 ? buffer.getWritePointer (0) : nullptr;
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    smoothed.setTargetValue (gain.load());

    if (left == nullptr)
        return;

    // Keep a private copy of every slot's signal: the monitor mixes are written over the same channels later.
    const auto hasSends = buffer.getNumChannels() >= firstSendChannel + maxSlots * 2;

    if (n > sends.getNumSamples())   // an unusually large block: make room (rare)
    {
        sends.setSize (maxSlots * 2, n);
        clickSignal.assign ((size_t) n, 0.0f);
    }

    if (hasSends)
        for (int ch = 0; ch < maxSlots * 2; ++ch)
            sends.copyFrom (ch, 0, buffer, firstSendChannel + ch, 0, n);

    // Transport: where this block starts, and how far each sample moves it on.
    // With the Studio's timeline driving, it says whether the clock runs in this block (and whether this is
    // a count-in: the click runs, but the playhead waits). Without it, the play button alone decides.
    const auto mode = transport.drive.load();
    const auto playing = mode < 0 ? transport.playing.load() : mode > 0;
    const auto countingIn = mode == 2;
    const auto sampleRate = transport.sampleRate.load();
    const auto beatsPerSample = (double) transport.bpm.load() / 60.0 / sampleRate;
    const auto beatsPerBar = jmax (1, transport.beatsPerBar.load());
    const auto clickOn = transport.clickOn.load();

    if (transport.restart.exchange (false))
    {
        transport.beats.store (0.0);
        transport.samples.store (0);
        lastBeat = -1;
    }

    auto position = transport.beats.load();
    auto loudest = 0.0f, hardest = 1.0f;

    if (transport.resync.exchange (false))
    {
        // The timeline has started or jumped. If it landed on a beat, that beat clicks; if it landed between
        // two, the next click is the next beat's.
        const auto whole = std::floor (position);
        lastBeat = (int64) whole - (position - whole < 2.0 * beatsPerSample ? 1 : 0);
        clickLevel = 0.0f;
    }

    // The plugins' delay compensation makes everything on the timeline arrive a little late: the click waits for it.
    const auto clickLag = jlimit (0, jmax (0, (int) clickLine.size() - 1), transport.clickDelay.load());
    const auto lineMask = (int) clickLine.size() - 1;

    for (int i = 0; i < n; ++i)
    {
        const auto g = smoothed.getNextValue();
        auto l = left[i] * g, r = right != nullptr ? right[i] * g : 0.0f;

        if (playing)
        {
            if (const auto beat = (int64) std::floor (position); beat != lastBeat)   // a new beat starts on this sample
            {
                lastBeat = beat;
                const auto inBar = (int) (((beat % beatsPerBar) + beatsPerBar) % beatsPerBar);   // a count-in runs up from below zero
                const auto first = inBar == 0;
                transport.beatInBar.store (inBar);
                clickLevel = (clickOn || countingIn) ? (first ? 0.4f : 0.28f) : 0.0f;   // a count-in is always heard
                clickPhase = 0.0f;
                clickStep = MathConstants<float>::twoPi * (first ? 1760.0f : 1175.0f) / (float) sampleRate;
            }

            position += beatsPerSample;
        }

        auto click = 0.0f;

        if (clickLevel > 0.0005f)   // the click is added after the master volume, so it stays audible when the band is turned down
        {
            click = clickLevel * std::sin (clickPhase);
            clickPhase += clickStep;
            clickLevel *= clickDecay;
        }

        if (! clickLine.empty())
        {
            clickLine[(size_t) clickLinePos] = click;
            click = clickLine[(size_t) ((clickLinePos - clickLag) & lineMask)];
            clickLinePos = (clickLinePos + 1) & lineMask;
        }

        l += click;
        r += click;
        clickSignal[(size_t) i] = click;

        if (! (std::isfinite (l) && std::isfinite (r)))   // a misbehaving plugin must never reach the speakers
            l = r = 0.0f;

        // Clamp down instantly on anything over the ceiling, then recover gradually.
        const auto level = jmax (std::abs (l), std::abs (r));
        const auto needed = level > ceiling ? ceiling / level : 1.0f;
        envelope = needed < envelope ? needed : envelope + (1.0f - envelope) * release;

        left[i] = l * envelope;

        if (right != nullptr)
            right[i] = r * envelope;

        loudest = jmax (loudest, level * envelope);
        hardest = jmin (hardest, envelope);
    }

    if (playing)
    {
        transport.beats.store (position);

        if (! countingIn)
            transport.samples.fetch_add (n);
    }
    else
    {
        transport.beatInBar.store (-1);
    }

    if (loudest > peak.load())
        peak.store (loudest);

    if (hardest < reduction.load())
        reduction.store (hardest);

    tap.write (buffer);   // recordings keep the main mix in stereo, whatever it is played from

    if (auto* sink = mixSink.load (std::memory_order_acquire))
        sink->push (buffer.getArrayOfReadPointers(), jmin (2, buffer.getNumChannels()), n);

    if (mainMono.load() && right != nullptr)
        for (int i = 0; i < n; ++i)
            left[i] = right[i] = 0.5f * (left[i] + right[i]);

    // (a test copy listening to one player's mix)
    auto* monitor = monitorSink.load (std::memory_order_acquire);
    const auto monitorMix = monitor != nullptr ? monitorSinkMix.load (std::memory_order_relaxed) : -1;

    // Personal monitor mixes: each one is its own balance and placing of the slots, plus the click, through its own limiter.
    for (int mix = 0; mix < maxMixes; ++mix)
    {
        const auto outChannel = firstMixChannel + mix * 2;

        if (buffer.getNumChannels() < outChannel + 2)
            break;

        buffer.clear (outChannel, 0, n);
        buffer.clear (outChannel + 1, 0, n);
        auto* nowGains = &sendNow[(size_t) (mix * maxSlots * 2)];   // [slot][side]
        const auto k = (size_t) mix;

        if (! (hasSends && mixActive[k].load()))
        {
            for (int i = 0; i < maxSlots * 2; ++i)
                nowGains[i] = 0.0f;

            mixGainNow[k] = mixGains[k].load();
            continue;
        }

        for (int slot = 0; slot < maxSlots; ++slot)
        {
            // This mix's level for the slot with this mix's pan in it: a gain for each side (the same at the centre).
            const auto at = (size_t) ((mix * maxSlots + slot) * 2);
            const auto targetL = sendTargets[at].load(), targetR = sendTargets[at + 1].load();
            auto& nowL = nowGains[slot * 2];
            auto& nowR = nowGains[slot * 2 + 1];

            if (targetL > 0.0f || targetR > 0.0f || nowL > 0.0f || nowR > 0.0f)   // fade to the new level across the block, so fader and pan moves don't click
            {
                buffer.addFromWithRamp (outChannel, 0, sends.getReadPointer (slot * 2), n, nowL, targetL);
                buffer.addFromWithRamp (outChannel + 1, 0, sends.getReadPointer (slot * 2 + 1), n, nowR, targetR);
                nowL = targetL;
                nowR = targetR;
            }
        }

        auto* outL = buffer.getWritePointer (outChannel);
        auto* outR = buffer.getWritePointer (outChannel + 1);
        const auto gainTarget = mixGains[k].load();
        const auto gainStep = (gainTarget - mixGainNow[k]) / (float) n;
        const auto withClick = mixClick[k].load();
        const auto mono = mixMono[k].load();
        auto g = mixGainNow[k], env = mixEnvelope[k], mixLoudest = 0.0f, mixHardest = 1.0f;

        for (int i = 0; i < n; ++i)
        {
            g += gainStep;
            auto l = outL[i] * g, r = outR[i] * g;

            if (mono)   // going to a single output: both sides of every instrument, at equal strength
                l = r = 0.5f * (l + r);

            if (withClick)
            {
                l += clickSignal[(size_t) i];
                r += clickSignal[(size_t) i];
            }

            if (! (std::isfinite (l) && std::isfinite (r)))
                l = r = 0.0f;

            const auto level = jmax (std::abs (l), std::abs (r));
            const auto needed = level > ceiling ? ceiling / level : 1.0f;
            env = needed < env ? needed : env + (1.0f - env) * release;
            outL[i] = l * env;
            outR[i] = r * env;
            mixLoudest = jmax (mixLoudest, level * env);
            mixHardest = jmin (mixHardest, env);
        }

        mixGainNow[k] = gainTarget;
        mixEnvelope[k] = env;

        if (mixLoudest > mixPeaks[k].load())
            mixPeaks[k].store (mixLoudest);

        if (mixHardest < mixReductions[k].load (std::memory_order_relaxed))   // this mix's limiter, for its light
            mixReductions[k].store (mixHardest, std::memory_order_relaxed);

        if (mix == monitorMix)
        {
            const float* both[2] = { outL, outR };
            monitor->push (both, 2, n);
        }
    }
}

//==============================================================================
Engine::Engine()
{
    const auto overrideDir = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {});
   #if JUCE_WINDOWS   // (%APPDATA%\LiveRoom: the Mac's lines below would give %APPDATA%\Application Support\LiveRoom. And nothing
                      //  to carry over: Live Room never had another name on Windows. docs/windows-port-plan.md 2.2, step W2)
    dataDir = overrideDir.isNotEmpty() ? File (overrideDir) : platform::dataFolder();
   #else
    dataDir = overrideDir.isNotEmpty() ? File (overrideDir)
                                       : File::getSpecialLocation (File::userApplicationDataDirectory)
                                             .getChildFile ("Application Support").getChildFile ("LiveRoom");

    // The app used to be called Band Room: carry its saved band and settings over the first time.
    if (overrideDir.isEmpty() && ! dataDir.exists())
        if (const auto old = dataDir.getSiblingFile ("Band" "Room"); old.isDirectory())
            old.moveFileTo (dataDir);
   #endif

    dataDir.createDirectory();

    // Neural Amp Modeler, built in: its sound files, and the format that makes it (Amp.h)
    amps = std::make_unique<amp::Library> (dataDir.getChildFile ("Amps"));
    formatManager.addFormat (std::make_unique<amp::Format> (*amps));

    // (a test copy only: effects of our own with a known gain and delay, for the checks of an instrument's effects
    //  chain. Source/TestEffect.h. The installed app has no such format and can load none of them.)
    if (overrideDir.isNotEmpty())
        formatManager.addFormat (std::make_unique<testfx::Format>());

    // Its saved pedals (docs/nam-plan.md 5d 7.5): the library deletes one only while no take is running, names the
    // scenes that hold it (scenes are the band's file, which it cannot see), and has the band saved when deleting
    // one took it off players' boards.
    amps->takeRunning = [this] { return ! pluginChangesAllowed(); };
    amps->bandChanged = [this] { touch(); };

    // An amp's Doubler has been switched (docs/nam-plan.md 5e, section 5): the gains are worked out again in the same
    // turn (isDoubled). Only the gains: this can come in the middle of a scene or a band being read.
    amps->doubledChanged = [this] { updateMixer(); sendChangeMessage(); };
    amps->scenesWith = [this] (const String& pedalId)
    {
        StringArray names;
        const std::function<bool (const XmlElement&)> holds = [&holds, &pedalId] (const XmlElement& e)
        {
            if (e.hasAttribute ("state"))
                if (MemoryBlock state; state.fromBase64Encoding (e.getStringAttribute ("state")) && amp::pedalsIn (state).contains (pedalId))
                    return true;

            for (auto* child : e.getChildIterator())
                if (holds (*child))
                    return true;

            return false;
        };

        for (auto* scene : scenes)
            if (scene->band != nullptr && holds (*scene->band))
                names.add (scene->name);

        return names;
    };

    // Its page (AmpPage.cpp) asks the app for a few words and to save the band when a setting changes there
    {
        const auto memberOf = [this] (amp::Processor& p) -> Member*
        {
            for (auto* m : members)
                if (m->processor() == &p)
                    return m;

            return nullptr;
        };
        auto& host = amp::pageHost();
        host.whose = [this, memberOf] (amp::Processor& p) { auto* m = memberOf (p); return m != nullptr ? needs::possessive (*this, *m) : String ("This instrument"); };
        host.instrumentWord = [memberOf] (amp::Processor& p) { auto* m = memberOf (p); return m != nullptr && m->type == InstrumentType::bass ? String ("bass") : String ("guitar"); };
        host.inputName = [this, memberOf] (amp::Processor& p) { auto* m = memberOf (p); return m != nullptr && m->inputChannel >= 0 ? inputName (m->inputChannel) : String ("your input"); };
        host.recording = [this] { return ! pluginChangesAllowed(); };
        host.changed = [this] (amp::Processor&) { touch(); };
    }

    auto format = std::make_unique<VST3PluginFormat>();
    vst3 = format.get();
    formatManager.addFormat (std::move (format));
   #if JUCE_PLUGINHOST_AU   // (the Mac's: CMakeLists.txt. Elsewhere the Studio's track effects are VST3 only)
    auto unitFormat = std::make_unique<AudioUnitPluginFormat>();
    audioUnits = unitFormat.get();
    formatManager.addFormat (std::move (unitFormat));
   #endif

    using IO = AudioProcessorGraph::AudioGraphIOProcessor;
    audioIn  = graph.addNode (std::make_unique<IO> (IO::audioInputNode));
    audioOut = graph.addNode (std::make_unique<IO> (IO::audioOutputNode));
    midiIn   = graph.addNode (std::make_unique<IO> (IO::midiInputNode));
    master   = graph.addNode (std::make_unique<MasterProcessor> (transport));
    secondIn = graph.addNode (std::make_unique<SecondInputNode> (secondInput));
    graph.setPlayHead (&transport);

    // The Studio's recorded tracks: the node's one pair into the main mix, and the same pair into its own slot of
    // the monitor mixer, the Song channel of the players' mixes (docs/architecture.md section 2).
    studioMix = graph.addNode (std::make_unique<studio::StudioMix> (timeline));

    for (int ch = 0; ch < 2; ++ch)
    {
        using Mix = studio::StudioMix;
        graph.addConnection ({ { studioMix->nodeID, Mix::mainPair + ch }, { master->nodeID, ch } });
        graph.addConnection ({ { studioMix->nodeID, Mix::mainPair + ch }, { master->nodeID, MasterProcessor::firstSendChannel + studioSlot * 2 + ch } });
    }

    // (a test copy may ask to play through whatever is there when the band's interface is not)
    standInAllowed = overrideDir.isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_TEST_STAND_IN", {}).isNotEmpty();

    // The band's own interface or nothing: with it away, the computer's microphone and speakers would be opened
    // in its place, and a live microphone beside its own speakers howls.
    auto savedDevice = parseXML (dataDir.getChildFile ("audio.xml"));

    // A first run (nothing saved) with exactly one audio interface connected opens that, not the computer's own
    // microphone and speakers (docs/first-run-plan.md E2; owner, 2026-12-23). With none or several it does what it
    // did. The device keeps the sample rate it has: one that has only just been plugged in is not asked to change it
    // (watchDevice's note on a UMC1820 at 44.1 kHz). Never in a test copy: it would open the interface the band is
    // playing through; the rule is tested on made-up lists (Tests/first_device.py).
   #if JUCE_WINDOWS
    // (not on Windows until its own first run is designed, docs/windows-port-plan.md 3.3 and step W7: every kind is
    //  unknown there, so a name alone would pick, and Windows Audio can list a headset for input and output by one name)
    const String firstDevice;
   #else
    const auto firstDevice = savedDevice == nullptr && overrideDir.isEmpty() ? firstRunDevice (listedDevices()) : String();
   #endif

    if (firstDevice.isNotEmpty())
    {
        AudioDeviceManager::AudioDeviceSetup first;
        first.inputDeviceName = first.outputDeviceName = firstDevice;
        deviceManager.initialise (256, 256, nullptr, true, {}, &first);
    }

    if (firstDevice.isEmpty() || ! deviceRunning())   // (an interface that would not open: the first run there was before)
        deviceManager.initialise (256, 256, savedDevice.get(), savedDevice == nullptr || standInAllowed);

    if (savedDevice == nullptr)
    {
        // First run: ask for a small buffer so playing through amp sims feels immediate.
        auto setup = deviceManager.getAudioDeviceSetup();
        setup.bufferSize = 128;
        deviceManager.setAudioDeviceSetup (setup, true);
    }

    if (savedDevice != nullptr)
    {
        // (if the chosen interface isn't there yet, something else or nothing was opened: keep looking for it)
        wantedDevice = std::make_unique<XmlElement> (*savedDevice);
        refuseStandIn();
        const auto now = deviceManager.getAudioDeviceSetup();
        lookingForDevice = ! deviceRunning() || now.outputDeviceName != savedDevice->getStringAttribute ("audioOutputDeviceName")
                                             || now.inputDeviceName != savedDevice->getStringAttribute ("audioInputDeviceName");
    }

    noteListedDevices();   // (what is listed at launch counts as settled: DeviceAges)
    deviceWatch = std::make_unique<DeviceWatch> (*this);

    // developer aid, only in a test copy: LIVEROOM_TEST_DROP_DEVICE=<seconds> closes the audio device once, as an
    // interface being unplugged would, to see it come back
    if (const auto drop = SystemStats::getEnvironmentVariable ("LIVEROOM_TEST_DROP_DEVICE", {}).getIntValue(); drop > 0 && overrideDir.isNotEmpty())
        Timer::callAfterDelay (drop * 1000, [this] { deviceManager.closeAudioDevice(); std::cerr << "TEST device closed, running=" << (int) deviceRunning() << std::endl; });

    updateMixer();   // wires the main mix to its outputs
    player.setProcessor (&graph);
    timeline.attach (player, graph);
    timeline.muteOutput = overrideDir.isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_SILENT", {}).isNotEmpty();
    if (LiveProbe::wanted())
        probe = std::make_unique<LiveProbe> (timeline, deviceManager, transport.samples, [this] (int note) { playTestNote (note); }, [this] { setPlaying (true); });

    // the timeline runs the player, block by block
    deviceManager.addAudioCallback (probe != nullptr ? static_cast<AudioIODeviceCallback*> (probe.get()) : &timeline);
    deviceManager.addMidiInputDeviceCallback ({}, &player);
    deviceManager.addMidiInputDeviceCallback ({}, &midiLog);
    deviceManager.addMidiInputDeviceCallback ({}, &drumHits);
    deviceManager.addMidiInputDeviceCallback ({}, &hatTrace);
    deviceManager.addMidiInputDeviceCallback ({}, &midiRouter);
    deviceManager.addChangeListener (this);
    wireStudioInputs();   // (the graph has the device's channels by now; a change of device wires them again: rewireAll)

    enableMidiInputs();
    midiListConnection = MidiDeviceListConnection::make ([this] { enableMidiInputs(); });

    if (auto xml = parseXML (dataDir.getChildFile ("plugins.xml")))
        knownPlugins.recreateFromXml (*xml);

    load();

    // An Audio Unit that took Live Room down while it was being looked at last time is not looked at again.
    if (const auto culprit = unitBeingScannedFile().loadFileAsString().trim(); culprit.isNotEmpty())
    {
        knownPlugins.addToBlacklist (culprit);
        unitBeingScannedFile().deleteFile();
    }

    if (knownPlugins.getNumTypes() == 0)
        startScan();
    else if (! unitsScannedFile().existsAsFile())   // (a list made before Audio Units were hosted: only they are looked for)
    {
        queueAudioUnits();

        if (! unitsToScan.isEmpty())
            startTimer (30);
    }

    studioPtr = std::make_unique<studio::Studio> (*this);
}

Engine::~Engine()
{
    deviceWatch.reset();
    studioPtr.reset();   // finishes any recording it is making, and saves its project
    stopRecording();
    stopTimer();
    scanner.reset();
    save();

    editors.releaseAll();   // (every plugin window, and any editor standing on the Stage)

    deviceManager.removeChangeListener (this);
    deviceManager.removeMidiInputDeviceCallback ({}, &midiRouter);
    deviceManager.removeMidiInputDeviceCallback ({}, &hatTrace);
    deviceManager.removeMidiInputDeviceCallback ({}, &drumHits);
    deviceManager.removeMidiInputDeviceCallback ({}, &midiLog);
    deviceManager.removeMidiInputDeviceCallback ({}, &player);
    deviceManager.removeAudioCallback (probe != nullptr ? static_cast<AudioIODeviceCallback*> (probe.get()) : &timeline);
    player.setProcessor (nullptr);

    for (auto* m : members)   // (the effects' editors go before their plugins do: onEffectGoing)
        dropEffects (*m);

    graph.clear();
    // The plugins that were on their way out are destroyed now. (Seldom the Studio's effects: the timeline's last
    // snapshot still holds those, and they go with it, after `leaving`, deleted where their deleter finds it gone.)
    leaving->close();
}

void Engine::enableMidiInputs()
{
    // Every connected MIDI device (e-kit, keyboard...) is listened to; which instrument hears which is the
    // member's choice (every device, unless one is picked: see setMidiInput).
    // (A test copy hears no real MIDI device: the checks send their own hits, and a copy that listened to the band's
    // kit would play its own drums on top of theirs.)
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_TEST_NO_MIDI", {}).isNotEmpty())
    {
        sendChangeMessage();
        return;
    }

    for (auto& d : MidiInput::getAvailableDevices())
        if (! deviceManager.isMidiInputDeviceEnabled (d.identifier))
            deviceManager.setMidiInputDeviceEnabled (d.identifier, true);

    sendChangeMessage();   // (the screens list the devices)
}

String Engine::interfaceName() const
{
    if (auto* device = deviceManager.getCurrentAudioDevice())
        return device->getName();

    if (wantedDevice != nullptr)
    {
        const auto in = wantedDevice->getStringAttribute ("audioInputDeviceName");
        return in.isNotEmpty() ? in : wantedDevice->getStringAttribute ("audioOutputDeviceName");
    }

    return {};
}

StringArray Engine::midiInputNames() const
{
    StringArray names;

    for (auto& d : MidiInput::getAvailableDevices())
        names.addIfNotAlreadyThere (d.name);

    return names;
}

bool Engine::midiInputAway (const Member& m) const
{
    if (m.midiInput.isEmpty())
        return false;

    const auto connected = midiInputNames();
    return m.midiInput == Member::everyMidiDevice ? connected.isEmpty() : ! connected.contains (m.midiInput);
}

void Engine::setMidiInput (Member& m, const String& device)
{
    m.midiInput = device;
    updateMidiRoutes();
    touch();
}

void Engine::updateMidiRoutes()
{
    MidiRouter::Routes routes;

    for (auto* m : members)
        if (m->midiRoute != nullptr)
        {
            // (with no device chosen the route is still theirs, and nothing arrives on it: they hear no device)
            const auto own = m->midiInput != Member::everyMidiDevice && m->isInstrumentPlugin();
            m->midiRoute->active = own;

            if (own)
                routes.push_back ({ m->midiInput, m->midiRoute });
        }

    midiRouter.set (std::move (routes));
}

void Engine::testMidiFrom (const String& device, int note, int velocity)
{
    // It reaches those who chose that device (the router) and those who listen to every device (the graph).
    const auto now = Time::getMillisecondCounterHiRes() * 0.001;

    for (const auto& message : { MidiMessage::noteOn (10, note, (uint8) jlimit (1, 127, velocity)).withTimeStamp (now),
                                 MidiMessage::noteOff (10, note).withTimeStamp (now + 0.1) })
    {
        midiRouter.from (device, message);
        player.getMidiMessageCollector().addMessageToQueue (message);
    }
}

//==============================================================================
Member* Engine::find (int id) const
{
    for (auto* m : members)
        if (m->id == id)
            return m;

    return nullptr;
}

int Engine::pickPicture (InstrumentType type, bool acoustic) const
{
    // The pictures a new instrument may get: any electric guitar, the one acoustic, any bass, either kit.
    Array<int> candidates;

    if (type == InstrumentType::guitar)
    {
        if (acoustic)
            candidates.add (acousticModel);
        else
            for (int i = 0; i < guitarModels; ++i)
                if (i != acousticModel)
                    candidates.add (i);
    }
    else if (type == InstrumentType::bass)    candidates = { 0, 1 };   // (the two the rooms have)
    else if (type == InstrumentType::drums)   candidates = { 0, 1 };
    else                                      candidates = { 0 };

    // Prefer one nobody in the band has yet, so two guitars can be told apart at a glance.
    Array<int> unused = candidates;

    for (auto* other : members)
        if (other->type == type)
            unused.removeAllInstancesOf (other->model);

    const auto& from = unused.isEmpty() ? candidates : unused;
    return from[Random::getSystemRandom().nextInt (from.size())];
}

static String usualName (const Member& m)
{
    switch (m.type)
    {
        case InstrumentType::guitar:  return m.isAcoustic() ? "Acoustic" : "Electric";
        case InstrumentType::bass:    return "Bass";
        case InstrumentType::drums:   return "Drums";
        case InstrumentType::keys:    return "Keys";
        case InstrumentType::vocals:  return m.source ? "Audio source" : m.ownerId != 0 ? "Mic" : "Vocals";
    }

    return {};
}

String Engine::instrumentName (const Member& m) const
{
    if (m.label.isNotEmpty())
        return m.label;

    // Count the same kind of thing among everything this person has, in order: the second is "Electric 2".
    const auto usual = usualName (m);
    const auto holderId = m.ownerId != 0 ? m.ownerId : m.id;
    auto number = 0;

    for (auto* other : members)
        if ((other->id == holderId || other->ownerId == holderId) && usualName (*other) == usual)
        {
            ++number;

            if (other == &m)
                break;
        }

    return number > 1 ? usual + " " + String (number) : usual;
}

void Engine::setInstrumentName (Member& m, const String& text)
{
    const auto wanted = text.trim().substring (0, 40);
    m.label.clear();
    m.label = wanted == instrumentName (m) ? String() : wanted;   // typing the usual name back means "no name of its own"
    touch();
}

Member& Engine::addMember (InstrumentType type, bool acoustic)
{
    auto* m = new Member();
    m->id = nextId++;
    m->type = type;

    auto count = 1;

    for (auto* other : members)
        count += (other->type == type && other->ownerId == 0) ? 1 : 0;

    m->name = defaultMemberName (type) + (count > 1 ? " " + String (count) : String());
    m->uid = Uuid().toString();
    m->model = pickPicture (type, acoustic);   // only a picture: one the band isn't using yet, where there is one
    m->inputChannel = -1;   // nothing is heard straight through until an input is chosen (or a plugin assigned)
    m->slot = freeSlot();
    m->gainNode = graph.addNode (std::make_unique<GainProcessor>());
    m->feedNode = makeFeed (*m);
    members.add (m);

    rewire (*m);
    touch();
    return *m;
}

Member* Engine::addPlayer (InstrumentType type, bool acoustic)
{
    return &addMember (type, acoustic);   // (never refused: the rooms' limit went with them, docs/stage-tabs-plan.md c2)
}

Array<Member*> Engine::attachmentsOf (int ownerId) const
{
    Array<Member*> result;

    for (auto* m : members)
        if (m->ownerId == ownerId && ownerId != 0)
            result.add (m);

    return result;
}

Member* Engine::micOf (int ownerId) const
{
    for (auto* m : attachmentsOf (ownerId))
        if (m->type == InstrumentType::vocals && ! m->source)   // (an audio source is not their microphone)
            return m;

    return nullptr;
}

Array<Member*> Engine::instrumentsOf (const Member& owner) const
{
    Array<Member*> result;

    if (owner.type != InstrumentType::vocals)
        result.add (find (owner.id));

    for (auto* m : attachmentsOf (owner.id))
        if (m->type != InstrumentType::vocals)
            result.add (m);

    return result;
}

Member* Engine::activeInstrument (const Member& owner) const
{
    if (owner.activeId < 0)   // they have switched everything off
        return nullptr;

    const auto instruments = instrumentsOf (owner);

    for (auto* m : instruments)
        if (m->id == owner.activeId)
            return m;

    return instruments.isEmpty() ? nullptr : instruments.getFirst();
}

void Engine::setActive (Member& owner, int instrumentId)
{
    owner.activeId = instrumentId;
    updateStandby();
    touch();
}

const char* const Engine::notWhileRecording = "Not while recording: press Stop first.";

String Engine::chooseLive (Member& m)
{
    auto* owner = m.ownerId != 0 ? find (m.ownerId) : &m;

    if (owner == nullptr || m.type == InstrumentType::vocals)
        return {};

    if (activeInstrument (*owner) == &m)
        return {};

    if (! pluginChangesAllowed())   // (recorded or counted in: which instrument is live is fixed for the take)
        return notWhileRecording;

    setActive (*owner, m.id);
    return {};
}

void Engine::updateStandby()
{
    // Whatever a member isn't currently playing goes quiet (they can switch everything off); microphones never do.
    for (auto* m : members)
        m->standby = false;

    for (auto* owner : members)
    {
        if (owner->ownerId != 0)
            continue;

        auto* active = activeInstrument (*owner);

        if (active != nullptr)
            owner->activeId = active->id;

        for (auto* m : instrumentsOf (*owner))
            m->standby = m != active;
    }

    for (auto* m : members)
        applyMute (*m);
}

void Engine::applyMute (Member& m)
{
    static_cast<GainProcessor*> (m.gainNode->getProcessor())->setMuted (m.muted || m.standby);
}

Member& Engine::attach (Member& owner, InstrumentType type, bool acoustic, bool source)
{
    const auto ownerId = owner.id;
    const auto ownerName = owner.name;

    auto& extra = addMember (type, acoustic);
    extra.ownerId = ownerId;
    extra.source = source && type == InstrumentType::vocals;
    extra.name = ownerName + (extra.source ? " audio" : type == InstrumentType::vocals ? " mic" : " " + instrumentLabel (type).toLowerCase());
    extra.amp = 0;                                  // every guitar and bass brings its own amp

    updateStandby();
    touch();
    return extra;
}

//==============================================================================
// The band's size (players: ownerId == 0). The rooms, their limits and the places in them went on 2026-12-17
// (docs/stage-tabs-plan.md c2).
int Engine::playerCount() const
{
    auto count = 0;

    for (auto* m : members)
        count += m->ownerId == 0 ? 1 : 0;

    return count;
}

void Engine::rememberLevels()
{
    for (auto* listener : members)
        if (listener->ownerId == 0)
            for (const auto& [channelId, send] : listener->sends)
                if (auto* source = find (channelId))
                {
                    const auto key = metKey (*listener, *source);

                    if (const auto found = metLevels.find (key);
                        found == metLevels.end() || ! approximatelyEqual (found->second.db, send.db) || ! approximatelyEqual (found->second.pan, send.pan))
                    {
                        metLevels[key] = { send.db, send.pan };   // (the level and the place; never a mute: nobody comes back silenced in someone's ears)
                        metLevelsChanged = true;
                    }
                }
}

void Engine::recallLevels (const Array<Member*>& arrivals)
{
    // For every pairing that involves someone who has just come in: if those two have met, the level is the
    // one last used between them; if not, whatever the arrival brought with them stands (or the usual level).
    for (auto* listener : members)
        if (listener->ownerId == 0)
            for (auto* source : members)
                if (arrivals.contains (listener) || arrivals.contains (source))
                    if (const auto found = metLevels.find (metKey (*listener, *source)); found != metLevels.end())
                    {
                        auto& send = listener->sends[source->id];
                        send.db = found->second.db;
                        send.pan = found->second.pan;
                    }
}

AudioProcessorGraph::Node::Ptr Engine::makeFeed (Member& m)
{
    auto feed = std::make_unique<studio::MemberFeed> (timeline, m.id);
    feed->gainNode = m.gainNode;
    m.midiRoute = std::make_shared<studio::MidiRoute>();
    feed->route = m.midiRoute;
    return graph.addNode (std::move (feed));
}

void Engine::removeMember (int id)
{
    if (onBandChanging != nullptr && find (id) != nullptr)
        onBandChanging (id);   // the Studio stops recording them before they go

    rememberLevels();   // before anyone goes, note how everyone had everyone

    for (int i = members.size(); --i >= 0;)
        if (members[i]->ownerId == id && id != 0)
            removeMember (members[i]->id);

    if (auto* m = find (id))
    {
        clearPlugin (*m);
        dropEffects (*m);   // (each effect's editor, then its plugin: the instrument is going, so nothing is faded)
        pictureFile (*m).deleteFile();
        recordingTaps.removeAllInstancesOf (static_cast<GainProcessor*> (m->gainNode->getProcessor()));
        static_cast<GainProcessor*> (m->gainNode->getProcessor())->tap.stop();
        graph.removeNode (m->gainNode.get());

        if (m->feedNode != nullptr)
            graph.removeNode (m->feedNode.get());

        members.removeObject (m);
        updateMidiRoutes();
        updateStandby();
        touch();
    }
}

//==============================================================================
XmlElement& Engine::library() const
{
    if (savedLibrary == nullptr)
    {
        savedLibrary = parseXML (libraryFile());

        if (savedLibrary == nullptr || ! savedLibrary->hasTagName ("SavedMembers"))
            savedLibrary = std::make_unique<XmlElement> ("SavedMembers");
    }

    return *savedLibrary;
}

void Engine::saveLibrary() const
{
    library().writeTo (libraryFile());
}

Array<Engine::SavedMember> Engine::savedMembers() const
{
    Array<SavedMember> list;

    for (auto* saved : library().getChildWithTagNameIterator ("SavedMember"))
    {
        const auto uid = saved->getStringAttribute ("uid");
        auto inRoom = false;

        for (auto* m : members)
            inRoom = inRoom || (m->ownerId == 0 && m->uid == uid);

        if (! inRoom)
            list.add ({ uid, saved->getStringAttribute ("name"), saved->getStringAttribute ("summary") });
    }

    return list;
}

bool Engine::isSaved (const Member& m) const
{
    for (auto* saved : library().getChildWithTagNameIterator ("SavedMember"))
        if (m.uid.isNotEmpty() && saved->getStringAttribute ("uid") == m.uid)
            return true;

    return false;
}

void Engine::saveMember (int id)
{
    if (auto* owner = find (id); owner != nullptr && owner->ownerId == 0)
    {
        // An earlier save of them is replaced with how they are now.
        if (owner->uid.isEmpty())
            owner->uid = Uuid().toString();

        for (auto* old : library().getChildWithTagNameIterator ("SavedMember"))
            if (old->getStringAttribute ("uid") == owner->uid)
            {
                library().removeChildElement (old, true);
                break;
            }

        auto* saved = library().createNewChildElement ("SavedMember");
        saved->setAttribute ("uid", owner->uid);
        saved->setAttribute ("name", owner->name);

        StringArray things;
        writeMember (*owner, *saved->createNewChildElement ("Member"));
        things.add (instrumentName (*owner));

        for (auto* extra : attachmentsOf (id))
        {
            writeMember (*extra, *saved->createNewChildElement ("Member"));
            things.add (instrumentName (*extra));
        }

        saved->setAttribute ("summary", things.joinIntoString (", "));
        saveLibrary();

        notice = "Saved " + owner->name + ". They can be added back from Add player.";
        noticeUntil = Time::getMillisecondCounterHiRes() + 5000.0;
        sendChangeMessage();
    }
}

Member* Engine::addSavedMember (const String& uid)
{
    XmlElement* saved = nullptr;

    for (auto* candidate : library().getChildWithTagNameIterator ("SavedMember"))
        if (candidate->getStringAttribute ("uid") == uid)
            saved = candidate;

    if (saved == nullptr)
        return nullptr;

    for (auto* m : members)   // already here
        if (m->ownerId == 0 && m->uid == uid)
            return m;

    // They come back with new numbers (the old ones may have been reused since), so anything that refers
    // to one of their own things by number is renumbered to match.
    std::map<int, int> renumbered;

    for (auto* e : saved->getChildWithTagNameIterator ("Member"))
        renumbered[e->getIntAttribute ("id")] = nextId++;

    auto newIdOf = [&] (int old) { const auto found = renumbered.find (old); return found != renumbered.end() ? found->second : 0; };

    XmlElement asNow ("Band");   // saved with today's meanings for inputs and outputs
    asNow.setAttribute ("directInputs", true);
    asNow.setAttribute ("outputCodes", true);
    Member* owner = nullptr;
    Array<Member*> arrivals;

    for (auto* e : saved->getChildWithTagNameIterator ("Member"))
    {
        XmlElement copy (*e);
        const auto oldActive = e->getIntAttribute ("active", 0);
        copy.setAttribute ("owner", newIdOf (e->getIntAttribute ("owner", 0)));
        copy.setAttribute ("active", oldActive < 0 ? -1 : newIdOf (oldActive));

        // Their balance of their own things follows the new numbers; their balance of anyone still in the room
        // is kept as it was (numbers are never reused); for anyone who has gone, it is dropped.
        for (int i = copy.getNumChildElements(); --i >= 0;)
            if (auto* send = copy.getChildElement (i); send->hasTagName ("Send"))
            {
                const auto old = send->getIntAttribute ("to");

                if (const auto to = newIdOf (old); to != 0)
                    send->setAttribute ("to", to);
                else if (old != studioChannelId && find (old) == nullptr)   // (the song's playback belongs to nobody: kept as it is)
                    copy.removeChildElement (send, true);
            }

        auto* m = new Member();
        m->id = newIdOf (e->getIntAttribute ("id"));
        m->type = (InstrumentType) jlimit (0, 4, e->getIntAttribute ("type"));
        m->slot = freeSlot();
        m->gainNode = graph.addNode (std::make_unique<GainProcessor>());
        m->feedNode = makeFeed (*m);
        members.add (m);
        readMember (*m, copy, asNow);
        arrivals.add (m);

        if (m->ownerId == 0)
            owner = m;
    }

    recallLevels (arrivals);
    updateStandby();
    touch();
    return owner;
}

void Engine::forgetSavedMember (const String& uid)
{
    for (auto* saved : library().getChildWithTagNameIterator ("SavedMember"))
        if (saved->getStringAttribute ("uid") == uid)
        {
            library().removeChildElement (saved, true);
            saveLibrary();
            sendChangeMessage();
            return;
        }
}

/** Which plugins each kind of band member is offered, by (part of) the plugin's name.
    An empty list means that instrument has no plugins yet.
*/
static StringArray pluginsFor (InstrumentType type)
{
    switch (type)
    {
        case InstrumentType::guitar:  return { "Nolly", "Tone King" };
        case InstrumentType::bass:    return { "Darkglass" };
        case InstrumentType::vocals:  return { "Mantra" };
        case InstrumentType::drums:
        case InstrumentType::keys:    return { "Superior Drummer" };   // the MIDI instruments
    }

    return {};
}

Array<PluginDescription> Engine::pluginChoices (InstrumentType type, int* madeFor) const
{
    const auto wanted = pluginsFor (type);
    const auto playsMidi = type == InstrumentType::drums || type == InstrumentType::keys;
    Array<PluginDescription> made, others;

    for (const auto& d : knownPlugins.getTypes())
    {
        auto isMade = false;

        for (auto& w : wanted)
            isMade = isMade || d.name.containsIgnoreCase (w);

        if (d.pluginFormatName != "VST3")
            continue;   // (Audio Units are for the Studio's track effects only: see Engine.h)

        if (isMade)
            made.add (d);
        else if (anyPlugin && ! playsMidi && ! d.isInstrument)   // advanced: the other amps and effects, never a MIDI instrument
            others.add (d);
    }

    const auto byName = [] (const auto& a, const auto& b) { return a.name.compareIgnoreCase (b.name) < 0; };
    std::sort (made.begin(), made.end(), byName);
    std::sort (others.begin(), others.end(), byName);

    // Neural Amp Modeler, built in: first for guitars and basses, because it is always there (docs/nam-plan.md 8a).
    // It models amps, so voices, keys and drums are not offered it.
    if (type == InstrumentType::guitar || type == InstrumentType::bass)
        made.insert (0, amp::description());

    if (madeFor != nullptr)
        *madeFor = made.size();

    made.addArray (others);
    return made;
}

void Engine::setAnyPlugin (bool allowed)
{
    anyPlugin = allowed;
    touch();
}

/** The colour Tone King itself is currently set to (it keeps one colour, shared by every copy of the plugin,
    in its own settings file), or -1 if that can't be read.
*/
static int toneKingPluginColour()
{
    const auto file = File::getSpecialLocation (File::userApplicationDataDirectory)
                          .getChildFile ("Application Support/Neural DSP/Tone King Imperial MKII X/plugin.settings");
    const auto name = file.loadFileAsString().fromFirstOccurrenceOf ("pluginSkin=\"", false, false).upToFirstOccurrenceOf ("\"", false, false);
    return StringArray { "Turquoise", "Red", "Brown", "Cream" }.indexOf (name);
}

bool Engine::pluginChangesAllowed() const
{
    return ! pretendTake && (studioPtr == nullptr || ! (studioPtr->isRecording() || studioPtr->isCountingIn()));
}

bool Engine::presetLoadAllowed (const Member& m) const
{
    return pluginChangesAllowed() || ! isSuperior (m);
}

bool Engine::showPluginPage (Member& m, PluginPage page)
{
    JUCE_ASSERT_MESSAGE_THREAD   // (the plugin is asked for its state and handed it back: never from the audio thread)

    auto* p = m.processor();

    // Neural Amp Modeler, built in: its page in view is its view's own state, not a setting. Nothing is read or
    // handed over, nothing is heard, and it works during a take (Design/07 A2; docs/nam-plan.md 3.2).
    if (auto* builtIn = dynamic_cast<amp::Processor*> (p))
    {
        builtIn->view = page == PluginPage::pedals ? amp::Processor::View::pedals : page == PluginPage::cab ? amp::Processor::View::cab : amp::Processor::View::amp;
        return true;
    }

    if (page == PluginPage::cab)
        return false;

    const auto wanted = p != nullptr && m.plugin ? presets::pageNumber (m.plugin->name, page == PluginPage::amp ? presets::Page::amp : presets::Page::pedals) : -1;

    if (wanted < 0)
        return false;

    // A plugin marked as one whose sound a page turn interrupts is never handed a page, nor asked for its state:
    // nothing is touched. None is marked today (Darkglass goes silent for a moment and the owner accepted it,
    // 2026-12-11: Presets.cpp's table).
    if (presets::pageTurnInterruptsSound (m.plugin->name))
        return false;

    const auto showing = presets::pageOf (*p);

    if (showing < 0)
        return false;

    if (showing == wanted)
        return true;

    // Recorded or counted in: the state is not touched (handing a plugin its whole state is what a preset load is).
    if (! pluginChangesAllowed())
        return false;

    // A window that would not follow all the way (Nolly's leaves the mark under its row of pictures where it was) goes
    // first, so that it is made anew on the page: about a tenth of a second when it is next shown. Not the plugin's
    // own window, which the player put there and which would close: it shows the page with its mark left behind.
    if (! presets::openWindowFollowsPage (m.plugin->name) && editors.placeOf (m) != PluginEditors::Place::ownWindow)
        editors.release (m);

    return presets::showPage (*p, wanted);
}

bool isSamePlugin (const PluginDescription& a, const PluginDescription& b)
{
    return a.pluginFormatName == b.pluginFormatName && a.uniqueId == b.uniqueId;
}

bool Engine::pluginSettingsKept (const Member& m, const PluginDescription& plugin)
{
    return std::any_of (m.kept.begin(), m.kept.end(), [&plugin] (const KeptSettings& k) { return isSamePlugin (k.plugin, plugin); });
}

bool Engine::choosePlugin (Member& m, const PluginDescription* wantedIn)
{
    // A copy, made before anything is touched: Put it back passes the description that is in m.kept itself, and the
    // list is changed below (the outgoing set goes in at its front, the oldest may go). Only the copy is used.
    // (Found by the architect in 0763eb7, which copied it after the insert: Tests/plugin_kept.py part 0.)
    const std::optional<PluginDescription> chosen = wantedIn != nullptr ? std::optional<PluginDescription> (*wantedIn) : std::nullopt;
    const auto* wanted = chosen ? &*chosen : nullptr;

    if (! pluginChangesAllowed() || (wanted == nullptr && ! m.plugin))
        return false;

    if (wanted != nullptr && m.plugin && isSamePlugin (*m.plugin, *wanted))
    {
        if (m.loading || m.processor() != nullptr)
            return false;   // (already there: nothing happens)

        // there but missing or failed: the one chosen (where the scan found it), with the settings it had
        const auto settings = m.pendingState;
        assignPlugin (m, *wanted, settings, true);
        return true;
    }

    // The editor goes first (which is also what reads Superior Drummer's editor-side settings); then the outgoing
    // plugin's settings are read and kept, in place of an older set for the same plugin.
    editors.release (m);

    // The chosen plugin's own set leaves the list before the outgoing one goes in: with the list full, the insert
    // below would otherwise push out a set for nothing, and the chosen plugin's own if it was the oldest
    // (Tests/plugin_kept.py part 6).
    MemoryBlock given;

    if (wanted != nullptr)
        for (auto k = m.kept.begin(); k != m.kept.end(); ++k)
            if (isSamePlugin (k->plugin, *wanted))
            {
                given = std::move (k->state);
                m.kept.erase (k);
                break;
            }

    if (m.plugin)
    {
        KeptSettings going;
        going.plugin = *m.plugin;

        if (auto* p = m.processor())   p->getStateInformation (going.state);
        else                           going.state = m.pendingState;   // (loading, missing or failed)

        if (! going.state.isEmpty())
        {
            m.kept.erase (std::remove_if (m.kept.begin(), m.kept.end(), [&going] (const KeptSettings& k) { return isSamePlugin (k.plugin, going.plugin); }), m.kept.end());
            m.kept.insert (m.kept.begin(), std::move (going));

            if ((int) m.kept.size() > Member::mostKept)
                m.kept.resize ((size_t) Member::mostKept);
        }
    }

    if (wanted == nullptr)
    {
        clearPlugin (m);
        return true;
    }

    assignPlugin (m, *wanted, given);
    return true;
}

bool Engine::keepEdited (Member& m, const String& presetName)
{
    auto* p = m.processor();

    if (p == nullptr || ! m.plugin)
        return false;

    // Superior Drummer: curves and hi-hat changed inside its own view reach the member's copy only when the view
    // leaves, and loading a kit writes that copy into the plugin. Taken now, they outlast the load.
    syncDrumSettings (m);

    EditedPreset now;
    now.plugin = *m.plugin;
    now.name = presetName;
    p->getStateInformation (now.state);

    if (now.state.isEmpty())
        return false;

    // Still exactly as the plugin arrived, with no settings given: nobody has changed anything, and what looks
    // edited is the plugin's own doing (Superior Drummer's default kit is marked as changed). Nothing to keep.
    if (! m.arrivedState.isEmpty())
    {
        // (the page showing is not a setting, Engine::showPluginPage; nor is the preset's name, which a Neural DSP
        // plugin gives itself a moment after it arrives)
        if (presets::sameButPage (now.state, m.arrivedState, true))
            return false;

        m.arrivedState.reset();   // (changed once: from now on the usual rule)
    }

    m.edited = std::move (now);
    return true;
}

bool Engine::putEditedBack (Member& m, const String* editedNow)
{
    // A copy first: the name may be the one in m.edited itself, which is moved from below (as choosePlugin's
    // description, which was in the list it changed).
    const std::optional<String> nowName = editedNow != nullptr ? std::optional<String> (*editedNow) : std::nullopt;
    auto* p = m.processor();

    if (! presetLoadAllowed (m) || p == nullptr || ! m.plugin || ! m.edited || ! isSamePlugin (m.edited->plugin, *m.plugin))
        return false;

    const auto back = std::move (*m.edited);
    m.edited.reset();

    if (nowName)
        keepEdited (m, *nowName);   // (what is there now is edited too: kept in turn)

    presets::putBack (*p, back.state);   // (the plugin's own "preset changed" mark ends as the set has it; the built-in amp keeps the player's Input and Output level)
    syncDrumSettings (m, true);   // (Superior Drummer: its curves and hi-hat are the member's, whatever the settings held)
    touch();
    return true;
}

void Engine::assignPlugin (Member& m, const PluginDescription& desc, MemoryBlock state, bool restoring)
{
    if (! restoring && ! pluginChangesAllowed())
        return;   // (not while a take is recorded: see pluginChangesAllowed)

    // however it arrives, the list of kept settings never names the plugin the instrument has
    m.kept.erase (std::remove_if (m.kept.begin(), m.kept.end(), [&desc] (const KeptSettings& k) { return isSamePlugin (k.plugin, desc); }), m.kept.end());

    const auto wasToneKing = m.plugin && m.plugin->name.containsIgnoreCase ("Tone King");   // (before clearPlugin forgets it)
    clearPlugin (m);

    // An amp or effect plugin needs something to work on: newly chosen, it starts with the first input.
    // Put back from a saved band, scene or player, "No input" is what was chosen and stays.
    if (m.inputChannel < 0 && ! desc.isInstrument && ! restoring)
        m.inputChannel = 0;

    // A newly assigned Tone King starts in the colour the plugin is showing; after that each member's amp
    // colour in the room is their own choice (the plugin can only show one colour for all its copies).
    if (desc.name.containsIgnoreCase ("Tone King") && ! wasToneKing && state.isEmpty() && ! restoring)
        if (const auto colour = toneKingPluginColour(); colour >= 0)
            m.toneKingColour = colour;

    m.plugin = desc;
    m.loading = true;
    m.seenDrums.clear();
    m.seenHat.clear();
    m.seenPreset.clear();
    rebuildHatPedalTable (m);   // (a hi-hat pedal's settings only reach Superior Drummer)
    rebuildVelocityTable (m);   // (and Superior Drummer applies its curves itself)
    rewire (m);   // nothing is heard from this instrument until its plugin has loaded
    m.pendingState = state;
    const auto serial = ++m.loadSerial;
    const auto id = m.id;

    // A plugin chosen by hand starts a moment later, once its "is loading" is on screen: a VST3 or an AU is made on the
    // message thread and holds it (a second or two for some), and made at once it held the old screen, the list still
    // open over it (owner, 2026-12-18). Put back from a band, scene or player: at once, as before.
    const auto start = [weak = WeakReference<Engine> (this), id, serial, desc]
    {
        if (weak == nullptr)
            return;

        if (auto* waiting = weak->find (id); waiting == nullptr || waiting->loadSerial != serial)
            return;   // removed or re-assigned before it started

        auto* device = weak->deviceManager.getCurrentAudioDevice();
        const auto sampleRate = device != nullptr ? device->getCurrentSampleRate() : 48000.0;
        const auto blockSize  = device != nullptr ? device->getCurrentBufferSizeSamples() : 512;

        weak->formatManager.createPluginInstanceAsync (desc, sampleRate, blockSize,
            [weak, id, serial] (std::unique_ptr<AudioPluginInstance> instance, const String& error)
            {
                if (weak == nullptr)
                    return;

                auto* member = weak->find (id);

                if (member == nullptr || member->loadSerial != serial)
                {
                    weak->leaving->keep (std::move (instance));   // removed or re-assigned while loading: not destroyed inside its own creation
                    return;
                }

                member->loading = false;

                if (instance == nullptr)
                {
                    member->loadError = error.isNotEmpty() ? error : "Couldn't load plugin";

                    // Missing or failed, decided now. A VST3 is a file at a path; anything else is named by an
                    // identifier, and is here if the scan found it. (The settings stay in pendingState either way.)
                    if (const auto& d = *member->plugin; File::isAbsolutePath (d.fileOrIdentifier))
                        member->loadFailure = File (d.fileOrIdentifier).exists() ? LoadFailure::failed : LoadFailure::missing;
                    else
                        member->loadFailure = weak->knownPlugins.getTypeForIdentifierString (d.createIdentifierString()) != nullptr ? LoadFailure::failed : LoadFailure::missing;
                }
                else
                {
                    const auto bySelf = member->pendingState.isEmpty();   // (no settings given: a plugin newly chosen)

                    if (! bySelf)
                        presets::handState (*instance, member->pendingState);   // (the plugin's own "preset changed" mark ends as saved)

                    member->pendingState.reset();
                    instance->setPlayHead (&weak->transport);   // so it can follow the band's tempo and play/stop
                    member->pluginNode = weak->graph.addNode (std::move (instance));
                    weak->rewire (*member);
                    weak->rebuildVelocityTable (*member);
                    weak->syncDrumSettings (*member, true);   // (Superior Drummer: the member's own curves and hi-hat, whatever the settings held)

                    // As it is now, with nothing changed by anybody: what Engine::keepEdited compares with before it
                    // keeps a set (Member::arrivedState). After the line above, which may write into Superior Drummer.
                    member->arrivedState.reset();

                    if (bySelf)
                        if (auto* p = member->processor())
                            p->getStateInformation (member->arrivedState);
                }

                weak->touch();
            });
    };

    if (restoring)
        start();
    else
        Timer::callAfterDelay (60, start);

    touch();
}

bool Engine::loadPluginAgain (Member& m)
{
    if (! m.plugin || m.loading || m.processor() != nullptr || ! pluginChangesAllowed())
        return false;

    // Copies first: assignPlugin begins by clearing the member's plugin, which resets both of these.
    auto description = *m.plugin;
    const auto settings = m.pendingState;

    // Not where the band says it is, but the scan found the same plugin elsewhere (the user's VST3 folder against
    // the computer's): that one, with the kept settings.
    if (File::isAbsolutePath (description.fileOrIdentifier) && ! File (description.fileOrIdentifier).exists())
        for (const auto& found : knownPlugins.getTypes())
            if (isSamePlugin (found, description) && found.isInstrument == description.isInstrument && File (found.fileOrIdentifier).exists())
            {
                description = found;
                break;
            }
    assignPlugin (m, description, settings, true);
    return true;
}

Array<PluginDescription> Engine::effectChoices() const
{
    Array<PluginDescription> found;

    for (const auto& d : knownPlugins.getTypes())
        if (! d.isInstrument)
            found.add (d);

    std::sort (found.begin(), found.end(), [] (const PluginDescription& a, const PluginDescription& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return found;
}

Array<PluginDescription> Engine::testEffectChoices() const
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty())   // (a test copy only: the installed app has no such format)
        return {};

    return testfx::descriptions();
}

std::unique_ptr<PluginDescription> Engine::effectNamed (const String& identifier) const
{
    for (const auto& d : testEffectChoices())   // (a test copy's song may have one of the test effects on a track)
        if (d.createIdentifierString() == identifier)
            return std::make_unique<PluginDescription> (d);

    return knownPlugins.getTypeForIdentifierString (identifier);
}

void Engine::loadEffect (const PluginDescription& desc, std::function<void (std::unique_ptr<AudioPluginInstance>, const String&)> done)
{
    auto* device = deviceManager.getCurrentAudioDevice();
    formatManager.createPluginInstanceAsync (desc, device != nullptr ? device->getCurrentSampleRate() : 48000.0,
                                             device != nullptr ? device->getCurrentBufferSizeSamples() : 512, std::move (done));
}

//==============================================================================
// An instrument's effects (Member::effects; Engine.h, addEffect)

void Engine::makeStereo (AudioPluginInstance& plugin)
{
    auto layout = plugin.getBusesLayout();

    if (! layout.inputBuses.isEmpty())    layout.inputBuses.getReference (0) = AudioChannelSet::stereo();
    if (! layout.outputBuses.isEmpty())   layout.outputBuses.getReference (0) = AudioChannelSet::stereo();

    if (layout != plugin.getBusesLayout())
        plugin.setBusesLayout (layout);
}

Array<PluginDescription> Engine::effectChoicesFor (const Member&) const
{
    // (every instrument is offered the same today; the instrument is asked for so that a rule by kind has a place)
    StringArray made;

    for (const auto type : allInstrumentTypes())
        made.addArray (pluginsFor (type));

    Array<PluginDescription> found;

    for (const auto& d : effectChoices())   // (by name; never a MIDI instrument, and never the built-in amp, which is not in that list)
    {
        auto isMade = d.pluginFormatName != "VST3";   // (Audio Units are for the Studio's track effects only)

        for (const auto& name : made)
            isMade = isMade || d.name.containsIgnoreCase (name);

        if (! isMade)
            found.add (d);
    }

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())   // (a test copy only: Source/TestEffect.h)
        found.addArray (testfx::descriptions());

    return found;
}

bool Engine::effectChangesAllowed() const
{
    return pluginChangesAllowed() && (studioPtr == nullptr || ! studioPtr->isExporting());
}

bool Engine::effectsHeard (const Member& m) const
{
    return ! m.pairHeardStraight();
}

int Engine::claimEffectId (int wanted)
{
    const auto taken = [this] (int id)
    {
        for (auto* m : members)
            if (m->effect (id) != nullptr)
                return true;

        return false;
    };

    if (wanted <= 0 || taken (wanted))
    {
        while (taken (nextEffectId))
            ++nextEffectId;

        wanted = nextEffectId;
    }

    nextEffectId = jmax (nextEffectId, wanted + 1);
    return wanted;
}

int Engine::placeEffect (Member& m, const PluginDescription& desc, MemoryBlock state, bool on, int at, int wantedId, bool byHand)
{
    Member::Effect fx;
    fx.id = claimEffectId (wantedId);
    fx.description = desc;
    fx.state = std::move (state);
    fx.on = on;
    const auto id = fx.id;
    const auto where = at < 0 || at > (int) m.effects.size() ? (int) m.effects.size() : at;
    m.effects.insert (m.effects.begin() + where, std::move (fx));
    startEffectLoad (m, id, byHand);
    return id;
}

int Engine::addEffect (Member& m, const PluginDescription& desc, int at)
{
    if (! effectChangesAllowed() || (int) m.effects.size() >= Member::mostEffects || ! effectsHeard (m)
        || desc.isInstrument || amp::isAmp (desc))
        return 0;

    const auto id = placeEffect (m, desc, {}, true, at, 0, true);
    touch();
    return id;
}

void Engine::startEffectLoad (Member& m, int effectId, bool byHand)
{
    auto* fx = m.effect (effectId);

    if (fx == nullptr)
        return;

    fx->loading = true;
    fx->error.clear();
    fx->failure = LoadFailure::none;
    leaving->keep (std::move (fx->arrived));
    const auto serial = ++fx->loadSerial;

    // (the answer always comes in a later turn of the message thread, never inside this call: JUCE posts it. By
    //  then the list may have moved, so the effect is found again by its number, and the serial says whether the
    //  answer is still wanted, as Engine::assignPlugin does for an instrument's plugin.)
    const auto start = [weak = WeakReference<Engine> (this), memberId = m.id, effectId, serial]
    {
        if (weak == nullptr)
            return;

        auto* member = weak->find (memberId);
        auto* waiting = member != nullptr ? member->effect (effectId) : nullptr;

        if (waiting == nullptr || waiting->loadSerial != serial)
            return;   // removed, or asked for again, before it started

        weak->loadEffect (waiting->description, [weak, memberId, effectId, serial] (std::unique_ptr<AudioPluginInstance> instance, const String& error)
        {
            if (weak != nullptr)
                weak->effectLoaded (memberId, effectId, serial, std::move (instance), error);
        });
    };

    // Chosen by hand (+, Change..., Load it again, a phone): a moment later, once its "is loading" is on screen. A VST3 is
    // made on the message thread and holds it, and made at once it held the chooser over the old window (owner,
    // 2026-12-18; as Engine::assignPlugin). Put back from a band or a scene: at once.
    if (byHand)
        Timer::callAfterDelay (60, start);
    else
        start();
}

void Engine::effectLoaded (int memberId, int effectId, int serial, std::unique_ptr<AudioPluginInstance> instance, const String& error)
{
    auto* m = find (memberId);
    auto* fx = m != nullptr ? m->effect (effectId) : nullptr;

    if (fx == nullptr || fx->loadSerial != serial)
    {
        leaving->keep (std::move (instance));   // removed, or asked for again, while it loaded: not destroyed inside its own creation
        return;
    }

    if (instance == nullptr)
    {
        fx->loading = false;
        fx->error = error.isNotEmpty() ? error : String ("Couldn't load plugin");

        // Missing or failed, decided now, as for an instrument's plugin. (The settings stay in `state` either way.)
        if (const auto& d = fx->description; File::isAbsolutePath (d.fileOrIdentifier))
            fx->failure = File (d.fileOrIdentifier).exists() ? LoadFailure::failed : LoadFailure::missing;
        else
            fx->failure = knownPlugins.getTypeForIdentifierString (d.createIdentifierString()) != nullptr ? LoadFailure::failed : LoadFailure::missing;

        touch();
        return;
    }

    if (! fx->state.isEmpty())
        instance->setStateInformation (fx->state.getData(), (int) fx->state.getSize());

    instance->setPlayHead (&transport);
    makeStereo (*instance);

    // A take began while it loaded: it is not wired in under the take (a plugin that arrives changes the wiring
    // and may change every track's delay: pluginChangesAllowed). It waits, loaded, and goes in when the take is
    // over (wireArrivedEffects, asked by updateMeters); until then the row still says loading.
    if (! effectChangesAllowed())
    {
        fx->arrived = std::move (instance);
        effectsWaiting = true;
        return;
    }

    wireEffect (*m, *fx, std::move (instance));
    touch();
}

void Engine::wireEffect (Member& m, Member::Effect& fx, std::unique_ptr<AudioPluginInstance> instance)
{
    // Into the graph first, unconnected, with the instrument still sounding: addNode has the plugin made ready on
    // this thread (its prepareToPlay), which may take a real reverb a while, and nothing of a plugin's own may run
    // inside the hold (architect's review, docs/realtime-rules.md 3.9). A node with no wires changes nobody's sound.
    fx.node = graph.addNode (std::move (instance));
    fx.loading = false;

    if (fx.node == nullptr)
    {
        fx.error = "Couldn't load plugin";
        fx.failure = LoadFailure::failed;
        return;
    }

    fx.state.reset();   // (the plugin has them now)
    fx.node->setBypassed (! fx.on);

    const auto held = holdChain (m);
    rewire (m);
    letChainGo (m, held);
}

void Engine::wireArrivedEffects()
{
    if (! effectsWaiting || ! effectChangesAllowed())
        return;

    effectsWaiting = false;

    for (auto* m : members)
        for (auto& fx : m->effects)
            if (fx.arrived != nullptr)
                wireEffect (*m, fx, std::move (fx.arrived));

    touch();
}

/*  An effect is about to leave: whoever shows its editor is told and an editor still there is deleted, a load on its
    way is disowned, and a copy that loaded during a take and never got wired is let go. All of it is the plugin's own
    code (an editor's destructor, a plugin's), so it is done before any hold is taken, never inside one (architect's
    review, docs/realtime-rules.md 3.9). The node stays in the graph: takeOut removes it. */
void Engine::effectGoing (Member& m, Member::Effect& fx)
{
    ++fx.loadSerial;   // (a load on its way is no longer this effect's)
    leaving->keep (std::move (fx.arrived));

    if (fx.node == nullptr)
        return;

    const auto node = fx.node;   // (the plugin outlives its editor, whatever the callback does)

    if (onEffectGoing != nullptr)
        onEffectGoing (m.id, fx.id);

    if (auto* p = node->getProcessor())
        if (auto* editor = p->getActiveEditor())
        {
            jassertfalse;    // whoever shows it did not let it go when told (onEffectGoing): it goes here, before its plugin
            delete editor;
        }
}

/*  Out of the graph, and handed to LeavingPlugins, whose hold is what keeps the plugin's destructor out of a hold on
    the chain: with the last hold on the node let go inside one, the destructor could run there (in rewire, when JUCE
    drops an older render sequence), and LeavingPlugins lets go only from its timer, which needs a turn of the run
    loop that a hold never gives. The node is handed back as well, and the callers that keep it past their hold
    (removeEffect, readEffects) are a second net, as they were the only one before. */
AudioProcessorGraph::Node::Ptr Engine::takeOut (Member::Effect& fx)
{
    const auto node = std::exchange (fx.node, nullptr);

    if (node != nullptr)
    {
        graph.removeNode (node.get());
        leaving->keep (node);   // (the plugin itself goes later, from the run loop: LeavingPlugins.h)
    }

    return node;
}

void Engine::dropEffects (Member& m)
{
    for (auto& fx : m.effects)
    {
        effectGoing (m, fx);
        takeOut (fx);
    }

    m.effects.clear();
}

bool Engine::removeEffect (Member& m, int effectId)
{
    const auto index = m.effectIndex (effectId);

    if (index < 0 || ! effectChangesAllowed())
        return false;

    effectGoing (m, m.effects[(size_t) index]);   // (its editor: before the hold)
    const auto wired = m.effects[(size_t) index].node != nullptr;
    const auto held = wired && holdChain (m);
    const auto node = takeOut (m.effects[(size_t) index]);   // (kept to the end of this function, past the hold)
    m.effects.erase (m.effects.begin() + index);

    if (wired)
        rewire (m);

    letChainGo (m, held);
    touch();
    return true;
}

bool Engine::moveEffect (Member& m, int effectId, int to)
{
    const auto from = m.effectIndex (effectId);

    if (from < 0 || ! effectChangesAllowed())
        return false;

    to = jlimit (0, (int) m.effects.size() - 1, to);

    if (to == from)
        return true;

    const auto wired = m.effects[(size_t) from].node != nullptr;
    const auto held = wired && holdChain (m);
    auto moved = std::move (m.effects[(size_t) from]);
    m.effects.erase (m.effects.begin() + from);
    m.effects.insert (m.effects.begin() + to, std::move (moved));

    if (wired)
        rewire (m);

    letChainGo (m, held);
    touch();
    return true;
}

bool Engine::setEffectOn (Member& m, int effectId, bool on)
{
    auto* fx = m.effect (effectId);

    if (fx == nullptr)
        return false;

    if (fx->on == on)
        return true;

    // A plugin with a bypass of its own is switched by its own parameter (Node::setBypassed sets it), keeps its
    // delay while off, as VST3 asks, and smooths the switch itself. One without: the graph passes the sound round
    // it from one block to the next, undelayed. That is a step in the sound, so this instrument is faded out round
    // it; and where the plugin reports a delay it is a step in time for the wet take, so it waits for Stop.
    auto* p = fx->processor();
    const auto graphPasses = p != nullptr && p->getBypassParameter() == nullptr;

    if (graphPasses && p->getLatencySamples() > 0 && ! pluginChangesAllowed())
        return false;

    fx->on = on;

    if (fx->node != nullptr)
    {
        const auto held = graphPasses && holdChain (m);
        fx->node->setBypassed (! on);
        letChainGo (m, held);
    }

    touch();
    return true;
}

bool Engine::loadEffectAgain (Member& m, int effectId)
{
    auto* fx = m.effect (effectId);

    if (fx == nullptr || fx->loading || fx->node != nullptr || ! effectChangesAllowed())
        return false;

    // Not where the band says it is, but the scan found the same plugin elsewhere: that one (as loadPluginAgain).
    if (File::isAbsolutePath (fx->description.fileOrIdentifier) && ! File (fx->description.fileOrIdentifier).exists())
        for (const auto& found : knownPlugins.getTypes())
            if (isSamePlugin (found, fx->description) && ! found.isInstrument && File (found.fileOrIdentifier).exists())
            {
                fx->description = found;
                break;
            }

    startEffectLoad (m, effectId, true);
    touch();
    return true;
}

std::shared_ptr<AudioProcessor> Engine::effectPlugin (const Member& m, int effectId) const
{
    if (const auto* fx = m.effect (effectId); fx != nullptr && fx->node != nullptr)
        return { fx->node->getProcessor(), [node = fx->node] (AudioProcessor*) {} };   // (the node is held with it, and let go on the thread that lets go of it: the message thread's)

    return {};
}

/*  The instrument's sound is faded to nothing at its volume stage, and this waits for the audio thread's word that
    it is there (GainProcessor::chainIsSilent): about holdSeconds and a block. Then the wiring before the stage may
    change with nothing of it heard, and letChainGo fades the instrument in again. The fade is this instrument's
    alone. What a rewire does to everybody is not taken away by it, and is older than it: while any chain in the band
    reports a delay, every render sequence JUCE builds starts its delay lines empty, so each delayed path drops its
    delay's worth of sound at a rewire, this one included (docs/realtime-rules.md 3.9 and 5).
    Nothing of a plugin's own may run between this and letChainGo (no prepareToPlay, no editor's or plugin's
    destructor): the instrument is silent for as long as that takes.
    With no device playing there is nothing to wait for and nothing heard: no hold is taken. With one that stops
    making blocks, it gives up after 60 ms without a block, and after half a second whatever happens; the change is
    then the hard cut it would have been without a hold. False: no hold was taken (no device; one is already held by
    whoever called earlier; or the instrument's effects are not in its sound), and letChainGo then does nothing.
    Message thread. */
bool Engine::holdChain (Member& m)
{
    if (m.gainNode == nullptr || ! effectsHeard (m) || ! deviceRunning())
        return false;

    auto* stage = static_cast<GainProcessor*> (m.gainNode->getProcessor());

    if (stage->chainIsHeld())
        return false;

    stage->holdChainNow();
    const auto began = Time::getMillisecondCounter();
    auto lastBlockAt = began;
    auto blocks = timeline.blocksMade.load (std::memory_order_relaxed);

    while (! stage->chainIsSilent())
    {
        const auto now = Time::getMillisecondCounter();

        if (const auto made = timeline.blocksMade.load (std::memory_order_relaxed); made != blocks)
        {
            blocks = made;
            lastBlockAt = now;
        }

        if (now - lastBlockAt > 60 || now - began > 500)
            break;

        Thread::sleep (1);
    }

    return true;
}

void Engine::letChainGo (Member& m, bool held)
{
    if (! held || m.gainNode == nullptr)
        return;

    // The block being made now may still run the wiring from before (the audio thread takes the new wiring at the
    // top of a block); it is silent at the stage. The fade in begins with the block after it, on the new wiring.
    timeline.waitForAudioThread();
    static_cast<GainProcessor*> (m.gainNode->getProcessor())->letChainGoNow();
}

int Engine::chainLatency (const Member& m) const
{
    auto total = m.processor() != nullptr ? m.processor()->getLatencySamples() : 0;

    if (effectsHeard (m) && (m.processor() != nullptr || ! m.plugin))
        for (const auto& fx : m.effects)
            if (auto* p = fx.processor(); p != nullptr && p->getTotalNumInputChannels() >= 1 && p->getTotalNumOutputChannels() >= 1)
                if (fx.on || p->getBypassParameter() != nullptr)   // (off with no bypass of its own: the graph passes the sound round it, undelayed)
                    total += p->getLatencySamples();

    return jmax (0, total);
}

AudioProcessor* Engine::lastInChain (const Member& m) const
{
    if (effectsHeard (m) && (m.processor() != nullptr || ! m.plugin))
        for (auto fx = m.effects.rbegin(); fx != m.effects.rend(); ++fx)
            if (auto* p = fx->processor(); p != nullptr && p->getTotalNumInputChannels() >= 1 && p->getTotalNumOutputChannels() >= 1)
                return p;

    return m.processor();
}

/*  An instrument's effects in its saved form: one element each, in order, under the instrument.
      <Effect id="3" on="1" state="base64"><PLUGIN .../></Effect>
    The description is a grandchild of the member, as a kept set's is, so a build from before effects, which reads the
    member's own PLUGIN child, is not misled: it passes the effects over, and writes a file without them. */
void Engine::writeEffects (const Member& m, XmlElement& e) const
{
    for (const auto& fx : m.effects)
    {
        auto* x = e.createNewChildElement ("Effect");
        x->setAttribute ("id", fx.id);
        x->setAttribute ("on", fx.on);
        MemoryBlock state;

        if (auto* p = fx.processor())        p->getStateInformation (state);
        else if (fx.arrived != nullptr)      fx.arrived->getStateInformation (state);
        else                                 state = fx.state;   // (loading, missing or failed: what it was given)

        x->setAttribute ("state", state.toBase64Encoding());
        x->addChildElement (fx.description.createXml().release());
    }
}

namespace
{
struct SavedEffect { PluginDescription description; MemoryBlock state; bool on = true; int id = 0; };

std::vector<SavedEffect> savedEffects (const XmlElement& e)
{
    std::vector<SavedEffect> saved;

    for (auto* x : e.getChildWithTagNameIterator ("Effect"))
    {
        SavedEffect one;
        auto* described = x->getChildByName ("PLUGIN");

        if (described == nullptr || ! one.description.loadFromXml (*described) || one.description.isInstrument
            || amp::isAmp (one.description) || (int) saved.size() >= Member::mostEffects)
            continue;

        one.state.fromBase64Encoding (x->getStringAttribute ("state"));
        one.on = x->getBoolAttribute ("on", true);
        one.id = x->getIntAttribute ("id");
        saved.push_back (std::move (one));
    }

    return saved;
}
}

/*  Whether the saved form names the chain the instrument has: the same plugins in the same order, none of them
    missing or failed (one that is would be loaded again). Then a scene only hands settings over and switches
    effects on and off; otherwise it brings another chain. */
bool Engine::sameChain (const Member& m, const XmlElement& e)
{
    const auto saved = savedEffects (e);

    if (saved.size() != m.effects.size())
        return false;

    for (size_t i = 0; i < saved.size(); ++i)
        if (m.effects[i].error.isNotEmpty() || m.effects[i].description.createIdentifierString() != saved[i].description.createIdentifierString())
            return false;

    return true;
}

void Engine::readEffects (Member& m, const XmlElement& e)
{
    auto saved = savedEffects (e);

    if (sameChain (m, e))
    {
        // The chain it has: each effect keeps running and is handed its settings, if they differ, and its switch.
        for (size_t i = 0; i < saved.size(); ++i)
        {
            const auto id = m.effects[i].id;

            if (auto* p = m.effects[i].processor())
            {
                MemoryBlock current;
                p->getStateInformation (current);

                if (! saved[i].state.isEmpty() && current != saved[i].state)
                    p->setStateInformation (saved[i].state.getData(), (int) saved[i].state.getSize());
            }
            else if (auto* waiting = m.effects[i].arrived.get())
            {
                if (! saved[i].state.isEmpty())
                    waiting->setStateInformation (saved[i].state.getData(), (int) saved[i].state.getSize());
            }
            else
            {
                m.effects[i].state = saved[i].state;   // (still loading: it picks this up when it arrives)
            }

            if (m.effects[i].on != saved[i].on)
                setEffectOn (m, id, saved[i].on);
            else if (auto* fx = m.effect (id); fx != nullptr && fx->node != nullptr && fx->processor()->getBypassParameter() != nullptr)
                fx->node->setBypassed (! fx->on);   // (its own bypass is a parameter, and may have come with the settings: the switch is ours)
        }

        return;
    }

    // Another chain: the one it has goes, and the saved one is loaded. (The editors first, then the hold; the
    // plugins themselves are kept until the hold is let go: see effectGoing and takeOut.)
    std::vector<AudioProcessorGraph::Node::Ptr> going;

    for (auto& fx : m.effects)
        effectGoing (m, fx);

    auto wired = false;

    for (const auto& fx : m.effects)
        wired = wired || fx.node != nullptr;

    const auto held = wired && holdChain (m);

    for (auto& fx : m.effects)
        going.push_back (takeOut (fx));

    m.effects.clear();

    if (wired)
        rewire (m);

    letChainGo (m, held);
    going.clear();

    for (auto& one : saved)
        placeEffect (m, one.description, std::move (one.state), one.on, -1, one.id);
}

void Engine::clearPlugin (Member& m)
{
    editors.release (m);   // (its own window, or its editor on the Stage: the editor goes before its plugin does)
    ++m.loadSerial;
    m.loading = false;
    m.loadError.clear();
    m.loadFailure = LoadFailure::none;
    m.pendingState.reset();
    m.plugin.reset();
    m.edited.reset();   // (edited settings kept before a preset: for the plugin it had)
    m.arrivedState.reset();
    rebuildHatPedalTable (m);
    rebuildVelocityTable (m);

    if (m.pluginNode != nullptr)
    {
        if (onBandChanging != nullptr)
            onBandChanging (m.id);   // the Studio stops recording through it first

        // The built-in amp leaves the band's count now: kept a moment like any plugin, it must not hold the room
        // its successor's pedals ask for (amp::Library::room; architect's review, 2026-12-18).
        if (auto* builtIn = dynamic_cast<amp::Processor*> (m.pluginNode->getProcessor()))
            builtIn->left();

        graph.removeNode (m.pluginNode.get());
        leaving->keep (std::exchange (m.pluginNode, nullptr));   // (the plugin itself goes later, from the run loop: LeavingPlugins.h)
    }

    if (m.tapNode != nullptr)   // (the Studio has let go of it: it stopped recording above)
    {
        graph.removeNode (m.tapNode.get());
        m.tapNode = nullptr;
    }

    rewire (m);   // with no plugin, the input is heard straight through
    touch();
}

void Engine::openEditor (Member& m)
{
    editors.openOwnWindow (m);
}

File Engine::pictureFile (const Member& m) const
{
    return dataDir.getChildFile ("picture_" + String (m.id) + ".png");
}

bool Engine::capturePicture (Member& m)
{
    // the plugin's own view, wherever it is showing: in its own window, or on the Stage
    auto picture = editors.picture (m);

    if (! picture.isValid())
        return false;

    // Superior Drummer: keep just the kit view, without the menus, side panel and song track.
    if (m.plugin && m.plugin->name.containsIgnoreCase ("Superior Drummer"))
        picture = picture.getClippedImage (picture.getBounds().toFloat().getProportion (Rectangle<float> (0.0f, 0.092f, 0.82f, 0.70f)).toNearestInt());

    // Plugins that draw straight to the GPU come back as a flat, empty image.
    auto blank = true;
    const auto reference = picture.getPixelAt (picture.getWidth() / 2, picture.getHeight() / 2);

    for (int i = 1; i < 20 && blank; ++i)
        for (int j = 1; j < 20 && blank; ++j)
            blank = picture.getPixelAt (picture.getWidth() * i / 20, picture.getHeight() * j / 20) == reference;

    if (blank)
        return false;

    m.picture = picture.createCopy();

    FileOutputStream out (pictureFile (m));

    if (out.openedOk())
    {
        out.setPosition (0);
        out.truncate();
        PNGImageFormat().writeImageToStream (m.picture, out);
    }

    touch();
    return true;
}

void Engine::clickEditor (Member& m, float xFraction, float yFraction)
{
    editors.press (m, xFraction, yFraction);
}

void Engine::clearPicture (Member& m)
{
    m.picture = {};
    pictureFile (m).deleteFile();
    touch();
}

void Engine::setInputPair (Member& m, int left, int right)
{
    m.inputChannel = left;
    m.inputRight = right;
    rewire (m);
    forgetInputMeter (m);
    touch();
}

/*  The input meter and its Clip light are about the socket the instrument comes in on: when another is chosen, what
    the old one showed is forgotten (a light about an input no longer used would send a player to the wrong Gain
    knob). Message thread, as Engine::updateMeters, the meters' one reader, is.
*/
void Engine::forgetInputMeter (Member& m)
{
    static_cast<studio::MemberFeed*> (m.feedNode->getProcessor())->readInputPeak();
    static_cast<GainProcessor*> (m.gainNode->getProcessor())->readInputPeak();
    m.inputLevel = 0.0f;
    m.inputClipped = false;
}

void Engine::setModuleSound (Member& m, bool on)
{
    m.moduleSound = on;
    rewire (m);
    touch();
}

void Engine::setSecondInput (const String& deviceName)
{
    secondInputWanted = deviceName == interfaceName() ? String() : deviceName;
    secondInput.close();
    secondInputError.clear();
    secondListedFor = secondStalled = 0;
    secondFramesAtWatch = -1;

    if (secondInputWanted.isNotEmpty())   // (picked from the list of what is connected: it can be opened now)
        secondInputError = secondInput.open (secondInputWanted);

    touch();
    sendChangeMessage();
}

StringArray Engine::secondInputChoices()
{
    auto names = secondInput.available();
    names.removeString (interfaceName());

    for (int i = names.size(); --i >= 0;)
        if (names[i].startsWith ("_JucePrivateAggregateDevice_"))
            names.remove (i);

    return names;
}

StringArray Engine::secondInputChannelNames() const
{
    StringArray names;

    for (int i = 0; i < secondInput.channels(); ++i)
        names.add (secondInput.name() + " " + String (i + 1));

    return names;
}

String Engine::inputName (int channel) const
{
    if (channel >= secondInputBase)
        return (secondInputWanted.isNotEmpty() ? secondInputWanted : String ("Second input")) + " " + String (channel - secondInputBase + 1);

    const auto names = inputChannelNames();
    return isPositiveAndBelow (channel, names.size()) ? names[channel] : "Input " + String (channel + 1);
}

/*  Every two seconds, with the main device's own watch: the second device is opened once it has been listed for
    three checks in a row (a device only just plugged in is left to settle), and closed if it stops sending.
*/
void Engine::watchSecondInput()
{
    if (secondInputWanted.isEmpty())
        return;

    if (secondInput.isOpen())
    {
        const auto frames = secondInput.framesHeard();
        secondStalled = frames == std::exchange (secondFramesAtWatch, frames) ? secondStalled + 1 : 0;

        if (secondStalled >= 3)
        {
            secondInput.close();
            secondStalled = secondListedFor = 0;
            sendChangeMessage();
        }

        return;
    }

    secondListedFor = secondInput.available().contains (secondInputWanted) ? secondListedFor + 1 : 0;

    if (secondListedFor >= 3)
    {
        secondListedFor = secondStalled = 0;
        secondFramesAtWatch = -1;
        secondInputError = secondInput.open (secondInputWanted);
        sendChangeMessage();
    }
}

String Engine::testSecondInput()
{
    // A 440 Hz tone "arrives" 64 samples at a time from a device running a little fast (48010 Hz) or slow, and is
    // read 128 at a time at 48000 Hz, for two minutes of made-up time. What comes out must be the same tone,
    // unbroken: its level steady, no sample far from the one before, the queue never run dry.
    String report;

    for (const auto sourceRate : { 48010.0, 47990.0, 44100.0 })
    {
        SecondInput s;
        const double mainRate = 48000.0;
        std::vector<float> in (64), out (128);
        double phase = 0.0, sourceTime = 0.0, mainTime = 0.0;
        float biggestStep = 0.0f, loudest = 0.0f, quietestPeak = 2.0f;
        int64 produced = 0;
        float windowPeak = 0.0f, last = 0.0f;
        bool started = false;

        while (mainTime < 120.0)
        {
            while (sourceTime <= mainTime)
            {
                for (auto& v : in)
                {
                    v = 0.5f * (float) std::sin (phase);
                    phase += MathConstants<double>::twoPi * 440.0 / sourceRate;
                }

                const float* channels[] = { in.data() };
                s.feedForTest (channels, 1, 64, sourceRate);
                sourceTime += 64.0 / sourceRate;
            }

            float* dest[] = { out.data() };
            s.read (dest, 1, 128, mainRate);
            mainTime += 128.0 / mainRate;

            for (auto v : out)
            {
                if (! started && v != 0.0f && mainTime > 1.0)   { started = true; last = v; }

                if (started)
                {
                    biggestStep = jmax (biggestStep, std::abs (v - last));
                    loudest = jmax (loudest, std::abs (v));
                    windowPeak = jmax (windowPeak, std::abs (v));

                    if (++produced % 4800 == 0)   { quietestPeak = jmin (quietestPeak, windowPeak); windowPeak = 0.0f; }
                }

                last = v;
            }
        }

        report << "rate " << sourceRate << " resyncs " << s.resyncs() << " step " << String (biggestStep, 4) << " loudest " << String (loudest, 4)
               << " quietest " << String (quietestPeak, 4) << " queue " << String (s.queueMs(), 2) << "\n";
    }

    return report;
}

void Engine::setInput (Member& m, int channel)
{
    m.inputChannel = channel;
    m.inputRight = -1;
    rewire (m);
    forgetInputMeter (m);
    touch();
}

void Engine::setGainDb (Member& m, float db)
{
    m.gainDb = db;
    pushMainGain (m);
    dirty = true;
}

void Engine::setPan (Member& m, float pan)
{
    m.pan = clampedPan (pan);
    pushMainGain (m);
    dirty = true;
}

void Engine::mainSides (float gainDb, float pan, bool monoOutput, float& left, float& right, bool doubled) noexcept
{
    // (a single output plays both sides added together: a pan there would only be a hidden volume, so the centre is used.
    //  A doubled channel is the played take on the left and a later one on the right: a pan, which is a balance, would
    //  leave a listener with the late take alone, so the centre is used for it too)
    const auto gain = Decibels::decibelsToGain (gainDb, -60.0f);
    panSides (monoOutput || doubled ? 0.0f : pan, left, right);
    left *= gain;     // (at the centre: gain times exactly 1, which is the gain itself)
    right *= gain;
}

void Engine::liveMainGains (const Member& m, float& left, float& right) const
{
    mainSides (m.gainDb, m.pan, mainIsMono(), left, right, isDoubled (m));
}

bool Engine::isDoubled (const Member& m) const
{
    if (const auto forced = doubledForTest.find (m.id); forced != doubledForTest.end())   // (a test copy's only)
        return forced->second;

    // The built-in amp's own switch (docs/nam-plan.md 5e section 15, asked for 1); no other plugin is ever doubled.
    if (auto* builtIn = dynamic_cast<const amp::Processor*> (m.processor()))
        return builtIn->doubled();

    return false;
}

bool Engine::hearsTwoSides (const Member& player) const
{
    return hears (player) == Hears::two;
}

Engine::Hears Engine::hears (const Member& player, bool* ownMix) const
{
    const auto* person = player.ownerId != 0 ? find (player.ownerId) : &player;
    const auto own = person != nullptr && person->mixIndex >= 0 && person->mixOutput >= 0;   // a mix of their own
    const auto output = own ? person->mixOutput : mainOutput;                               // else the Main mix

    if (ownMix != nullptr)
        *ownMix = own;

    return output < 0 ? Hears::none : isStereoOutput (output) ? Hears::two : Hears::one;
}

void Engine::pushMainGain (Member& m)
{
    if (m.gainNode == nullptr)
        return;

    // (docs/nam-plan.md 5e, 5.2 and 5.3: a doubled channel sits in the centre, and in a Main mix on one output its
    //  right side is made the played take before the volume, since that mix is folded only after its limiter)
    const auto doubled = isDoubled (m);
    float left, right;
    mainSides (m.gainDb, m.pan, mainIsMono(), left, right, doubled);
    auto* stage = static_cast<GainProcessor*> (m.gainNode->getProcessor());
    stage->setGain (left, right);
    stage->setMainPlayedSide (doubled && mainIsMono());
}

void Engine::setMuted (Member& m, bool muted)
{
    m.muted = muted;
    applyMute (m);
    touch();
}

//==============================================================================
void Engine::rewire (Member& m)
{
    using Graph = AudioProcessorGraph;
    updateMidiRoutes();   // (a plugin just given or taken away changes who is played over MIDI)
    const auto gainId = m.gainNode->nodeID;
    const auto feedId = m.feedNode->nodeID;
    auto* stage = static_cast<GainProcessor*> (m.gainNode->getProcessor());
    stage->setMetersInput (false);   // (before the wires change: its input meter is the feed's unless the pair below is wired)

    const auto isEffect = [&m] (Graph::NodeID id)
    {
        for (const auto& fx : m.effects)
            if (fx.node != nullptr && fx.node->nodeID == id)
                return true;

        return false;
    };

    for (auto& c : graph.getConnections())
        if (c.source.nodeID == gainId || c.destination.nodeID == gainId
            || c.source.nodeID == feedId || c.destination.nodeID == feedId
            || (m.pluginNode != nullptr && (c.source.nodeID == m.pluginNode->nodeID || c.destination.nodeID == m.pluginNode->nodeID))
            || (m.tapNode != nullptr && c.destination.nodeID == m.tapNode->nodeID)
            || isEffect (c.source.nodeID) || isEffect (c.destination.nodeID))
            graph.removeConnection (c);

    for (int ch = 0; ch < 2; ++ch)   // every member feeds the master stage, which feeds the speakers
        graph.addConnection ({ { gainId, ch }, { master->nodeID, ch } });

    if (m.slot >= 0)                 // ...and, before its volume, its own slot in the monitor mixer
        for (int ch = 0; ch < 2; ++ch)
            graph.addConnection ({ { gainId, ch + 2 }, { master->nodeID, MasterProcessor::firstSendChannel + m.slot * 2 + ch } });

    // The member's (mono) device input and the MIDI arrive through their feed, which passes both straight on
    // unless the Studio is playing one of their recorded tracks in their place (see Studio/Timeline.h).
    // (an input numbered from secondInputBase is a channel of the second audio device)
    const auto from = [this] (int channel)
    {
        return channel >= secondInputBase ? AudioProcessorGraph::NodeAndChannel { secondIn->nodeID, jlimit (0, SecondInput::maxChannels - 1, channel - secondInputBase) }
                                          : AudioProcessorGraph::NodeAndChannel { audioIn->nodeID, channel };
    };

    // An audio source given a stereo pair (and no plugin) is heard left and right as it comes: straight into its
    // volume, past the feed, which carries one channel. (The Studio does not record it yet.)
    // (Drums told to play the module's own sound do the same with a plugin loaded: it gets no notes and is not heard.)
    // (Its effects, if it has any, stay loaded and are not in the sound: Engine::effectsHeard.)
    if (m.pairHeardStraight())
    {
        graph.addConnection ({ { midiIn->nodeID, Graph::midiChannelIndex }, { feedId, Graph::midiChannelIndex } });
        graph.addConnection ({ from (m.inputChannel), { gainId, 0 } });
        graph.addConnection ({ from (m.inputRight), { gainId, 1 } });
        // The block being made now may still run the wiring from before (JUCE hands the audio thread the new wiring at
        // the top of a block): its stage could be given a plugin's output, and one loud block of that would light the
        // Input page's Clip, which stays lit. So the meter is switched on once that block is done: message thread,
        // at most one block, and no wait at all when no block is being made. (Architect's review, realtime-rules 3.8.)
        timeline.waitForAudioThread();
        stage->setMetersInput (true);
        return;
    }

    if (m.inputChannel >= 0)
        graph.addConnection ({ from (m.inputChannel), { feedId, 0 } });

    graph.addConnection ({ { midiIn->nodeID, Graph::midiChannelIndex }, { feedId, Graph::midiChannelIndex } });

    // What the volume stage is given: the pairs of outputs that are heard, summed. It passes through the instrument's
    // effects first, in their order (below); with none it goes straight to the stage, as it always did.
    struct Heard { Graph::NodeID node; int left, right; };
    std::vector<Heard> heard;
    auto* p = m.processor();

    if (p == nullptr)
    {
        // No plugin assigned: the instrument goes straight in. Its input feeds its effects, if it has any, and its
        // volume control, so it is heard clean. (A plugin that is still loading, or failed to load, stays silent
        // instead, and its effects with it.)
        if (! m.plugin)
            heard.push_back ({ feedId, 0, 1 });
    }
    else
    {
        const auto pluginId = m.pluginNode->nodeID;
        const auto numIns = p->getTotalNumInputChannels();
        const auto numOuts = p->getTotalNumOutputChannels();

        // Guitar/bass/mic style plugins get the member's input on both sides.
        if (! m.isInstrumentPlugin())
            for (int ch = 0; ch < jmin (2, numIns); ++ch)
                graph.addConnection ({ { feedId, ch }, { pluginId, ch } });

        if (p->acceptsMidi())
            graph.addConnection ({ { feedId, Graph::midiChannelIndex }, { pluginId, Graph::midiChannelIndex } });

        if (numOuts == 1)        heard.push_back ({ pluginId, 0, 0 });
        else if (numOuts >= 2)   heard.push_back ({ pluginId, 0, 1 });

        // A drum plugin with an output for each drum: all of them are heard (so the kit is whole however the plugin's
        // own mixer sends its drums out), and each can be recorded on its own (see OutputTap).
        if (const auto pairs = m.outputPairs(); pairs > 1)
        {
            for (int pair = 1; pair < pairs; ++pair)
                heard.push_back ({ pluginId, pair * 2, pair * 2 + 1 });

            if (m.tapNode == nullptr)
                m.tapNode = graph.addNode (std::make_unique<OutputTap>());

            if (m.tapNode != nullptr)
                for (int ch = 0; ch < pairs * 2; ++ch)
                    graph.addConnection ({ { pluginId, ch }, { m.tapNode->nodeID, ch } });
        }
    }

    // The effects, in order: each is given what is heard so far on its first two inputs (one input: the left side),
    // and its first two outputs are what is heard from then on (one output: on both sides). One that is not running
    // (loading, missing, failed, or waiting for a take to end) is passed over; one that is off is in the chain all
    // the same, and the graph or the plugin's own bypass passes the sound by it (setEffectOn).
    if (! heard.empty())
        for (const auto& fx : m.effects)
            if (auto* e = fx.processor(); e != nullptr && e->getTotalNumInputChannels() >= 1 && e->getTotalNumOutputChannels() >= 1)
            {
                const auto effectId = fx.node->nodeID;

                for (const auto& from : heard)
                {
                    graph.addConnection ({ { from.node, from.left }, { effectId, 0 } });

                    if (e->getTotalNumInputChannels() >= 2)
                        graph.addConnection ({ { from.node, from.right }, { effectId, 1 } });
                }

                heard.clear();
                heard.push_back ({ effectId, 0, e->getTotalNumOutputChannels() >= 2 ? 1 : 0 });
            }

    for (const auto& from : heard)
    {
        graph.addConnection ({ { from.node, from.left }, { gainId, 0 } });
        graph.addConnection ({ { from.node, from.right }, { gainId, 1 } });
    }
}

void Engine::setMasterDb (float db)
{
    masterDb = db;
    static_cast<MasterProcessor*> (master->getProcessor())->setGain (Decibels::decibelsToGain (db, -60.0f));
    dirty = true;
}

File Engine::recordingsFolder() const
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        return dataDir.getChildFile ("Recordings");   // keep test runs out of the Music folder

    return File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Live Room");
}

double Engine::recordingSeconds() const
{
    return recording ? (Time::getMillisecondCounterHiRes() - recordingStarted) * 0.001 : 0.0;
}

void Engine::startRecording()
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (recording || device == nullptr)
        return;

    // One folder per take, named by date and time (and by the scene, if one is selected).
    auto name = Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S");

    if (auto* scene = scenes[currentScene])
        name << " - " << File::createLegalFileName (scene->name);

    currentRecording = recordingsFolder().getChildFile (name);

    if (! currentRecording.createDirectory())
    {
        notice = "Couldn't create " + currentRecording.getFullPathName();
        noticeUntil = Time::getMillisecondCounterHiRes() + 8000.0;
        sendChangeMessage();
        return;
    }

    const auto sampleRate = device->getCurrentSampleRate();
    recordThread.startThread();
    static_cast<MasterProcessor*> (master->getProcessor())->tap.start (currentRecording.getChildFile ("Mix.wav"), sampleRate, recordThread);

    if (recordStems)
    {
        for (auto* m : members)
        {
            if (m->processor() == nullptr)
                continue;

            auto* stage = static_cast<GainProcessor*> (m->gainNode->getProcessor());
            const auto file = currentRecording.getChildFile (File::createLegalFileName (m->name) + ".wav").getNonexistentSibling();

            if (stage->tap.start (file, sampleRate, recordThread))
                recordingTaps.add (stage);
        }
    }

    recording = true;
    recordingStarted = Time::getMillisecondCounterHiRes();
    sendChangeMessage();
}

void Engine::stopRecording()
{
    if (! recording)
        return;

    static_cast<MasterProcessor*> (master->getProcessor())->tap.stop();

    for (auto* stage : recordingTaps)
        stage->tap.stop();

    recordingTaps.clear();
    recording = false;
    notice = "Recording saved in " + currentRecording.getParentDirectory().getFileName() + " / " + currentRecording.getFileName();
    noticeUntil = Time::getMillisecondCounterHiRes() + 8000.0;
    sendChangeMessage();
}

void Engine::setPlaying (bool shouldPlay)
{
    // The band's play button is the Studio's timeline. As it always has, it starts from the top of a bar
    // (the one the playhead is in: the very first, unless the Studio has moved it), and stopping goes back there.
    if (studioPtr != nullptr)
    {
        if (shouldPlay)
        {
            const auto perBar = transport.sampleRate.load() * 60.0 / (double) transport.bpm.load() * (double) transport.beatsPerBar.load();
            const auto bar = std::floor (((double) studioPtr->position() + 1.0) / perBar);
            studioPtr->locate ((int64) std::llround (bar * perBar));
            studioPtr->play();
        }
        else
        {
            studioPtr->stop();
            studioPtr->stop();   // the second returns to where play began
        }
    }

    transport.playing.store (shouldPlay);
    sendChangeMessage();
}

void Engine::setBpm (float bpm)
{
    transport.bpm.store (jlimit (30.0f, 300.0f, bpm));
    touch();
}

void Engine::setBeatsPerBar (int beats)
{
    transport.beatsPerBar.store (jlimit (1, 12, beats));
    touch();
}

void Engine::setClick (bool on)
{
    transport.clickOn.store (on);
    touch();
}

void Engine::tapTempo()
{
    const auto now = Time::getMillisecondCounterHiRes() * 0.001;

    if (! tapTimes.isEmpty() && now - tapTimes.getLast() > 2.0)   // a long pause starts a fresh count
        tapTimes.clear();

    tapTimes.add (now);

    while (tapTimes.size() > 5)
        tapTimes.remove (0);

    if (tapTimes.size() >= 2)
        setBpm ((float) roundToInt (60.0 * (tapTimes.size() - 1) / (tapTimes.getLast() - tapTimes.getFirst())));
}

void Engine::touch()
{
    updateMixer();
    dirty = true;
    sendChangeMessage();
}

int Engine::freeSlot() const
{
    for (int slot = 0; slot < studioSlot; ++slot)   // (the last slot is the Studio's)
    {
        auto taken = false;

        for (auto* m : members)
            taken = taken || m->slot == slot;

        if (! taken)
            return slot;
    }

    return -1;   // the mixer is full: this one still plays in the main mix, but not in the monitor mixes
}

Member::Send Engine::sendOf (const Member& owner, int channelId) const
{
    const auto found = owner.sends.find (channelId);
    return found != owner.sends.end() ? found->second : Member::Send();
}

float Engine::sendDb (const Member& owner, int channelId) const      { return sendOf (owner, channelId).db; }
float Engine::sendPan (const Member& owner, int channelId) const     { return sendOf (owner, channelId).pan; }
bool Engine::sendMuted (const Member& owner, int channelId) const    { return sendOf (owner, channelId).muted; }

void Engine::rememberSend (const Member& owner, int channelId)
{
    if (auto* source = find (channelId))   // remembered by who they are, for when they next share a room
    {
        const auto send = sendOf (owner, channelId);
        metLevels[metKey (owner, *source)] = { send.db, send.pan };
        metLevelsChanged = true;
    }
}

void Engine::setSendDb (Member& owner, int channelId, float db)
{
    owner.sends[channelId].db = db;
    rememberSend (owner, channelId);
    updateMixer();
    dirty = true;
}

void Engine::setSendPan (Member& owner, int channelId, float pan)
{
    if (channelId == studioChannelId)   // the song's playback is a finished stereo mix: it is not placed
        return;

    owner.sends[channelId].pan = clampedPan (pan);
    rememberSend (owner, channelId);
    updateMixer();
    dirty = true;
}

void Engine::setSendMuted (Member& owner, int channelId, bool muted)
{
    owner.sends[channelId].muted = muted;   // (not remembered between people: see rememberLevels)
    updateMixer();
    dirty = true;
}

void Engine::setSend (Member& owner, int channelId, Member::Send send)
{
    send.pan = channelId == studioChannelId ? 0.0f : clampedPan (send.pan);
    owner.sends[channelId] = send;
    rememberSend (owner, channelId);
    updateMixer();
    dirty = true;
}

void Engine::sendSides (const Member::Send& send, bool monoOutput, float& left, float& right, bool doubled) noexcept
{
    if (send.muted)   // silent in this mix alone
    {
        left = right = 0.0f;
        return;
    }

    // (a mix on a single output has both sides added together: its pans are kept but the centre is used)
    const auto level = Decibels::decibelsToGain (send.db, -60.0f);

    if (doubled && monoOutput)
    {
        // A doubled channel's two sides are two takes, and added together they sound hollow. A mix on a single
        // output adds its two sides and halves the sum (MasterProcessor, before that mix's limiter): given the left
        // twice and the right not at all, the half of the sum is the played take at the level, as with the Doubler off.
        left = 2.0f * level;
        right = 0.0f;
        return;
    }

    panSides (monoOutput || doubled ? 0.0f : send.pan, left, right);   // (doubled: the centre, as in mainSides)
    left *= level;    // (at the centre: level times exactly 1, which is the level itself)
    right *= level;
}

void Engine::sendGains (const Member& owner, int channelId, float& left, float& right) const
{
    const auto* channel = channelId == studioChannelId ? nullptr : find (channelId);
    sendSides (sendOf (owner, channelId), mixIsMono (owner), left, right, channel != nullptr && isDoubled (*channel));
}

void Engine::setMixLevelDb (Member& owner, float db)
{
    owner.mixLevelDb = db;
    updateMixer();
    dirty = true;
}

void Engine::setMainOutput (int outputCode)
{
    mainOutput = outputCode;
    touch();
}

void Engine::setMixOutput (Member& owner, int outputCode)
{
    owner.mixOutput = outputCode;
    touch();
}

void Engine::setMixClick (Member& owner, bool on)
{
    owner.mixClick = on;
    touch();
}

String Engine::outputName (int code)
{
    if (code < 0)
        return "Off";

    const auto first = firstChannelOf (code) + 1;
    return isStereoOutput (code) ? "Outputs " + String (first) + "-" + String (first + 1) + " (stereo)" : "Output " + String (first);
}

Array<int> Engine::outputChoices() const
{
    Array<int> codes;

    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        const auto channels = device->getActiveOutputChannels().countNumberOfSetBits();

        for (int ch = 0; ch < channels; ++ch)
            codes.add (ch);

        for (int pair = 0; pair * 2 + 1 < channels; ++pair)
            codes.add (stereoOutput + pair);
    }

    return codes;
}

StringArray Engine::sharersOf (int mixOwnerId) const
{
    // Two mixes sent to the same output are simply added together there, which is rarely what anyone wants.
    auto channelsOf = [] (int code)
    {
        Array<int> channels;

        if (code >= 0)
        {
            channels.add (firstChannelOf (code));

            if (isStereoOutput (code))
                channels.add (firstChannelOf (code) + 1);
        }

        return channels;
    };

    auto* self = find (mixOwnerId);
    const auto mine = channelsOf (mixOwnerId == 0 ? mainOutput : self != nullptr ? self->mixOutput : -1);
    StringArray names;

    auto overlaps = [&mine, &channelsOf] (int code)
    {
        for (auto ch : channelsOf (code))
            if (mine.contains (ch))
                return true;

        return false;
    };

    if (mixOwnerId != 0 && overlaps (mainOutput))
        names.add ("the main mix");

    for (auto* m : members)
        if (m->ownerId == 0 && m->id != mixOwnerId && m->mixIndex >= 0 && overlaps (m->mixOutput))
            names.add (m->name);

    return names;
}

void Engine::updateMixer()
{
    if (master == nullptr)
        return;

    auto* stage = static_cast<MasterProcessor*> (master->getProcessor());

    // Personal mixes belong to band members, not to the extra things they carry.
    auto next = 0;

    for (auto* m : members)
        m->mixIndex = (m->ownerId == 0 && next < maxMixes) ? next++ : -1;

    for (auto* m : members)   // (asked once for all the gains below; updateMeters looks for a switch thrown since)
        m->doubled = isDoubled (*m);

    stage->setMainMono (mainIsMono());

    for (auto* m : members)   // (the Main mix may have moved between a single output and a pair: a pan counts only on a pair)
        pushMainGain (*m);

    String routing;
    routing << "main>" << mainOutput << ";";

    for (int mix = 0; mix < maxMixes; ++mix)
    {
        Member* owner = nullptr;

        for (auto* m : members)
            if (m->mixIndex == mix)
                owner = m;

        const auto active = owner != nullptr && owner->mixOutput >= 0;
        const auto mono = active && mixIsMono (*owner);
        stage->setMix (mix, active, active ? Decibels::decibelsToGain (owner->mixLevelDb, -60.0f) : 0.0f, active && owner->mixClick, mono);

        for (int slot = 0; slot < maxSlots; ++slot)
        {
            // This mix's level and pan for the slot, as a gain for each side; nothing when it is muted in this mix.
            auto left = 0.0f, right = 0.0f;

            if (active)
                for (auto* m : members)
                    if (m->slot == slot)
                        sendSides (sendOf (*owner, m->id), mono, left, right, m->doubled);

            if (active && slot == studioSlot)   // the Studio's recorded tracks, heard like one more instrument
                sendSides (sendOf (*owner, studioChannelId), mono, left, right);

            stage->setSend (mix, slot, left, right);
        }

        if (active)
            routing << mix << ">" << owner->mixOutput << ";";
    }

    if (routing != mixRouting)   // only touch the wiring when a mix moved to different outputs
    {
        mixRouting = routing;

        for (auto& c : graph.getConnections())
            if (c.source.nodeID == master->nodeID)
                graph.removeConnection (c);

        // A mix on a stereo pair sends its left and right there; on a single output it has already been
        // folded to mono, so its left channel alone carries everything.
        auto connect = [this] (int firstSourceChannel, int code)
        {
            if (code < 0)
                return;

            for (int ch = 0; ch < (isStereoOutput (code) ? 2 : 1); ++ch)
                graph.addConnection ({ { master->nodeID, firstSourceChannel + ch }, { audioOut->nodeID, firstChannelOf (code) + ch } });
        };

        connect (0, mainOutput);

        for (auto* m : members)
            if (m->mixIndex >= 0)
                connect (MasterProcessor::firstMixChannel + m->mixIndex * 2, m->mixOutput);
    }
}

studio::StudioMix& Engine::studioMixer()   { return *static_cast<studio::StudioMix*> (studioMix->getProcessor()); }

/*  The interface's inputs into the node that plays the Studio's tracks, so that a track of no one can record and hear
    an input of its own (docs/track-inputs-plan.md 2.1). Done once for a device, never when a track's input is chosen:
    that changes only the Studio's snapshot. Each wire is one source into one input, which the graph gives the node
    as the source's own buffer: nothing is mixed, copied or delayed for it, and the graph's latency is what it was.
    The inputs come in after the node's two outputs (StudioMix::firstInputChannel): the channels below are wired
    from nothing, which is why the graph gives the node buffers of its own there and clears them before every block.
    The node relies on that and clears nothing itself (Timeline.h, THE NODE'S CHANNELS): the two asserts below hold it.
*/
void Engine::wireStudioInputs()
{
    if (studioMix == nullptr)
        return;

    using Update = AudioProcessorGraph::UpdateKind;   // (one rebuild of the graph's sequence for all of them, at the end)

    for (auto& c : graph.getConnections())
        if (c.destination.nodeID == studioMix->nodeID)
            graph.removeConnection (c, Update::none);

    const auto fromDevice = jmin ((int) studio::StudioMix::mostDeviceInputs, audioIn->getProcessor()->getTotalNumOutputChannels());

    // (the node's inputs come in after its outputs: input n on its channel firstInputChannel + n, so that no input
    //  shares a channel with an output and none is ever copied for the node. Nothing is ever wired below that.)
    const auto first = (int) studio::StudioMix::firstInputChannel;

    for (int ch = 0; ch < fromDevice; ++ch)
        graph.addConnection ({ { audioIn->nodeID, ch }, { studioMix->nodeID, first + ch } }, Update::none);

    for (int ch = 0; ch < jmin ((int) studio::StudioMix::mostSecondInputs, (int) SecondInput::maxChannels); ++ch)
        graph.addConnection ({ { secondIn->nodeID, ch }, { studioMix->nodeID, first + studio::StudioMix::mostDeviceInputs + ch } }, Update::none);

    // What the graph's clearing of the node's outputs rests on (the comment above): nothing ends at the node below its
    // first input, and it has at least as many inputs as outputs (a node's outputs beyond its inputs are not cleared).
    jassert (std::none_of (graph.getConnections().begin(), graph.getConnections().end(), [this, first] (const AudioProcessorGraph::Connection& c)
                           { return c.destination.nodeID == studioMix->nodeID && c.destination.channelIndex < first; }));
    jassert (studioMix->getProcessor()->getTotalNumInputChannels() >= studioMix->getProcessor()->getTotalNumOutputChannels());

    graph.rebuild();
}

int Engine::studioChannelOf (int input) const
{
    if (input < 0 || studioMix == nullptr)
        return -1;

    if (input >= secondInputBase)
    {
        const auto index = input - secondInputBase;
        return secondInput.isOpen() && index < jmin (secondInput.channels(), (int) studio::StudioMix::mostSecondInputs)
                 ? studio::StudioMix::mostDeviceInputs + index : -1;
    }

    return input < studio::StudioMix::mostDeviceInputs
             && graph.isConnected ({ { audioIn->nodeID, input }, { studioMix->nodeID, studio::StudioMix::firstInputChannel + input } }) ? input : -1;
}

bool Engine::mainMixIsWired() const
{
    return master != nullptr && mainOutput >= 0
        && graph.isConnected ({ { master->nodeID, 0 }, { audioOut->nodeID, firstChannelOf (mainOutput) } });
}

void Engine::rewireAll()
{
    mixRouting = "?";   // the outputs may have changed, so wire the monitor mixes up afresh
    updateMixer();
    wireStudioInputs();

    for (auto* m : members)
        rewire (*m);
}

void Engine::changeListenerCallback (ChangeBroadcaster*)
{
    refuseStandIn();   // (when its device goes, the device manager opens the computer's own in its place)

    // The device manager says something changed. It also says so when nothing of ours did (a device plugged in
    // or unplugged somewhere else, the list of devices re-read): only a different device, sample rate, buffer
    // size or set of channels is a change of device.
    String now ("none");

    if (auto* device = deviceManager.getCurrentAudioDevice())
        now = device->getTypeName() + "|" + device->getName() + "|" + String (device->getCurrentSampleRate()) + "|"
            + String (device->getCurrentBufferSizeSamples()) + "|" + device->getActiveInputChannels().toString (2) + "|"
            + device->getActiveOutputChannels().toString (2) + "|" + String ((int) device->isOpen());

    if (std::exchange (deviceInUse, now) == now)
    {
        sendChangeMessage();   // (the screens may still want to show a new list of devices)
        return;
    }

    // The audio device changed: channel counts may differ, so rebuild the routing.
    if (onBandChanging != nullptr)
        onBandChanging (0);   // the Studio finishes any recording, and stops

    stopRecording();   // the sample rate may have changed too, so finish the take cleanly
    rewireAll();
    dirty = true;
    sendChangeMessage();
}

struct Engine::DeviceWatch final : private Timer
{
    explicit DeviceWatch (Engine& e) : engine (e)   { startTimer (2000); }
    void timerCallback() override                   { engine.watchDevice(); }
    Engine& engine;
};

bool Engine::deviceRunning() const
{
    auto* device = deviceManager.getCurrentAudioDevice();
    return device != nullptr && device->isOpen() && device->isPlaying();
}

/*  Closes a device that was opened in place of the band's own: the device manager falls back to the computer's
    microphone and speakers when the interface is unplugged, which feeds back. Silence until the interface is
    back, or until another is picked in Audio Settings.
*/
void Engine::refuseStandIn()
{
    if (standInAllowed || choosingDevice || wantedDevice == nullptr || deviceManager.getCurrentAudioDevice() == nullptr)
        return;

    const auto now = deviceManager.getAudioDeviceSetup();

    if (now.outputDeviceName == wantedDevice->getStringAttribute ("audioOutputDeviceName")
         && now.inputDeviceName == wantedDevice->getStringAttribute ("audioInputDeviceName"))
        return;

    deviceManager.closeAudioDevice();
    lookingForDevice = true;

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        std::cerr << "TEST stand-in device " << now.outputDeviceName << " closed" << std::endl;
}

/*  Every two seconds: is the band's audio interface running? If it has gone (a USB interface unplugged or
    re-connected stops for good as far as the device manager is concerned), wait for it to be listed again and
    open it with the settings it had. A device the user picks by hand meanwhile becomes the chosen one.
*/
void Engine::watchDevice()
{
    noteListedDevices();
    watchSecondInput();
    refuseStandIn();

    const auto now = deviceManager.getAudioDeviceSetup();
    const auto running = deviceRunning();

    // A device that says it is running and has made no sound for three checks in a row is stuck: it is closed,
    // and opened again like one that was unplugged.
    const auto blocks = timeline.blocksMade.load();
    const auto exporting = studioPtr != nullptr && studioPtr->isExporting();   // (an export takes the device's work away while it runs)
    stalledChecks = running && ! choosingDevice && ! exporting && blocks == std::exchange (blocksAtLastWatch, blocks) ? stalledChecks + 1 : 0;

    if (stalledChecks >= 3 && wantedDevice != nullptr)
    {
        stalledChecks = 0;
        deviceListedFor = 0;
        deviceManager.closeAudioDevice();
        lookingForDevice = true;
        sendChangeMessage();
        return;
    }

    if (choosingDevice || ! lookingForDevice)
    {
        if (running)
        {
            // whatever is in use is what the band chose (while the Audio Settings window is open, even more so)
            if (auto state = deviceManager.createStateXml())
                wantedDevice = std::move (state);

            lookingForDevice = false;
            return;
        }

        if (choosingDevice || wantedDevice == nullptr)
            return;

        lookingForDevice = true;
        sendChangeMessage();   // (the screens show that there is no audio device)
    }

    const auto wantedOut = wantedDevice->getStringAttribute ("audioOutputDeviceName");
    const auto wantedIn = wantedDevice->getStringAttribute ("audioInputDeviceName");

    if (running && now.outputDeviceName == wantedOut && now.inputDeviceName == wantedIn)
    {
        lookingForDevice = false;
        deviceListedFor = 0;
        return;
    }

    if (running && studioPtr != nullptr && (studioPtr->isRecording() || studioPtr->isExporting()))
        return;   // not in the middle of a take or an export on the stand-in

    if (auto* type = deviceManager.getCurrentDeviceTypeObject())
    {
        type->scanForDevices();

        const auto listed = (wantedOut.isEmpty() || type->getDeviceNames (false).contains (wantedOut))
                         && (wantedIn.isEmpty() || type->getDeviceNames (true).contains (wantedIn));

        // An interface that has only just been plugged in is left alone until it has been listed for three
        // checks in a row (about six seconds). Opened within a second of appearing, a UMC1820 that came up at
        // 44.1 kHz sent the device layer round and round re-configuring it, and the app stood still for a minute.
        deviceListedFor = listed ? deviceListedFor + 1 : 0;

        if (listed && deviceListedFor >= 3)
        {
            deviceListedFor = 0;
            deviceManager.closeAudioDevice();
            deviceManager.initialise (256, 256, wantedDevice.get(), standInAllowed);
            refuseStandIn();
            lookingForDevice = ! deviceRunning();

            if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
                std::cerr << "TEST device looked for and opened again, running=" << (int) deviceRunning() << " as " << deviceSummary() << std::endl;
        }
    }
}

StringArray Engine::inputChannelNames() const
{
    StringArray names;

    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        const auto all = device->getInputChannelNames();
        const auto active = device->getActiveInputChannels();

        for (int i = 0; i < all.size(); ++i)
            if (active[i])
                names.add (all[i].containsOnly ("0123456789") ? "Input " + all[i] : all[i]);
    }

    return names;
}

String Engine::deviceSummary() const
{
    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        const auto sr = device->getCurrentSampleRate();
        const auto latencyMs = sr > 0 ? 1000.0 * (device->getCurrentBufferSizeSamples() + device->getInputLatencyInSamples()
                                                  + device->getOutputLatencyInSamples()) / sr
                                      : 0.0;

        return device->getName() + "  |  " + String (sr / 1000.0, 1) + " kHz  |  "
             + String (device->getCurrentBufferSizeSamples()) + " samples  |  ~" + String (latencyMs, 1) + " ms";
    }

    if (lookingForDevice && wantedDevice != nullptr)
    {
        const auto out = wantedDevice->getStringAttribute ("audioOutputDeviceName");
        const auto name = out.isNotEmpty() ? out : wantedDevice->getStringAttribute ("audioInputDeviceName");

        if (name.isNotEmpty())
            return name + " is not connected - no sound until it is back (or pick another in Audio Settings)";
    }

    return "No audio device - open Audio Settings";
}

//==============================================================================
// The plain list of audio devices (docs/first-run-plan.md 2.2: E1 and E2). Message thread.

namespace
{
/** What a device manager lists, as it has it (JUCE keeps the list current by itself when a device comes or goes).
    The first asking makes the manager's device types and reads their lists; no device is opened. */
Array<Engine::SeenDevice> devicesSeenBy (AudioDeviceManager& manager)
{
    Array<Engine::SeenDevice> seen;
    manager.getAvailableDeviceTypes();

    if (auto* type = manager.getCurrentDeviceTypeObject())
    {
        const auto inputs = type->getDeviceNames (true), outputs = type->getDeviceNames (false);

        for (auto& name : outputs)
            seen.add ({ name, inputs.contains (name), true, 0 });

        for (auto& name : inputs)
            if (! outputs.contains (name))
                seen.add ({ name, true, false, 0 });
    }

    return seen;
}

/** Every name a device manager lists, for input or output; nothing if it has not made its device types yet. */
StringArray namesListedBy (AudioDeviceManager& manager)
{
    StringArray names;

    if (auto* type = manager.getCurrentDeviceTypeObject())
    {
        names = type->getDeviceNames (false);
        names.addArray (type->getDeviceNames (true));
        names.removeDuplicates (false);
    }

    return names;
}
}

void Engine::DeviceAges::note (const StringArray& listedNow, double nowMs)
{
    for (auto it = firstListed.begin(); it != firstListed.end();)
        it = listedNow.contains (it->first) ? std::next (it) : firstListed.erase (it);

    for (auto& name : listedNow)
        firstListed.emplace (name, noted ? nowMs : nowMs - settleMs);   // (emplace: a name already there keeps its time)

    noted = true;
}

bool Engine::DeviceAges::settled (const String& name, double nowMs) const
{
    if (! noted)
        return true;

    const auto it = firstListed.find (name);
    return it != firstListed.end() && nowMs - it->second >= settleMs;
}

void Engine::noteListedDevices()
{
    deviceAges.note (namesListedBy (deviceManager), Time::getMillisecondCounterHiRes());
}

Array<Engine::ListedDevice> Engine::listDevices (const Array<SeenDevice>& seen, const String& inputInUse, const String& outputInUse)
{
    using Kind = platform::AudioDeviceKind;
    Array<ListedDevice> interfaces, others;
    const SeenDevice* ownOut = nullptr;
    const SeenDevice* ownIn = nullptr;

    for (auto& d : seen)
    {
        const auto kind = (Kind) d.kind;

        if (kind == Kind::builtIn && ! (d.input && d.output))
        {
            // (the computer's own sound, which the system lists as two devices: one row, below)
            if (d.output && ownOut == nullptr)   ownOut = &d;
            if (d.input && ownIn == nullptr)     ownIn = &d;
            continue;
        }

        if (! (d.input && d.output))
            continue;

        ListedDevice row;
        row.name = row.inputName = row.outputName = d.name;
        row.ownSound = kind == Kind::builtIn;
        // An interface: its name does not say otherwise, and the system calls it a box on a cable, or does not say.
        // (By name alone a meeting or streaming program's device, "NoMachine Audio Adapter", would pass.)
        row.isInterface = needs::isInterface (d.name) && (kind == Kind::wired || kind == Kind::unknown);
        row.inUse = outputInUse == d.name && inputInUse == d.name;

        // (a program's device, wireless headphones, a screen with a microphone: not in the plain list. The full panel,
        //  under More, still chooses them.)
        if (row.isInterface || row.ownSound)
            (row.isInterface ? interfaces : others).add (row);
    }

    if (ownOut != nullptr)
    {
        ListedDevice row;
        row.name = row.outputName = ownOut->name;
        row.inputName = ownIn != nullptr ? ownIn->name : String();
        row.ownSound = true;
        row.inUse = outputInUse == row.outputName && inputInUse == row.inputName;
        others.add (row);
    }

    interfaces.addArray (others);
    return interfaces;
}

String Engine::firstRunDevice (const Array<ListedDevice>& listed)
{
    String only;

    for (auto& d : listed)
        if (d.isInterface)
        {
            if (only.isNotEmpty())
                return {};   // (two interfaces: which is the band's is not for a guess)

            only = d.name;
        }

    return only;
}

Array<Engine::SeenDevice> Engine::seenDevices()
{
    auto seen = devicesSeenBy (deviceManager);

    // What each is joined by is asked of the system once for a list of names, not at every reading (Audio settings
    // reads once a second, the first-run guide four times): a device's kind does not change while it is listed.
    StringArray names;

    for (auto& d : seen)
        names.add (d.name);

    if (names != kindsReadFor)
    {
        kindsRead.clearQuick();

        for (auto& name : names)
            kindsRead.add ((int) platform::audioDeviceKind (name));

        kindsReadFor = names;
    }

    for (int i = 0; i < seen.size(); ++i)
        seen.getReference (i).kind = kindsRead[i];

    return seen;
}

Array<Engine::ListedDevice> Engine::listedDevices()
{
    const auto open = deviceManager.getCurrentAudioDevice() != nullptr;
    const auto now = deviceManager.getAudioDeviceSetup();
    auto listed = listDevices (seenDevices(), open ? now.inputDeviceName : String(), open ? now.outputDeviceName : String());
    const auto nowMs = Time::getMillisecondCounterHiRes();

    for (auto& d : listed)
        d.ready = deviceAges.settled (d.outputName, nowMs) && (d.inputName.isEmpty() || deviceAges.settled (d.inputName, nowMs));

    return listed;
}

bool Engine::currentDeviceIsInterface()
{
    if (! deviceRunning())
        return false;

    for (auto& d : listedDevices())
        if (d.inUse)
            return d.isInterface;

    return false;
}

String Engine::useDevice (const String& name)
{
    ListedDevice row;

    for (auto& d : listedDevices())
        if (d.name == name)
            row = d;

    if (row.name.isEmpty())
        return name + " is not connected.";

    if (row.inUse && deviceRunning())
        return {};

    if (studioPtr != nullptr && studioPtr->isExporting())   return "Not while a song is being exported.";
    if (studioPtr != nullptr && studioPtr->isRecording())   return "Not while recording: press Stop first.";

    // Never one that has only just appeared (DeviceAges; docs/realtime-rules.md 3.16): it is asked for 48 kHz below.
    if (! row.ready)
        return name + " has only just been connected. Try again in a few seconds.";

    const auto wasRunning = deviceRunning();
    std::unique_ptr<XmlElement> before (wantedDevice != nullptr ? new XmlElement (*wantedDevice) : nullptr);   // (the band's device as the engine remembers it)

    // As a choice in the full panel is: while it is made, the engine neither looks for the old device nor closes the
    // new one as a stand-in, and what then runs is the band's own (watchDevice). The device manager tells the engine
    // of the change as it does for the full panel (changeListenerCallback: the routing is built again).
    const ScopedValueSetter<bool> choosing (choosingDevice, true);

    AudioDeviceManager::AudioDeviceSetup setup;
    setup.inputDeviceName = row.inputName;
    setup.outputDeviceName = row.outputName;
    setup.sampleRate = 48000.0;   // (the device manager takes the nearest rate the device offers)
    setup.bufferSize = 128;       // (and the nearest size: small, so playing through an amp feels immediate)
    // every channel, asked for by number: "the default channels" would be as few as were last ticked in the full panel
    setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
    setup.inputChannels.setRange (0, 256, true);
    setup.outputChannels.setRange (0, 256, true);

    const auto error = deviceManager.setAudioDeviceSetup (setup, true);

    if (error.isNotEmpty() || ! deviceRunning())
    {
        // The device that played before is closed by now: it is put back at once, as the engine remembers it
        // (wantedDevice: what ran a moment ago), and not left for watchDevice to find six seconds later. Where that
        // does not bring it back, watchDevice still looks for it as it did (outside Audio settings; inside, once the
        // window is closed).
        auto back = false;

        if (wasRunning && before != nullptr)
        {
            deviceManager.closeAudioDevice();
            deviceManager.initialise (256, 256, before.get(), standInAllowed);
            const auto now = deviceManager.getAudioDeviceSetup();
            back = deviceRunning() && now.outputDeviceName == before->getStringAttribute ("audioOutputDeviceName")
                                   && now.inputDeviceName == before->getStringAttribute ("audioInputDeviceName");
        }

        return name + " could not be opened." + (back ? " Sound goes through " + deviceManager.getAudioDeviceSetup().outputDeviceName + " as before." : String())
                    + (error.isNotEmpty() ? " (" + error.upToFirstOccurrenceOf ("\n", false, false).trim() + ")" : String());
    }

    watchDevice();   // (takes what runs now as the band's device)
    dirty = true;    // (and the next save writes it to audio.xml)
    return {};
}

String Engine::runDeviceListTest (const File& cases, const File& report)
{
    const auto asked = JSON::parse (cases);

    if (! asked.isObject())
        return "the cases could not be read";

    auto rowsOf = [] (const Array<ListedDevice>& listed)
    {
        Array<var> rows;

        for (auto& d : listed)
        {
            auto* row = new DynamicObject();
            row->setProperty ("name", d.name);
            row->setProperty ("inputName", d.inputName);
            row->setProperty ("outputName", d.outputName);
            row->setProperty ("isInterface", d.isInterface);
            row->setProperty ("ownSound", d.ownSound);
            row->setProperty ("inUse", d.inUse);
            rows.add (var (row));
        }

        return var (rows);
    };

    auto* root = new DynamicObject();
    const var keep (root);
    Array<var> answers;

    if (auto* list = asked["cases"].getArray())
        for (auto& c : *list)
        {
            Array<SeenDevice> seen;

            if (auto* devices = c["devices"].getArray())
                for (auto& d : *devices)
                    seen.add ({ d["name"].toString(), (bool) d["input"], (bool) d["output"], (int) platform::audioDeviceKindFromWord (d["kind"].toString()) });

            const auto listed = listDevices (seen, c["inputInUse"].toString(), c["outputInUse"].toString());
            auto* answer = new DynamicObject();
            answer->setProperty ("name", c["name"]);
            answer->setProperty ("rows", rowsOf (listed));
            answer->setProperty ("first", firstRunDevice (listed));
            answers.add (var (answer));
        }

    root->setProperty ("cases", var (answers));

    // When a device may be opened (DeviceAges), on a made-up run of lists: "told" the list at those times, then asked.
    {
        Array<var> said;

        if (auto* runs = asked["ages"].getArray())
            for (auto& run : *runs)
            {
                DeviceAges ages;
                Array<var> line;

                if (auto* steps = run.getArray())
                    for (auto& step : *steps)
                    {
                        if (step.hasProperty ("listed"))
                        {
                            StringArray names;

                            if (auto* listedNow = step["listed"].getArray())
                                for (auto& n : *listedNow)
                                    names.add (n.toString());

                            ages.note (names, (double) step["at"]);
                        }
                        else
                        {
                            line.add (ages.settled (step["ask"].toString(), (double) step["at"]));
                        }
                    }

                said.add (var (line));
            }

        root->setProperty ("ages", var (said));
    }

    // What this computer lists now: read from a device manager of its own that is never started, so nothing is opened.
    {
        AudioDeviceManager manager;
        auto seen = devicesSeenBy (manager);
        Array<var> real;

        for (auto& d : seen)
            d.kind = (int) platform::audioDeviceKind (d.name);

        for (auto& d : seen)
        {
            auto* device = new DynamicObject();
            device->setProperty ("name", d.name);
            device->setProperty ("input", d.input);
            device->setProperty ("output", d.output);
            device->setProperty ("kind", platform::word ((platform::AudioDeviceKind) d.kind));
            real.add (var (device));
        }

        const auto listed = listDevices (seen, {}, {});
        root->setProperty ("seen", var (real));
        root->setProperty ("rows", rowsOf (listed));
        root->setProperty ("first", firstRunDevice (listed));
        root->setProperty ("opened", manager.getCurrentAudioDevice() != nullptr);
    }

    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}

void Engine::playTestNote (int midiNote)
{
    auto& collector = player.getMidiMessageCollector();
    const auto now = Time::getMillisecondCounterHiRes() * 0.001;
    for (const auto& message : { MidiMessage::noteOn (1, midiNote, (uint8) 110).withTimeStamp (now), MidiMessage::noteOff (1, midiNote).withTimeStamp (now + 0.2) })
    {
        collector.addMessageToQueue (message);
        midiRouter.toEveryone (message);   // (those who listen to one device don't hear the rest: they get it here)
    }
}

String Engine::describeLevels() const
{
    String text;

    for (auto* m : members)
        text << m->name << (m->processor() != nullptr ? "" : " (no plugin)") << ": "
             << String (Decibels::gainToDecibels (m->level, -100.0f), 1) << " dB,  ";

    for (auto* m : members)
        if (m->mixIndex >= 0 && m->mixOutput >= 0)
            text << m->name << "'s mix: " << String (Decibels::gainToDecibels (m->mixMeter, -100.0f), 1) << " dB,  ";

    return text << "master: " << String (Decibels::gainToDecibels (masterLevel, -100.0f), 1) << " dB,  limiter: "
                << String (limiterDb, 1) << " dB,  connections: " << (int) graph.getConnections().size();
}

void Engine::updateMeters()
{
    wireArrivedEffects();   // (an effect that finished loading during a take goes into the sound once the take is over)

    auto* out = static_cast<MasterProcessor*> (master->getProcessor());
    masterLevel = jmax (out->readPeak(), masterLevel * 0.85f);

    for (auto* m : members)
    {
        if (m->mixIndex >= 0)
        {
            m->mixMeter = jmax (out->readMixPeak (m->mixIndex), m->mixMeter * 0.85f);
            m->mixLimiterDb = jmax (-Decibels::gainToDecibels (out->readMixReduction (m->mixIndex), -60.0f), m->mixLimiterDb * 0.8f);   // (as the Main mix's, below)

            if (m->mixLimiterDb < 0.05f)
                m->mixLimiterDb = 0.0f;

            const auto now = Time::getMillisecondCounter();

            if (m->mixLimiterDb >= Member::tooLoudDb)
                m->mixTooLoudUntil = now + Member::tooLoudHoldMs;

            m->mixTooLoud = m->mixTooLoudUntil != 0 && (int32) (m->mixTooLoudUntil - now) > 0;
        }
        else
        {
            m->mixLimiterDb = 0.0f;
            m->mixTooLoud = false;
            m->mixTooLoudUntil = 0;
        }
    }

    limiterDb = jmax (-Decibels::gainToDecibels (out->readReduction(), -60.0f), limiterDb * 0.8f);

    if (masterLevel < 0.0005f)   masterLevel = 0.0f;
    if (limiterDb < 0.05f)       limiterDb = 0.0f;

    for (auto* m : members)
    {
        auto* stage = static_cast<GainProcessor*> (m->gainNode->getProcessor());
        const auto finite = [] (float peak) { return std::isfinite (peak) ? peak : 0.0f; };   // (a non-finite peak would hold the meter at full for good)
        const auto pk = finite (stage->readPeak());
        m->level = jmax (pk, m->level * 0.85f);

        if (m->level < 0.0005f)
            m->level = 0.0f;

        m->sendLevel = jmax (finite (stage->readSendPeak()), m->sendLevel * 0.85f);   // before the Main mix volume: what the players' mixes are given

        if (m->sendLevel < 0.0005f)
            m->sendLevel = 0.0f;

        // What comes in, before the plugin: the feed's meter, or the volume stage's for an input pair that goes past
        // the feed (only one of the two is ever given anything; both are taken so that neither keeps an old peak).
        // The clip light is set from the same reading: a block's peak can only go unread behind a larger one that
        // was read (realtime-rules 3.1), so a sample at full scale is never missed.
        const auto fromFeed = finite (static_cast<studio::MemberFeed*> (m->feedNode->getProcessor())->readInputPeak());
        const auto fromStage = finite (stage->readInputPeak());
        const auto in = jmax (fromFeed, fromStage);
        m->inputLevel = jmax (in, m->inputLevel * 0.85f);

        if (m->inputLevel < 0.0005f)
            m->inputLevel = 0.0f;

        if (in >= Member::inputClipAt && ! m->standby)   // (on standby nothing of it is heard or recorded, and its page shows no level)
            m->inputClipped = true;
    }

    // A Doubler switched since the gains were last pushed (docs/nam-plan.md 5e, section 5): whoever sets the switch
    // calls touch() and the gains follow in that turn; this is for anything that did not, a tick later at most.
    auto switched = false;

    for (auto* m : members)
        switched = switched || isDoubled (*m) != m->doubled;

    if (switched)
    {
        updateMixer();
        sendChangeMessage();
    }
}

//==============================================================================
void Engine::startScan()
{
    if (scanner != nullptr)
        return;

    scanner = std::make_unique<PluginDirectoryScanner> (knownPlugins, *vst3, vst3->getDefaultLocationsToSearch(),
                                                        true, dataDir.getChildFile ("crashed-plugins.txt"), false);
    scanStatus = "Scanning plugins...";
    queueAudioUnits();
    startTimer (30);
    sendChangeMessage();
}

void Engine::queueAudioUnits()
{
    unitsToScan.clear();

    if (audioUnits == nullptr)
        return;

    // units that are not for making music with, and would only clutter the list of effects
    static const char* const notWanted[] = { "AUNetSend", "AURoundTripAAC", "AUDeferredRenderer", "AUSampleDelay", "AUSoundFieldPanner",
                                             "AUSphericalHeadPanner", "AUVectorPanner", "AUHRTFPanner", "AUAudioFilePlayer", "AUNetReceive",
                                             "AUScheduledSoundPlayer", "AUSpeechSynthesis", "AUMultiSplitter", "AUMultiChannelMixer",
                                             "AUMatrixMixer", "AURogerBeep", "AUMixer", "AUMixer3D", "AUSpatialMixer", "AUMerger", "AUSplitter", "AUConverter" };

    for (const auto& identifier : audioUnits->searchPathsForPlugins ({}, false, false))
    {
        if (! identifier.startsWithIgnoreCase ("AudioUnit:Effects/") || knownPlugins.getBlacklistedFiles().contains (identifier))
            continue;

        const auto name = audioUnits->getNameOfPluginFromIdentifier (identifier);
        auto wanted = true;

        for (const auto* word : notWanted)
            wanted = wanted && ! name.equalsIgnoreCase (word);

        for (const auto& known : knownPlugins.getTypes())   // (the same plugin as a VST3: one of them is enough)
            wanted = wanted && ! (known.pluginFormatName == "VST3" && known.name.equalsIgnoreCase (name));

        if (wanted)
            unitsToScan.add (identifier);
    }
}

void Engine::timerCallback()
{
    String next;

    if (scanner != nullptr)
    {
        if (scanner->scanNextFile (true, next))
            scanStatus = "Scanning " + File::createFileWithoutCheckingPath (next).getFileNameWithoutExtension() + "...";
        else
            scanner.reset();
    }
    else if (! unitsToScan.isEmpty())
    {
        const auto identifier = unitsToScan[0];
        unitsToScan.remove (0);
        scanStatus = "Scanning " + audioUnits->getNameOfPluginFromIdentifier (identifier) + "...";
        unitBeingScannedFile().replaceWithText (identifier);   // (if it takes Live Room down, it is passed over next time)
        OwnedArray<PluginDescription> found;
        knownPlugins.scanAndAddFile (identifier, true, found, *audioUnits);
        unitBeingScannedFile().deleteFile();
    }

    if (scanner == nullptr && unitsToScan.isEmpty())
    {
        stopTimer();
        scanStatus.clear();
        unitsScannedFile().replaceWithText ("Audio Units have been looked for.");

        if (auto xml = knownPlugins.createXml())
            xml->writeTo (dataDir.getChildFile ("plugins.xml"));
    }

    sendChangeMessage();
}

//==============================================================================
/*  Everything about one instrument or microphone, as it is saved: in a band, in a scene, or in the
    library of saved members.
*/
void Engine::writeMember (const Member& m, XmlElement& element, bool withVelocityCurves) const
{
    auto* e = &element;
    e->setAttribute ("id", m.id);
    e->setAttribute ("type", (int) m.type);
    e->setAttribute ("name", m.name);
    e->setAttribute ("model", m.model);

    if (m.label.isNotEmpty())
        e->setAttribute ("label", m.label);

    e->setAttribute ("amp", m.amp);
    e->setAttribute ("toneKingColour", m.toneKingColour);
    e->setAttribute ("owner", m.ownerId);
    e->setAttribute ("active", m.activeId);
    // (x, y, ampX and ampSide, where it and its amp stood in the first room, are no longer written (docs/cleanup-old-stage.md
    //  step 7), nor station, where a player stood in the rooms (docs/stage-tabs-plan.md c2). An older build that opens
    //  this file seats everyone again, by its own orders.)
    e->setAttribute ("input", m.inputChannel);

    if (m.midiInput.isNotEmpty())
        e->setAttribute ("midiInput", m.midiInput);

    if (m.source)
        e->setAttribute ("source", true);

    if (m.inputRight >= 0)
        e->setAttribute ("inputRight", m.inputRight);

    e->setAttribute ("gainDb", m.gainDb);

    if (m.pan != 0.0f)   // (no attribute: the centre, as in every band saved before there was a pan)
        e->setAttribute ("pan", m.pan);

    e->setAttribute ("muted", m.muted);

    if (m.moduleSound)
        e->setAttribute ("moduleSound", true);

    if (m.ownerId == 0)   // their personal monitor mix
    {
        e->setAttribute ("mixOutput", m.mixOutput);
        e->setAttribute ("mixLevelDb", m.mixLevelDb);
        e->setAttribute ("mixClick", m.mixClick);

        for (auto& [channelId, s] : m.sends)
        {
            auto* send = e->createNewChildElement ("Send");
            send->setAttribute ("to", channelId);
            send->setAttribute ("db", s.db);

            if (s.pan != 0.0f)   // (no attribute: the centre, and not muted in this mix)
                send->setAttribute ("pan", s.pan);

            if (s.muted)
                send->setAttribute ("muted", true);
        }
    }

    // (ampHead, ampCab and ampBoard, how an amp looked in the rooms, are no longer written: they went with the rooms,
    //  docs/stage-tabs-plan.md c1. A band file that has them still opens: they are passed over.)

    // Their velocity curves: one element for each different curve, with the notes that have it.
    //   <Velocity notes="38 40 37" points="0,0 0.5,0.25 1,1"/>
    if (withVelocityCurves)
    {
        std::map<String, StringArray> notesWith;

        for (const auto& [note, points] : m.velocityCurves)
        {
            StringArray pairs;

            for (const auto& p : points)
                pairs.add (String (p.x, 4) + "," + String (p.y, 4));

            notesWith[pairs.joinIntoString (" ")].add (String (note));
        }

        for (const auto& [points, notes] : notesWith)
        {
            auto* curve = e->createNewChildElement ("Velocity");
            curve->setAttribute ("notes", notes.joinIntoString (" "));
            curve->setAttribute ("points", points);
        }
    }

    // Their hi-hat pedal, if it isn't as it comes: whether hits follow it, and where each sound begins, for each
    // number of sounds a kit's hi-hat has had.   <HatPedal follow="1"><Sounds count="7" at="45 60 79 99 117 123"/></HatPedal>
    if (withVelocityCurves && (m.hatPedal.follow || ! m.hatPedal.positions.empty()))
    {
        auto* pedal = e->createNewChildElement ("HatPedal");
        pedal->setAttribute ("follow", m.hatPedal.follow);

        for (const auto& [count, at] : m.hatPedal.positions)
        {
            StringArray numbers;

            for (const auto position : at)
                numbers.add (String (position));

            auto* sounds = pedal->createNewChildElement ("Sounds");
            sounds->setAttribute ("count", count);
            sounds->setAttribute ("at", numbers.joinIntoString (" "));
        }
    }

    // Their own kit: each pad, where it stands and the notes it sends.
    //   <KitPad name="Crash" position="Cymbal1"><Hit label="Crash" notes="49 55"/></KitPad>   <DrumAt place="SL-X|Cymbal1" drum="cymbal2_1"/>
    if (withVelocityCurves)
    {
        for (const auto& pad : m.kitPads)
        {
            auto* p = e->createNewChildElement ("KitPad");
            p->setAttribute ("name", pad.name);
            p->setAttribute ("position", pad.position);

            if (pad.type.isNotEmpty())
                p->setAttribute ("type", pad.type);

            for (const auto& [label, notes] : pad.notes)
            {
                StringArray numbers;

                for (const auto note : notes)
                    numbers.add (String (note));

                auto* hit = p->createNewChildElement ("Hit");
                hit->setAttribute ("label", label);
                hit->setAttribute ("notes", numbers.joinIntoString (" "));
            }
        }

        for (const auto& [place, drum] : m.drumAt)
        {
            auto* d = e->createNewChildElement ("DrumAt");
            d->setAttribute ("place", place);
            d->setAttribute ("drum", drum);
        }
    }

    if (m.plugin)
    {
        e->addChildElement (m.plugin->createXml().release());

        MemoryBlock state;

        if (auto* p = m.processor())
            p->getStateInformation (state);
        else
            state = m.pendingState;

        e->setAttribute ("state", state.toBase64Encoding());
    }

    // The settings of plugins it had before: with a whole band and a saved player, not with a scene (ten scenes
    // would hold ten copies). The description is a grandchild, so a build from before this, which reads the
    // member's own PLUGIN child, is not misled.
    if (withVelocityCurves)
        for (const auto& k : m.kept)
        {
            auto* kept = e->createNewChildElement ("Kept");
            kept->setAttribute ("state", k.state.toBase64Encoding());
            kept->addChildElement (k.plugin.createXml().release());
        }

    writeEffects (m, *e);   // (with a band, a scene and a saved player: a scene is the sound, and the effects are part of it)

    if (m.uid.isNotEmpty())
        e->setAttribute ("uid", m.uid);
}

std::unique_ptr<XmlElement> Engine::createBandXml (const String& tag, bool withVelocityCurves) const
{
    auto band = std::make_unique<XmlElement> (tag);
    band->setAttribute ("masterDb", masterDb);
    band->setAttribute ("directInputs", true);
    band->setAttribute ("mainOutput", mainOutput);
    band->setAttribute ("outputCodes", true);   // mix outputs are saved as output codes, not the older pair numbers   // saved by a version where "no plugin" means the input is heard straight through
    band->setAttribute ("bpm", transport.bpm.load());
    band->setAttribute ("beatsPerBar", transport.beatsPerBar.load());
    band->setAttribute ("click", transport.clickOn.load());

    if (secondInputWanted.isNotEmpty())
        band->setAttribute ("secondInput", secondInputWanted);

    for (auto* m : members)
        writeMember (*m, *band->createNewChildElement ("Member"), withVelocityCurves);

    return band;
}

/*  Sets one instrument or microphone up from its saved form (see writeMember). A plugin that is already
    running and is the right one is kept and only handed its settings.
*/
static bool keepsItsPlugin (const Member&, const PluginDescription&);   // (with sceneRefusedNow, below)

void Engine::readMember (Member& m, const XmlElement& e, const XmlElement& band, bool withVelocityCurves)
{
    const auto type = m.type;
    // Who this is stays fixed. Forms saved before members had identities carry none: then whoever is already
    // here under that number keeps theirs, and anyone newly made gets one (to be saved from now on).
    if (const auto saved = e.getStringAttribute ("uid"); saved.isNotEmpty())
        m.uid = saved;

    if (m.uid.isEmpty())
    {
        m.uid = Uuid().toString();
        madeUids = true;
    }

    m.name = e.getStringAttribute ("name", defaultMemberName (type));
    // (an older file's x, y, ampSide and station, where a player stood in the rooms, are passed over)
    m.model = e.getIntAttribute ("model", 0);

    if (type == InstrumentType::bass && m.model == 2)   // (a third bass picture that no room has: it was drawn as the
        m.model = 0;                                    //  first, and is now read as the first. cleanup-old-stage.md 5.4)

    m.label = e.getStringAttribute ("label");
    m.amp = e.getIntAttribute ("amp", 0);
    m.toneKingColour = jlimit (0, 3, e.getIntAttribute ("toneKingColour", 3));
    m.ownerId = e.getIntAttribute ("owner", 0);
    m.activeId = e.getIntAttribute ("active", 0);
    m.inputChannel = e.getIntAttribute ("input", 0);
    m.midiInput = e.getStringAttribute ("midiInput");
    m.source = e.getBoolAttribute ("source") && m.type == InstrumentType::vocals;
    m.inputRight = m.takesPair() ? e.getIntAttribute ("inputRight", -1) : -1;

    // Bands saved before direct inputs existed had silent, plugin-less members with an input selected.
    // Those must not suddenly go live (a microphone into speakers would howl), so they start with no input.
    if (! band.hasAttribute ("directInputs") && e.getChildByName ("PLUGIN") == nullptr)
        m.inputChannel = -1;

    m.muted = e.getBoolAttribute ("muted");
    m.pan = clampedPan ((float) e.getDoubleAttribute ("pan", 0.0));   // (handed to the volume stage by setGainDb, below)
    m.moduleSound = e.getBoolAttribute ("moduleSound");
    m.mixOutput = e.getIntAttribute ("mixOutput", -1);

    if (m.mixOutput >= 0 && ! band.hasAttribute ("outputCodes"))   // saved when mixes could only use stereo pairs
        m.mixOutput += stereoOutput;
    m.mixLevelDb = (float) e.getDoubleAttribute ("mixLevelDb", 0.0);
    m.mixClick = e.getBoolAttribute ("mixClick", true);
    m.sends.clear();

    for (auto* send : e.getChildWithTagNameIterator ("Send"))
    {
        const auto to = send->getIntAttribute ("to");

        if (to <= -10)   // (the part channels of a backing song, -10 to -15, removed 2026-12-23: a band file was never meant to hold one, and one met there is passed over)
            continue;

        m.sends[to] = { (float) send->getDoubleAttribute ("db", 0.0),
                        to == studioChannelId ? 0.0f : clampedPan ((float) send->getDoubleAttribute ("pan", 0.0)),
                        send->getBoolAttribute ("muted") };
    }

    // (ampHead, ampCab and ampBoard in an older band file: how its amp looked in the rooms, which are gone. Passed over.)

    if (withVelocityCurves)   // (not from a scene: recalling one leaves the member's curves as they are)
    {
        m.velocityCurves.clear();

        for (auto* curve : e.getChildWithTagNameIterator ("Velocity"))
        {
            Array<int> notes;
            Array<Point<double>> points;

            for (const auto& note : StringArray::fromTokens (curve->getStringAttribute ("notes"), " ", ""))
                notes.add (note.containsOnly ("0123456789") ? note.getIntValue() : -1);

            for (const auto& pair : StringArray::fromTokens (curve->getStringAttribute ("points"), " ", ""))
                points.add ({ pair.upToFirstOccurrenceOf (",", false, false).getDoubleValue(), pair.fromFirstOccurrenceOf (",", false, false).getDoubleValue() });

            setVelocityCurve (m, notes, points);   // (which turns away anything that isn't a curve)
        }

        rebuildVelocityTable (m);

        m.kitPads.clear();
        m.drumAt.clear();

        for (auto* p : e.getChildWithTagNameIterator ("KitPad"))
        {
            Member::KitPad pad;
            pad.name = p->getStringAttribute ("name");
            pad.position = p->getStringAttribute ("position");
            pad.type = p->getStringAttribute ("type");

            for (auto* hit : p->getChildWithTagNameIterator ("Hit"))
                for (const auto& note : StringArray::fromTokens (hit->getStringAttribute ("notes"), " ", ""))
                    if (note.containsOnly ("0123456789") && note.getIntValue() < 128)
                        pad.notes[hit->getStringAttribute ("label")].addIfNotAlreadyThere (note.getIntValue());

            if (pad.position.isNotEmpty())
                m.kitPads.add (pad);
        }

        for (auto* d : e.getChildWithTagNameIterator ("DrumAt"))
            m.drumAt[d->getStringAttribute ("place")] = d->getStringAttribute ("drum");

        m.hatPedal = {};

        if (auto* pedal = e.getChildByName ("HatPedal"))
        {
            m.hatPedal.follow = pedal->getBoolAttribute ("follow");

            for (auto* sounds : pedal->getChildWithTagNameIterator ("Sounds"))
            {
                Array<int> at;
                auto sound = true;

                for (const auto& number : StringArray::fromTokens (sounds->getStringAttribute ("at"), " ", ""))
                {
                    sound = sound && number.containsOnly ("0123456789") && number.getIntValue() <= 127 && (at.isEmpty() || number.getIntValue() >= at.getLast());
                    at.add (number.getIntValue());
                }

                if (sound && ! at.isEmpty() && sounds->getIntAttribute ("count") == at.size() + 1)
                    m.hatPedal.positions[at.size() + 1] = at;
            }
        }
    }

    setGainDb (m, (float) e.getDoubleAttribute ("gainDb", 0.0));
    rewire (m);

    PluginDescription desc;
    MemoryBlock state;
    auto* pluginXml = e.getChildByName ("PLUGIN");
    const auto hasPlugin = pluginXml != nullptr && desc.loadFromXml (*pluginXml);
    state.fromBase64Encoding (e.getStringAttribute ("state"));

    // Kept settings come with a whole band or a saved player; a scene neither brings nor changes them.
    if (withVelocityCurves)
    {
        m.kept.clear();

        for (auto* k : e.getChildWithTagNameIterator ("Kept"))
        {
            KeptSettings one;
            auto* described = k->getChildByName ("PLUGIN");

            if (described != nullptr && one.plugin.loadFromXml (*described) && one.state.fromBase64Encoding (k->getStringAttribute ("state"))
                && ! one.state.isEmpty() && ! (hasPlugin && isSamePlugin (one.plugin, desc)) && ! pluginSettingsKept (m, one.plugin)
                && (int) m.kept.size() < Member::mostKept)
                m.kept.push_back (std::move (one));
        }
    }

    // The hi-hat's notes in the kit these settings hold (a scene can bring another kit), from the stored text:
    // the plugin itself isn't asked. Only looked at for a drummer with pedal settings of their own.
    if (hasPlugin && m.hatPedal.follow && desc.name.containsIgnoreCase ("Superior Drummer"))
        m.hatNotes = hatNotesIn (superior::textIn (state), m.hatNotes);

    const ScopeGuard hatPedalLast { [this, &m] { rebuildHatPedalTable (m); } };   // (once the plugin below is the member's)

    if (! hasPlugin)
    {
        if (m.plugin)
            clearPlugin (m);
    }
    else if (keepsItsPlugin (m, desc))
    {
        // Same plugin as now: keep it running and just hand it the scene's settings, if they differ.
        if (auto* p = m.processor())
        {
            MemoryBlock current;
            p->getStateInformation (current);

            // (the same but for the page its window shows is the same: a page turned, Engine::showPluginPage, is no
            // reason to hand the plugin everything again or to forget the edited set)
            if (! state.isEmpty() && ! presets::sameButPage (current, state))
            {
                presets::handState (*p, state);   // (the plugin's own "preset changed" mark ends as the scene has it)
                syncDrumSettings (m, true);   // (Superior Drummer: its curves and hi-hat are the member's, whatever the scene held)
                m.edited.reset();   // (other settings now: the edited set kept before a preset is from before them)
            }
        }
        else
        {
            m.pendingState = state;   // still loading: it will pick this up when it arrives
            m.edited.reset();
        }
    }
    else
    {
        const auto savedColour = m.toneKingColour;
        assignPlugin (m, desc, state, true);   // (as saved: an instrument left on "No input" keeps it)
        m.toneKingColour = savedColour;   // a saved band keeps each member's own amp colour
    }

    readEffects (m, e);   // (a file from before effects has none: the instrument then has none)
}

/** Makes the band match a snapshot. Members and plugins that are already in place are kept running
    and only have their settings changed, so recalling a scene doesn't reload everything.
*/
void Engine::applyBandXml (const XmlElement& band, bool withVelocityCurves)
{
    setMasterDb ((float) band.getDoubleAttribute ("masterDb", 0.0));
    transport.bpm.store (jlimit (30.0f, 300.0f, (float) band.getDoubleAttribute ("bpm", transport.bpm.load())));
    transport.beatsPerBar.store (jlimit (1, 12, band.getIntAttribute ("beatsPerBar", transport.beatsPerBar.load())));
    transport.clickOn.store (band.getBoolAttribute ("click", transport.clickOn.load()));
    secondInputWanted = band.getStringAttribute ("secondInput");   // (opened by the device watch, once it has been listed a few seconds)

    mainOutput = band.getIntAttribute ("mainOutput", stereoOutput);

    // (A band or a scene from before the player tabs may say stageRoom and roomNotChosen, and its players station and
    //  ampHead, ampCab, ampBoard: all passed over (docs/stage-tabs-plan.md c2). The old rule that gave a second guitar or
    //  bass its amp back in a band from before places (no stageRoom) is gone with them: it would fire for every file
    //  now that stageRoom is not written, and "No amp" must stay (owner, 2026-12-16).)
    Array<int> wanted, unwanted;

    for (auto* e : band.getChildWithTagNameIterator ("Member"))
        wanted.add (e->getIntAttribute ("id"));

    for (auto* m : members)
        if (! wanted.contains (m->id))
            unwanted.add (m->id);

    for (auto id : unwanted)
        removeMember (id);

    for (auto* e : band.getChildWithTagNameIterator ("Member"))
    {
        const auto id = e->getIntAttribute ("id", nextId);
        const auto type = (InstrumentType) jlimit (0, 4, e->getIntAttribute ("type"));
        auto* m = find (id);

        if (m != nullptr && m->type != type)
        {
            removeMember (id);
            m = nullptr;
        }

        if (m == nullptr)
        {
            m = new Member();
            m->id = id;
            m->type = type;
            m->slot = freeSlot();
            m->gainNode = graph.addNode (std::make_unique<GainProcessor>());
            m->feedNode = makeFeed (*m);
            members.add (m);
        }

        nextId = jmax (nextId, id + 1);
        readMember (*m, *e, band, withVelocityCurves);
    }

    updateStandby();
    touch();
}

//==============================================================================
int Engine::addScene()
{
    StringArray taken;

    for (auto* scene : scenes)
        taken.add (scene->name);

    auto number = scenes.size() + 1;

    while (taken.contains ("Scene " + String (number)))
        ++number;

    auto* scene = scenes.add (new Scene());
    scene->name = "Scene " + String (number);
    scene->band = createBandXml ("Band", false);
    currentScene = scenes.size() - 1;
    touch();
    return currentScene;
}

void Engine::updateScene (int index)
{
    if (auto* scene = scenes[index])
    {
        scene->band = createBandXml ("Band", false);
        currentScene = index;
        touch();
    }
}

/*  Whether an instrument that is read from a band or a scene naming this plugin keeps the plugin it has (readMember
    then only hands it the settings) instead of loading one. One test for readMember and for sceneRefusedNow, so
    the judge and the recall cannot disagree. A plugin still loading with the same description counts as the same. */
static bool keepsItsPlugin (const Member& m, const PluginDescription& named)
{
    return m.plugin && m.loadError.isEmpty() && m.plugin->createIdentifierString() == named.createIdentifierString();
}

/*  Whether two kits would have Superior Drummer play from the same samples: the same places, and in each the same
    drum from the same library hit with the same thing, or nothing in both. Levels, curves, notes and the mixer are
    not looked at: changing those reads nothing from disk. (Engine::sceneRefusedNow; docs/architecture.md section 5.) */
static bool sameSamples (const superior::Kit& a, const superior::Kit& b)
{
    if (! a.valid || ! b.valid || a.pieces.size() != b.pieces.size())
        return false;

    for (const auto& piece : a.pieces)
    {
        const superior::Piece* other = nullptr;

        for (const auto& candidate : b.pieces)
            if (candidate.box == piece.box && candidate.position == piece.position)
                other = &candidate;

        if (other == nullptr || other->empty != piece.empty)
            return false;

        if (! piece.empty && (other->library != piece.library || other->drum != piece.drum || other->tool != piece.tool))
            return false;
    }

    return true;
}

String Engine::sceneRefusedNow (int index) const
{
    auto* scene = scenes[index];

    if (scene == nullptr || pluginChangesAllowed())
        return {};

    return sceneRefusedByTake (*scene);   // (only a take refuses a scene: the rooms' limit went, docs/stage-tabs-plan.md c2)
}

String Engine::sceneRefusedByTake (const Scene& scene) const
{
    const auto& band = *scene.band;
    const auto saved = [&band] (int id) -> const XmlElement*
    {
        for (auto* e : band.getChildWithTagNameIterator ("Member"))
            if (e->getIntAttribute ("id") == id)
                return e;

        return nullptr;
    };
    const auto typeOf = [] (const XmlElement& e)   { return (InstrumentType) jlimit (0, 4, e.getIntAttribute ("type")); };
    // a player by name ("Yash"), one of their instruments as theirs ("Yash's bass", or by the name its player gave it)
    const auto named = [] (const String& owner, const String& label, InstrumentType type)   { return owner + "'s " + (label.isNotEmpty() ? label : instrumentLabel (type).toLowerCase()); };
    const auto whose = [this] (const Member& m)   { auto* owner = m.ownerId != 0 ? find (m.ownerId) : nullptr; return owner != nullptr ? owner->name : m.name; };
    const auto thing = [this, &named] (const Member& m)   { auto* owner = m.ownerId != 0 ? find (m.ownerId) : nullptr; return owner != nullptr ? named (owner->name, m.label, m.type) : m.name; };

    for (auto* m : members)
    {
        const auto* e = saved (m->id);

        // gone from the scene, or another kind under the same id (which is removed and made anew)
        if (e == nullptr || typeOf (*e) != m->type)
            return "This scene removes " + thing (*m) + ". Press Stop first.";

        PluginDescription named;
        auto* pluginXml = e->getChildByName ("PLUGIN");
        const auto hasPlugin = pluginXml != nullptr && named.loadFromXml (*pluginXml);

        if (hasPlugin ? ! keepsItsPlugin (*m, named) : m->plugin.has_value())
            return "This scene changes " + whose (*m) + "'s plugin. Press Stop first.";

        // Its effects: another chain (a plugin added, removed, moved, or one that is missing and would be loaded) is
        // a change of wiring, refused like a change of plugin. The same chain with other settings, or with effects
        // switched on and off, is recalled, with one exception: the switch of an effect that has no bypass of its
        // own and reports a delay (Engine::setEffectOn refuses that one during a take, and never half a scene).
        if (! sameChain (*m, *e))
            return "This scene changes " + whose (*m) + "'s effects. Press Stop first.";

        {
            const auto saved = savedEffects (*e);   // (as many as the instrument has, in its order: sameChain)

            for (size_t i = 0; i < saved.size() && i < m->effects.size(); ++i)
                if (auto* p = m->effects[i].processor(); p != nullptr && p->getBypassParameter() == nullptr && p->getLatencySamples() > 0
                                                         && saved[i].on != m->effects[i].on)
                    return "This scene changes " + whose (*m) + "'s effects. Press Stop first.";
        }

        // Superior Drummer, kept and running: a scene that gives it another kit, or another drum in one place, would
        // have it read samples from disk while the take runs (the rule of Engine::presetLoadAllowed, here for a
        // scene; coordinator, 2026-12-11). Judged from the scene's saved settings against the kit running now: one
        // read of the plugin on the message thread, which the recall would make anyway. No settings saved for it:
        // nothing would change. Either kit unreadable: it cannot be judged, and is refused (never half a scene).
        if (hasPlugin && isSuperior (*m) && m->processor() != nullptr)
            if (MemoryBlock state; state.fromBase64Encoding (e->getStringAttribute ("state")) && ! state.isEmpty())
                if (! sameSamples (superior::describe (superior::textIn (state)), superior::describe (superior::read (*m->processor()))))
                    return "This scene changes " + whose (*m) + "'s drum kit. Press Stop first.";
    }

    // Which instrument a player has live: a band take has no track for one on standby, which is why `live` is
    // refused during a take everywhere else. (Its own reason, apart from the two above: architect's addition, to be
    // confirmed by the owner; this loop is all there is to take out.)
    // Compared as what would be live, resolved as activeInstrument resolves it (below 0 nobody; the instrument with
    // that number if the player has it; else their first), not as the numbers saved: a scene saved with 0, or with
    // the number of an instrument since removed, changes nothing and is not refused.
    for (auto* m : members)
        if (const auto* e = saved (m->id); m->ownerId == 0 && e != nullptr)
        {
            Array<int> theirs;

            if (typeOf (*e) != InstrumentType::vocals)
                theirs.add (m->id);

            for (auto* other : band.getChildWithTagNameIterator ("Member"))
                if (other->getIntAttribute ("owner", 0) == m->id && typeOf (*other) != InstrumentType::vocals)
                    theirs.add (other->getIntAttribute ("id"));

            const auto number = e->getIntAttribute ("active", 0);
            const auto would = number < 0 ? -1 : theirs.contains (number) ? number : theirs.isEmpty() ? -1 : theirs.getFirst();
            auto* now = activeInstrument (*m);

            if (would != (now != nullptr ? now->id : -1))
                return "This scene changes what " + m->name + " plays. Press Stop first.";
        }

    for (auto* e : band.getChildWithTagNameIterator ("Member"))
        if (find (e->getIntAttribute ("id")) == nullptr)
        {
            const auto* owner = e->getIntAttribute ("owner", 0) != 0 ? saved (e->getIntAttribute ("owner", 0)) : nullptr;
            return "This scene adds " + (owner != nullptr ? named (owner->getStringAttribute ("name"), e->getStringAttribute ("label"), typeOf (*e)) : e->getStringAttribute ("name")) + ". Press Stop first.";
        }

    return {};
}

void Engine::forgetRefusal()
{
    if (const auto said = std::exchange (refusal, String()); said.isNotEmpty() && said == notice)   // (not somebody else's, put there since)
    {
        notice.clear();
        noticeUntil = 0.0;
        sendChangeMessage();
    }
}

bool Engine::recallScene (int index)
{
    forgetRefusal();

    if (const auto why = sceneRefusedNow (index); why.isNotEmpty())
    {
        notice = refusal = why;   // (the same words for the keys, the setlist's buttons and a test copy's `scene`)
        noticeUntil = Time::getMillisecondCounterHiRes() + 8000.0;
        sendChangeMessage();
        return false;
    }

    if (auto* scene = scenes[index])
    {
        currentScene = index;
        applyBandXml (*scene->band, false);
        return true;
    }

    return false;
}

bool Engine::stepScene (int delta)
{
    forgetRefusal();   // (also when there is nowhere to go)

    if (scenes.isEmpty())
        return false;

    const auto next = currentScene < 0 ? 0 : jlimit (0, scenes.size() - 1, currentScene + delta);
    return next != currentScene && recallScene (next);
}

void Engine::renameScene (int index, const String& name)
{
    if (auto* scene = scenes[index]; scene != nullptr && name.trim().isNotEmpty())
    {
        scene->name = name.trim();
        touch();
    }
}

void Engine::deleteScene (int index)
{
    if (isPositiveAndBelow (index, scenes.size()))
    {
        forgetRefusal();   // (a refusal named a scene by its number, which this changes)
        scenes.remove (index);
        currentScene = currentScene == index ? -1 : currentScene > index ? currentScene - 1 : currentScene;
        touch();
    }
}

void Engine::moveScene (int index, int delta)
{
    const auto target = index + delta;

    if (isPositiveAndBelow (index, scenes.size()) && isPositiveAndBelow (target, scenes.size()))
    {
        forgetRefusal();   // (a refusal named a scene by its number, which this changes)
        scenes.swap (index, target);
        currentScene = currentScene == index ? target : currentScene == target ? index : currentScene;
        touch();
    }
}

//==============================================================================
namespace
{
/** Copies a file to another name so that the name only ever holds the whole of it: copied under a name of its own,
    read back and compared, and only then renamed. (A copy that stopped half way must never pass for the backup.) */
bool copyWhole (const File& from, const File& to)
{
    const auto part = to.getSiblingFile (to.getFileName() + ".part");
    const auto whole = part.deleteFile() && from.copyFileTo (part) && part.hasIdenticalContentTo (from) && part.moveFileTo (to);

    if (! whole)
        part.deleteFile();

    return whole;
}
}

void Engine::save()
{
    // (how long this took, for whoever asks: every running plugin is asked for its settings here, on the message thread)
    const auto began = Time::getMillisecondCounterHiRes();
    const ScopeGuard timed { [this, began] { lastSaveMs = Time::getMillisecondCounterHiRes() - began; } };

    // The first save of a band read from before the player tabs: the file as it was is kept once, beside it, before it is
    // written over. An earlier backup is never replaced (the oldest is the one from before the player tabs).
    const auto sessionFile = dataDir.getChildFile ("session.xml");
    auto writeSession = true;

    // A session.xml that could not be read at launch is kept aside first, whole (the band started empty: writing now
    // would put an empty band over it). While it cannot be kept, nothing is written.
    if (! unreadableKept)
    {
        if (! sessionFile.existsAsFile() || copyWhole (sessionFile, unreadableSession))
            unreadableKept = true;
        else
            writeSession = false;
    }

    if (tabsBackupDue)
    {
        const auto copy = sessionFile.getSiblingFile ("session.xml.before-stage-tabs");

        if (! sessionFile.existsAsFile() || copy.existsAsFile() || copyWhole (sessionFile, copy))
            tabsBackupDue = false;
        else
            writeSession = false;   // (no backup, no write: tried again at the next save)
    }

    if (! writeSession)   // (said each time it is tried, so it stays on screen while it lasts)
    {
        notice = "Changes to the band are not being saved: Live Room could not keep a copy of the saved band first. Check that the disk has free space.";
        noticeUntil = Time::getMillisecondCounterHiRes() + 8000.0;
        sendChangeMessage();
    }

    // (not built when it will not be written: it asks every plugin for its whole state, and a save that is waiting
    //  for its backup is tried again every few seconds)
    if (writeSession)
    {
        auto root = createBandXml ("LiveRoom");
        root->setAttribute ("velocityForm", 3);   // (see bringStoredVelocityUpToDate)
        root->setAttribute ("currentScene", currentScene);
        root->setAttribute ("recordStems", recordStems);
        root->setAttribute ("studioColourBy", studioColourBy);
        root->setAttribute ("studioColourScheme", studioColourScheme);
        root->setAttribute ("anyPlugin", anyPlugin);

        for (auto* scene : scenes)
        {
            auto* e = root->createNewChildElement ("Scene");
            e->setAttribute ("name", scene->name);
            e->addChildElement (new XmlElement (*scene->band));
        }

        root->writeTo (sessionFile);
    }

    // (while the chosen interface is away, it is still the one to remember: not whatever stands in for it)
    if (lookingForDevice && wantedDevice != nullptr)
        wantedDevice->writeTo (dataDir.getChildFile ("audio.xml"));
    else if (auto device = deviceManager.createStateXml())
        device->writeTo (dataDir.getChildFile ("audio.xml"));

    rememberLevels();

    if (metLevelsChanged)
    {
        XmlElement levels ("Levels");

        for (const auto& [key, met] : metLevels)
        {
            auto* e = levels.createNewChildElement ("Level");
            e->setAttribute ("between", key);
            e->setAttribute ("db", met.db);

            if (met.pan != 0.0f)   // (no attribute: the centre)
                e->setAttribute ("pan", met.pan);
        }

        levels.writeTo (metLevelsFile());
        metLevelsChanged = false;
    }

    dirty = ! writeSession;
}

/** Takes the rooms' attributes out of a band file, its scenes included (stageRoom and roomNotChosen on the band and
    every Band, station, ampHead, ampCab and ampBoard on every Member): what the rooms and the amp looks kept, gone with
    them (docs/stage-tabs-plan.md c1, c2). Only the root, Band and Member elements are touched: a plugin's own settings
    further down may use the same names for something else. Says whether there were any. */
static bool passOverRoomAttributes (XmlElement& root)
{
    static const char* const old[] { "stageRoom", "roomNotChosen", "station", "ampHead", "ampCab", "ampBoard" };
    auto found = false;
    std::function<void (XmlElement&)> clean = [&] (XmlElement& e)
    {
        if (&e == &root || e.hasTagName ("Band") || e.hasTagName ("Member"))
            for (auto* name : old)
                if (e.hasAttribute (name))
                {
                    e.removeAttribute (name);
                    found = true;
                }

        for (auto* child : e.getChildIterator())
            clean (*child);
    };

    clean (root);
    return found;
}

void Engine::load()
{
    if (const auto levels = parseXML (metLevelsFile()))
        for (auto* e : levels->getChildWithTagNameIterator ("Level"))
            metLevels[e->getStringAttribute ("between")] = { (float) e->getDoubleAttribute ("db", 0.0), clampedPan ((float) e->getDoubleAttribute ("pan", 0.0)) };

    const auto sessionFile = dataDir.getChildFile ("session.xml");
    auto root = parseXML (sessionFile);

    if (root != nullptr && ! root->hasTagName ("LiveRoom"))
        root.reset();

    // A file that is there and cannot be read: the band starts empty, and the file is kept aside, whole, before anything
    // can write over it (here at once, and again by save if this fails). An empty file holds nothing to keep.
    if (root == nullptr)
    {
        if (sessionFile.existsAsFile() && sessionFile.getSize() > 0)
        {
            unreadableSession = sessionFile.getSiblingFile ("session.xml.unreadable-" + Time::getCurrentTime().formatted ("%Y-%m-%d-%H%M%S"));
            unreadableKept = copyWhole (sessionFile, unreadableSession);
            notice = "The saved band could not be read, so Live Room started with no players. The file is kept as "
                   + unreadableSession.getFileName() + " in the Live Room folder.";
            noticeUntil = Time::getMillisecondCounterHiRes() + 30000.0;
        }

        return;
    }

    // Bands kept by earlier versions held velocity curves in other ways: put right once, before anything is made from them.
    const auto broughtUpToDate = bringStoredVelocityUpToDate (*root, dataDir.getChildFile ("session.xml"));

    if (bringStoredVelocityUpToDate (library(), libraryFile()))
        saveLibrary();

    // A band saved before the player tabs: its rooms' attributes (the band's room, where each player stood, how each amp
    // looked) are passed over, here and in its scenes, and never written again. The file as it was is kept once, as
    // session.xml.before-stage-tabs, before the first write over it (see save), so a devel build from before can still
    // open the band with its places. Opening alone writes nothing.
    tabsBackupDue = passOverRoomAttributes (*root);

    madeUids = false;
    applyBandXml (*root);

    for (auto* e : root->getChildWithTagNameIterator ("Scene"))
    {
        if (auto* band = e->getChildByName ("Band"))
        {
            auto* scene = scenes.add (new Scene());
            scene->name = e->getStringAttribute ("name", "Scene " + String (scenes.size()));
            scene->band = std::make_unique<XmlElement> (*band);
        }
    }

    currentScene = jlimit (-1, scenes.size() - 1, root->getIntAttribute ("currentScene", -1));
    recordStems = root->getBoolAttribute ("recordStems", true);
    studioColourBy = jlimit (0, 2, root->getIntAttribute ("studioColourBy", 0));
    studioColourScheme = jmax (0, root->getIntAttribute ("studioColourScheme", 0));
    anyPlugin = root->getBoolAttribute ("anyPlugin", false);
    dirty = madeUids;   // identities given to members saved before they had them must be written down, or they would change every launch
    rememberLevels();

    if (broughtUpToDate)
        save();   // at once, so it is only ever done the once
}

//==============================================================================
// Velocity curves (see Member::velocityCurves)
namespace
{
using VelocityCurve = Array<Point<double>>;

bool soundVelocityCurve (const VelocityCurve& points)
{
    auto sound = points.size() >= 2 && points.size() <= 16;   // (as many as Superior Drummer takes)

    for (int i = 0; sound && i < points.size(); ++i)
    {
        const auto p = points[i];
        sound = p.x >= 0.0 && p.x <= 1.0 && p.y >= 0.0 && p.y <= 1.0                   // (which also turns away anything that isn't a number)
                && (i == 0 ? p.x < 0.0005 : p.x > points[i - 1].x + 0.001)
                && (i < points.size() - 1 || p.x > 0.9995);
    }

    return sound;
}

bool sameVelocityCurve (const VelocityCurve& a, const VelocityCurve& b)
{
    if (a.size() != b.size())
        return false;

    for (int i = 0; i < a.size(); ++i)
        if (std::abs (a[i].x - b[i].x) > 0.0005 || std::abs (a[i].y - b[i].y) > 0.0005)
            return false;

    return true;
}

/*  One row of the table: every velocity through the curve, straight lines between its points. Worked out the
    way the phone's page works it out (the same sums in the same order, halves rounded up), so what the page
    says a hit "plays as" is what is played. A hit never becomes silence (velocity 0 would be a note-off), nor
    louder than the loudest there is.
*/
void fillVelocityRow (uint8* row, const VelocityCurve& points)
{
    // (each sum on its own, as the page's are: the compiler must not merge a multiply and an add into one
    // step, which rounds differently in the last place and can tip an exact half the other way)
    #pragma clang fp contract(off)

    for (int velocity = 1; velocity < 128; ++velocity)
    {
        const auto x = (double) velocity / 127.0;
        auto y = points.getLast().y;

        for (int k = 1; k < points.size(); ++k)
            if (x <= points[k].x)
            {
                const auto a = points[k - 1], b = points[k];
                y = a.y + (b.y - a.y) * (b.x > a.x ? (x - a.x) / (b.x - a.x) : 1.0);
                break;
            }

        const auto scaled = y * 127.0;
        const auto whole = std::floor (scaled);
        row[velocity] = (uint8) jlimit (1.0, 127.0, scaled - whole >= 0.5 ? whole + 1.0 : whole);   // (as the page's Math.round)
    }
}
}

bool Engine::setVelocityCurve (Member& m, const Array<int>& notes, const Array<Point<double>>& points)
{
    if (notes.isEmpty() || ! soundVelocityCurve (points))
        return false;

    for (const auto note : notes)
        if (! isPositiveAndBelow (note, 128))
            return false;

    // (A straight line with a point along it is kept: it is a handle the player has put there to drag.)
    const auto straight = points.size() == 2 && std::abs (points[0].y) < 0.0005 && std::abs (points[1].y - 1.0) < 0.0005;

    for (const auto note : notes)
    {
        if (straight)   m.velocityCurves.erase (note);
        else            m.velocityCurves[note] = points;
    }

    rebuildVelocityTable (m);
    dirty = true;   // saved with the band
    return true;
}

void Engine::setHatFollow (Member& m, bool follow)
{
    m.hatPedal.follow = follow;
    rebuildHatPedalTable (m);
    dirty = true;   // saved with the band
}

void Engine::drumSettingsSeen (Member& m, const String& text)
{
    if (text.isEmpty())
        return;

    if (const auto now = hatNotesIn (text, m.hatNotes); ! (now == m.hatNotes))
    {
        m.hatNotes = now;
        rebuildHatPedalTable (m);
    }
}

//==============================================================================
// Superior Drummer's own curves and hi-hat positions, and the member's copy of them (see syncDrumSettings in Engine.h)
namespace
{
VelocityCurve curveOfPad (const superior::Articulation& pad)
{
    VelocityCurve c;

    if (! pad.curveOff)
        for (const auto& p : pad.curve)
            c.add ({ (double) p.x, (double) p.y });

    return c;
}

String curveText (const VelocityCurve& c)
{
    StringArray pairs;

    for (const auto& p : c)
        pairs.add (String (p.x, 4) + "," + String (p.y, 4));

    return pairs.joinIntoString (" ");
}

/*  The curve most of those notes have in the member's copy, counting only notes that have one; none: empty. */
VelocityCurve keptCurve (const Member& m, const Array<int>& notes)
{
    std::map<String, std::pair<int, VelocityCurve>> seen;
    String most;

    for (const auto note : notes)
        if (const auto kept = m.velocityCurves.find (note); kept != m.velocityCurves.end())
        {
            const auto key = curveText (kept->second);
            auto& entry = seen[key];
            entry.second = kept->second;

            if (++entry.first > (most.isEmpty() ? 0 : seen[most].first))
                most = key;
        }

    return most.isEmpty() ? VelocityCurve() : seen[most].second;
}

Array<int> hitNotesOf (const superior::PieceMap& map)
{
    Array<int> notes;

    for (const auto& pad : map.pads)
        if (! pad.isControl())
            for (const auto note : pad.notes)
                if (isPositiveAndBelow (note, 128))
                    notes.addIfNotAlreadyThere (note);

    return notes;
}

/*  What is in each place of the kit: the drum, by its own name in the plugin (empty: nothing there). */
std::map<int, String> drumsIn (const superior::Kit& kit)
{
    std::map<int, String> drums;

    for (const auto& piece : kit.pieces)
        if (! piece.empty)
            drums[piece.box] = piece.library + "|" + piece.drum + "|" + piece.tool;

    return drums;
}

String hatIn (const superior::Kit& kit)
{
    for (const auto& piece : kit.pieces)
        if (! piece.empty && piece.kind.containsIgnoreCase ("hat"))
            return piece.library + "|" + piece.drum + "|" + piece.tool;

    return {};
}

String padCurvesText (const superior::PieceMap& map)
{
    StringArray pads;

    for (const auto& pad : map.pads)
        if (! pad.isControl())
            pads.add (pad.pad + "=" + curveText (curveOfPad (pad)));

    return pads.joinIntoString (";");
}
}

/*  Hands Superior Drummer an edited copy of its settings and checks that it holds them; if it doesn't, the very
    state it had before goes back. Returns what went wrong, or nothing.
*/
String Engine::writeDrumSettings (Member& m, const String& before, const String& changed)
{
    auto& processor = *m.processor();
    MemoryBlock stateBefore;
    processor.getStateInformation (stateBefore);

    if (superior::write (processor, changed) && superior::sameMapping (superior::read (processor), changed))
    {
        touch();   // plugin settings are part of the saved band
        return {};
    }

    processor.setStateInformation (stateBefore.getData(), (int) stateBefore.getSize());
    return superior::sameMapping (superior::read (processor), before)
             ? "Superior Drummer did not keep that change, so the drums are as they were."
             : "Superior Drummer did not keep that change and could not be put back as it was. Check the plugin on the computer.";
}

/*  Remembers what the plugin holds now, so that the next look can tell what was changed inside it. */
void Engine::noteDrumSettings (Member& m, const String& text)
{
    const auto kit = superior::describe (text);
    const auto drums = drumsIn (kit);
    m.seenDrums.clear();

    for (const auto& map : superior::mapping (text))
        if (const auto drum = drums.find (map.box); drum != drums.end())
            m.seenDrums[map.box] = { drum->second, padCurvesText (map) };

    drumSettingsSeen (m, text);
    m.seenHat = hatIn (kit);
    m.seenHatStarts = m.hatNotes.starts;
    m.seenPreset = kit.preset + "|" + kit.library;
}

//==============================================================================
// The player's own kit (see Member::kitPads)

/*  A name for each place in the kit that stays the same from one kit to the next: the plugin's own name for the place,
    and, where two places share one (it has two called "Cymbal5"), which of them it is ("Cymbal5#2").
*/
static std::map<int, String> placesIn (const superior::Kit& kit)
{
    std::map<int, String> places;
    std::map<String, int> seen;

    for (const auto& piece : kit.pieces)
    {
        const auto nth = ++seen[piece.position];
        places[piece.box] = piece.position + (nth > 1 ? "#" + String (nth) : String());
    }

    return places;
}

static const superior::Piece* pieceAt (const superior::Kit& kit, const String& place)
{
    const auto places = placesIn (kit);

    for (const auto& piece : kit.pieces)
        if (const auto at = places.find (piece.box); at != places.end() && at->second == place)
            return &piece;

    return nullptr;
}

/*  Libraries name their places differently: the kick is "KickR" in one and "Kick" in another, the first floor tom
    "Tom4" or "Floortom1", the ride "Cymbal4", "Ride4" or "Ride1". So a pad whose own place a kit does not have
    stands in at the place that does the same job there: the kick at the kick, a rack tom at the nearest rack tom,
    the ride at the ride, a cymbal at the nearest cymbal no other pad has. Its own place is kept, and it goes back
    to it with a kit that has it. Returns the box each pad stands at in this kit (-1: nothing here does its job).
*/
namespace
{
struct KitRole { enum Kind { kick, snare, hats, rackTom, floorTom, ride, cymbal, other } kind = other; int number = 0; };

KitRole roleOf (const String& place, bool isRide)
{
    const auto position = place.upToFirstOccurrenceOf ("#", false, false);
    const auto number = position.getTrailingIntValue();
    const auto stem = position.dropLastCharacters (number > 0 ? String (number).length() : 0).toLowerCase();

    if (isRide || stem == "ride")     return { KitRole::ride, 0 };
    if (stem.startsWith ("kick"))     return { KitRole::kick, 0 };
    if (stem == "snare")              return { KitRole::snare, 0 };
    if (stem == "hats")               return { KitRole::hats, 0 };
    if (stem == "tom")                return number <= 3 ? KitRole { KitRole::rackTom, jmax (1, number) } : KitRole { KitRole::floorTom, number - 3 };
    if (stem == "racktom")            return { KitRole::rackTom, jmax (1, number) };
    if (stem == "floortom")           return { KitRole::floorTom, jmax (1, number) };

    if (stem == "cymbal" || stem == "crash" || stem == "china" || stem == "splash")
        return { KitRole::cymbal, number };

    return {};
}

std::vector<int> boxesFor (const Array<Member::KitPad>& pads, const superior::Kit& kit)
{
    std::vector<int> boxes ((size_t) pads.size(), -1);
    std::set<int> taken;

    for (int i = 0; i < pads.size(); ++i)
        if (const auto* piece = pieceAt (kit, pads.getReference (i).position))
        {
            boxes[(size_t) i] = piece->box;
            taken.insert (piece->box);
        }

    for (int i = 0; i < pads.size(); ++i)
    {
        if (boxes[(size_t) i] >= 0)
            continue;

        const auto& pad = pads.getReference (i);
        const auto role = roleOf (pad.position, pad.type == "Ride" || pad.name.containsIgnoreCase ("ride"));

        if (role.kind == KitRole::other)
            continue;

        const superior::Piece* best = nullptr;
        auto bestScore = 0;

        for (const auto& piece : kit.pieces)
        {
            const auto there = roleOf (piece.position, piece.kind == "Ride");

            if (there.kind != role.kind)
                continue;

            // a place no pad has comes first, then the nearest in number
            const auto score = (taken.count (piece.box) != 0 ? 1000 : 0) + std::abs (there.number - role.number) * 2 + (there.number > role.number ? 1 : 0);

            if (best == nullptr || score < bestScore)
            {
                best = &piece;
                bestScore = score;
            }
        }

        if (best != nullptr)
        {
            boxes[(size_t) i] = best->box;
            taken.insert (best->box);
        }
    }

    return boxes;
}

/** Which of the member's pads stands at this place of the kit (its own, or standing in), or -1. */
int padAtBox (const Member& m, const superior::Kit& kit, int box)
{
    const auto boxes = boxesFor (m.kitPads, kit);

    for (int i = 0; i < m.kitPads.size(); ++i)
        if (boxes[(size_t) i] == box && box >= 0)
            return i;

    return -1;
}
}

std::vector<int> Engine::kitPadBoxes (const Member& m, const String& text) const
{
    return boxesFor (m.kitPads, superior::describe (text));
}

String Engine::placeOf (const String& text, int box) const
{
    const auto places = placesIn (superior::describe (text));
    const auto at = places.find (box);
    return at != places.end() ? at->second : String();
}

int Engine::boxOf (const String& text, const String& place) const
{
    const auto kit = superior::describe (text);
    const auto* piece = pieceAt (kit, place);
    return piece != nullptr ? piece->box : -1;
}
String Member::cymbalType (const String& name)
{
    for (const auto* word : { "Stack", "Splash", "China", "Crash", "Ride" })
        if (name.containsIgnoreCase (word))
            return word;

    return {};
}

String Engine::withKitPads (const Member& m, const String& original) const
{
    auto text = original;
    const auto boxes = boxesFor (m.kitPads, superior::describe (original));   // (its own place, or the one it stands in at)

    for (int padIndex = 0; padIndex < m.kitPads.size(); ++padIndex)
    {
        const auto& pad = m.kitPads.getReference (padIndex);
        const auto kit = superior::describe (text);
        const superior::Piece* piece = nullptr;

        for (const auto& candidate : kit.pieces)
            if (candidate.box == boxes[(size_t) padIndex])
                piece = &candidate;

        if (piece == nullptr)
            continue;   // nothing in this kit does this pad's job: its notes play whatever the kit has them play

        if (piece->empty || pad.type.isNotEmpty())
        {
            // Nothing stands there in this kit, or the pad is a cymbal of one kind (a crash) and the kit may have put
            // another there (a splash): the one the player last chose for the place, or the first of that kind there is.
            const auto choices = superior::choicesFor (*piece);
            const auto kept = m.drumAt.find (piece->library + "|" + piece->position);
            String drum;

            for (const auto& choice : choices)
                if (kept != m.drumAt.end() && choice.drum == kept->second)
                    drum = choice.drum;

            if (drum.isEmpty() && (piece->empty || Member::cymbalType (piece->name) != pad.type))
            {
                for (const auto& choice : choices)
                    if (drum.isEmpty() && pad.type.isNotEmpty() && Member::cymbalType (choice.name) == pad.type)
                        drum = choice.drum;

                if (drum.isEmpty() && piece->empty && ! choices.isEmpty())
                    drum = choices[0].drum;
            }

            if (drum.isNotEmpty() && (piece->empty || drum != piece->drum))
                text = superior::withDrum (text, piece->box, drum);
        }

        // A note the kit already plays at this place is left exactly as the kit has it (its makers chose the way of
        // hitting each note plays). Only a note that plays another place, or nothing, is brought here: to the way of
        // hitting it played before, or else the place's main one (never its first, which may be a ruff or a muted hit).
        std::map<String, Array<int>> to;

        for (const auto& map : superior::mapping (text))
            if (map.box == piece->box)
            {
                Array<int> here;

                for (const auto& a : map.pads)
                    if (! a.isControl())
                        here.addArray (a.notes);

                for (const auto& [label, notes] : pad.notes)
                {
                    const superior::Articulation* same = nullptr, *mainOne = nullptr, *first = nullptr;
                    auto best = 1000;

                    for (const auto& a : map.pads)
                    {
                        if (a.isControl())
                            continue;

                        if (first == nullptr)   first = &a;
                        if (a.label == label)   same = &a;

                        int rank = 0;

                        for (const auto* word : { "Crash", "Center", "Hit", "Bow Tip", "Closed Tip", "Edge" })
                        {
                            if (a.label == word && rank < best)
                            {
                                best = rank;
                                mainOne = &a;
                            }

                            ++rank;
                        }
                    }

                    if (const auto* target = same != nullptr ? same : mainOne != nullptr ? mainOne : first)
                        for (const auto note : notes)
                            if (! here.contains (note))
                            {
                                if (to.find (target->pad) == to.end())
                                    to[target->pad] = target->notes;   // (with the notes it has)

                                to[target->pad].addIfNotAlreadyThere (note);
                            }
                }
            }

        for (const auto& [padName, notes] : to)
        {
            String problem;

            if (const auto next = superior::withNotes (text, piece->box, padName, notes, true, problem); next.isNotEmpty())
                text = next;
        }
    }

    return text;
}

String Engine::addKitPad (Member& m, const String& name, int box, const Array<int>& notes)
{
    const auto text = syncDrumSettings (m);

    if (text.isEmpty())
        return "Live Room could not read Superior Drummer's settings.";

    Member::KitPad pad;
    pad.name = name.trim().substring (0, 40);

    pad.position = placeOf (text, box);

    for (const auto& piece : superior::describe (text).pieces)
        if (piece.box == box && pad.name.isEmpty())
            pad.name = piece.label;

    if (pad.position.isEmpty())
        return "That place is not in the kit.";

    const auto standingThere = padAtBox (m, superior::describe (text), box);   // (its own place, or standing in there)

    if (notes.isEmpty() && standingThere >= 0)
        return m.kitPads.getReference (standingThere).name + " already stands there.";

    // each note under the way of hitting it plays now (one that plays nothing yet: whatever the place has first)
    const auto maps = superior::mapping (text);

    for (const auto note : notes)
    {
        if (! isPositiveAndBelow (note, 128))
            return "A note has to be between 0 and 127.";

        String label;

        for (const auto& map : maps)
            for (const auto& a : map.pads)
                if (! a.isControl() && a.notes.contains (note) && label.isEmpty())
                    label = a.label;

        pad.notes[label].addIfNotAlreadyThere (note);
    }

    const auto before = m.kitPads;

    // a note belongs to one pad, and one pad stands at a place
    for (int i = m.kitPads.size(); --i >= 0;)
    {
        auto& other = m.kitPads.getReference (i);

        auto lost = false, none = true;

        for (auto& [label, has] : other.notes)
            for (const auto note : notes)
                lost = has.removeAllInstancesOf (note) > 0 || lost;

        for (const auto& [label, has] : other.notes)
            none = none && has.isEmpty();

        // (a pad left with nothing by this one goes; one added by its place and not yet given a note stays)
        if ((none && lost) || i == standingThere)
            m.kitPads.remove (i);
    }

    m.kitPads.add (pad);
    const auto changed = withKitPads (m, text);

    if (changed != text)
        if (const auto failed = writeDrumSettings (m, text, changed); failed.isNotEmpty())
        {
            m.kitPads = before;
            return failed;
        }

    // a cymbal is of one kind, and stays that kind whatever a kit puts in its place (see withKitPads)
    for (const auto& piece : superior::describe (changed).pieces)
        if (piece.box == box && (piece.kind.containsIgnoreCase ("Cymbal") || piece.kind.containsIgnoreCase ("Ride")))
            m.kitPads.getReference (m.kitPads.size() - 1).type = Member::cymbalType (piece.name);

    if (notes.isEmpty())
    {
        // added by its place alone: it starts with the notes the kit has there now, and each is learned from there
        auto& added = m.kitPads.getReference (m.kitPads.size() - 1);

        for (const auto& map : superior::mapping (changed))
            if (map.box == box)
                for (const auto& a : map.pads)
                    if (! a.isControl() && ! a.notes.isEmpty())
                    {
                        added.notes[a.label] = a.notes;

                        for (int i = 0; i < m.kitPads.size() - 1; ++i)
                            for (auto& [label, has] : m.kitPads.getReference (i).notes)
                                for (const auto note : a.notes)
                                    has.removeAllInstancesOf (note);
                    }
    }

    noteDrumSettings (m, superior::read (*m.processor()));
    dirty = true;   // saved with the band
    return {};
}

String Engine::moveKitPad (Member& m, int index, int box)
{
    if (! isPositiveAndBelow (index, m.kitPads.size()))
        return "That pad is no longer in your kit.";

    const auto text = syncDrumSettings (m);

    if (text.isEmpty())
        return "Live Room could not read Superior Drummer's settings.";

    const auto position = placeOf (text, box);

    if (position.isEmpty())
        return "That place is not in the kit.";

    if (const auto there = padAtBox (m, superior::describe (text), box); there >= 0 && there != index)
        return m.kitPads.getReference (there).name + " already stands there. Move or remove it first.";

    const auto was = m.kitPads.getReference (index).position;
    m.kitPads.getReference (index).position = position;
    const auto changed = withKitPads (m, text);

    if (changed != text)
        if (const auto failed = writeDrumSettings (m, text, changed); failed.isNotEmpty())
        {
            m.kitPads.getReference (index).position = was;
            return failed;
        }

    noteDrumSettings (m, superior::read (*m.processor()));
    dirty = true;
    return {};
}

String Engine::removeKitPad (Member& m, int index)
{
    if (! isPositiveAndBelow (index, m.kitPads.size()))
        return "That pad is no longer in your kit.";

    m.kitPads.remove (index);
    dirty = true;
    return {};
}

void Engine::kitPadNotesSet (Member& m, int box, const String& padName)
{
    if (m.kitPads.isEmpty() || m.processor() == nullptr)
        return;

    const auto text = superior::read (*m.processor());
    const auto standingThere = padAtBox (m, superior::describe (text), box);
    String label;
    Array<int> notes;

    for (const auto& map : superior::mapping (text))
        if (map.box == box)
            for (const auto& a : map.pads)
                if (a.pad == padName)
                {
                    label = a.label;
                    notes = a.notes;
                }

    for (int i = 0; i < m.kitPads.size(); ++i)
    {
        auto& pad = m.kitPads.getReference (i);

        for (auto& [l, has] : pad.notes)
            for (const auto note : notes)
                has.removeAllInstancesOf (note);   // (taken from wherever they were)

        if (i == standingThere && label.isNotEmpty())
            pad.notes[label] = notes;
    }

    dirty = true;
}

void Engine::drumChosen (Member& m, const String& textBefore, int box, const String& drum)
{
    for (const auto& piece : superior::describe (textBefore).pieces)
        if (piece.box == box && drum.isNotEmpty())
        {
            m.drumAt[piece.library + "|" + piece.position] = drum;
            dirty = true;

            // the pad that stands there is now that kind of cymbal
            if (const auto there = padAtBox (m, superior::describe (textBefore), box); there >= 0)
                if (auto& pad = m.kitPads.getReference (there); pad.type.isNotEmpty())
                    for (const auto& choice : superior::choicesFor (piece))
                        if (choice.drum == drum && Member::cymbalType (choice.name).isNotEmpty())
                            pad.type = Member::cymbalType (choice.name);
        }
}

String Engine::syncDrumSettings (Member& m, bool loaded)
{
    auto* processor = m.processor();

    if (processor == nullptr || ! isSuperior (m))
        return {};

    auto text = superior::read (*processor);

    if (text.isEmpty())
        return {};

    // Another kit than last time (or settings Live Room has just loaded): first the player's own pads go back to their
    // places, so that the curves below find each note where it now is.
    if (! m.kitPads.isEmpty())
        if (const auto now = superior::describe (text); loaded || m.seenPreset != now.preset + "|" + now.library)
            if (const auto placed = withKitPads (m, text); placed != text)
            {
                writeDrumSettings (m, text, placed);
                text = superior::read (*processor);
            }

    const auto kit = superior::describe (text);
    const auto drums = drumsIn (kit);
    auto changed = text;
    auto copied = false;
    String problem;

    for (const auto& map : superior::mapping (text))
    {
        const auto drum = drums.find (map.box);
        const auto notes = hitNotesOf (map);

        if (drum == drums.end() || notes.isEmpty())
            continue;

        const auto seen = m.seenDrums.find (map.box);

        if (! loaded && seen != m.seenDrums.end() && seen->second.drum == drum->second)
        {
            // The same drum as last time: a curve that has changed since was changed inside the plugin. Into the copy.
            if (seen->second.curves != padCurvesText (map))
                for (const auto& pad : map.pads)
                    if (! pad.isControl())
                    {
                        const auto curve = curveOfPad (pad);

                        for (const auto note : pad.notes)
                            if (isPositiveAndBelow (note, 128))
                            {
                                if (curve.isEmpty())   m.velocityCurves.erase (note);
                                else                   m.velocityCurves[note] = curve;
                            }

                        copied = true;
                    }

            continue;
        }

        // Another drum here than last time (or the first look, or settings just loaded): the copy goes into the plugin,
        // if it has anything for these notes and the pads don't already have it.
        const auto kept = keptCurve (m, notes);

        if (kept.isEmpty())
            continue;

        auto differs = false;

        for (const auto& pad : map.pads)
            if (! pad.isControl())
                if (const auto own = keptCurve (m, pad.notes); ! own.isEmpty() && ! sameVelocityCurve (own, curveOfPad (pad)))
                    differs = true;

        if (differs)
        {
            Array<Point<float>> points;

            for (const auto& p : kept)
                points.add ({ (float) p.x, (float) p.y });

            if (const auto next = superior::withCurve (changed, map.box, points, problem); next.isNotEmpty())
                changed = next;
        }
    }

    // The hi-hat: where each of its sounds begins, kept for each number of sounds a kit's hi-hat has had.
    const auto hat = hatNotesIn (text, {});
    const auto hatDrum = hatIn (kit);

    if (! hat.starts.isEmpty())
    {
        const auto count = hat.starts.size() + 1;
        const auto kept = m.hatPedal.positions.find (count);

        if (! loaded && m.seenHat == hatDrum && m.seenHatStarts.size() == hat.starts.size())
        {
            if (m.seenHatStarts != hat.starts)   // (set in the plugin: its own calibration, say)
            {
                m.hatPedal.positions[count] = hat.starts;
                copied = true;
            }
        }
        else if (kept == m.hatPedal.positions.end())
        {
            m.hatPedal.positions[count] = hat.starts;   // none kept yet for a hi-hat like this: what the plugin has is the copy
            copied = true;
        }
        else if (kept->second != hat.starts)
        {
            if (const auto next = superior::withPedalStarts (changed, kept->second, problem); next.isNotEmpty())
                changed = next;
        }
    }

    if (changed != text)
    {
        writeDrumSettings (m, text, changed);
        text = superior::read (*processor);
    }

    noteDrumSettings (m, text);

    if (copied)
        dirty = true;   // saved with the band

    return text;
}

String Engine::setDrumCurve (Member& m, int box, const Array<Point<double>>& points)
{
    if (! soundVelocityCurve (points))
        return "That is not a curve Live Room can use.";

    const auto text = syncDrumSettings (m);   // (first, so that nothing changed inside the plugin is lost)

    if (text.isEmpty())
        return "Live Room could not read Superior Drummer's settings.";

    Array<Point<float>> shape;

    for (const auto& p : points)
        shape.add ({ (float) p.x, (float) p.y });

    String problem;
    const auto changed = superior::withCurve (text, box, shape, problem);

    if (problem.isNotEmpty() || changed.isEmpty())
        return problem.isNotEmpty() ? problem : String ("That drum is no longer in the kit.");

    if (changed != text)
        if (const auto failed = writeDrumSettings (m, text, changed); failed.isNotEmpty())
            return failed;

    // The copy: the notes that drum has in this kit, or (the whole kit) every note there is, so that it holds for any kit.
    Array<int> notes;

    if (box < 0)
        for (int note = 0; note < 128; ++note)
            notes.add (note);
    else
        for (const auto& map : superior::mapping (text))
            if (map.box == box)
                notes = hitNotesOf (map);

    const auto straight = points.size() == 2 && std::abs (points[0].y) < 0.0005 && std::abs (points[1].y - 1.0) < 0.0005;

    for (const auto note : notes)
    {
        if (straight)   m.velocityCurves.erase (note);
        else            m.velocityCurves[note] = points;
    }

    noteDrumSettings (m, superior::read (*m.processor()));
    dirty = true;   // saved with the band
    return {};
}

String Engine::setHatStarts (Member& m, const Array<int>* positions)
{
    const auto text = syncDrumSettings (m);

    if (text.isEmpty())
        return "Live Room could not read Superior Drummer's settings.";

    const auto own = m.hatNotes.starts;

    if (own.isEmpty())
        return "This kit doesn't say where its hi-hat sounds begin, so they can't be set here.";

    if (positions != nullptr && positions->size() != own.size())
        return "There is one pedal number for each sound after the first, from 0 to 127, and none lower than the one before.";

    // (none: back to where the kit begins them before anything is set)
    String problem;
    const auto changed = superior::withPedalStarts (text, positions != nullptr ? *positions : Array<int>(), problem, positions == nullptr);

    if (problem.isNotEmpty() || changed.isEmpty())
        return problem.isNotEmpty() ? problem : String ("This kit's hi-hat can't be set here.");

    const auto wanted = hatNotesIn (changed, {}).starts;

    if (changed != text)
        if (const auto failed = writeDrumSettings (m, text, changed); failed.isNotEmpty())
            return failed;

    m.hatPedal.positions[own.size() + 1] = wanted;
    noteDrumSettings (m, superior::read (*m.processor()));
    dirty = true;   // saved with the band
    return {};
}

/*  The table the member's feed passes notes and the pedal through (see studio::HatPedalTable), or none when
    there is nothing to change: the settings as they come, or a plugin that isn't Superior Drummer.
*/
void Engine::rebuildHatPedalTable (Member& m)
{
    auto* feed = m.feedNode != nullptr ? dynamic_cast<studio::MemberFeed*> (m.feedNode->getProcessor()) : nullptr;

    if (feed == nullptr)
        return;

    const auto& pedal = m.hatPedal;
    const auto& notes = m.hatNotes;
    const auto drums = m.plugin && isSuperior (m);

    if (drums)
        drumHits.pedalController = notes.controller;
        hatTrace.controller = notes.controller;   // (the phone shows where the foot is)

    const auto follows = drums && pedal.follow && (notes.tipTrigger >= 0 || notes.edgeTrigger >= 0);
    if (! follows)
    {
        feed->setHatPedalTable (timeline, nullptr);
        return;
    }

    auto table = std::make_shared<studio::HatPedalTable>();
    table->controller = notes.controller;

    for (int i = 0; i < 128; ++i)
    {
        table->note[i] = (uint8) i;
        table->position[i] = (uint8) i;
    }

    if (follows)
    {
        // (a note that plays something else as well keeps its place only if it is a hi-hat note here: the kit's
        // own list decides, and the trigger notes themselves and the pedal's are never in it)
        if (notes.tipTrigger >= 0)
            for (const auto note : notes.tip)
                table->note[note] = (uint8) notes.tipTrigger;

        if (notes.edgeTrigger >= 0)
            for (const auto note : notes.edge)
                table->note[note] = (uint8) notes.edgeTrigger;
    }

    feed->setHatPedalTable (timeline, table);
}

/*  The table the member's feed looks each hit up in. It is made from the notes and their curves alone: which
    drum a note plays in the plugin's present kit has nothing to do with it, so there is nothing to do when the
    kit changes and the plugin's settings are never read for this.
*/
void Engine::rebuildVelocityTable (Member& m)
{
    auto* feed = m.feedNode != nullptr ? dynamic_cast<studio::MemberFeed*> (m.feedNode->getProcessor()) : nullptr;

    if (feed == nullptr)
        return;

    if (m.velocityCurves.empty() || isSuperior (m))   // (Superior Drummer applies its curves itself: see syncDrumSettings)
    {
        feed->setVelocityTable (timeline, nullptr);   // every hit passes as it came, and nothing is looked at
        return;
    }

    auto table = std::make_shared<studio::VelocityTable>();

    for (int note = 0; note < 128; ++note)
        for (int velocity = 0; velocity < 128; ++velocity)
            table->out[note][velocity] = (uint8) velocity;

    for (const auto& [note, points] : m.velocityCurves)
        fillVelocityRow (table->out[note], points);

    feed->setVelocityTable (timeline, table);
}

//==============================================================================
/*  Earlier versions kept a drummer's velocity curves and hi-hat positions themselves and applied them before the
    plugin. With Superior Drummer they are now the plugin's own (see syncDrumSettings), so what a stored band
    (session.xml) or the library of saved members kept for a Superior Drummer member is dropped, once, when it is
    read at launch: the plugin's settings are left exactly as stored, and the copy starts again from them. The file
    is copied beside itself first, as "<name>.before-velocity3". Returns true if anything was changed.
*/
bool Engine::bringStoredVelocityUpToDate (XmlElement& root, const File& file)
{
    if (root.getIntAttribute ("velocityForm") >= 3)
        return false;

    const auto before = root.toString();

    const std::function<void (XmlElement&)> visit = [&visit] (XmlElement& e)
    {
        if (e.hasTagName ("Member"))
        {
            auto* plugin = e.getChildByName ("PLUGIN");

            if (plugin != nullptr && plugin->getStringAttribute ("name").containsIgnoreCase ("Superior Drummer"))
            {
                while (auto* curve = e.getChildByName ("Velocity"))
                    e.removeChildElement (curve, true);

                if (auto* pedal = e.getChildByName ("HatPedal"))
                {
                    pedal->deleteAllChildElements();
                    pedal->removeAttribute ("openAt");
                    pedal->removeAttribute ("closedAt");
                }
            }

            e.removeAttribute ("velocityImported");
            return;
        }

        for (auto* child : e.getChildIterator())
            visit (*child);
    };

    visit (root);
    const auto changed = root.toString() != before;
    root.setAttribute ("velocityForm", 3);   // (written with the next ordinary save if nothing needed putting right)

    if (! changed)
        return false;

    if (file.existsAsFile())
        if (const auto copy = file.getSiblingFile (file.getFileName() + ".before-velocity3"); ! copy.existsAsFile())
            file.copyFileTo (copy);

    return true;
}
