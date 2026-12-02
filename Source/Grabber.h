// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>
#include "Core/LinkDropState.h"

namespace linkdrop
{

/** Runs one yt-dlp job at a time on its own background thread.
    Never touches the audio thread. The UI polls getStatus() on a timer. */
class Grabber : private juce::Thread
{
public:
    enum class Kind { grab, update };

    struct Job
    {
        Kind kind = Kind::grab;
        juce::StringArray argv;
        juce::StringArray extraPath;
        juce::String url;        // grab only: recorded in the history
        juce::String failHint;   // appended to error messages, e.g. how to update
    };

    struct Status
    {
        bool busy = false;
        double progress = 0.0;   // 0..1, or -1 for "working, size unknown"
        juce::String message;
        bool isError = false;
    };

    Grabber();
    ~Grabber() override;

    /** Called on the worker thread when a grab succeeds. */
    std::function<void (const GrabRecord&)> onGrabbed;

    /** Returns false if a job is already running. */
    bool start (Job job);

    void cancel();

    Status getStatus() const;
    bool isBusy() const;

private:
    void run() override;
    void runGrab();
    void runUpdate();
    void setStatus (bool busy, double progress, const juce::String& message, bool isError);

    mutable juce::CriticalSection lock;
    Status status;
    Job job;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Grabber)
};

} // namespace linkdrop
