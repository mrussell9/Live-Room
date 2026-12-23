#include "DrumChart.h"

#include <algorithm>
#include <map>
#include <set>

namespace studio::drumchart
{
namespace
{
enum Note { kick = 36, snare = 38, hihat = 42, ride = 51, crash = 49, crash2 = 57, tomYellow = 48, tomBlue = 45, tomGreen = 43 };
constexpr int normal = 96, accent = 120, ghost = 50;

std::map<String, String> readIni (const File& file)
{
    std::map<String, String> values;

    for (auto line : StringArray::fromLines (file.loadFileAsString()))
    {
        line = line.trim();

        if (line.startsWithChar ('[') || line.startsWithChar (';') || ! line.containsChar ('='))
            continue;

        values[line.upToFirstOccurrenceOf ("=", false, false).trim().toLowerCase()] = line.fromFirstOccurrenceOf ("=", false, false).trim();
    }

    return values;
}

/** a .chart's sections: name -> its lines */
std::map<String, StringArray> sections (const String& text)
{
    std::map<String, StringArray> out;
    String name;
    bool inside = false;

    for (auto line : StringArray::fromLines (text.removeCharacters (String::charToString (0xfeff))))
    {
        line = line.trim();

        if (line.startsWithChar ('[') && line.endsWithChar (']'))
            name = line.substring (1, line.length() - 1);
        else if (line == "{")
            inside = true;
        else if (line == "}")
            inside = false;
        else if (inside && line.isNotEmpty())
            out[name].add (line);
    }

    return out;
}

struct TempoMap
{
    std::vector<std::pair<int64, double>> changes;   // (tick, beats a minute), the first at tick 0
    double resolution = 192.0;

