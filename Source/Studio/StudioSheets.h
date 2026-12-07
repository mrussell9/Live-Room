#pragma once

#include "Arrange.h"

/** The panels that open over the Studio: Export, and the one that asks for a project's name. Each is a card;
    the view dims itself and stands the card in the middle (StudioView::showSheet).
*/
namespace studio
{
/** Export: the whole project or the loop, the mix alone or every track too, with progress and a way to stop. */
std::unique_ptr<Component> makeExportCard (Arrange&, std::function<void()> close);

/** The Studio's settings: what tracks are coloured by, and in which colour scheme. A change shows at once. */
std::unique_ptr<Component> makeSettingsCard (Arrange&, std::function<void()> close);

/** Asks for a name. `accept` is given what was typed and returns an empty string if that was fine (the card
    then closes), or what was wrong with it, which is shown.
*/
std::unique_ptr<Component> makeNameCard (const String& title, const String& explanation, const String& initialText, const String& okText,
                                         std::function<String (const String&)> accept, std::function<void()> close);

/** Says what is about to happen and asks whether to go on. */
std::unique_ptr<Component> makeConfirmCard (const String& title, const String& text, const String& okText,
                                            std::function<void()> confirmed, std::function<void()> close);

/** Card background: a raised panel with a soft shadow. */
void paintCard (Graphics&, Rectangle<int> bounds);
}
