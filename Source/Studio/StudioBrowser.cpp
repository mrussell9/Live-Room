#include "StudioBrowser.h"

namespace studio
{
StudioBrowser::StudioBrowser (Arrange& arrange)  : a (arrange)
{
}

void StudioBrowser::refresh()
{
}

void StudioBrowser::tick()
{
}

void StudioBrowser::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
}
}
