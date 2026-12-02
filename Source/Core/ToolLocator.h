// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

namespace linkdrop
{

/** Homebrew's default prefixes on Apple Silicon and Intel. DAWs launched from
    the Dock usually don't have these on PATH, so they are always searched. */
juce::StringArray homebrewBinDirectories();

/** Folders package managers install tools into, searched after PATH.
    macOS: Homebrew. Windows: winget, Scoop and Chocolatey. */
juce::StringArray wellKnownToolDirectories();

/** The file name of a tool on this platform: "yt-dlp" on macOS, "yt-dlp.exe" on Windows. */
juce::String executableName (const juce::String& tool);

/** PATH entries followed by wellKnownToolDirectories(), without duplicates. */
juce::StringArray toolSearchDirectories (const juce::String& pathEnvironment);

/** True if the file exists and the current user can execute it. */
bool isExecutableFile (const juce::File& file);

/** Finds an executable called `name`.
    A non-empty `userOverride` wins if it is executable; otherwise each of
    `searchDirectories` is tried in order. Returns an invalid File if not found. */
juce::File findTool (const juce::String& name,
                     const juce::String& userOverride,
                     const juce::StringArray& searchDirectories);

/** Convenience: searches the current process PATH plus the well-known folders. */
juce::File findTool (const juce::String& name, const juce::String& userOverride);

} // namespace linkdrop
