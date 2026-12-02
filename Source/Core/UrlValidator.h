// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

struct UrlCheck
{
    bool ok = false;
    juce::String url;   // normalised: lower-case scheme and host, surrounding whitespace removed
    juce::String host;  // lower-case host name, no port
    juce::String error; // user-facing reason when !ok
};

/** Checks that user input is an https:// URL with a real host name before
    anything is passed to yt-dlp.

    Rejected: other schemes, missing or malformed hosts, single-label hosts
    (e.g. "localhost"), IP literals, user-info ("user:pass@"), whitespace or
    control characters anywhere, and anything longer than 2048 characters.
*/
UrlCheck validateUrl (const juce::String& input);

} // namespace linkdrop
