#include "LogicProject.h"

#include <set>

namespace media
{
namespace
{
using juce::uint8;
using juce::uint32;
using juce::uint64;

constexpr size_t mostRegions = 20000, mostTracks = 2000;

[[noreturn]] void unreadable (const String& why)   { fail ("projectUnreadable", why); }

/** Bytes that are looked at only through these: `has` first, or a 0 is what is read. */
struct Bytes
{
    const uint8* data = nullptr;
    size_t size = 0;

    bool has (size_t at, size_t count) const   { return at <= size && count <= size - at; }
    int u8 (size_t at) const        { return has (at, 1) ? data[at] : 0; }
    int u16 (size_t at) const       { return has (at, 2) ? (int) juce::ByteOrder::littleEndianShort (data + at) : 0; }
    uint32 u32 (size_t at) const    { return has (at, 4) ? juce::ByteOrder::littleEndianInt (data + at) : 0; }
    uint64 u64 (size_t at) const    { return has (at, 8) ? juce::ByteOrder::littleEndianInt64 (data + at) : 0; }
    Bytes part (size_t at, size_t count) const   { return has (at, count) ? Bytes { data + at, count } : Bytes(); }

    /** A time: whole ticks at `at` + 2, 65536ths of one at `at`. */
    double ticks (size_t at) const   { return (double) u32 (at + 2) + (double) u16 (at) / 65536.0; }

    static String tidy (const String& text)
    {
        String clean;

        for (auto c : text)
            if (c >= 32 && c != 127)
                clean << c;

        return clean.trim().substring (0, 200);
    }

    /** A name: how many letters, then the letters. Empty when they would go past the end. */
    String name8 (size_t at) const
    {
        const auto count = (size_t) u16 (at);

        if (! has (at, 2) || ! has (at + 2, count))
            return {};

        const auto* chars = reinterpret_cast<const char*> (data + at + 2);
        String text;

        if (juce::CharPointer_UTF8::isValidString (chars, (int) count))
            text = String::fromUTF8 (chars, (int) count);
        else
            for (size_t i = 0; i < count && data[at + 2 + i] != 0; ++i)
                text << (juce::juce_wchar) data[at + 2 + i];

        return tidy (text);
    }

