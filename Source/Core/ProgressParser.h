// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

struct OutputEvent
{
    enum class Type { other, progress, file, error, warning };

    Type type = Type::other;
    double fraction = -1.0; // progress: 0..1, or -1 when the total size is unknown
    juce::String text;      // file: absolute path; error/warning/other: the message
};

/** Interprets one line of yt-dlp output produced by buildGrabArguments(). */
OutputEvent parseOutputLine (const juce::String& line);

} // namespace linkdrop
