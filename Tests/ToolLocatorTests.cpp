// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/ToolLocator.h"

using namespace linkdrop;

class ToolLocatorTests final : public juce::UnitTest
{
public:
    ToolLocatorTests() : juce::UnitTest ("Tool locator", "LinkDrop") {}

    static juce::File makeTool (const juce::File& dir, const juce::String& name, bool executable)
    {
        dir.createDirectory();
        auto f = dir.getChildFile (executableName (name));
        f.replaceWithText ("#!/bin/sh\nexit 0\n", false, false, "\n");
        f.setExecutePermission (executable);
        return f;
    }

    void runTest() override
    {
        const auto root = juce::File::createTempFile ("linkdrop-tools");
        root.createDirectory();
        const auto a = root.getChildFile ("a");
        const auto b = root.getChildFile ("b");
        const auto custom = root.getChildFile ("custom dir");

       #if JUCE_WINDOWS
        beginTest ("search directories: PATH order (;-separated), case-insensitive duplicates, no relative entries");
        {
            const auto dirs = toolSearchDirectories ("C:\\Windows\\system32;;relative\\bin;C:\\Tools;c:\\tools");
            expectEquals (dirs[0], juce::String ("C:\\Windows\\system32"));
            expectEquals (dirs[1], juce::String ("C:\\Tools"));
            expect (! dirs.contains ("relative\\bin"));
            expect (! dirs.contains ("c:\\tools"));
        }

        beginTest ("tools are looked up as .exe");
        expectEquals (executableName ("yt-dlp"), juce::String ("yt-dlp.exe"));
        expectEquals (executableName ("ffmpeg.exe"), juce::String ("ffmpeg.exe"));
       #else
        beginTest ("search directories: PATH order, then Homebrew, no duplicates or relative entries");
        {
            const auto dirs = toolSearchDirectories ("/usr/bin:/bin::relative/bin:/opt/homebrew/bin:/usr/bin");
            expect (dirs == juce::StringArray { "/usr/bin", "/bin", "/opt/homebrew/bin", "/usr/local/bin" },
                    dirs.joinIntoString (":"));

            const auto minimal = toolSearchDirectories ("/usr/bin:/bin:/usr/sbin:/sbin");
            expect (minimal.contains ("/opt/homebrew/bin"));
            expect (minimal.contains ("/usr/local/bin"));
        }
       #endif

        beginTest ("finds the first executable match in order");
        {
            makeTool (a, "yt-dlp", true);
            const auto inB = makeTool (b, "yt-dlp", true);

            expectEquals (findTool ("yt-dlp", {}, { a.getFullPathName(), b.getFullPathName() }).getFullPathName(),
                          a.getChildFile (executableName ("yt-dlp")).getFullPathName());
            expectEquals (findTool ("yt-dlp", {}, { root.getChildFile ("missing").getFullPathName(), b.getFullPathName() }).getFullPathName(),
                          inB.getFullPathName());
        }

       #if ! JUCE_WINDOWS // Windows has no execute bit
        beginTest ("skips files that are not executable");
        {
            makeTool (a, "ffmpeg", false);
            const auto good = makeTool (b, "ffmpeg", true);
            expectEquals (findTool ("ffmpeg", {}, { a.getFullPathName(), b.getFullPathName() }).getFullPathName(),
                          good.getFullPathName());
            expect (! isExecutableFile (a.getChildFile ("ffmpeg")));
            expect (isExecutableFile (good));
            expect (! isExecutableFile (a)); // a directory
        }
       #endif

        beginTest ("returns an invalid file when nothing is found");
        {
            expect (findTool ("not-a-real-tool", {}, { a.getFullPathName(), b.getFullPathName() }) == juce::File());
        }

        beginTest ("user override wins, as a file or as its folder");
        {
            const auto mine = makeTool (custom, "yt-dlp", true);
            expectEquals (findTool ("yt-dlp", mine.getFullPathName(), { a.getFullPathName() }).getFullPathName(),
                          mine.getFullPathName());
            expectEquals (findTool ("yt-dlp", "  " + custom.getFullPathName() + "  ", { a.getFullPathName() }).getFullPathName(),
                          mine.getFullPathName());
        }

        beginTest ("a broken or relative override falls back to searching");
        {
            const auto fallback = a.getChildFile (executableName ("yt-dlp"));
            expectEquals (findTool ("yt-dlp", root.getChildFile ("nope").getFullPathName(), { a.getFullPathName() }).getFullPathName(),
                          fallback.getFullPathName());
            expectEquals (findTool ("yt-dlp", "yt-dlp", { a.getFullPathName() }).getFullPathName(),
                          fallback.getFullPathName());
           #if ! JUCE_WINDOWS
            const auto notExec = makeTool (custom, "ffmpeg", false);
            expectEquals (findTool ("ffmpeg", notExec.getFullPathName(), { b.getFullPathName() }).getFullPathName(),
                          b.getChildFile ("ffmpeg").getFullPathName());
           #endif
        }

        root.deleteRecursively();
    }
};

static ToolLocatorTests toolLocatorTests;