    double seconds (int64 tick) const
    {
        double s = 0.0;

        for (size_t i = 0; i < changes.size(); ++i)
        {
            const auto at = changes[i].first;
            const auto bpm = changes[i].second;

            if (i + 1 == changes.size() || tick < changes[i + 1].first)
                return s + (double) (tick - at) / resolution * 60.0 / bpm;

            s += (double) (changes[i + 1].first - at) / resolution * 60.0 / bpm;
        }

        return s;
    }
};

std::vector<Hit> readDotChart (const File& file, double delay, String& problem)
{
    auto s = sections (file.loadFileAsString());
    TempoMap tempo;
    double offset = 0.0;

    for (const auto& line : s["Song"])
    {
        const auto key = line.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto value = line.fromFirstOccurrenceOf ("=", false, false).trim().unquoted();

        if (key == "Resolution" && value.getDoubleValue() > 0.0)  tempo.resolution = value.getDoubleValue();
        if (key == "Offset")                                     offset = value.getDoubleValue();
    }

    for (const auto& line : s["SyncTrack"])
    {
        auto words = StringArray::fromTokens (line, " =", {});
        words.removeEmptyStrings();

        if (words.size() >= 3 && words[1] == "B" && words[2].getLargeIntValue() > 0)
            tempo.changes.push_back ({ words[0].getLargeIntValue(), (double) words[2].getLargeIntValue() / 1000.0 });
    }

    std::sort (tempo.changes.begin(), tempo.changes.end());

    if (tempo.changes.empty() || tempo.changes.front().first != 0)
        tempo.changes.insert (tempo.changes.begin(), { (int64) 0, 120.0 });

    StringArray lines;

    for (const auto* difficulty : { "Expert", "Hard", "Medium", "Easy" })
        if (! (lines = s[String (difficulty) + "Drums"]).isEmpty())
            break;

    if (lines.isEmpty())
    {
        problem = "The chart has no drum part.";
        return {};
    }

    std::map<int64, std::set<int>> lanes;
    bool cymbalMarks = false;

    for (const auto& line : lines)
    {
        auto words = StringArray::fromTokens (line, " =", {});
        words.removeEmptyStrings();

        if (words.size() >= 3 && words[1] == "N")
        {
            const auto lane = words[2].getIntValue();
            lanes[words[0].getLargeIntValue()].insert (lane);
            cymbalMarks = cymbalMarks || (lane >= 66 && lane <= 68);
        }
    }

    std::vector<Hit> hits;

    for (const auto& [tick, set] : lanes)
    {
        const auto t = tempo.seconds (tick) + offset + delay;
        const auto has = [&set = set] (int lane) { return set.count (lane) > 0; };
        const auto velocity = [&has] (int lane) { return has (34 + lane) ? accent : has (40 + lane) ? ghost : normal; };
        const auto cymbal = [&has, cymbalMarks] (int lane, bool unmarked) { return cymbalMarks ? has (64 + lane) : unmarked; };

        if (has (0) || has (32))  hits.push_back ({ t, kick, velocity (0) });
        if (has (1))              hits.push_back ({ t, snare, velocity (1) });
        if (has (2))              hits.push_back ({ t, cymbal (2, true) ? hihat : tomYellow, velocity (2) });
        if (has (3))              hits.push_back ({ t, cymbal (3, false) ? ride : tomBlue, velocity (3) });
        if (has (4))              hits.push_back ({ t, cymbal (4, true) ? crash : tomGreen, velocity (4) });
        if (has (5))              hits.push_back ({ t, crash, velocity (4) });   // (a five-lane chart's green)
    }

    return hits;
}

std::vector<Hit> readDotMid (const File& file, double delay, String& problem)
{
    MidiFile midi;
    FileInputStream in (file);

    if (! in.openedOk() || ! midi.readFrom (in, true))
    {
        problem = "The chart can't be read.";
        return {};
    }

    midi.convertTimestampTicksToSeconds();   // (through the tempo track)
    const MidiMessageSequence* drums = nullptr;

    for (int i = 0; i < midi.getNumTracks() && drums == nullptr; ++i)
        for (const auto* e : *midi.getTrack (i))
            if (e->message.isTrackNameEvent() && e->message.getTextFromTextMetaEvent().trim().equalsIgnoreCase ("PART DRUMS"))
            {
                drums = midi.getTrack (i);
                break;
            }

    if (drums == nullptr)
    {
        problem = "The chart has no drum part.";
        return {};
    }

    bool dynamics = false;
    std::array<bool, 3> tom {};   // yellow, blue, green held as toms
    std::vector<Hit> hits;

    // (marks first at a moment, then notes: a tom mark that starts with a note covers it)
    std::vector<const MidiMessage*> events;

    for (const auto* e : *drums)
        events.push_back (&e->message);

    std::stable_sort (events.begin(), events.end(), [] (const MidiMessage* a, const MidiMessage* b)
    {
        const auto mark = [] (const MidiMessage* m) { return (m->isNoteOnOrOff() && m->getNoteNumber() >= 110 && m->getNoteNumber() <= 112) || m->isTextMetaEvent(); };
        return a->getTimeStamp() < b->getTimeStamp() || (a->getTimeStamp() == b->getTimeStamp() && mark (a) && ! mark (b));
    });

    for (const auto* m : events)
    {
        if (m->isTextMetaEvent() && m->getTextFromTextMetaEvent().contains ("ENABLE_CHART_DYNAMICS"))
            dynamics = true;

        if (! m->isNoteOnOrOff())
            continue;

        const auto n = m->getNoteNumber();

        if (n >= 110 && n <= 112)
        {
            tom[(size_t) (n - 110)] = m->isNoteOn();
            continue;
        }

        if (! m->isNoteOn() || n < 95 || n > 100)
            continue;

        const auto v = m->getVelocity();
        const auto velocity = ! dynamics ? normal : v >= 127 ? accent : v <= 1 ? ghost : normal;
        const auto t = m->getTimeStamp() + delay;

        switch (n)
        {
            case 95: case 96: hits.push_back ({ t, kick, velocity }); break;
            case 97:          hits.push_back ({ t, snare, velocity }); break;
            case 98:          hits.push_back ({ t, tom[0] ? tomYellow : hihat, velocity }); break;
            case 99:          hits.push_back ({ t, tom[1] ? tomBlue : ride, velocity }); break;
            case 100:         hits.push_back ({ t, tom[2] ? tomGreen : crash, velocity }); break;
            default: break;
        }
    }

    return hits;
}
}

bool looksLikeChartFolder (const File& folder)
{
    return folder.isDirectory() && (folder.getChildFile ("notes.chart").existsAsFile() || folder.getChildFile ("notes.mid").existsAsFile());
}

std::vector<Hit> readChart (const File& chart, double delaySeconds, String& problem)
{
    auto hits = chart.hasFileExtension ("chart") ? readDotChart (chart, delaySeconds, problem) : readDotMid (chart, delaySeconds, problem);
    std::stable_sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.seconds < b.seconds; });

    // The blue cymbal is a ride only where it is ridden: a run of at least 4 hits, each within 0.75 s of the last. Alone
    // or in twos and threes it is a second crash (owner, 2026-12-23: R U Mine has no ride; its blue cymbals are crashes).
    std::vector<size_t> blue;

    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].note == ride)
            blue.push_back (i);

    for (size_t a = 0; a < blue.size();)
    {
        auto b = a + 1;

        while (b < blue.size() && hits[blue[b]].seconds - hits[blue[b - 1]].seconds <= 0.75)
            ++b;

        if (b - a < 4)
            for (auto i = a; i < b; ++i)
                hits[blue[i]].note = crash2;

        a = b;
    }

    if (problem.isEmpty() && hits.empty())
        problem = "The chart's drum part has no notes.";

    return hits;
}

