#pragma once

#include "Arrange.h"

namespace studio
{
/** A small flat slider for a track's volume or pan: drag sideways, double-click to put it back. */
class MiniSlider final : public Component,
                         public SettableTooltipClient
{
public:
    MiniSlider (double minimum, double maximum, double restingValue, bool fromCentre);

    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void setValue (double);

    double value = 0.0;
    std::function<void()> onDragStart, onDrag, onDragEnd;   // one undo step from start to end
    std::function<String (double)> textFor;
    double skew = 1.0;                   // above 1 gives the upper part of the range more room
    bool automated = false;              // it is following an automation curve: its thumb is amber

private:
    double proportion() const;
    const double low, high, resting;
    const bool centred;
    double valueAtDown = 0.0;
    bool dragging = false;
};

//==============================================================================
/** One track's header: name, whose it is, what kind, record, mute, solo, volume, pan and a meter. */
class TrackHeader final : public Component,
                          public SettableTooltipClient
{
public:
    TrackHeader (Arrange&, const ValueTree& track);

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    bool reordering = false;             // being dragged up or down the list
    void refresh();                      // after the track or the band changed
    void tick();                         // redraws the meter if the level changed

    ValueTree track;
    int mainHeight = 80;                 // the part beside the clips; lanes open beneath it make the header taller

private:
    Member* member() const;
    String subtitle() const;
    void showMenu();
    void setOnTrack (const Identifier& property, const var& value, const String& what);

    Arrange& a;
    Label name;
    IconButton armButton { "R", {} }, muteButton { "M", {} }, soloButton { "S", {} };
    IconButton openButton { "Open", icons::chevronRight(), "Show or hide the tracks inside (double-click the folder does the same)" },
               previousTake { "Previous take", icons::chevronLeft(), "The band take before this one" },
               nextTake { "Next take", icons::chevronRight(), "The band take after this one" },
               takeChooser { "Band take", {}, "Which take of the whole band is heard: choose, rename or delete" };
    bool isFolder() const                { return textIn (track, ids::kind) == "folder"; }
    bool isBandFolder() const;
    void showBandTakeMenu();
    IconButton takesButton { "Takes", icons::layers(), "Show this track's takes as lanes: sweep across a take to make that stretch the one that is heard" },
               autoButton { "Automation", icons::curve(), "Show the volume or pan curve under the clips" };
    IconButton effectsButton { "FX", {}, "Effects on this track: add a plugin, open it, turn it off or remove it" };
    bool hasEffects() const;             // an audio track (wet or dry): its sound can pass through plugins of its own
    void showEffectsMenu();
    const TrackRow* row() const;
    void showAutomationMenu();
    bool lockedShown = false;            // its controls are disabled because a recording is going on
    MiniSlider volume { -60.0, 6.0, 0.0, false }, pan { -1.0, 1.0, 0.0, true };
    Rectangle<int> meterArea, badgeArea, subtitleArea;
    float shownLevel = -1.0f;
    bool resizing = false;
    int heightAtDown = 0;
};

/** The column of headers, scrolled up and down with the lanes. */
class HeaderList final : public Component
{
public:
    explicit HeaderList (Arrange&);

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;   // the line that shows where a dragged track would land
    void resized() override               { layOut(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void rebuild();                      // the list of tracks changed
    void refresh();                      // something about them changed
    void layOut();                       // rows moved (scrolling, heights)
    void tick();

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;

private:
    Arrange& a;
    OwnedArray<TrackHeader> headers;
};
}
