#include "../PluginEmbedTrial.h"

/*  EMBED TRIAL, as it is on Windows: NOT HERE (docs/windows-port-plan.md 2.1, "leave out"). The trial itself is the
    Mac's (Source/PluginEmbedTrial.cpp and .mm, Cocoa) and answered its question there. wanted() is false, so the lines
    marked "EMBED TRIAL" in MainComponent.cpp and StagePanel.cpp never make one; this file exists only so that those
    lines link without being touched. Every other body is the least a class of this shape needs and is never reached.

    If the Mac takes the trial out, as PluginEmbedTrial.h describes, this file and its line in CMakeLists.txt go too.
    Written in step W1, compiled and linked only.
*/
bool PluginEmbedTrial::wanted()
{
    return false;
}

PluginEmbedTrial::PluginEmbedTrial (Engine& e, Component& roomArea, Component& w, std::function<int()> selectedId, std::function<void (int)> selectIt)
    : engine (e), room (roomArea), window (w), selected (std::move (selectedId)), select (std::move (selectIt))
{
    jassertfalse;   // (wanted() is false: nothing may make one)
}

PluginEmbedTrial::~PluginEmbedTrial() = default;

void PluginEmbedTrial::pluginGoing (int)                                        {}
String PluginEmbedTrial::test (const StringArray&)                              { return "the embed trial is the Mac's only\n"; }

void PluginEmbedTrial::paint (Graphics&)                                        {}
void PluginEmbedTrial::resized()                                                {}
void PluginEmbedTrial::moved()                                                  {}
void PluginEmbedTrial::visibilityChanged()                                      {}
void PluginEmbedTrial::componentMovedOrResized (Component&, bool, bool)         {}
bool PluginEmbedTrial::keyPressed (const KeyPress&, Component*)                 { return false; }
void PluginEmbedTrial::timerCallback()                                          {}
void PluginEmbedTrial::Body::paint (Graphics&)                                  {}
bool PluginEmbedTrial::TopKeys::keyPressed (const KeyPress&, Component*)        { return false; }
