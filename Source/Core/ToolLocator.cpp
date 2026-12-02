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

juce::StringArray wellKnownToolDirectories()
{
   #if JUCE_WINDOWS
    juce::StringArray dirs;
    const auto env = [] (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}); };

    if (const auto local = env ("LOCALAPPDATA"); local.isNotEmpty())
        dirs.add (juce::File (local).getChildFile ("Microsoft\\WinGet\\Links").getFullPathName());

    if (const auto scoop = env ("SCOOP"); scoop.isNotEmpty())
        dirs.add (juce::File (scoop).getChildFile ("shims").getFullPathName());

    if (const auto home = env ("USERPROFILE"); home.isNotEmpty())
        dirs.add (juce::File (home).getChildFile ("scoop\\shims").getFullPathName());

    if (const auto choco = env ("ChocolateyInstall"); choco.isNotEmpty())
        dirs.add (juce::File (choco).getChildFile ("bin").getFullPathName());

    if (const auto data = env ("ProgramData"); data.isNotEmpty())
        dirs.add (juce::File (data).getChildFile ("chocolatey\\bin").getFullPathName());

    dirs.removeDuplicates (true);
    return dirs;
   #else
    return homebrewBinDirectories();
   #endif
}

juce::String executableName (const juce::String& tool)
{
   #if JUCE_WINDOWS
    return tool.endsWithIgnoreCase (".exe") ? tool : tool + ".exe";
   #else
    return tool;
   #endif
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
    dirs.addArray (wellKnownToolDirectories());
    dirs.trim();
    dirs.removeEmptyStrings();
   #if JUCE_WINDOWS
    dirs.removeDuplicates (true);
   #else
    dirs.removeDuplicates (false);
   #endif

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
    const auto fileName = executableName (name);

    if (overridePath.isNotEmpty() && juce::File::isAbsolutePath (overridePath))
    {
        const juce::File f (overridePath);

        if (isExecutableFile (f))
            return f;

        // A folder is fine too: look for the tool inside it.
        if (f.isDirectory() && isExecutableFile (f.getChildFile (fileName)))
            return f.getChildFile (fileName);
    }

    for (const auto& dir : searchDirectories)
    {
        const auto candidate = juce::File (dir).getChildFile (fileName);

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
