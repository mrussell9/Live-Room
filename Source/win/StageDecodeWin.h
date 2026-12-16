#pragma once

#include "StagePixels.h"

/*  THE ROOMS' FILES READ WITH WINDOWS' OWN DECODER, WIC (Windows Imaging Component, part of Windows: nothing to
    install). docs/windows-port-plan.md 2.3.1, points 2 and 6, built first at the owner's word of 2026-12-16 (a room's
    first picture under 1 s): a grey file is read as one byte a pixel, a paint layer as the file's own bytes, and the
    plate in bands of rows, scaled as it is read and never held whole.

    Kept apart from StageArtWin.cpp so that windows.h and its Rectangle never meet JUCE's names there. Any thread that
    may use COM: the first call on a thread starts COM on it for this file's own use (multithreaded; or, on a thread
    that already has it, as it is) and makes a factory of its own, both let go when the thread ends.
*/
namespace stage::wic
{
/** A file's pixels, tight rows: one channel (grey) or four. */
struct Picture
{
    int w = 0, h = 0, channels = 1;
    std::vector<juce::uint8> data;
    juce::int64 bytes() const   { return (juce::int64) data.size(); }
};

/** Reads the whole file: channels 1, grey; 4, premultiplied B, G, R, A (JUCE's ARGB in memory), or with `straight`
    R, G, B, A as the file holds them, not premultiplied (a pedal's paint layer). False if it cannot be read. */
bool decode (const juce::File&, int channels, Picture& out, bool straight = false);

/** The file opened to be read in bands of rows, four channels premultiplied B, G, R, A, from the top down: for the
    plate (pixels::scale asks only the rows and columns the picture shows, in order). Null if it cannot be opened;
    w and h are its size. A row it then cannot read is null. */
std::unique_ptr<pixels::Rows> openRows (const juce::File&, int& w, int& h);
}
