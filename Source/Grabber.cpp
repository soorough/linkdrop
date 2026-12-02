// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Grabber.h"
#include "Core/ProcessRunner.h"
#include "Core/ProgressParser.h"

namespace linkdrop
{

Grabber::Grabber() : juce::Thread ("LinkDrop grabber") {}

Grabber::~Grabber()
{
    // The ProcessRunner in run() terminates the child when the loop exits.
    stopThread (8000);
}

bool Grabber::start (Job newJob)
{
    {
        const juce::ScopedLock sl (lock);

        if (status.busy)
            return false;

        status = { true, -1.0, newJob.kind == Kind::grab ? "Starting yt-dlp..." : "Checking for yt-dlp updates...", false };
    }

    // The previous job has published its final status; let its thread finish.
    stopThread (2000);

    job = std::move (newJob);
    startThread (juce::Thread::Priority::low);
    return true;
}

void Grabber::cancel()
{
    signalThreadShouldExit();
}

Grabber::Status Grabber::getStatus() const
{
    const juce::ScopedLock sl (lock);
    return status;
}

bool Grabber::isBusy() const
{
    const juce::ScopedLock sl (lock);
    return status.busy;
}

void Grabber::setStatus (bool busy, double progress, const juce::String& message, bool isError)
{
    const juce::ScopedLock sl (lock);
    status = { busy, progress, message, isError };
}

void Grabber::run()
{
    if (job.kind == Kind::grab)
        runGrab();
    else
        runUpdate();
}

namespace
{
    struct RunResult
    {
        bool cancelled = false;
        int exitCode = -1;
        juce::String startError;
    };

    /** Runs argv, feeding each output line to onLine, until it exits or the thread is asked to stop. */
    template <typename LineFn>
    RunResult runProcess (juce::Thread& thread, const juce::StringArray& argv,
                          const juce::StringArray& extraPath, LineFn&& onLine)
    {
        RunResult result;
        ProcessRunner runner;

        if (const auto started = runner.start (argv, extraPath); started.failed())
        {
            result.startError = started.getErrorMessage();
            return result;
        }

        for (;;)
        {
            if (thread.threadShouldExit())
            {
                result.cancelled = true;
                runner.terminate();

                if (! runner.waitForExit (3000))
                    runner.forceKill();

                result.exitCode = runner.waitForExit().value_or (-1);
                return result;
            }

            juce::StringArray lines;
            const auto more = runner.readLines (lines, 100);

            for (const auto& line : lines)
                onLine (line);

            if (! more)
                break;
        }

        result.exitCode = runner.waitForExit().value_or (-1);
        return result;
    }
}

void Grabber::runGrab()
{
    juce::String filePath, lastError, lastLine;
    bool converting = false;

    const auto result = runProcess (*this, job.argv, job.extraPath, [&] (const juce::String& line)
    {
        const auto e = parseOutputLine (line);

        switch (e.type)
        {
            case OutputEvent::Type::progress:
                if (e.fraction >= 0.999)
                {
                    converting = true;
                    setStatus (true, -1.0, "Converting to WAV...", false);
                }
                else if (! converting)
                {
                    setStatus (true, e.fraction,
                               e.fraction < 0 ? juce::String ("Downloading...")
                                              : "Downloading... " + juce::String (juce::roundToInt (e.fraction * 100.0)) + "%",
                               false);
                }
                break;

            case OutputEvent::Type::file:    filePath = e.text; break;
            case OutputEvent::Type::error:   lastError = e.text; break;
            case OutputEvent::Type::warning: break;
            case OutputEvent::Type::other:   if (e.text.isNotEmpty()) lastLine = e.text; break;
        }
    });

    if (result.startError.isNotEmpty())
        return setStatus (false, 0.0, result.startError, true);

    if (result.cancelled)
        return setStatus (false, 0.0, "Cancelled.", false);

    const juce::File file (filePath);

    if (result.exitCode == 0 && juce::File::isAbsolutePath (filePath) && file.existsAsFile())
    {
        if (onGrabbed)
            onGrabbed ({ job.url, file, juce::Time::getCurrentTime() });

        return setStatus (false, 1.0, "Saved " + file.getFileName(), false);
    }

    auto message = lastError.isNotEmpty() ? lastError
                 : lastLine.isNotEmpty()  ? lastLine
                 : result.exitCode == 0   ? juce::String ("yt-dlp finished but didn't report a file.")
                                          : "yt-dlp failed (exit code " + juce::String (result.exitCode) + ").";

    if (job.failHint.isNotEmpty())
        message << " " << job.failHint;

    setStatus (false, 0.0, message, true);
}

void Grabber::runUpdate()
{
    juce::String lastError, lastLine;

    const auto result = runProcess (*this, job.argv, job.extraPath, [&] (const juce::String& line)
    {
        const auto e = parseOutputLine (line);

        if (e.type == OutputEvent::Type::error)
            lastError = e.text;
        else if (e.text.trim().isNotEmpty())
            lastLine = e.text.trim();
    });

    if (result.startError.isNotEmpty())
        return setStatus (false, 0.0, result.startError, true);

    if (result.cancelled)
        return setStatus (false, 0.0, "Update cancelled.", false);

    if (result.exitCode == 0 && lastError.isEmpty())
        return setStatus (false, 1.0, lastLine.isNotEmpty() ? lastLine : juce::String ("yt-dlp is up to date."), false);

    auto message = lastError.isNotEmpty() ? lastError
                 : lastLine.isNotEmpty()  ? lastLine
                                          : "yt-dlp -U failed (exit code " + juce::String (result.exitCode) + ").";

    if (job.failHint.isNotEmpty())
        message << " " << job.failHint;

    setStatus (false, 0.0, message, true);
}

} // namespace linkdrop
