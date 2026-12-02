// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/GrabCommand.h"
#include "Core/UrlValidator.h"
#include "TestPaths.h"

using namespace linkdrop;

class GrabCommandTests final : public juce::UnitTest
{
public:
    GrabCommandTests() : juce::UnitTest ("Command construction", "LinkDrop") {}

    void runTest() override
    {
        const auto ytDlp = testFile ("/opt/homebrew/bin/yt-dlp");
        const auto ffmpeg = testFile ("/opt/homebrew/bin/ffmpeg");
        const auto dest = testFile ("/Users/me/Music/LinkDrop");

        beginTest ("grab arguments match the spec, as separate argv entries");
        {
            const auto args = buildGrabArguments ({ ytDlp, ffmpeg, dest, "https://example.com/watch?v=1" });

            const juce::StringArray expected {
                testPath ("/opt/homebrew/bin/yt-dlp"),
                "-x",
                "--audio-format", "wav",
                "--audio-quality", "0",
                "-o", testPath ("/Users/me/Music/LinkDrop/%(title)s.%(ext)s"),
                "--ffmpeg-location", testPath ("/opt/homebrew/bin/ffmpeg"),
                "--no-playlist",
                "--newline",
                "--progress",
                "--progress-template",
                "download:LINKDROP_PROGRESS %(progress.downloaded_bytes)s %(progress.total_bytes)s %(progress.total_bytes_estimate)s",
                "--print", "after_move:LINKDROP_FILE %(filepath)s",
                "--",
                "https://example.com/watch?v=1"
            };

            expectEquals (args.size(), expected.size());

            for (int i = 0; i < expected.size(); ++i)
                expectEquals (args[i], expected[i], "argument " + juce::String (i));
        }

        beginTest ("URL is the last argument and comes after --");
        {
            const auto args = buildGrabArguments ({ ytDlp, ffmpeg, dest, "https://example.com/x" });
            expectEquals (args[args.size() - 2], juce::String ("--"));
            expectEquals (args[args.size() - 1], juce::String ("https://example.com/x"));
            expectEquals (args.indexOf ("--"), args.size() - 2, "only one -- separator");
        }

        beginTest ("shell metacharacters and spaces are never split or quoted");
        {
            const auto check = validateUrl ("https://example.com/a;rm -rf ~");
            expect (! check.ok, "validator rejects the space");

            const juce::String url ("https://example.com/a;b|c&d$(whoami)`id`'q'\"q\"");
            expect (validateUrl (url).ok);

            const auto spacedDest = testFile ("/Users/me/My Music/Link Drop; $(x)");
            const auto args = buildGrabArguments ({ testFile ("/Applications/My Tools/yt-dlp"), ffmpeg, spacedDest, url });

            expectEquals (args[0], testPath ("/Applications/My Tools/yt-dlp"));
            expectEquals (args[args.size() - 1], url);
            expect (args.contains (testPath ("/Users/me/My Music/Link Drop; $(x)/%(title)s.%(ext)s")));
            expectEquals (args.size(), 19);
        }

        beginTest ("output template uses the chosen destination");
        {
            const auto args = buildGrabArguments ({ ytDlp, ffmpeg, testFile ("/Volumes/Samples/Grabs"), "https://example.com" });
            const auto o = args.indexOf ("-o");
            expect (o > 0);
            expectEquals (args[o + 1], testPath ("/Volumes/Samples/Grabs/%(title)s.%(ext)s"));
        }

        beginTest ("update and version arguments");
        {
            expect (buildUpdateArguments (ytDlp) == juce::StringArray { testPath ("/opt/homebrew/bin/yt-dlp"), "-U" });
            expect (buildVersionArguments (ytDlp) == juce::StringArray { testPath ("/opt/homebrew/bin/yt-dlp"), "--version" });
        }
    }
};

static GrabCommandTests grabCommandTests;
