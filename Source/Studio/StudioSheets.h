#pragma once

#include "Arrange.h"

/** The sheets that open over the Studio (Design/06-studio-lower.md section 6): Export, the name dialog, the confirm
    dialog, and the Studio's colour settings (until they move to Settings > Appearance). Each is a flat panel with a
    1 px line; the view places it (StudioView::showSheet). Return presses the light button, Escape cancels.
    A test copy (LIVEROOM_STUDIO_TEST) writes what the open sheet shows to sheet.json; LIVEROOM_SHEET_GALLERY=<folder>
    draws every sheet and state off screen once, when Export is first opened.
*/
namespace studio
{
/** Export: the mix (always) and a file for each track if wanted; the whole song or the loop range; where to save;
    progress and Stop; what was written, Show in Finder and Export again. Only what is built. */
std::unique_ptr<Component> makeExportCard (Arrange&, std::function<void()> close);

/** The Studio's settings: what tracks are coloured by, and in which colour scheme. A change shows at once. */
std::unique_ptr<Component> makeSettingsCard (Arrange&, std::function<void()> close);   // no `close`: the Appearance page (no Done)

/** Asks for a name. `accept` is given what was typed and returns an empty string if that was fine (the card
    then closes), or what was wrong with it, which is shown.
*/
std::unique_ptr<Component> makeNameCard (const String& title, const String& explanation, const String& initialText, const String& okText,
                                         std::function<String (const String&)> accept, std::function<void()> close);

/** Says what is about to happen and asks whether to go on. */
std::unique_ptr<Component> makeConfirmCard (const String& title, const String& text, const String& okText,
                                            std::function<void()> confirmed, std::function<void()> close);

/** IMPORT AUDIO (Design/05-studio.md U2): what the file is (read by the helper), where it goes (this song or a new one,
    named after the file), and the Separate instruments tick with its time, its condition and its disk. Return imports,
    Escape cancels; Cancel leaves nothing behind. */
std::unique_ptr<Component> makeImportCard (Arrange&, const File& file, std::function<void()> close);

/** SEPARATE INSTRUMENTS (U3), on an imported song: every part ticked, OFF FOR whom, the time and disk lines. */
std::unique_ptr<Component> makeSeparateCard (Arrange&, int importId, std::function<void()> close);

/** The flask (U1): 13 px, never coloured. */
void drawFlask (Graphics&, Rectangle<float> box, Colour);

/** A sheet's background: a flat panel with a 1 px line. */
void paintCard (Graphics&, Rectangle<int> bounds);
}
