#include "../StageArt.h"
#include "../StageArtCommon.h"

/*  THE ROOMS WITH NO PICTURES, Windows' part of the Art until W6 builds it (docs/windows-port-plan.md 2.3.1).

    Since step S3 the catalogue, the layouts, artFolder and footprint are every system's (Source/StageCatalogue.cpp),
    and so are the Art's rules (request, rest, run, the masks: Source/StageArtCommon.cpp). What is left to each
    system is what decodes, scales and composes: the Mac's is Source/StageArt.cpp. Here, in this commit alone, its
    empty form: no thread is started, nothing is decoded, no frame is ever made, so latest() stays empty and the
    views draw their plain rooms.
*/
namespace stage
{
struct Art::Decoded {};
struct Art::Base {};

// (no thread is started: there is nothing for it to build)
Art::Art (std::unique_ptr<Catalogue> c)  : Thread ("Live Room stage art"), cat (std::move (c))
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().add (this);
}

Art::~Art()
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().removeFirstMatchingValue (this);
    cancelPendingUpdate();
}

void Art::letGo()
{
    holding = false;
}

std::shared_ptr<Art::Frame> Art::build (const Request&)                         { return {}; }
Art::Decoded* Art::decodedLayer (const Piece&, Frame&)                          { return nullptr; }
void Art::trimCache (int64)                                                     {}
Image Art::pictureFor (int, int)                                                { return {}; }
}
