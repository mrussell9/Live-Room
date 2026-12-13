#include "StudioInspector.h"

namespace studio
{
StudioInspector::StudioInspector (Arrange& arrange)  : a (arrange)
{
}

void StudioInspector::refresh()
{
}

void StudioInspector::tick()
{
}

void StudioInspector::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
}
}
