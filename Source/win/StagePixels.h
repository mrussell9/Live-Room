#pragma once

#include <JuceHeader.h>

/*  THE ROOMS' PIXEL LOOPS ON WINDOWS (docs/windows-port-plan.md 2.3.1, point 2): what CoreGraphics does for the Mac's
    Art, as plain C++ over rows of bytes. No system call, no JUCE drawing, no allocation but the vectors named. Used by
    Source/win/StageArtWin.cpp on the art's thread, and by `--test-stage-pixels` (Tests/stage_pixels.py) on its own.

    Pixels are as the Mac's Art keeps them: four channels premultiplied B, G, R, A (JUCE's ARGB in memory), or one grey
    channel, in tight rows.
*/
namespace stage::pixels
{
/** Where one axis of a scaled picture takes its source pixels from: for each output pixel the first source pixel and
    its weights (Lanczos 3, its window widened by the reduction so that every source pixel counts). The source is
    `sourceLength` pixels, drawn so that it covers [at, at + length) of the output; outside the source is transparent
    (zero), and the weights are normalised by the whole window, so an edge falls off as CoreGraphics' does. */
struct Axis
{
    std::vector<int> first, count;
    std::vector<int> offset;     // into weights
    std::vector<float> weights;
    int widest = 0;              // the most weights any output pixel has
    int lowest = 0, highest = -1;   // the source pixels any output pixel uses

    static Axis make (int outputLength, double at, double length, int sourceLength);
};

/** A source that hands out rows in order (a decoder reading a file in bands, or pixels already in memory): row y's
    bytes, `channels` a pixel, from column `columnsFrom` (as asked by `begin`). Rows are asked in increasing y. */
struct Rows
{
    virtual ~Rows() = default;
    virtual bool begin (int columnsFrom, int columnsTo, int rowsFrom, int rowsTo)   { juce::ignoreUnused (columnsFrom, columnsTo, rowsFrom, rowsTo); return true; }
    virtual const juce::uint8* row (int y) = 0;
};

/** Rows of pixels already in memory. */
struct MemoryRows final : Rows
{
    MemoryRows (const juce::uint8* d, int w, int ch)  : data (d), width (w), channels (ch) {}
    bool begin (int from, int, int, int) override   { columnsFrom = from; return true; }
    const juce::uint8* row (int y) override               { return data + ((size_t) y * (size_t) width + (size_t) columnsFrom) * (size_t) channels; }
    const juce::uint8* data;
    int width, channels, columnsFrom = 0;
};

/** The source (sourceW x sourceH, `channels` 1 or 4) drawn into `out` (outW x outH, rows of outW * channels, filled
    in whole) over the rectangle `at` in output pixels: two passes on the stored values, premultiplied. Pixels the
    source does not reach are 0. False if the rows could not be read. */
bool scale (Rows& source, int sourceW, int sourceH, int channels,
            juce::uint8* out, int outW, int outH, juce::Rectangle<double> at);

/** The same for pixels in memory. */
inline bool scale (const juce::uint8* source, int sourceW, int sourceH, int channels,
                   juce::uint8* out, int outW, int outH, juce::Rectangle<double> at)
{
    MemoryRows rows (source, sourceW, channels);
    return scale (rows, sourceW, sourceH, channels, out, outW, outH, at);
}

/** (x x y + 127) / 255, the blends' rounding. */
inline int times (int x, int y)   { return (x * y + 127) / 255; }

/** The shadow over premultiplied B, G, R, A: black with the shadow as its alpha. d = d x (255 - s) / 255 for the
    colours, a = s + a x (255 - s) / 255. */
void shadowOver (juce::uint8* d, const juce::uint8* s, int n);

/** A premultiplied picture over another: d = s + d x (255 - a) / 255, all four. */
void over (juce::uint8* d, const juce::uint8* s, int n);

/** The same with s darkened first as the Mac's faded piece is (CoreGraphics' source-atop of (0.04, 0.04, 0.05) at
    `darkness`): each colour s x (1 - darkness) + colour x a x darkness; a stays. */
void fadedOver (juce::uint8* d, const juce::uint8* s, int n, double darkness);

/** A piece's outline: the pixels outside it (alpha at or below `threshold`) within a round pen of radius r of a pixel
    inside, 255, else 0. The shared stage::ring's answer byte for byte (checked by runTests), in time that does not
    grow with the pen's area. */
std::vector<juce::uint8> ring (const std::vector<juce::uint8>& a, int w, int h, int r, int threshold);

/** One channel out of four (3: the alpha). */
void channelOf (const juce::uint8* bgra, juce::uint8* out, int n, int channel);

/** For `--test-stage-pixels <report.json>` (Main.cpp, Windows only; Tests/stage_pixels.py): the loops on known
    pictures: the same size comes back byte for byte, a flat colour stays flat at every reduction from 1 to 5, a
    one-pixel line stays where it should, the three blends on known values. Writes each check and its figures;
    returns what went wrong, or nothing. */
juce::String runTests (const juce::File& report);
}
