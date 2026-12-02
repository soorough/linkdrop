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
        auto f = dir.getChildFile (name);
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

        beginTest ("search directories: PATH order, then Homebrew, no duplicates or relative entries");
        {
            const auto dirs = toolSearchDirectories ("/usr/bin:/bin::relative/bin:/opt/homebrew/bin:/usr/bin");
            expect (dirs == juce::StringArray { "/usr/bin", "/bin", "/opt/homebrew/bin", "/usr/local/bin" },
                    dirs.joinIntoString (":"));

            const auto minimal = toolSearchDirectories ("/usr/bin:/bin:/usr/sbin:/sbin");
            expect (minimal.contains ("/opt/homebrew/bin"));
            expect (minimal.contains ("/usr/local/bin"));
        }

        beginTest ("finds the first executable match in order");
        {
            makeTool (a, "yt-dlp", true);
            const auto inB = makeTool (b, "yt-dlp", true);

            expectEquals (findTool ("yt-dlp", {}, { a.getFullPathName(), b.getFullPathName() }).getFullPathName(),
                          a.getChildFile ("yt-dlp").getFullPathName());
            expectEquals (findTool ("yt-dlp", {}, { root.getChildFile ("missing").getFullPathName(), b.getFullPathName() }).getFullPathName(),
                          inB.getFullPathName());
        }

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
            const auto fallback = a.getChildFile ("yt-dlp");
            expectEquals (findTool ("yt-dlp", root.getChildFile ("nope").getFullPathName(), { a.getFullPathName() }).getFullPathName(),
                          fallback.getFullPathName());
            expectEquals (findTool ("yt-dlp", "yt-dlp", { a.getFullPathName() }).getFullPathName(),
                          fallback.getFullPathName());
            const auto notExec = makeTool (custom, "ffmpeg", false);
            expectEquals (findTool ("ffmpeg", notExec.getFullPathName(), { b.getFullPathName() }).getFullPathName(),
                          b.getChildFile ("ffmpeg").getFullPathName());
        }

        root.deleteRecursively();
    }
};

static ToolLocatorTests toolLocatorTests;
