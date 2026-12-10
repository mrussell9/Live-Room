#pragma once

#include <JuceHeader.h>

/*  THE WORDS OVER A PEDAL IN ITS CLOSE-UP (Design/03-stage.md R6): which names and values are drawn, and where.

    The pedal carries its own printed words; Live Room adds the values. A name of ours stands on the printed word and
    covers it, and only where the print cannot be read (a capital under 7 pt), is cryptic or is hidden. Looking like the
    plugin's pedal comes first (owner, 2026-12-10): the print stays where the art puts it, and where one of our labels
    would touch a printed word it does not cover, a control or another label, OURS gives way: it moves a little, then
    goes to the other side of its control, then is left out until its control is pointed at. So at rest nothing ever
    overlaps, and the full name and value of the control pointed at are always shown.

    Pure: rectangles in, rectangles out, in points of the room area. The caller projects the controls and the art's
    printed-word boxes (StageCamera.h) and measures the text. Tested by table (`--test-stage-scene`). */
namespace stage::scene
{

struct LabelControl
{
    enum class Place
    {
        upper,                                // the value over the pedal's far edge (the upper row; a switch among it)
        lower,                                // under the name, or under the knob if the name is over it
        beside,                               // at the right of the name (a knob alone in its row)
        right,                                // at the right of the control (a switch among the knobs: Attack)
        onWord,                               // on the printed word of the position chosen (SMOOTH / SNAPPY)
        foot                                  // under a footswitch: On, Off
    };

    String id;
    Place place = Place::lower;
    Point<double> at;                         // the control's middle
    double reach = 12.0;                      // the furthest its pointer gets from there, at any setting
    Rectangle<double> print;                  // the box of its printed name or sign; empty: none
    Rectangle<double> chosen;                 // onWord: the box of the chosen position's word
    double capital = 0.0;                     // how tall its printed capitals are on the screen; 0: no printed name to judge
    bool cryptic = false, hidden = false;     // a sign, FBK, COMP; behind a knob from this camera
    bool known = true;                        // false: the plugin does not give it; a grey name, no value
    double nameWidth = 0.0, valueWidth = 0.0; // our words, measured at 12 pt, without the plate's margins; a value of 0: none to show
};

struct PedalLabel
{
    enum class What { name, value, both };
    int control = -1;
    What what = What::value;
    Rectangle<double> box;
    bool covers = false;                      // it stands on printed words: drawn opaque
    bool line = false;                        // pointed at, and away from its control: a thin line joins the two
};

struct PedalLabels
{
    bool ownNames = false;                    // the print is too small: every name is ours
    std::vector<PedalLabel> shown;            // the pointed control's last, so that it is drawn over the others
    std::vector<int> leftOut;                 // controls whose value (or name) had no clear place at rest
};

/** safe: where labels may stand (the safe area). farEdge: the screen y of the pedal's far edge. others: printed words that
    belong to no control (the pedal's own name, the other positions of a switch). taken: the heading, the button, a message.
    pointed: the control pointed at or turned, or -1. */
PedalLabels placeLabels (const std::vector<LabelControl>&, Rectangle<double> safe, double farEdge,
                         const std::vector<Rectangle<double>>& others, const std::vector<Rectangle<double>>& taken, int pointed = -1);

inline constexpr double labelHeight = 18.0, labelMargin = 5.0, labelGap = 4.0, smallestCapital = 7.0;

}
