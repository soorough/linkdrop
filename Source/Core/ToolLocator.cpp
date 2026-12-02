// LinkDrop - AGPL-3.0 (see LICENSE)
#include "ToolLocator.h"

#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

namespace linkdrop
{

juce::StringArray homebrewBinDirectories()
{
    return { "/opt/homebrew/bin", "/usr/local/bin" };
}

juce::StringArray toolSearchDirectories (const juce::String& pathEnvironment)
{
   #if JUCE_WINDOWS
    constexpr auto separator = ";";
   #else
    constexpr auto separator = ":";
   #endif

    juce::StringArray dirs;
    dirs.addTokens (pathEnvironment, separator, {});
    dirs.addArray (homebrewBinDirectories());
    dirs.trim();
    dirs.removeEmptyStrings();
    dirs.removeDuplicates (false);

    // Relative PATH entries depend on the host's working directory; never trust them.
    juce::StringArray absolute;

    for (const auto& d : dirs)
        if (juce::File::isAbsolutePath (d))
            absolute.add (d);

    return absolute;
}

bool isExecutableFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

   #if JUCE_WINDOWS
    return true;
   #else
    return ::access (file.getFullPathName().toRawUTF8(), X_OK) == 0;
   #endif
}

juce::File findTool (const juce::String& name,
                     const juce::String& userOverride,
                     const juce::StringArray& searchDirectories)
{
    const auto overridePath = userOverride.trim();

    if (overridePath.isNotEmpty() && juce::File::isAbsolutePath (overridePath))
    {
        const juce::File f (overridePath);

        if (isExecutableFile (f))
            return f;

        // A folder is fine too: look for the tool inside it.
        if (f.isDirectory() && isExecutableFile (f.getChildFile (name)))
            return f.getChildFile (name);
    }

    for (const auto& dir : searchDirectories)
    {
        const auto candidate = juce::File (dir).getChildFile (name);

        if (isExecutableFile (candidate))
            return candidate;
    }

    return {};
}

juce::File findTool (const juce::String& name, const juce::String& userOverride)
{
    return findTool (name, userOverride,
                     toolSearchDirectories (juce::SystemStats::getEnvironmentVariable ("PATH", {})));
}

} // namespace linkdrop
