// Neural Amp Modeler, built in, under the thread sanitizer (docs/nam-plan.md 5d 11; docs/realtime-rules.md).
// A program of its own, built and run by Tests/amp_tsan.py from Source/Amp.cpp, Source/AmpTest.cpp and this file,
// with Core's and JUCE's objects of the sanitizer build (build-studio-tsan). No engine, no device, no window, no sound.
//
//   offline <made> <report.json>   amp::runOfflineTests, everything Tests/amp_engine.py drives: the processing thread
//                                  against the loader and against JUCE's convolution thread. Its checks call
//                                  prepareToPlay and processBlock from one thread, so it says nothing of the
//                                  message thread against the audio thread.
//   threads <made> <seconds>       that: one thread inside processBlock without a pause, as a device calls it, while
//                                  this one does what a person, a phone, a scene and the library do: boards put
//                                  together and taken apart, footswitches and knobs, amp sounds, settings read and
//                                  written, a saved pedal changed, deleted and added again, a change of rate.
//
// A sanitizer build is many times slower, so every file would measure too heavy and be refused: the bar is lifted
// (Library::setHeaviestForTest), and the band's room with it. What the checks of `offline` say about time is not
// read here; Tests/amp_engine.py is the test of that. The sanitizer's own report is what this is for.
#include "../Source/Amp.h"

#include <atomic>
#include <iostream>
#include <thread>

// (the amp's page, Source/AmpPage.cpp, is not linked: there is no window here)
AudioProcessorEditor* amp::Processor::createEditor()   { return nullptr; }

