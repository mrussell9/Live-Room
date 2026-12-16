#pragma once

#include "StageArt.h"

/*  INSIDE THE ART, for its two systems' files alone (Source/StageArt.cpp, the Mac's; Source/win/StageArtWin.cpp,
    Windows'): what both build with, written once in Source/StageArtCommon.cpp (docs/windows-port-plan.md 2.3.1,
    step S3). Nothing else includes this. Until S3 these were in StageArt.cpp's unnamed namespaces.
*/
namespace stage
{
constexpr double fadedDarkness = 0.6;   // how much darker a faded piece is drawn (0: as it is, 1: black)

/** Every Art there is (message thread only: made, asked and deleted there). One room's pictures at a time:
    Art::request tells the others to rest. */
Array<Art*>& everyRoom();

/** The pixels within r of a shape (a > threshold), minus the shape: a ring r pixels wide, as one channel. */
std::vector<uint8> ring (const std::vector<uint8>& a, int w, int h, int r, int threshold);

/** One channel of w x h as JUCE's single-channel image. */
Image channelImage (const std::vector<uint8>& a, int w, int h);

/** What a single-channel image holds, in bytes. */
int64 channelBytes (const Image&);

/** A layer as it is kept, decoded and scaled: its spot and item, and for a pedal's body its paint too. */
String layerKey (const Catalogue&, const Piece&);
}
