// Neural Amp Modeler, built in: the hold (docs/nam-plan.md 5d 15, "The hold", P4a item 6). A program of its own, built
// and run by Tests/amp_hold.py from Source/Amp.cpp and this file with Core's and JUCE's objects of the test build
// (build-drums), WITHOUT the thread sanitizer: the sanitizer sees nothing in this (every value is an atomic), and a
// one-thread test cannot hold it. No engine, no device, no window, no sound.
//
// What must hold: while a new board is on its way, none of its switches and knobs is heard on the board that is still
// playing. One thread is inside processBlock without a pause, as a device calls it. This one is the message thread:
// before each change the board is {Boost, Slow, Unity} with Unity's Level at 10 (12 dB up on a pedal that changes
// nothing), and it is changed for a board of three other pedals. Unity's place then goes to one of those, with its
// Level at rest: if that reached the board that is still playing, its level would fall, by the whole 12 dB. So from
// the moment the change is asked for until the dip begins, the level of each block must stay where it was.
//
// "Slow" is a pedal whose model takes most of a piece's time (the made-up A1 standard shape), standing before Unity:
// the audio thread is then, most of the time, between the start of a piece and the moment Unity's stage runs, which
// is where a count read first and a knob read afterwards could let a new board's knob through. It makes the test
// meet that moment in most changes and not in one of a hundred (the amp as it was before the review: see amp_hold.py).
//
//   amp_hold <made> <changes>      (made: Tests/amp_models.py's folder, with pedals/ in it)
#include "../Source/Amp.h"

#include <atomic>
#include <iostream>
#include <thread>