Folder read (const File& folder)
{
    Folder out;
    auto ini = readIni (folder.getChildFile ("song.ini"));
    const auto artist = ini["artist"], title = ini["name"];
    out.name = (artist.isNotEmpty() && title.isNotEmpty() ? artist + " - " + title : title.isNotEmpty() ? title : folder.getFileName()).trim();

    out.chart = folder.getChildFile ("notes.chart").existsAsFile() ? folder.getChildFile ("notes.chart") : folder.getChildFile ("notes.mid");

    if (! out.chart.existsAsFile())
    {
        out.problem = "There's no chart (notes.chart or notes.mid) in " + folder.getFileName() + ".";
        return out;
    }

    // The song's audio: one file. A folder whose song is in pieces (drums.ogg, guitar.ogg, ...) is not taken yet: song.ogg
    // alone would then be only part of it.
    StringArray pieces;

    for (const auto& f : folder.findChildFiles (File::findFiles, false))
        if (f.hasFileExtension ("ogg;opus;mp3;wav;flac") && ! f.getFileNameWithoutExtension().equalsIgnoreCase ("song")
            && ! f.getFileNameWithoutExtension().equalsIgnoreCase ("preview") && ! f.getFileNameWithoutExtension().equalsIgnoreCase ("crowd"))
            pieces.add (f.getFileName());

    for (const auto* ext : { "ogg", "mp3", "wav", "flac" })
        if (folder.getChildFile (String ("song.") + ext).existsAsFile())
            out.audio = folder.getChildFile (String ("song.") + ext);

    if (! pieces.isEmpty())
    {
        out.problem = "This song comes in pieces (" + pieces.joinIntoString (", ") + "). Live Room takes songs in one file (song.ogg) for now.";
        return out;
    }

    if (! out.audio.existsAsFile())
    {
        out.problem = folder.getChildFile ("song.opus").existsAsFile() ? "The song is in an .opus file, which Live Room can't read yet."
                                                                      : "There's no song file (song.ogg) in " + folder.getFileName() + ".";
        return out;
    }

    // (song.ini's delay, in milliseconds: every note that much later)
    out.hits = readChart (out.chart, ini["delay"].getDoubleValue() / 1000.0, out.problem);
    return out;
}
}
