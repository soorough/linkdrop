// LinkDrop - AGPL-3.0 (see LICENSE)
#include "ProgressParser.h"
#include "GrabCommand.h"

namespace linkdrop
{

namespace
{
    // yt-dlp prints "NA" for missing fields and may print floats for estimates.
    double parseNumber (const juce::String& s)
    {
        if (s.isEmpty() || ! s.containsOnly ("0123456789."))
            return -1.0;

        return s.getDoubleValue();
    }
}

OutputEvent parseOutputLine (const juce::String& rawLine)
{
    const auto line = rawLine.trimEnd();
    OutputEvent e;
    e.text = line;

    const juce::String progressMarker (markers::progress);
    const juce::String fileMarker (markers::file);

    if (line.startsWith (progressMarker + " "))
    {
        juce::StringArray parts;
        parts.addTokens (line.substring (progressMarker.length()), " ", {});
        parts.removeEmptyStrings();

        e.type = OutputEvent::Type::progress;

        const auto done = parseNumber (parts[0]);
        auto total = parseNumber (parts[1]);

        if (total <= 0.0)
            total = parseNumber (parts[2]);

        if (done >= 0.0 && total > 0.0)
            e.fraction = juce::jlimit (0.0, 1.0, done / total);

        return e;
    }

    if (line.startsWith (fileMarker + " "))
    {
        e.type = OutputEvent::Type::file;
        e.text = line.substring (fileMarker.length() + 1);
        return e;
    }

    if (line.startsWith ("ERROR:"))
    {
        e.type = OutputEvent::Type::error;
        e.text = line.substring (6).trim();
        return e;
    }

    if (line.startsWith ("WARNING:"))
    {
        e.type = OutputEvent::Type::warning;
        e.text = line.substring (8).trim();
        return e;
    }

    return e;
}

} // namespace linkdrop
