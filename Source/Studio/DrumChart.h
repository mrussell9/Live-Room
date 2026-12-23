#pragma once

#include <JuceHeader.h>

#include <vector>

/*
    DRUM CHARTS: a Clone Hero song folder read for the Studio's Import Clone Hero song... (owner, 2026-12-22: "import from a
    folder for the clone hero song and it will automatically take care of everything using what is in the folder").

    A folder holds song.ini (name, artist, delay), the chart (notes.chart, or notes.mid in the Rock Band layout) and the
    song's audio. The chart is timed against the folder's own audio, so the two line up by themselves: the drums are
    read at their real times through the chart's own tempo map, and nothing is lined up by ear.

    The drum part becomes General MIDI drums, which Superior Drummer's default map reads: kick 36, snare 38; yellow
    cymbal hi-hat closed 42 (a chart does not say open or closed), blue cymbal ride 51 where it is ridden (a run of 4 or
    more, each within 0.75 s) and crash 2 57 where it is not, green cymbal crash 49; yellow,
    blue and green toms 48, 45, 43. Velocity 96, accented 120, ghost 50.
      notes.chart  [SyncTrack] "tick = B milliBPM"; [ExpertDrums] "tick = N lane length": 0 kick, 1 red, 2 yellow,
                   3 blue, 4 green, 32 2x kick; 66/67/68 make yellow/blue/green cymbals (unmarked: toms); 34-38 accent,
                   40-44 ghost of lanes 0-4. A chart with no cymbal marks at all (not pro drums): yellow hi-hat, blue
                   tom, green crash.
      notes.mid    the track "PART DRUMS": expert 96 kick, 97 red, 98 yellow, 99 blue, 100 green, 95 2x kick; yellow,
                   blue and green are cymbals unless a tom mark (110, 111, 112) is held over them; velocity 127 accent and
                   1 ghost when the chart says [ENABLE_CHART_DYNAMICS]. Its tempo track times it.
*/
namespace studio::drumchart
{
struct Hit
{
    double seconds = 0.0;   // from the start of the song's audio
    int note = 36, velocity = 96;
};

struct Folder
{
    String name;              // "Artist - Name" from song.ini, or the folder's name
    File audio;               // song.ogg (or .mp3, .wav, .flac)
    File chart;               // notes.chart or notes.mid
    std::vector<Hit> hits;    // in time order
    String problem;           // why it can't be brought in (empty: it can)
};

bool looksLikeChartFolder (const File&);   // a folder with notes.chart or notes.mid in it
Folder read (const File& folder);

/** The hits of a chart file alone (seconds through its tempo map, plus delaySeconds). For the test door too. */
std::vector<Hit> readChart (const File& chart, double delaySeconds, String& problem);
}
