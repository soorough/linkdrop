// LinkDrop - AGPL-3.0 (see LICENSE)
#include "LinkDropState.h"

namespace linkdrop
{

juce::File LinkDropState::defaultDestination()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LinkDrop");
}

void LinkDropState::addRecord (const GrabRecord& record)
{
    recent.erase (std::remove_if (recent.begin(), recent.end(),
                                  [&] (const GrabRecord& r) { return r.file == record.file; }),
                  recent.end());

    recent.insert (recent.begin(), record);

    if ((int) recent.size() > maxRecent)
        recent.resize ((size_t) maxRecent);
}

std::unique_ptr<juce::XmlElement> LinkDropState::toXml() const
{
    auto xml = std::make_unique<juce::XmlElement> (xmlTag);
    xml->setAttribute ("version", 1);
    xml->setAttribute ("destination", destination.getFullPathName());
    xml->setAttribute ("lastUrl", lastUrl);

    for (const auto& r : recent)
    {
        auto* e = xml->createNewChildElement ("Grab");
        e->setAttribute ("url", r.url);
        e->setAttribute ("file", r.file.getFullPathName());
        e->setAttribute ("time", juce::String (r.time.toMilliseconds()));
    }

    return xml;
}

LinkDropState LinkDropState::fromXml (const juce::XmlElement& xml)
{
    LinkDropState s;

    if (! xml.hasTagName (xmlTag))
        return s;

    const auto dest = xml.getStringAttribute ("destination");

    if (juce::File::isAbsolutePath (dest))
        s.destination = juce::File (dest);

    s.lastUrl = xml.getStringAttribute ("lastUrl");

    for (auto* e : xml.getChildWithTagNameIterator ("Grab"))
    {
        const auto file = e->getStringAttribute ("file");

        if (! juce::File::isAbsolutePath (file))
            continue;

        GrabRecord r;
        r.url = e->getStringAttribute ("url");
        r.file = juce::File (file);
        r.time = juce::Time (e->getStringAttribute ("time").getLargeIntValue());
        s.recent.push_back (r);

        if ((int) s.recent.size() >= maxRecent)
            break;
    }

    return s;
}

} // namespace linkdrop