// (the amp's page, Source/AmpPage.cpp, is not linked: there is no window here)
AudioProcessorEditor* amp::Processor::createEditor()   { return nullptr; }

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::cerr << "amp_hold <made> <changes>" << std::endl;
        return 2;
    }

    const ScopedJuceInitialiser_GUI juce;
    const File made { String (argv[1]) };
    const auto wanted = String (argv[2]).getIntValue();
    const auto home = made.getSiblingFile ("hold");   // (a folder of its own: a library keeps its pedals beside its folder)
    home.deleteRecursively();
    amp::Library library (home.getChildFile ("library"));
    library.setRoomLimitForTest (1.0e9);
    const auto pedals = made.getChildFile ("pedals");
    amp::PedalLook plain;
    plain.name = "Unity";
    const auto unity = library.addPedalNow (pedals.getChildFile ("unity.nam"), plain);
    amp::PedalLook full;
    full.drive = full.tone = full.blend = true;
    full.name = "A";
    const auto pa = library.addPedalNow (pedals.getChildFile ("a2_1.nam"), full);
    full.name = "B";
    const auto pb = library.addPedalNow (pedals.getChildFile ("a2_2.nam"), full);
    full.name = "C";
    const auto pc = library.addPedalNow (pedals.getChildFile ("a2_3.nam"), full);
    plain.name = "Slow";
    const auto slow = library.addPedalNow (made.getChildFile ("a1_standard.nam"), plain);

    if (! (unity.ok && pa.ok && pb.ok && pc.ok && slow.ok))
    {
        std::cout << "HOLD could not add the pedals: " << unity.error << " " << pa.error << " " << pb.error << " " << pc.error << " " << slow.error << std::endl;
        return 3;
    }

    amp::Processor p (library);
    p.setRateAndBufferSizeDetails (48000.0, 64);
    p.prepareToPlay (48000.0, 64);

    std::atomic<bool> stop { false }, armed { false };
    std::atomic<int> dipsAtArm { 0 };
    std::atomic<float> lowest { 1.0f }, last { 0.0f };
    std::atomic<int64> blocks { 0 }, notNumbers { 0 };

    // The audio thread: a tone, block after block with no pause. The lowest block's peak is kept while armed and while
    // no dip has begun since (the dip is counted at the start of the block in which its fade begins).
    std::thread audio ([&]
    {
        AudioBuffer<float> buffer (1, 64);
        MidiBuffer midi;
        int n = 0;

        while (! stop.load())
        {
            auto* d = buffer.getWritePointer (0);

            for (int i = 0; i < 64; ++i, ++n)
                d[i] = 0.01f * (float) std::sin (MathConstants<double>::twoPi * (double) (n % 16) / 16.0);

            p.processBlock (buffer, midi);
            auto peak = 0.0f;

            for (int i = 0; i < 64; ++i)
            {
                if (! std::isfinite (d[i]))
                    notNumbers.fetch_add (1);

                peak = jmax (peak, std::abs (d[i]));
            }

            last.store (peak);
            blocks.fetch_add (1);

            if (armed.load() && p.dipsDone() == dipsAtArm.load() && peak < lowest.load())
                lowest.store (peak);
        }
    });

    // (nothing on its way, and the dip that took what arrived over: 10 ms down, 10 ms up)
    const auto settle = [&p]
    {
        const auto start = Time::getMillisecondCounter();

        while (p.isLoading() && Time::getMillisecondCounter() - start < 20000)
            Thread::sleep (1);

        Thread::sleep (30);
        return ! p.isLoading();
    };
    const auto levelOf = [&p, &unity] (float value)
    {
        for (const auto& e : p.board())
            if (e.id == unity.pedal.id && e.level != nullptr)
                e.level->setValueNotifyingHost (e.level->convertTo0to1 (value));
    };

    for (auto* q : p.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (q); r != nullptr && r->getParameterID() == "gateOn")
            r->setValueNotifyingHost (0.0f);

    // What the board {Boost, Slow, Unity} gives with Unity's Level at rest: Level 10 is 12 dB over that.
    p.setAmpSound ({});
    p.setBoard ({ amp::boostId, slow.pedal.id, unity.pedal.id });
    settle();
    Thread::sleep (100);
    const auto atRest = last.load();

    int done = 0, leaked = 0, notSteady = 0, unsettled = 0;
    auto worst = 1.0f, steadyLast = 0.0f;
    Random random (5);

    for (int attempt = 0; done < wanted && attempt < 2 * wanted; ++attempt)
    {
        // The board that plays: Unity new on it, its Level put to 10 before the board is taken, so that it starts there.
        p.setBoard ({ amp::boostId, slow.pedal.id, unity.pedal.id });
        levelOf (10.0f);
        unsettled += settle() ? 0 : 1;

        // Awake and busy for a moment of no fixed length before the change, not asleep: a thread that has just woken
        // takes many times longer from the count to the parameters it writes after it, and the moment that matters
        // (both inside one piece of the audio thread's) is then never met. Found by trying: asleep until the change,
        // the amp as it was before the review passed this test a thousand times out of a thousand.
        for (const auto until = Time::getHighResolutionTicks() + Time::secondsToHighResolutionTicks (0.0005 + 0.001 * random.nextDouble()); Time::getHighResolutionTicks() < until;)
            levelOf (10.0f);

        const auto steady = last.load();

        if (steady < 3.9f * atRest)   // (not at +12 dB: this change says nothing, and is not counted)
        {
            ++notSteady;
            p.setBoard ({ amp::boostId });
            settle();
            continue;
        }

        steadyLast = steady;
        lowest.store (1.0f);
        dipsAtArm.store (p.dipsDone());
        armed.store (true);
        p.setBoard ({ amp::boostId, pa.pedal.id, pb.pedal.id, pc.pedal.id });
        unsettled += settle() ? 0 : 1;
        armed.store (false);
        const auto low = jmin (1.0f, lowest.load() / steady);
        ++done;

        if (low < 0.9f)
            ++leaked;

        worst = jmin (worst, low);
    }

    stop.store (true);
    audio.join();
    p.releaseResources();
    std::cout << "HOLD changes " << done << " leaked " << leaked << " lowest " << String (worst, 5) << " atRest " << String (atRest, 5) << " steady " << String (steadyLast, 5)
              << " notSteady " << notSteady << " unsettled " << unsettled << " blocks " << blocks.load() << " notNumbers " << notNumbers.load()
              << " dips " << p.dipsDone() << " boards " << p.boardsTaken() << " passedBy " << p.boardsPassedBy() << " badBlocks " << p.badBlocks() << std::endl;
    return 0;
}
