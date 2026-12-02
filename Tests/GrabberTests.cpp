// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Grabber.h"
#include "Core/GrabCommand.h"
#include "Core/ToolLocator.h"
#include "Core/UrlValidator.h"

using namespace linkdrop;

/** Drives the real Grabber thread and ProcessRunner against a fake yt-dlp
    script, so the whole background pipeline is tested without the network.
    Set LINKDROP_INTEGRATION_URL to also grab a real link with the installed
    yt-dlp and ffmpeg (only use content you have the rights to). */
class GrabberTests final : public juce::UnitTest
{
public:
    GrabberTests() : juce::UnitTest ("Grabber", "LinkDrop") {}

    static juce::File writeScript (const juce::File& dir, const juce::String& name, const juce::String& body)
    {
        auto f = dir.getChildFile (name);
        f.replaceWithText ("#!/bin/sh\n" + body, false, false, "\n");
        f.setExecutePermission (true);
        return f;
    }

    static Grabber::Status waitUntilIdle (Grabber& g, int timeoutMs)
    {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;

        while (g.isBusy() && juce::Time::getMillisecondCounter() < end)
            juce::Thread::sleep (20);

        return g.getStatus();
    }

    void runTest() override
    {
       #if ! JUCE_WINDOWS
        const auto dir = juce::File::createTempFile ("linkdrop-grabber");
        dir.createDirectory();
        const auto dest = dir.getChildFile ("out dir");
        dest.createDirectory();

        // Echoes its arguments, reports progress and "downloads" a file.
        const auto fakeYtDlp = writeScript (dir, "yt-dlp", R"(
for a in "$@"; do printf '%s\n' "ARG:$a" >> "$(dirname "$0")/args.log"; done
echo "[generic] Extracting URL"
echo "LINKDROP_PROGRESS 10 100 NA"
echo "LINKDROP_PROGRESS 60 100 NA"
echo "LINKDROP_PROGRESS 100 100 NA"
out="$(dirname "$0")/out dir/Fake Title.wav"
printf 'RIFF' > "$out"
echo "LINKDROP_FILE $out"
)");

        beginTest ("successful grab records the file and passes argv intact");
        {
            Grabber g;
            std::vector<GrabRecord> grabbed;
            g.onGrabbed = [&] (const GrabRecord& r) { grabbed.push_back (r); };

            const juce::String url ("https://example.com/watch?v=1&x=$(id);y");
            expect (validateUrl (url).ok);

            Grabber::Job job;
            job.url = url;
            job.argv = buildGrabArguments ({ fakeYtDlp, juce::File ("/bin/echo"), dest, url });
            expect (g.start (job));
            expect (! g.start (job), "only one job at a time");

            const auto s = waitUntilIdle (g, 10000);
            expect (! s.busy);
            expect (! s.isError, s.message);
            expectEquals (s.message, juce::String ("Saved Fake Title.wav"));
            expectEquals ((int) grabbed.size(), 1);

            if (! grabbed.empty())
            {
                expectEquals (grabbed[0].url, url);
                expectEquals (grabbed[0].file.getFullPathName(), dest.getChildFile ("Fake Title.wav").getFullPathName());
            }

            juce::StringArray logged;
            logged.addLines (dir.getChildFile ("args.log").loadFileAsString());
            logged.removeEmptyStrings();
            expectEquals (logged[logged.size() - 1], "ARG:" + url);
            expect (logged.contains ("ARG:" + dest.getFullPathName() + "/%(title)s.%(ext)s"));
        }

        beginTest ("yt-dlp errors are reported with the hint");
        {
            const auto failing = writeScript (dir, "yt-dlp-fail", R"(
echo "[generic] Extracting URL"
echo "ERROR: Unsupported URL: https://example.com/nope" 1>&2
exit 1
)");
            Grabber g;
            bool called = false;
            g.onGrabbed = [&] (const GrabRecord&) { called = true; };

            Grabber::Job job;
            job.url = "https://example.com/nope";
            job.argv = { failing.getFullPathName(), "--", job.url };
            job.failHint = "Try updating.";
            expect (g.start (job));

            const auto s = waitUntilIdle (g, 10000);
            expect (s.isError);
            expectEquals (s.message, juce::String ("Unsupported URL: https://example.com/nope Try updating."));
            expect (! called);
        }

        beginTest ("exit 0 without a file is an error");
        {
            const auto silent = writeScript (dir, "yt-dlp-silent", "exit 0\n");
            Grabber g;
            Grabber::Job job;
            job.argv = { silent.getFullPathName() };
            expect (g.start (job));
            const auto s = waitUntilIdle (g, 10000);
            expect (s.isError);
        }

        beginTest ("cancel stops the process quickly");
        {
            const auto slow = writeScript (dir, "yt-dlp-slow", R"(
echo "LINKDROP_PROGRESS 1 100 NA"
sleep 30
)");
            Grabber g;
            Grabber::Job job;
            job.argv = { slow.getFullPathName() };
            expect (g.start (job));

            juce::Thread::sleep (300);
            expect (g.isBusy());

            const auto start = juce::Time::getMillisecondCounter();
            g.cancel();
            const auto s = waitUntilIdle (g, 5000);
            expect (! s.busy);
            expectEquals (s.message, juce::String ("Cancelled."));
            expect (juce::Time::getMillisecondCounter() - start < 4000);
        }

        beginTest ("destroying a busy grabber doesn't hang");
        {
            const auto slow = dir.getChildFile ("yt-dlp-slow");
            const auto start = juce::Time::getMillisecondCounter();
            {
                Grabber g;
                Grabber::Job job;
                job.argv = { slow.getFullPathName() };
                expect (g.start (job));
                juce::Thread::sleep (200);
            }
            expect (juce::Time::getMillisecondCounter() - start < 5000);
        }

        beginTest ("a missing program is reported");
        {
            Grabber g;
            Grabber::Job job;
            job.argv = { dir.getChildFile ("does-not-exist").getFullPathName() };
            expect (g.start (job));
            const auto s = waitUntilIdle (g, 5000);
            expect (s.isError);
            expect (s.message.startsWith ("Couldn't start"), s.message);
        }

        if (const auto realUrl = juce::SystemStats::getEnvironmentVariable ("LINKDROP_INTEGRATION_URL", {}); realUrl.isNotEmpty())
        {
            beginTest ("integration: real yt-dlp grab of " + realUrl);

            const auto ytDlp = findTool ("yt-dlp", {});
            const auto ffmpeg = findTool ("ffmpeg", {});
            const auto check = validateUrl (realUrl);
            expect (check.ok, check.error);
            expect (ytDlp != juce::File() && ffmpeg != juce::File(), "yt-dlp and ffmpeg must be installed");

            if (check.ok && ytDlp != juce::File() && ffmpeg != juce::File())
            {
                Grabber g;
                std::vector<GrabRecord> grabbed;
                g.onGrabbed = [&] (const GrabRecord& r) { grabbed.push_back (r); };

                Grabber::Job job;
                job.url = check.url;
                job.argv = buildGrabArguments ({ ytDlp, ffmpeg, dest, check.url });
                job.extraPath = homebrewBinDirectories();
                expect (g.start (job));

                const auto s = waitUntilIdle (g, 300000);
                expect (! s.isError, s.message);
                expectEquals ((int) grabbed.size(), 1);

                if (! grabbed.empty())
                {
                    expect (grabbed[0].file.existsAsFile());
                    expect (grabbed[0].file.hasFileExtension ("wav"));
                    logMessage ("Grabbed " + grabbed[0].file.getFullPathName()
                                + " (" + juce::File::descriptionOfSizeInBytes (grabbed[0].file.getSize()) + ")");
                }
            }
        }

        dir.deleteRecursively();
       #endif
    }
};

static GrabberTests grabberTests;
