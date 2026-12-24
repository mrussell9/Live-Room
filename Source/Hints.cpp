#include "Hints.h"

namespace ui::hints
{
String get (const File& folder, const String& name)
{
    const auto xml = parseXML (fileIn (folder));
    return xml != nullptr ? xml->getStringAttribute (name) : String();
}

void set (const File& folder, const String& name, const String& value)
{
    auto xml = parseXML (fileIn (folder));

    if (xml == nullptr)
        xml = std::make_unique<XmlElement> ("Hints");

    if (value.isEmpty())   xml->removeAttribute (name);
    else                   xml->setAttribute (name, value);

    xml->writeTo (fileIn (folder));
}

bool seen (const File& folder, const String& name)
{
    const auto xml = parseXML (fileIn (folder));
    return xml != nullptr && xml->getBoolAttribute (name);
}

void markSeen (const File& folder, const String& name)   { set (folder, name, "1"); }

bool guideAtLaunch (const File& folder, bool bandIsEmpty, bool bandUnreadable)
{
    const auto flag = get (folder, "firstRun");

    if (flag == "started")
        return true;   // (quit half way: back at the first step not done)

    if (flag.isNotEmpty() || bandUnreadable)
        return false;  // (decided before; or a band that could not be read, a fault and not a first run: nothing written)

    if (! bandIsEmpty)
    {
        set (folder, "firstRun", "notNeeded");   // (a band from before the guide: it never sees it)
        return false;
    }

    set (folder, "firstRun", "started");
    return true;
}
}
