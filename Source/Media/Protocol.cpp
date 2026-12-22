#include "Media.h"

#include <iostream>
#include <mutex>
#include <thread>

/*  The helper's side of the job protocol (appendix A 4.1): lines out, lines in, and the journal.
*/
namespace media
{
void fail (const String& code, const String& detail, const juce::NamedValueSet& more)
{
    throw Fail { code, detail, more };
}

var object (std::initializer_list<std::pair<const char*, var>> pairs)
{
    auto* made = new juce::DynamicObject();

    for (auto& pair : pairs)
        made->setProperty (pair.first, pair.second);

    return var (made);
}

void set (var& target, const String& name, const var& value)
{
    if (auto* o = target.getDynamicObject())
        o->setProperty (name, value);
}

void sayLine (const var& line)
{
    static std::mutex one;
    const auto text = juce::JSON::toString (line, true).toStdString();
    const std::lock_guard<std::mutex> lock (one);
    std::fwrite (text.data(), 1, text.size(), stdout);
    std::fputc ('\n', stdout);
    std::fflush (stdout);
}

var numberOrNull (double value)
{
    return std::isfinite (value) ? var (value) : var();
}

var decibels (double linear)
{
    return linear > 0.0 ? var (20.0 * std::log10 (linear)) : var();
}

//==============================================================================
Control& Control::get()
{
    static Control one;
    return one;
}

void Control::listen()
{
    std::thread ([this]
    {
        std::string line;

        while (std::getline (std::cin, line))
        {
            const auto word = String (line).trim();

            if (word == "pause")        pauseAsked = true;
            else if (word == "resume")  pauseAsked = false;
            else if (word == "cancel")  cancelAsked = true;
        }

        // The end of stdin: the app has gone (quit, crashed or was killed). Nothing is tidied: the journal and the
        // finished stages stay as they are for "Carry on", and whole files are only ever put in place by a rename.
        std::_Exit (3);
    }).detach();
}

void Control::checkpoint()
{
    auto waiting = false;
    const auto began = juce::Time::getMillisecondCounterHiRes();

    for (;;)
    {
        if (cancelAsked)
            fail ("cancelled");

        const auto memory = memoryLevel.load();

        if (memory >= 4)
            fail ("outOfMemory", "the system says memory is critical");

        if (! pauseAsked && memory < 2)
            break;

        if (! waiting)
        {
            waiting = true;
            sayLine (object ({ { "event", "paused" }, { "why", pauseAsked ? "asked" : "memory" } }));
        }

        juce::Thread::sleep (50);
    }

    if (waiting)
    {
        pausedSeconds += (juce::Time::getMillisecondCounterHiRes() - began) / 1000.0;
        sayLine (object ({ { "event", "resumed" } }));
    }
}

//==============================================================================
void Progress::plan (const std::vector<std::pair<String, double>>& stagesAndWeights, int firstToRun)
{
    stages = stagesAndWeights;
    total = 0.0;
    before = 0.0;

    for (int i = 0; i < (int) stages.size(); ++i)
    {
        total += stages[(size_t) i].second;

        if (i < firstToRun)
            before += stages[(size_t) i].second;
    }

    total = juce::jmax (total, 1.0e-9);
    startedOverall = before / total;
    startTime = juce::Time::getMillisecondCounterHiRes() / 1000.0;
}

double Progress::secondsRunning() const
{
    return juce::Time::getMillisecondCounterHiRes() / 1000.0 - startTime - Control::get().pausedSeconds;
}

void Progress::begin (const String& stage)
{
    now = stage;
    weight = 0.0;
    before = 0.0;

    for (auto& s : stages)
    {
        if (s.first == stage)
        {
            weight = s.second;
            break;
        }

        before += s.second;
    }

    lastLine = 0.0;
    line (0.0);
}

void Progress::update (double done)
{
    const auto t = juce::Time::getMillisecondCounterHiRes();

    if (t - lastLine >= 250.0)
        line (juce::jlimit (0.0, 1.0, done));
}

void Progress::end()
{
    line (1.0);
    sayLine (object ({ { "event", "stageDone" }, { "stage", now } }));
}

void Progress::line (double done)
{
    lastLine = juce::Time::getMillisecondCounterHiRes();
    const auto overall = juce::jlimit (0.0, 1.0, (before + weight * done) / total);
    auto message = object ({ { "stage", now }, { "done", done }, { "overall", overall } });

    // The time left, from what this run has done so far; said once there is enough to go by.
    const auto ran = secondsRunning();
    const auto gained = overall - startedOverall;
    set (message, "eta", ran >= 5.0 && gained > 0.02 ? var (juce::roundToInt (ran * (1.0 - overall) / gained)) : var());
    sayLine (message);
}

//==============================================================================
void Journal::open (const File& journalFile)
{
    file = journalFile;
    lines.clear();
    StringArray text;
    file.readLines (text);

    for (auto& t : text)
    {
        // (a last line cut off by a kill is no line)
        const auto parsed = juce::JSON::parse (t);

        if (parsed.isObject() && parsed["stage"].isString())
            lines.push_back ({ parsed["stage"].toString(), parsed["facts"] });
    }
}

bool Journal::has (const String& stage) const
{
    for (auto& l : lines)
        if (l.first == stage)
            return true;

    return false;
}

var Journal::facts (const String& stage) const
{
    for (auto& l : lines)
        if (l.first == stage)
            return l.second;

    return {};
}

void Journal::add (const String& stage, const var& facts)
{
    lines.push_back ({ stage, facts });
    juce::FileOutputStream out (file);

    if (! out.openedOk())
        fail ("internal", "the journal cannot be written: " + file.getFullPathName());

    out.writeText (juce::JSON::toString (object ({ { "stage", stage }, { "facts", facts } }), true) + "\n", false, false, nullptr);
    out.flush();
}

void Journal::forgetFrom (const String& stage, const StringArray& order)
{
    const auto from = order.indexOf (stage);

    if (from < 0)
        return;

    for (auto i = lines.size(); i-- > 0;)
        if (order.indexOf (lines[i].first) >= from)
            lines.erase (lines.begin() + (std::ptrdiff_t) i);

    rewrite();
}

void Journal::rewrite()
{
    if (lines.empty())   // (a job that has finished nothing has no journal: a refusal before the start leaves no file)
    {
        file.deleteFile();
        return;
    }

    String text;

    for (auto& l : lines)
        text << juce::JSON::toString (object ({ { "stage", l.first }, { "facts", l.second } }), true) << "\n";

    const auto temp = tempOf (file);
    temp.replaceWithText (text, false, false, "\n");
    renameOver (temp, file);
}
}
