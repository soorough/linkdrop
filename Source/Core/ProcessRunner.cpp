// LinkDrop - AGPL-3.0 (see LICENSE)
#include "ProcessRunner.h"

#if JUCE_WINDOWS
 // Windows isn't a target yet; fall back to JUCE's ChildProcess, which also
 // takes an argument array (no shell).
#else
 #include <cerrno>
 #include <csignal>
 #include <fcntl.h>
 #include <poll.h>
 #include <spawn.h>
 #include <sys/wait.h>
 #include <unistd.h>

 extern char** environ;
#endif

namespace linkdrop
{

#if JUCE_WINDOWS

struct ProcessRunner::Impl
{
    juce::ChildProcess process;
    juce::String pending;
    bool finished = false;
};

ProcessRunner::ProcessRunner() : impl (std::make_unique<Impl>()) {}
ProcessRunner::~ProcessRunner() { impl->process.kill(); }

juce::Result ProcessRunner::start (const juce::StringArray& argv, const juce::StringArray&)
{
    if (! impl->process.start (argv))
        return juce::Result::fail ("Couldn't start " + argv[0]);

    return juce::Result::ok();
}

bool ProcessRunner::readLines (juce::StringArray& lines, int)
{
    if (impl->finished)
        return false;

    char buffer[4096];
    const auto n = impl->process.readProcessOutput (buffer, sizeof (buffer));

    if (n > 0)
        impl->pending += juce::String::fromUTF8 (buffer, n);

    if (n <= 0 && ! impl->process.isRunning())
    {
        impl->finished = true;
        if (impl->pending.isNotEmpty())
            lines.add (impl->pending);
        impl->pending.clear();
        return true;
    }

    while (true)
    {
        const auto nl = impl->pending.indexOfAnyOf ("\r\n");
        if (nl < 0)
            break;
        lines.add (impl->pending.substring (0, nl));
        impl->pending = impl->pending.substring (nl + 1);
    }

    lines.removeEmptyStrings();
    return true;
}

std::optional<int> ProcessRunner::waitForExit (int timeoutMs)
{
    if (! impl->process.waitForProcessToFinish (timeoutMs))
        return std::nullopt;

    return (int) impl->process.getExitCode();
}

void ProcessRunner::terminate()       { impl->process.kill(); }
void ProcessRunner::forceKill()       { impl->process.kill(); }
bool ProcessRunner::isRunning() const { return impl->process.isRunning(); }

#else

struct ProcessRunner::Impl
{
    std::atomic<pid_t> pid { -1 };
    int readFd = -1;
    std::string pending;
    bool eof = false;
    std::atomic<bool> reaped { false };
    int exitCode = -1;

    void closeRead()
    {
        if (readFd >= 0)
            ::close (readFd);

        readFd = -1;
    }

