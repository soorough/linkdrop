// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/ProcessRunner.h"

using namespace linkdrop;

class ProcessRunnerTests final : public juce::UnitTest
{
public:
    ProcessRunnerTests() : juce::UnitTest ("Process runner", "LinkDrop") {}

    static juce::StringArray runToEnd (ProcessRunner& r)
    {
        juce::StringArray all;
        while (r.readLines (all, 1000)) {}
        return all;
    }

    void runTest() override
    {
       #if ! JUCE_WINDOWS
        beginTest ("arguments reach the program verbatim (no shell)");
        {
            ProcessRunner r;
            const juce::StringArray argv { "/bin/echo", "a;b", "$(whoami)", "`id`", "c d", "*", "'q'" };
            expect (r.start (argv).wasOk());
            const auto lines = runToEnd (r);
            expectEquals (lines.size(), 1);
            expectEquals (lines[0], juce::String ("a;b $(whoami) `id` c d * 'q'"));
            expectEquals (r.waitForExit().value_or (-99), 0);
        }

        beginTest ("stdout and stderr are both captured, line by line");
        {
            ProcessRunner r;
            expect (r.start ({ "/bin/sh", "-c", "echo out; echo err 1>&2; printf 'no newline'" }).wasOk());
            const auto lines = runToEnd (r);
            expect (lines.contains ("out"));
            expect (lines.contains ("err"));
            expect (lines.contains ("no newline"));
        }

        beginTest ("exit codes");
        {
            ProcessRunner r;
            expect (r.start ({ "/usr/bin/false" }).wasOk());
            runToEnd (r);
            expectEquals (r.waitForExit().value_or (-99), 1);
        }

        beginTest ("extra PATH directories come first");
        {
            ProcessRunner r;
            expect (r.start ({ "/usr/bin/env" }, { "/linkdrop/test/bin" }).wasOk());
            const auto lines = runToEnd (r);
            juce::String path;
            for (const auto& l : lines)
                if (l.startsWith ("PATH="))
                    path = l;
            expect (path.startsWith ("PATH=/linkdrop/test/bin:"), path);
            r.waitForExit();
        }

        beginTest ("relative or missing programs are refused");
        {
            ProcessRunner r1;
            expect (r1.start ({ "echo", "hi" }).failed());

            ProcessRunner r2;
            expect (r2.start ({ "/definitely/not/here" }).failed());
        }

        beginTest ("terminate stops a running process group");
        {
            ProcessRunner r;
            expect (r.start ({ "/bin/sh", "-c", "sleep 30 & sleep 30; wait" }).wasOk());
            juce::StringArray ignored;
            r.readLines (ignored, 100);
            expect (r.isRunning());

            const auto start = juce::Time::getMillisecondCounter();
            r.terminate();
            const auto code = r.waitForExit (3000);
            expect (code.has_value(), "process should exit after SIGTERM");
            expect (*code >= 128);
            expect (juce::Time::getMillisecondCounter() - start < 3000);
            expect (! r.isRunning());
        }

        beginTest ("waitForExit times out while running; destructor cleans up");
        {
            auto r = std::make_unique<ProcessRunner>();
            expect (r->start ({ "/bin/sleep", "30" }).wasOk());
            expect (! r->waitForExit (50).has_value());
            const auto start = juce::Time::getMillisecondCounter();
            r.reset();
            expect (juce::Time::getMillisecondCounter() - start < 3000);
        }
       #endif
    }
};

static ProcessRunnerTests processRunnerTests;
