// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace linkdrop
{

/** Runs a child process from an argument vector (never through a shell),
    merging stdout and stderr into one stream that is read line by line.

    On POSIX the child gets its own process group so that terminate() also stops
    anything it spawned (yt-dlp runs ffmpeg). `extraPathDirectories` are put
    in front of the child's PATH, because plug-in hosts launched from the Dock
    have a minimal PATH and yt-dlp looks there for helpers such as deno.

    Use one instance from one thread, except terminate() and forceKill(),
    which may be called from any thread. The destructor stops the process
    if it is still running.
*/
class ProcessRunner
{
public:
    ProcessRunner();
    ~ProcessRunner();

    /** argv[0] must be an absolute path to the executable. */
    juce::Result start (const juce::StringArray& argv,
                        const juce::StringArray& extraPathDirectories = {});

    /** Waits up to timeoutMs for output and appends any complete lines.
        Returns false once the process has closed its output and all lines
        have been returned. */
    bool readLines (juce::StringArray& lines, int timeoutMs);

    /** Waits up to timeoutMs (-1 = forever) for the process to exit.
        Returns its exit code (128 + signal number if it was killed), or
        std::nullopt if it is still running when the timeout expires. */
    std::optional<int> waitForExit (int timeoutMs = -1);

    /** Sends SIGTERM to the process group. Safe from any thread. */
    void terminate();

    /** Sends SIGKILL to the process group. Safe from any thread. */
    void forceKill();

    bool isRunning() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE (ProcessRunner)
};

} // namespace linkdrop
