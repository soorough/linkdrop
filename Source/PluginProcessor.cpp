// LinkDrop - AGPL-3.0 (see LICENSE)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Core/GrabCommand.h"
#include "Core/ToolLocator.h"
#include "Core/UrlValidator.h"

LinkDropProcessor::LinkDropProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    grabber.onGrabbed = [this] (const linkdrop::GrabRecord& record)
    {
        modifyState ([&] (linkdrop::LinkDropState& s) { s.addRecord (record); });
    };
}

// `grabber` is the last member, so it is destroyed first: its destructor
// stops the worker thread (and yt-dlp) before the state it writes to goes away.
LinkDropProcessor::~LinkDropProcessor() = default;

//==============================================================================
bool LinkDropProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Any channel layout, as long as the output matches the input.
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return ! in.isDisabled() && in == out;
}

// Pure passthrough: the host gives us the input in the same buffer it reads
// the output from, so leaving it untouched is the whole effect. No latency,
// no allocation, no locks.
void LinkDropProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

void LinkDropProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&)
{
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

//==============================================================================
juce::AudioProcessorEditor* LinkDropProcessor::createEditor()
{
    return new LinkDropEditor (*this);
}

void LinkDropProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    std::unique_ptr<juce::XmlElement> xml;

    {
        const juce::ScopedLock sl (stateLock);
        xml = state.toXml();
    }

    copyXmlToBinary (*xml, destData);
}

void LinkDropProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto loaded = linkdrop::LinkDropState::fromXml (*xml);
        modifyState ([&] (linkdrop::LinkDropState& s) { s = std::move (loaded); });
    }
}

//==============================================================================
template <typename Fn>
void LinkDropProcessor::modifyState (Fn&& fn)
{
    {
        const juce::ScopedLock sl (stateLock);
        fn (state);
    }

    ++stateVersion;
}

linkdrop::LinkDropState LinkDropProcessor::getState() const
{
    const juce::ScopedLock sl (stateLock);
    return state;
}

void LinkDropProcessor::setDestination (const juce::File& folder)
{
    modifyState ([&] (linkdrop::LinkDropState& s) { s.destination = folder; });
}

void LinkDropProcessor::setLastUrl (const juce::String& url)
{
    const juce::ScopedLock sl (stateLock);
    state.lastUrl = url; // the editor already shows it; no refresh needed
}

void LinkDropProcessor::removeRecent (const juce::File& file)
{
    modifyState ([&] (linkdrop::LinkDropState& s)
    {
        std::erase_if (s.recent, [&] (const linkdrop::GrabRecord& r) { return r.file == file; });
    });
}

void LinkDropProcessor::clearRecent()
{
    modifyState ([] (linkdrop::LinkDropState& s) { s.recent.clear(); });
}

//==============================================================================
LinkDropProcessor::Tools LinkDropProcessor::locateTools() const
{
    return { linkdrop::findTool ("yt-dlp", globalSettings->getYtDlpOverride()),
             linkdrop::findTool ("ffmpeg", globalSettings->getFfmpegOverride()) };
}

namespace
{
    juce::StringArray childPathFor (const LinkDropProcessor::Tools& tools)
    {
        // yt-dlp looks on PATH for ffmpeg/ffprobe and JavaScript runtimes (deno, node).
        juce::StringArray dirs;

        for (const auto& f : { tools.ytDlp, tools.ffmpeg })
            if (f != juce::File())
                dirs.add (f.getParentDirectory().getFullPathName());

        dirs.addArray (linkdrop::wellKnownToolDirectories());
        dirs.removeDuplicates (false);
        return dirs;
    }

    /** yt-dlp installed by a package manager can't update itself with -U. */
    juce::String packageManagerUpdateHint (const juce::File& ytDlp)
    {
        const auto real = (ytDlp.isSymbolicLink() ? ytDlp.getLinkedTarget() : ytDlp).getFullPathName();
        const auto path = ytDlp.getFullPathName();

       #if JUCE_WINDOWS
        if (path.containsIgnoreCase ("\\WinGet\\") || real.containsIgnoreCase ("\\WinGet\\"))
            return "This yt-dlp came from winget: run \"winget upgrade yt-dlp.yt-dlp\" instead.";

        if (path.containsIgnoreCase ("\\scoop\\"))
            return "This yt-dlp came from Scoop: run \"scoop update yt-dlp\" instead.";

        if (path.containsIgnoreCase ("\\chocolatey\\"))
            return "This yt-dlp came from Chocolatey: run \"choco upgrade yt-dlp\" instead.";
       #else
        if (real.contains ("/Cellar/") || path.startsWith ("/opt/homebrew/"))
            return "This yt-dlp came from Homebrew: run \"brew upgrade yt-dlp\" in Terminal instead.";
       #endif

        return {};
    }

    juce::String missingToolMessage (const juce::String& name)
    {
       #if JUCE_WINDOWS
        const juce::String install = "winget install " + juce::String (name == "yt-dlp" ? "yt-dlp.yt-dlp" : "Gyan.FFmpeg");
       #else
        const juce::String install = "brew install " + name;
       #endif

        return name + " wasn't found. Install it (" + install + ") or set its location in Settings.";
    }
}

juce::String LinkDropProcessor::startGrab (const juce::String& urlText)
{
    const auto check = linkdrop::validateUrl (urlText);

    if (! check.ok)
        return check.error;

    const auto tools = locateTools();

    if (tools.ytDlp == juce::File())
        return missingToolMessage ("yt-dlp");

    if (tools.ffmpeg == juce::File())
        return missingToolMessage ("ffmpeg");

    const auto destination = getState().destination;

    if (! destination.isDirectory())
        if (const auto created = destination.createDirectory(); created.failed())
            return "Couldn't create " + destination.getFullPathName() + ": " + created.getErrorMessage();

    if (! destination.hasWriteAccess())
        return "Can't write to " + destination.getFullPathName() + ". Choose another folder.";

    linkdrop::Grabber::Job job;
    job.kind = linkdrop::Grabber::Kind::grab;
    job.url = check.url;
    job.argv = linkdrop::buildGrabArguments ({ tools.ytDlp, tools.ffmpeg, destination, check.url });
    job.extraPath = childPathFor (tools);
    job.failHint = "If this keeps happening, try Settings > Update yt-dlp.";

    if (! grabber.start (std::move (job)))
        return "A grab is already running.";

    return {};
}

juce::String LinkDropProcessor::startUpdate()
{
    const auto tools = locateTools();

    if (tools.ytDlp == juce::File())
        return missingToolMessage ("yt-dlp");

    linkdrop::Grabber::Job job;
    job.kind = linkdrop::Grabber::Kind::update;
    job.argv = linkdrop::buildUpdateArguments (tools.ytDlp);
    job.extraPath = childPathFor (tools);

    job.failHint = packageManagerUpdateHint (tools.ytDlp);

    if (! grabber.start (std::move (job)))
        return "Wait for the current grab to finish first.";

    return {};
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LinkDropProcessor();
}