    String name16 (size_t at) const
    {
        const auto count = (size_t) u16 (at);
        String text;

        if (! has (at, 2) || ! has (at + 2, count * 2))
            return {};

        for (size_t i = 0; i < count; ++i)
        {
            auto c = (uint32) u16 (at + 2 + i * 2);

            if (c >= 0xd800 && c < 0xdc00 && i + 1 < count)   // (a letter in two halves)
                if (const auto low = (uint32) u16 (at + 4 + i * 2); low >= 0xdc00 && low < 0xe000)
                {
                    c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
                    ++i;
                }

            if (c == 0)
                break;

            if (c < 0xd800 || c >= 0xe000)
                text << (juce::juce_wchar) c;
        }

        return tidy (text);
    }
};

struct TrackRow { bool unheard = false; uint32 channel = 0; };

struct Sequence
{
    String name;
    double length = -1.0;     // in ticks; under 0: not to be read
    std::vector<TrackRow> tracks;
    std::vector<Bytes> events;
};

struct Placed
{
    bool audio = false;
    double tick = 0.0;
    int track = 0;            // from 1
    uint32 sequence = 0, region = 0, file = 0;
};

std::vector<Placed> placedIn (const Sequence& s)
{
    std::vector<Placed> all;

    for (const auto& d : s.events)
        for (size_t o = 0; d.has (o, 16);)
        {
            const auto kind = d.u8 (o);

            if (kind == 0xf1)
                break;

            if (kind == 0x24 || kind == 0x20)
            {
                if (all.size() >= mostRegions)
                    unreadable ("more regions than any song has");

                if (! d.has (o, 80))   // (cut short: told of as a region on no known track)
                {
                    all.push_back ({ true });
                    break;
                }

                all.push_back ({ kind == 0x24, d.ticks (o + 2), d.u16 (o + 20), d.u32 (o + 32), d.u32 (o + 40), d.u32 (o + 44) });
                o += 80;
            }
            else
            {
                o += 16;
            }
        }

    return all;
}
}

double LogicSong::secondsAt (double tick) const
{
    // (before the first tempo named, that tempo; 120 only when none is, which readers of this never leave so)
    auto bpm = tempos.empty() ? 120.0 : tempos.front().second;
    double seconds = 0.0, at = 0.0;

    for (const auto& [when, next] : tempos)
    {
        if (when >= tick)
            break;

        if (when > at)
        {
            seconds += (when - at) / ticksPerBeat * 60.0 / bpm;
            at = when;
        }

        bpm = next;
    }

    return seconds + (tick - at) / ticksPerBeat * 60.0 / bpm;
}

LogicSong readLogicProject (const void* data, size_t size)
{
    const Bytes all { static_cast<const uint8*> (data), size };
    static constexpr uint8 magic[] = { 0x23, 0x47, 0xc0, 0xab };

    if (size < 24 || std::memcmp (data, magic, 4) != 0)
        unreadable ("not a ProjectData");

    struct Stretch { uint64 start = 0; uint32 length = 0; String name; };
    std::map<uint32, String> files, channels;
    std::map<std::pair<uint32, uint32>, Stretch> stretches;
    std::map<std::pair<int, uint32>, Sequence> sequences;
    Sequence* current = nullptr;   // (a map's entries stay where they are)

    for (size_t o = 24; all.has (o, 36);)
    {
        const auto count = all.u64 (o + 28);

        if (count > size - o - 36)
            unreadable ("cut short");

        const auto d = all.part (o + 36, (size_t) count);
        const auto kind = all.u16 (o + 4 + 2);
        const auto object = all.u32 (o + 4 + 6), sub = all.u32 (o + 4 + 10);
        const auto is = [&] (const char* tag) { return std::memcmp (all.data + o, tag, 4) == 0; };   // (tags are written backwards)

        if (is ("lFuA"))        files[object] = d.name16 (8);
        else if (is ("gRuA"))   stretches[{ object, sub }] = { d.u64 (6), d.u32 (22), d.name8 (66) };
        else if (is ("ivnE"))   channels[object] = d.name8 (158);
        else if (is ("qeSM"))
        {
            Sequence s;
            const auto letters = (size_t) d.u16 (16);
            const auto lengthAt = 18 + letters + (letters & 1) + 58;
            s.name = d.name8 (16);

            if (d.has (lengthAt, 6))
                s.length = d.ticks (lengthAt);

            current = &(sequences[{ kind, object }] = std::move (s));
        }
        else if (is ("karT") && current != nullptr && d.size >= 57)
        {
            if (current->tracks.size() >= mostTracks)
                unreadable ("more tracks than any song has");

            current->tracks.push_back ({ (d.u8 (3) & 0x08) != 0, d.u32 (8) });
        }
        else if (is ("qSvE") && current != nullptr)
        {
            current->events.push_back (d);
        }

        o += 36 + (size_t) count;
    }

    const auto arrangement = sequences.find ({ 0x17, 4 });

    if (arrangement == sequences.end())
        unreadable ("no arrangement in it");

    LogicSong song;

    // The tempo and its changes: a row that starts with 0x60, and the row after it.
    for (const auto& [key, s] : sequences)
        if (key.first == 3)
            for (const auto& d : s.events)
                for (size_t o = 0; d.has (o, 32) && d.u8 (o) != 0xf1;)
                {
                    if (d.u8 (o) != 0x60)
                    {
                        o += 16;
                        continue;
                    }

                    const auto bpm = (double) d.u32 (o + 16) / 10000.0;

                    if (bpm >= 4.0 && bpm <= 1000.0)
                        song.tempos.push_back ({ (double) d.u32 (o + 4), bpm });
                    else
                        song.unread.push_back ({ "tempo", {}, {} });

                    o += 32;
                }

    std::stable_sort (song.tempos.begin(), song.tempos.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });

