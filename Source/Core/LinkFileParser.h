// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

/** Pulls a link out of dragged text: the first non-empty line, or the
    "URL=" line of an InternetShortcut. Returns an empty string if none. */
juce::String extractLinkFromText (const juce::String& text);

/** Reads the link from a dropped .webloc (macOS) or .url (Windows) file.
    Returns an empty string for anything else. */
juce::String extractLinkFromFile (const juce::File& file);

} // namespace linkdrop
