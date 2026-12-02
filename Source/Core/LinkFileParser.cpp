// LinkDrop - AGPL-3.0 (see LICENSE)
#include "LinkFileParser.h"

namespace linkdrop
{

namespace
{
    constexpr juce::int64 maxLinkFileSize = 64 * 1024;

    juce::String urlFromWeblocXml (const juce::String& content)
    {
        const auto xml = juce::parseXML (content);

        if (xml == nullptr)
            return {};

        // <plist><dict><key>URL</key><string>https://…</string></dict></plist>
        if (auto* dict = xml->getChildByName ("dict"))
        {
            bool nextIsUrl = false;

            for (auto* child : dict->getChildIterator())
            {
                if (nextIsUrl && child->hasTagName ("string"))
                    return child->getAllSubText().trim();

                nextIsUrl = child->hasTagName ("key") && child->getAllSubText().trim() == "URL";
            }
        }

        return {};
    }
}

juce::String extractLinkFromText (const juce::String& text)
{
    juce::StringArray lines;
    lines.addLines (text);
    lines.trim();
    lines.removeEmptyStrings();

    for (const auto& line : lines)
        if (line.startsWithIgnoreCase ("URL="))
            return line.substring (4).trim();

    return lines[0];
}

juce::String extractLinkFromFile (const juce::File& file)
{
    if (! file.existsAsFile() || file.getSize() > maxLinkFileSize)
        return {};

    const auto ext = file.getFileExtension().toLowerCase();

    if (ext == ".webloc")
    {
        // Binary plists are converted by macOS's plutil; XML ones parse directly.
        const auto content = file.loadFileAsString();

        if (content.trimStart().startsWith ("<"))
            return urlFromWeblocXml (content);

       #if JUCE_MAC
        juce::ChildProcess plutil;

        if (plutil.start (juce::StringArray { "/usr/bin/plutil", "-convert", "xml1", "-o", "-", file.getFullPathName() },
                          juce::ChildProcess::wantStdOut))
        {
            const auto converted = plutil.readAllProcessOutput();

            if (plutil.waitForProcessToFinish (2000))
                return urlFromWeblocXml (converted);

            plutil.kill();
        }
       #endif

        return {};
    }

    if (ext == ".url")
        return extractLinkFromText (file.loadFileAsString());

    return {};
}

} // namespace linkdrop