namespace
{
constexpr double rate = 48000.0;
constexpr int block = 64;

bool settle (amp::Processor& p)
{
    const auto start = Time::getMillisecondCounter();

    while (p.isLoading())
    {
        Thread::sleep (1);

        if (Time::getMillisecondCounter() - start > 20000)
            return false;
    }

    Thread::sleep (30);   // (the dip that takes what arrived)
    return true;
}

int threads (const File& made, double seconds)
{
    // (a folder of its own: a library keeps its pedals beside its own folder, and `offline` has its library beside `made`)
    const auto home = made.getSiblingFile ("threads");
    home.deleteRecursively();
    amp::Library library (home.getChildFile ("library"));
    library.setRoomLimitForTest (1.0e9);

    const auto a = library.addNow (made.getChildFile ("a2.nam"), "One");
    const auto b = library.addNow (made.getChildFile ("a2b.nam"), "Two");
    const auto cab = library.addNow (made.getChildFile ("cab.wav"), "Cab");
    const auto pedals = made.getChildFile ("pedals");
    const auto pedalFile = [&pedals] (const char* name)   { return pedals.getChildFile (String (name) + ".nam"); };
    amp::PedalLook look;
    look.drive = look.tone = look.blend = true;
    look.name = "A";
    const auto pa = library.addPedalNow (pedalFile ("drive_a"), look);
    look.name = "B";
    const auto pb = library.addPedalNow (pedalFile ("drive_b"), look);
    look.name = "C";
    const auto pc = library.addPedalNow (pedalFile ("a2_1"), look);
    look.name = "D";
    const auto pd = library.addPedalNow (pedalFile ("lstm_1"), look);

    if (! (a.ok && b.ok && cab.ok && pa.ok && pb.ok && pc.ok && pd.ok))
    {
        std::cout << "THREADS could not add its files: " << a.error << b.error << cab.error << pa.error << pb.error << pc.error << pd.error << std::endl;
        return 2;
    }

    const String ia = pa.pedal.id, ib = pb.pedal.id, ic = pc.pedal.id;
    auto id = pd.pedal.id;
    amp::Processor p (library), other (library);

    for (auto* q : { &p, &other })
    {
        q->setRateAndBufferSizeDetails (rate, block);
        q->prepareToPlay (rate, block);
    }

    std::atomic<bool> stop { false }, pause { false }, paused { false };
    std::atomic<int> blocks { 0 }, notNumbers { 0 };

    // The audio thread: processBlock on both amps, without a pause but the one a change of rate needs (a host never
    // calls prepareToPlay while it is processing).
    std::thread audio ([&]
    {
        AudioBuffer<float> buffer (2, block);   // (two sides, as the engine hands them: the Doubler's second take is the right)
        MidiBuffer midi;
        int n = 0;

        while (! stop.load())
        {
            if (pause.load())
            {
                paused.store (true);
                std::this_thread::yield();
                continue;
            }

            paused.store (false);

            for (auto* q : { &p, &other })
            {
                auto* d = buffer.getWritePointer (0);

                for (int i = 0; i < block; ++i, ++n)
                    d[i] = 0.1f * (float) std::sin (MathConstants<double>::twoPi * (double) (n % 200) / 200.0);

                q->processBlock (buffer, midi);

                const auto* right = buffer.getReadPointer (1);

                for (int i = 0; i < block; ++i)
                    if (! std::isfinite (d[i]) || ! std::isfinite (right[i]))
                        notNumbers.fetch_add (1);
            }

            blocks.fetch_add (1);
        }
    });

    Random random (7);
    const auto knobs = [&random] (amp::Processor& q)
    {
        for (auto* parameter : q.getParameters())
            if (random.nextInt (3) == 0)
                parameter->setValueNotifyingHost (random.nextFloat());
    };
    const auto boards = [&] () -> std::vector<StringArray>
    {
        return { { amp::boostId, ia }, { ia, amp::boostId, ib }, { ib, ia }, { ia, ib, ic, amp::boostId }, { amp::boostId },
                 { id, amp::boostId, ic, ia }, {}, { ic }, { amp::boostId, id, ib, ia } };
    };

    MemoryBlock kept, keptOther;
    const auto start = Time::getMillisecondCounter();
    int rounds = 0, refused = 0, unsettled = 0;

    while ((double) (Time::getMillisecondCounter() - start) < seconds * 1000.0)
    {
        const auto all = boards();
        const auto& one = all[(size_t) rounds % all.size()];
        const auto& two = all[(size_t) (rounds * 5 + 3) % all.size()];

        refused += p.setBoard (one).ok ? 0 : 1;
        knobs (p);                                      // (footswitches and knobs straight after: the board is still on its way)
        other.setBoard (two);
        Thread::sleep (random.nextInt (12));
        knobs (other);

        switch (rounds % 8)
        {
            case 0:  p.setAmpSound ((rounds / 8) % 2 == 0 ? a.sound.id : b.sound.id); p.setBoard (two); break;   // an amp sound and a board together
            case 1:  for (int k = 0; k < 20; ++k) p.setBoard (all[(size_t) k % all.size()]); break;              // twenty requests at once
            case 2:  p.getStateInformation (kept); other.getStateInformation (keptOther); break;
            case 3:  if (kept.getSize() > 0) { other.setStateInformation (kept.getData(), (int) kept.getSize()); p.setStateInformation (keptOther.getData(), (int) keptOther.getSize()); } break;   // a scene
            case 4:  p.setCab ((rounds / 8) % 2 == 0 ? cab.sound.id : String()); look.name = "A" + String (rounds); look.blend = ! look.blend; library.updatePedal (ia, look); break;
            case 5:  library.removePedal (id); break;   // (a saved pedal deleted: both boards lose it)
            case 6:
            {
                look.name = "D";
                const auto again = library.addPedalNow (pedalFile ("lstm_1"), look);   // (and added again: boards that still name it are mended)
                id = again.ok ? again.pedal.id : id;
                break;
            }
            default:
                if (rounds % 32 == 7)   // a device at another rate, and back
                {
                    pause.store (true);

                    while (! paused.load())
                        std::this_thread::yield();

                    for (auto* q : { &p, &other })
                    {
                        q->prepareToPlay (44100.0, block);
                        q->prepareToPlay (rate, block);
                    }

                    pause.store (false);
                }
                break;
        }

        (void) p.board();
        (void) p.status();
        (void) p.doubled();              // (the Doubler's switch and Spread are among the knobs thrown above; what the
        (void) p.doublerAttacks();       //  audio thread says of it is read here as the test copy's /amps reads it)
        (void) p.doublerTurns();
        (void) p.doublerDistanceMs();
        (void) library.room();
        (void) library.pedalUsers (ia);

        if (rounds % 3 == 0)
            unsettled += settle (p) && settle (other) ? 0 : 1;
        else
            Thread::sleep (random.nextInt (25));

        ++rounds;
    }

    p.setBoard ({ amp::boostId });
    other.setBoard ({ amp::boostId });
    unsettled += settle (p) && settle (other) ? 0 : 1;
    stop.store (true);
    audio.join();

    const auto bad = p.badBlocks() + other.badBlocks();

    for (auto* q : { &p, &other })
        q->releaseResources();

    std::cout << "THREADS rounds " << rounds << " blocks " << blocks.load() << " refused " << refused << " unsettled " << unsettled
              << " notNumbers " << notNumbers.load() << " badBlocks " << bad << " dips " << p.dipsDone() + other.dipsDone()
              << " boards " << p.boardsTaken() + other.boardsTaken() << std::endl;
    return unsettled == 0 && notNumbers.load() == 0 ? 0 : 3;
}
}

int main (int argc, char** argv)
{
    if (argc < 4)
        return 1;

    const ScopedJuceInitialiser_GUI juce;
    amp::Library::setHeaviestForTest (1.0e9);
    const String what (argv[1]);
    const File made { String (argv[2]) };

    if (what == "offline")
    {
        const auto problem = amp::runOfflineTests (made.getParentDirectory(), File (String (argv[3])));
        std::cout << (problem.isEmpty() ? String ("AMP done") : "AMP " + problem) << std::endl;
        return problem.isEmpty() ? 0 : 2;
    }

    if (what == "threads")
        return threads (made, String (argv[3]).getDoubleValue());

    return 1;
}
