// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

/** Markers yt-dlp is told to print so its output can be parsed reliably. */
namespace markers
{
    inline constexpr const char* progress = "LINKDROP_PROGRESS";
    inline constexpr const char* file     = "LINKDROP_FILE";
}

struct GrabRequest
{
    juce::File ytDlp;
    juce::File ffmpeg;
    juce::File destination;
    juce::String url; // must already have passed validateUrl()
};

/** The full argument vector (argv[0] is the yt-dlp path) for a grab.
    The URL is always the final argument, after "--", so it can never be
    read as an option. These are passed straight to exec, never to a shell. */
juce::StringArray buildGrabArguments (const GrabRequest& request);

/** argv for "yt-dlp -U". */
juce::StringArray buildUpdateArguments (const juce::File& ytDlp);

/** argv for "yt-dlp --version". */
juce::StringArray buildVersionArguments (const juce::File& ytDlp);

} // namespace linkdrop
