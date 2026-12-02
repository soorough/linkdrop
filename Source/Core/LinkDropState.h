// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

struct GrabRecord
{
    juce::String url;
    juce::File file;
    juce::Time time;

    bool operator== (const GrabRecord& o) const { return url == o.url && file == o.file && time == o.time; }
};

/** Everything LinkDrop saves in the host project. Plain data; the processor
    guards it with a lock. */
struct LinkDropState
{
    static constexpr int maxRecent = 25;

    juce::File destination = defaultDestination();
    std::vector<GrabRecord> recent; // newest first
    juce::String lastUrl;           // contents of the URL box

    static juce::File defaultDestination();

    /** Adds to the top of the list. An older entry for the same file is
        replaced; the list is trimmed to maxRecent. */
    void addRecord (const GrabRecord& record);

    std::unique_ptr<juce::XmlElement> toXml() const;

    /** Missing or malformed fields keep their defaults. */
    static LinkDropState fromXml (const juce::XmlElement& xml);

    static constexpr const char* xmlTag = "LinkDropState";
};

} // namespace linkdrop