    const auto& arrange = arrangement->second;

    for (size_t i = 0; i < arrange.tracks.size(); ++i)
    {
        const auto channel = channels.find (arrange.tracks[i].channel);
        const auto name = channel != channels.end() ? channel->second : String();
        song.tracks.add (name.isNotEmpty() ? name : "Track " + String ((int) i + 1));
    }

    std::set<String> heardFiles, unheardFiles;

    // One stretch of a recording, on track `track`, heard only between `from` and `to` when they are given.
    auto lay = [&] (const Placed& p, int track, double tick, double from, double to)
    {
        const auto found = stretches.find ({ p.file, p.region });
        const auto file = files.find (p.file);
        const auto name = found != stretches.end() && found->second.name.isNotEmpty() ? found->second.name
                        : file != files.end() ? file->second : String();

        // (2^40 samples are most of a year at 48 kHz)
        if (found == stretches.end() || file == files.end() || file->second.isEmpty() || found->second.length == 0
             || found->second.start > (uint64) 1 << 40)
        {
            song.unread.push_back ({ "region", name, song.tracks[track] });
            return;
        }

        heardFiles.insert (file->second);

        if (song.regions.size() >= mostRegions)
            unreadable ("more regions than any song has");

        song.regions.push_back ({ track, name, file->second, tick, from, to, (int64) found->second.start, (int64) found->second.length });
    };

    for (const auto& p : placedIn (arrange))
    {
        const auto track = p.track - 1;

        if (! juce::isPositiveAndBelow (track, song.tracks.size()))
        {
            const auto found = stretches.find ({ p.file, p.region });
            const auto inside = sequences.find ({ 0x17, p.sequence });
            song.unread.push_back ({ "region", p.audio ? (found != stretches.end() ? found->second.name : String())
                                                       : (inside != sequences.end() ? inside->second.name : String()), {} });
            continue;
        }

        if (p.audio)
        {
            lay (p, track, p.tick, 0.0, 0.0);
            continue;
        }

        const auto found = sequences.find ({ 0x17, p.sequence });

        if (found == sequences.end() || p.sequence == 4)
        {
            song.unread.push_back ({ "region", {}, song.tracks[track] });
            continue;
        }

        const auto& folder = found->second;
        const auto takes = placedIn (folder);

        if (takes.empty())   // (a sequence with no regions in it holds notes)
        {
            song.notesTracks.addIfNotAlreadyThere (song.tracks[track]);
            continue;
        }

        if (folder.length <= 0.0)
        {
            song.unread.push_back ({ "folder", folder.name, song.tracks[track] });
            continue;
        }

        // A take folder: what is heard is the comp, between the folder's two ends.
        for (const auto& take : takes)
        {
            const auto row = (size_t) (take.track - 1);
            const auto known = take.track >= 1 && row < folder.tracks.size();

            if (known && folder.tracks[row].unheard)
            {
                if (const auto file = files.find (take.file); take.audio && file != files.end())
                    unheardFiles.insert (file->second);

                continue;
            }

            const auto inside = sequences.find ({ 0x17, take.sequence });

            if (! known || ! take.audio)
            {
                song.unread.push_back ({ take.audio ? "region" : "nested",
                                         take.audio || inside == sequences.end() ? folder.name : inside->second.name, song.tracks[track] });
                continue;
            }

            const auto tick = p.tick + take.tick - LogicSong::folderOrigin;

            if (tick < p.tick + folder.length)
                lay (take, track, tick, p.tick, p.tick + folder.length);
            else if (const auto file = files.find (take.file); file != files.end())
                unheardFiles.insert (file->second);
        }
    }

    for (const auto& f : unheardFiles)
        if (heardFiles.count (f) == 0)
            song.unheardFiles.add (f);

    std::stable_sort (song.regions.begin(), song.regions.end(), [] (const auto& a, const auto& b)
                      { return a.track != b.track ? a.track < b.track : a.tick < b.tick; });
    return song;
}
}