    void flushLines (juce::StringArray& lines, bool includePartial)
    {
        size_t start = 0;

        for (size_t i = 0; i < pending.size(); ++i)
        {
            if (pending[i] == '\n' || pending[i] == '\r')
            {
                if (i > start)
                    lines.add (juce::String::fromUTF8 (pending.data() + start, (int) (i - start)));

                start = i + 1;
            }
        }

        pending.erase (0, start);

        if (includePartial && ! pending.empty())
        {
            lines.add (juce::String::fromUTF8 (pending.data(), (int) pending.size()));
            pending.clear();
        }
    }
};

ProcessRunner::ProcessRunner() : impl (std::make_unique<Impl>()) {}

ProcessRunner::~ProcessRunner()
{
    if (impl->pid.load() > 0 && ! impl->reaped.load())
    {
        terminate();

        if (! waitForExit (2000))
        {
            forceKill();
            waitForExit();
        }
    }

    impl->closeRead();
}

juce::Result ProcessRunner::start (const juce::StringArray& argv, const juce::StringArray& extraPathDirectories)
{
    jassert (impl->pid.load() < 0); // one process per runner

    if (argv.isEmpty() || ! juce::File::isAbsolutePath (argv[0]))
        return juce::Result::fail ("Internal error: program path must be absolute.");

    int fds[2];

    if (::pipe (fds) != 0)
        return juce::Result::fail ("Couldn't create a pipe: " + juce::String (std::strerror (errno)));

    ::fcntl (fds[0], F_SETFD, FD_CLOEXEC);

    // argv
    std::vector<std::string> argStorage;
    argStorage.reserve ((size_t) argv.size());

    for (const auto& a : argv)
        argStorage.emplace_back (a.toStdString());

    std::vector<char*> args;
    for (auto& a : argStorage)
        args.push_back (a.data());
    args.push_back (nullptr);

    // environment: inherit, but put extra directories first on PATH
    std::vector<std::string> envStorage;
    juce::String existingPath;

    for (char** e = environ; e != nullptr && *e != nullptr; ++e)
    {
        const std::string entry (*e);

        if (entry.rfind ("PATH=", 0) == 0)
            existingPath = juce::String::fromUTF8 (entry.c_str() + 5);
        else
            envStorage.push_back (entry);
    }

    juce::StringArray pathParts (extraPathDirectories);
    pathParts.addTokens (existingPath, ":", {});
    pathParts.removeEmptyStrings();
    pathParts.removeDuplicates (false);
    envStorage.push_back ("PATH=" + pathParts.joinIntoString (":").toStdString());

    std::vector<char*> envp;
    for (auto& e : envStorage)
        envp.push_back (e.data());
    envp.push_back (nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init (&actions);
    posix_spawn_file_actions_addopen (&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2 (&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2 (&actions, fds[1], STDERR_FILENO);

    posix_spawnattr_t attr;
    posix_spawnattr_init (&attr);
    short flags = POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK;
   #if JUCE_MAC
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT; // don't leak the host's file descriptors
   #endif
    posix_spawnattr_setflags (&attr, flags);
    posix_spawnattr_setpgroup (&attr, 0);

    sigset_t defaultSignals, noSignals;
    sigfillset (&defaultSignals);
    sigemptyset (&noSignals);
    posix_spawnattr_setsigdefault (&attr, &defaultSignals);
    posix_spawnattr_setsigmask (&attr, &noSignals);

    pid_t child = -1;
    const auto err = posix_spawn (&child, args[0], &actions, &attr, args.data(), envp.data());

    posix_spawn_file_actions_destroy (&actions);
    posix_spawnattr_destroy (&attr);
    ::close (fds[1]);

    if (err != 0)
    {
        ::close (fds[0]);
        return juce::Result::fail ("Couldn't start " + argv[0] + ": " + juce::String (std::strerror (err)));
    }

    impl->readFd = fds[0];
    impl->pid.store (child);
    return juce::Result::ok();
}

bool ProcessRunner::readLines (juce::StringArray& lines, int timeoutMs)
{
    if (impl->eof)
        return false;

    if (impl->readFd < 0)
    {
        impl->eof = true;
        return false;
    }

    pollfd pfd { impl->readFd, POLLIN, 0 };
    const auto ready = ::poll (&pfd, 1, timeoutMs);

    if (ready < 0 && errno == EINTR)
        return true;

    if (ready <= 0)
        return true; // timeout: still running

    char buffer[4096];
    const auto n = ::read (impl->readFd, buffer, sizeof (buffer));

    if (n > 0)
    {
        impl->pending.append (buffer, (size_t) n);
        impl->flushLines (lines, false);
        return true;
    }

    if (n < 0 && (errno == EINTR || errno == EAGAIN))
        return true;

    // EOF or error
    impl->flushLines (lines, true);
    impl->closeRead();
    impl->eof = true;
    return ! lines.isEmpty();
}

std::optional<int> ProcessRunner::waitForExit (int timeoutMs)
{
    const auto pid = impl->pid.load();

    if (pid <= 0)
        return -1;

    if (impl->reaped.load())
        return impl->exitCode;

    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (0, timeoutMs);

    for (;;)
    {
        int status = 0;
        const auto r = ::waitpid (pid, &status, timeoutMs < 0 ? 0 : WNOHANG);

        if (r == pid)
        {
            impl->exitCode = WIFEXITED (status)   ? WEXITSTATUS (status)
                           : WIFSIGNALED (status) ? 128 + WTERMSIG (status)
                                                  : -1;
            impl->reaped.store (true);
            return impl->exitCode;
        }

        if (r < 0 && errno != EINTR)
        {
            impl->reaped.store (true);
            impl->exitCode = -1;
            return impl->exitCode;
        }

        if (timeoutMs >= 0)
        {
            if (juce::Time::getMillisecondCounter() >= deadline)
                return std::nullopt;

            juce::Thread::sleep (10);
        }
    }
}

void ProcessRunner::terminate()
{
    const auto pid = impl->pid.load();

    // Negative pid: the whole process group (yt-dlp and the ffmpeg it runs).
    if (pid > 0 && ! impl->reaped.load())
        ::kill (-pid, SIGTERM);
}

void ProcessRunner::forceKill()
{
    const auto pid = impl->pid.load();

    if (pid > 0 && ! impl->reaped.load())
        ::kill (-pid, SIGKILL);
}

bool ProcessRunner::isRunning() const
{
    const auto pid = impl->pid.load();
    return pid > 0 && ! impl->reaped.load();
}

#endif

} // namespace linkdrop
