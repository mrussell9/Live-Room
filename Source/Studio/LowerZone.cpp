#include "LowerZone.h"

namespace studio
{
LowerZone::LowerZone (Arrange& arrange)  : a (arrange)
{
}

void LowerZone::refresh()
{
}

void LowerZone::tick()
{
}

void LowerZone::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
}
}
